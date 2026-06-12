#include "tftp_common.h"

typedef struct {
    char server_ip[64];
    unsigned short server_port;
    char mode[32];
    int connected;
} client_state;

static void trim_newline(char *s) {
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == '\n' || s[n - 1] == '\r')) {
        s[--n] = '\0';
    }
}

static int make_server_addr(const client_state *state, struct sockaddr_in *addr) {
    memset(addr, 0, sizeof(*addr));
    addr->sin_family = AF_INET;
    addr->sin_port = htons(state->server_port);
    return inet_pton(AF_INET, state->server_ip, &addr->sin_addr) == 1 ? 0 : -1;
}

static void print_error_packet(const tftp_packet *packet) {
    printf("ERROR %u: %s\n", packet->error_code, packet->error_msg);
}

static int download_file(const client_state *state, const char *remote_name, const char *local_name) {
    socket_t sock = udp_socket_bind(0);
    if (sock == INVALID_SOCKET) {
        printf("could not create UDP socket: %s\n", socket_error_text());
        return 1;
    }
    socket_set_timeout(sock, TFTP_TIMEOUT_SECONDS);

    FILE *fp = fopen(local_name, strcmp(state->mode, "netascii") == 0 ? "w" : "wb");
    if (!fp) {
        printf("could not open local file for writing: %s\n", local_name);
        CLOSESOCKET(sock);
        return 1;
    }

    struct sockaddr_in server;
    if (make_server_addr(state, &server) != 0) {
        printf("invalid server address\n");
        fclose(fp);
        CLOSESOCKET(sock);
        return 1;
    }

    unsigned char request[TFTP_PACKET_SIZE];
    int request_len = make_request(request, OP_RRQ, remote_name, state->mode);
    unsigned char ack[TFTP_PACKET_SIZE];
    unsigned char recvbuf[TFTP_PACKET_SIZE];
    unsigned short expected = 1;
    int retries = 0;
    int have_transfer_peer = 0;
    struct sockaddr_in transfer_peer;

    sendto(sock, (const char *)request, request_len, 0, (const struct sockaddr *)&server, sizeof(server));

    for (;;) {
        struct sockaddr_in peer;
        socklen_t peer_len = sizeof(peer);
        int got = recvfrom(sock, (char *)recvbuf, sizeof(recvbuf), 0, (struct sockaddr *)&peer, &peer_len);
        if (got < 0) {
            if (++retries > TFTP_MAX_RETRIES) {
                printf("transfer timed out\n");
                fclose(fp);
                CLOSESOCKET(sock);
                return 1;
            }
            if (expected == 1 && !have_transfer_peer) {
                sendto(sock, (const char *)request, request_len, 0, (const struct sockaddr *)&server, sizeof(server));
            }
            continue;
        }
        retries = 0;

        if (!have_transfer_peer) {
            transfer_peer = peer;
            have_transfer_peer = 1;
        } else if (!same_peer(&transfer_peer, &peer)) {
            send_error_packet(sock, &peer, ERR_UNKNOWN_ID, "Unknown transfer ID");
            continue;
        }

        tftp_packet packet;
        if (parse_packet(recvbuf, got, &packet) != 0) {
            send_error_packet(sock, &peer, ERR_ILLEGAL, "Illegal TFTP operation");
            continue;
        }
        if (packet.opcode == OP_ERROR) {
            print_error_packet(&packet);
            fclose(fp);
            CLOSESOCKET(sock);
            return 1;
        }
        if (packet.opcode != OP_DATA) {
            send_error_packet(sock, &peer, ERR_ILLEGAL, "Expected DATA");
            fclose(fp);
            CLOSESOCKET(sock);
            return 1;
        }

        if (packet.block == expected) {
            if (packet.data_len > 0 && fwrite(packet.data, 1, packet.data_len, fp) != (size_t)packet.data_len) {
                send_error_packet(sock, &peer, ERR_DISK_FULL, "Disk full or allocation exceeded");
                fclose(fp);
                CLOSESOCKET(sock);
                return 1;
            }
            int ack_len = make_ack(ack, packet.block);
            sendto(sock, (const char *)ack, ack_len, 0, (const struct sockaddr *)&transfer_peer, sizeof(transfer_peer));
            expected++;
            if (packet.data_len < TFTP_DATA_SIZE) {
                break;
            }
        } else if (packet.block == (unsigned short)(expected - 1)) {
            int ack_len = make_ack(ack, packet.block);
            sendto(sock, (const char *)ack, ack_len, 0, (const struct sockaddr *)&transfer_peer, sizeof(transfer_peer));
        }
    }

    fclose(fp);
    CLOSESOCKET(sock);
    printf("downloaded %s to %s\n", remote_name, local_name);
    return 0;
}

