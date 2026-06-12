#include "tftp_common.h"

int net_init(void) {
#ifdef _WIN32
    WSADATA wsa;
    return WSAStartup(MAKEWORD(2, 2), &wsa);
#else
    signal(SIGCHLD, SIG_IGN);
    return 0;
#endif
}

void net_cleanup(void) {
#ifdef _WIN32
    WSACleanup();
#endif
}

const char *socket_error_text(void) {
#ifdef _WIN32
    static char msg[64];
    snprintf(msg, sizeof(msg), "socket error %d", WSAGetLastError());
    return msg;
#else
    return strerror(errno);
#endif
}

socket_t udp_socket_bind(unsigned short port) {
    socket_t sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock == INVALID_SOCKET) {
        return INVALID_SOCKET;
    }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port);

    if (bind(sock, (struct sockaddr *)&addr, sizeof(addr)) == SOCKET_ERROR) {
        CLOSESOCKET(sock);
        return INVALID_SOCKET;
    }
    return sock;
}

void socket_set_timeout(socket_t sock, int seconds) {
#ifdef _WIN32
    DWORD timeout_ms = (DWORD)(seconds * 1000);
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, (const char *)&timeout_ms, sizeof(timeout_ms));
#else
    struct timeval tv;
    tv.tv_sec = seconds;
    tv.tv_usec = 0;
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
#endif
}

static unsigned short read_u16(const unsigned char *p) {
    return (unsigned short)((p[0] << 8) | p[1]);
}

static void write_u16(unsigned char *p, unsigned short v) {
    p[0] = (unsigned char)(v >> 8);
    p[1] = (unsigned char)(v & 0xff);
}

void lower_string(char *s) {
    while (*s) {
        *s = (char)tolower((unsigned char)*s);
        s++;
    }
}

int parse_packet(const unsigned char *buf, int len, tftp_packet *packet) {
    memset(packet, 0, sizeof(*packet));
    if (len < 2) {
        return -1;
    }

    packet->opcode = read_u16(buf);
    if (packet->opcode == OP_RRQ || packet->opcode == OP_WRQ) {
        int pos = 2;
        int start = pos;
        while (pos < len && buf[pos] != 0) {
            pos++;
        }
        if (pos == len || pos == start || pos - start >= (int)sizeof(packet->filename)) {
            return -1;
        }
        memcpy(packet->filename, buf + start, pos - start);
        packet->filename[pos - start] = '\0';
        pos++;

        start = pos;
        while (pos < len && buf[pos] != 0) {
            pos++;
        }
        if (pos == len || pos == start || pos - start >= (int)sizeof(packet->mode)) {
            return -1;
        }
        memcpy(packet->mode, buf + start, pos - start);
        packet->mode[pos - start] = '\0';
        lower_string(packet->mode);
        return 0;
    }

    if (packet->opcode == OP_DATA) {
        if (len < 4 || len > TFTP_PACKET_SIZE) {
            return -1;
        }
        packet->block = read_u16(buf + 2);
        packet->data_len = len - 4;
        memcpy(packet->data, buf + 4, packet->data_len);
        return 0;
    }

    if (packet->opcode == OP_ACK) {
        if (len != 4) {
            return -1;
        }
        packet->block = read_u16(buf + 2);
        return 0;
    }

    if (packet->opcode == OP_ERROR) {
        if (len < 5) {
            return -1;
        }
        packet->error_code = read_u16(buf + 2);
        int msg_len = len - 4;
        if (msg_len >= (int)sizeof(packet->error_msg)) {
            msg_len = (int)sizeof(packet->error_msg) - 1;
        }
        memcpy(packet->error_msg, buf + 4, msg_len);
        packet->error_msg[msg_len] = '\0';
        return 0;
    }

    return -1;
}

int make_request(unsigned char *buf, unsigned short opcode, const char *filename, const char *mode) {
    int filename_len = (int)strlen(filename);
    int mode_len = (int)strlen(mode);
    if (filename_len <= 0 || mode_len <= 0 || 2 + filename_len + 1 + mode_len + 1 > TFTP_PACKET_SIZE) {
        return -1;
    }
    write_u16(buf, opcode);
    memcpy(buf + 2, filename, filename_len + 1);
    memcpy(buf + 3 + filename_len, mode, mode_len + 1);
    return 2 + filename_len + 1 + mode_len + 1;
}

int make_data(unsigned char *buf, unsigned short block, const unsigned char *data, int len) {
    if (len < 0 || len > TFTP_DATA_SIZE) {
        return -1;
    }
    write_u16(buf, OP_DATA);
    write_u16(buf + 2, block);
    if (len > 0) {
        memcpy(buf + 4, data, len);
    }
    return 4 + len;
}

int make_ack(unsigned char *buf, unsigned short block) {
    write_u16(buf, OP_ACK);
    write_u16(buf + 2, block);
    return 4;
}

int make_error(unsigned char *buf, unsigned short code, const char *message) {
    int msg_len = (int)strlen(message);
    if (msg_len > TFTP_PACKET_SIZE - 5) {
        msg_len = TFTP_PACKET_SIZE - 5;
    }
    write_u16(buf, OP_ERROR);
    write_u16(buf + 2, code);
    memcpy(buf + 4, message, msg_len);
    buf[4 + msg_len] = '\0';
    return 5 + msg_len;
}

int send_error_packet(socket_t sock, const struct sockaddr_in *peer, unsigned short code, const char *message) {
    unsigned char buf[TFTP_PACKET_SIZE];
    int len = make_error(buf, code, message);
    return sendto(sock, (const char *)buf, len, 0, (const struct sockaddr *)peer, sizeof(*peer));
}

int same_peer(const struct sockaddr_in *a, const struct sockaddr_in *b) {
    return a->sin_addr.s_addr == b->sin_addr.s_addr && a->sin_port == b->sin_port;
}