static int upload_file(const client_state *state, const char *local_name, const char *remote_name) {
    FILE *fp = fopen(local_name, strcmp(state->mode, "netascii") == 0 ? "r" : "rb");
    if (!fp) {
        printf("could not open local file for reading: %s\n", local_name);
        return 1;
    }

    socket_t sock = udp_socket_bind(0);
    if (sock == INVALID_SOCKET) {
        printf("could not create UDP socket: %s\n", socket_error_text());
        fclose(fp);
        return 1;
    }
    socket_set_timeout(sock, TFTP_TIMEOUT_SECONDS);

    struct sockaddr_in server;
    if (make_server_addr(state, &server) != 0) {
        printf("invalid server address\n");
        fclose(fp);
        CLOSESOCKET(sock);
        return 1;
    }

    unsigned char request[TFTP_PACKET_SIZE];
    int request_len = make_request(request, OP_WRQ, remote_name, state->mode);
    unsigned char recvbuf[TFTP_PACKET_SIZE];
    struct sockaddr_in transfer_peer;
    int have_transfer_peer = 0;
    int retries = 0;

    sendto(sock, (const char *)request, request_len, 0, (const struct sockaddr *)&server, sizeof(server));

    for (;;) {
        struct sockaddr_in peer;
        socklen_t peer_len = sizeof(peer);
        int got = recvfrom(sock, (char *)recvbuf, sizeof(recvbuf), 0, (struct sockaddr *)&peer, &peer_len);
        if (got < 0) {
            if (++retries > TFTP_MAX_RETRIES) {
                printf("transfer timed out waiting for ACK 0\n");
                fclose(fp);
                CLOSESOCKET(sock);
                return 1;
            }
            sendto(sock, (const char *)request, request_len, 0, (const struct sockaddr *)&server, sizeof(server));
            continue;
        }
        tftp_packet packet;
        if (parse_packet(recvbuf, got, &packet) == 0 && packet.opcode == OP_ERROR) {
            print_error_packet(&packet);
            fclose(fp);
            CLOSESOCKET(sock);
            return 1;
        }
        if (parse_packet(recvbuf, got, &packet) == 0 && packet.opcode == OP_ACK && packet.block == 0) {
            transfer_peer = peer;
            have_transfer_peer = 1;
            break;
        }
    }

    if (!have_transfer_peer) {
        fclose(fp);
        CLOSESOCKET(sock);
        return 1;
    }

    unsigned char data[TFTP_DATA_SIZE];
    unsigned char packetbuf[TFTP_PACKET_SIZE];
    unsigned short block = 1;
    int data_len;

    do {
        data_len = (int)fread(data, 1, TFTP_DATA_SIZE, fp);
        int packet_len = make_data(packetbuf, block, data, data_len);
        retries = 0;

        while (retries <= TFTP_MAX_RETRIES) {
            sendto(sock, (const char *)packetbuf, packet_len, 0, (const struct sockaddr *)&transfer_peer, sizeof(transfer_peer));

            struct sockaddr_in peer;
            socklen_t peer_len = sizeof(peer);
            int got = recvfrom(sock, (char *)recvbuf, sizeof(recvbuf), 0, (struct sockaddr *)&peer, &peer_len);
            if (got < 0) {
                retries++;
                continue;
            }
            if (!same_peer(&transfer_peer, &peer)) {
                send_error_packet(sock, &peer, ERR_UNKNOWN_ID, "Unknown transfer ID");
                continue;
            }

            tftp_packet ack;
            if (parse_packet(recvbuf, got, &ack) == 0 && ack.opcode == OP_ACK && ack.block == block) {
                break;
            }
            if (ack.opcode == OP_ERROR) {
                print_error_packet(&ack);
                fclose(fp);
                CLOSESOCKET(sock);
                return 1;
            }
        }

        if (retries > TFTP_MAX_RETRIES) {
            printf("transfer timed out\n");
            fclose(fp);
            CLOSESOCKET(sock);
            return 1;
        }
        block++;
    } while (data_len == TFTP_DATA_SIZE);

    fclose(fp);
    CLOSESOCKET(sock);
    printf("uploaded %s to %s\n", local_name, remote_name);
    return 0;
}

static void show_help(void) {
    printf("commands:\n");
    printf("  connect <ip> [port]\n");
    printf("  get <remote-file> [local-file]\n");
    printf("  put <local-file> [remote-file]\n");
    printf("  mode <octet|netascii>\n");
    printf("  bye | quit\n");
}

int main(void) {
    if (net_init() != 0) {
        fprintf(stderr, "network initialization failed\n");
        return 1;
    }

    client_state state;
    memset(&state, 0, sizeof(state));
    strcpy(state.mode, "octet");
    state.server_port = TFTP_DEFAULT_PORT;

    printf("TFTP client. Type help for commands.\n");
    char line[512];
    while (1) {
        printf("tftp> ");
        fflush(stdout);
        if (!fgets(line, sizeof(line), stdin)) {
            break;
        }
        trim_newline(line);
        if (!*line) {
            continue;
        }

        char *cmd = strtok(line, " \t");
        char *arg1 = strtok(NULL, " \t");
        char *arg2 = strtok(NULL, " \t");
        lower_string(cmd);

        if (strcmp(cmd, "bye") == 0 || strcmp(cmd, "quit") == 0) {
            break;
        } else if (strcmp(cmd, "help") == 0 || strcmp(cmd, "?") == 0) {
            show_help();
        } else if (strcmp(cmd, "connect") == 0) {
            if (!arg1) {
                printf("usage: connect <ip> [port]\n");
                continue;
            }
            strncpy(state.server_ip, arg1, sizeof(state.server_ip) - 1);
            state.server_port = arg2 ? (unsigned short)atoi(arg2) : TFTP_DEFAULT_PORT;
            state.connected = 1;
            printf("connected to %s:%u\n", state.server_ip, state.server_port);
        } else if (strcmp(cmd, "mode") == 0) {
            if (!arg1) {
                printf("current mode: %s\n", state.mode);
                continue;
            }
            lower_string(arg1);
            if (strcmp(arg1, "octet") != 0 && strcmp(arg1, "netascii") != 0) {
                printf("mode must be octet or netascii\n");
                continue;
            }
            strncpy(state.mode, arg1, sizeof(state.mode) - 1);
            printf("mode set to %s\n", state.mode);
        } else if (strcmp(cmd, "get") == 0) {
            if (!state.connected) {
                printf("not connected. use: connect <ip> [port]\n");
                continue;
            }
            if (!arg1) {
                printf("usage: get <remote-file> [local-file]\n");
                continue;
            }
            download_file(&state, arg1, arg2 ? arg2 : arg1);
        } else if (strcmp(cmd, "put") == 0) {
            if (!state.connected) {
                printf("not connected. use: connect <ip> [port]\n");
                continue;
            }
            if (!arg1) {
                printf("usage: put <local-file> [remote-file]\n");
                continue;
            }
            upload_file(&state, arg1, arg2 ? arg2 : arg1);
        } else {
            printf("unknown command: %s\n", cmd);
            show_help();
        }
    }

    net_cleanup();
    return 0;
}
