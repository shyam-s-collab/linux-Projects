#include "tftp_common.h"

typedef struct {
    unsigned short worker_port;
    struct sockaddr_in client;
    tftp_packet request;
} worker_job;

static unsigned short next_worker_port = TFTP_FIRST_WORKER_PORT;

static int valid_filename(const char *name) {
    if (!name || !*name || strstr(name, "..") || strchr(name, '/') || strchr(name, '\\')) {
        return 0;
    }
    return 1;
}

static const char *open_mode_for_read(const char *mode) {
    return strcmp(mode, "netascii") == 0 ? "r" : "rb";
}

static const char *open_mode_for_write(const char *mode) {
    return strcmp(mode, "netascii") == 0 ? "w" : "wb";
}

static int send_file(socket_t sock, const struct sockaddr_in *client, const tftp_packet *request) {
    FILE *fp = fopen(request->filename, open_mode_for_read(request->mode));
    if (!fp) {
        send_error_packet(sock, client, ERR_NOT_FOUND, "File not found");
        return 1;
    }

    unsigned char data[TFTP_DATA_SIZE];
    unsigned char packet[TFTP_PACKET_SIZE];
    unsigned char recvbuf[TFTP_PACKET_SIZE];
    unsigned short block = 1;
    int last_len;

    do {
        last_len = (int)fread(data, 1, TFTP_DATA_SIZE, fp);
        int packet_len = make_data(packet, block, data, last_len);
        int retries = 0;

        while (retries <= TFTP_MAX_RETRIES) {
            sendto(sock, (const char *)packet, packet_len, 0, (const struct sockaddr *)client, sizeof(*client));

            struct sockaddr_in peer;
            socklen_t peer_len = sizeof(peer);
            int got = recvfrom(sock, (char *)recvbuf, sizeof(recvbuf), 0, (struct sockaddr *)&peer, &peer_len);
            if (got < 0) {
                retries++;
                continue;
            }
            if (!same_peer(client, &peer)) {
                send_error_packet(sock, &peer, ERR_UNKNOWN_ID, "Unknown transfer ID");
                continue;
            }

            tftp_packet ack;
            if (parse_packet(recvbuf, got, &ack) == 0 && ack.opcode == OP_ACK && ack.block == block) {
                break;
            }
            if (ack.opcode == OP_ERROR) {
                fclose(fp);
                return 1;
            }
        }

        if (retries > TFTP_MAX_RETRIES) {
            fclose(fp);
            return 1;
        }
        block++;
    } while (last_len == TFTP_DATA_SIZE);

    fclose(fp);
    return 0;
}

static int receive_file(socket_t sock, const struct sockaddr_in *client, const tftp_packet *request) {
    FILE *existing = fopen(request->filename, "rb");
    if (existing) {
        fclose(existing);
        send_error_packet(sock, client, ERR_EXISTS, "File exists");
        return 1;
    }

    FILE *fp = fopen(request->filename, open_mode_for_write(request->mode));
    if (!fp) {
        send_error_packet(sock, client, ERR_ACCESS, "Access violation");
        return 1;
    }

    unsigned char ack[TFTP_PACKET_SIZE];
    unsigned char recvbuf[TFTP_PACKET_SIZE];
    unsigned short expected = 1;
    int ack_len = make_ack(ack, 0);
    sendto(sock, (const char *)ack, ack_len, 0, (const struct sockaddr *)client, sizeof(*client));

    for (;;) {
        struct sockaddr_in peer;
        socklen_t peer_len = sizeof(peer);
        int got = recvfrom(sock, (char *)recvbuf, sizeof(recvbuf), 0, (struct sockaddr *)&peer, &peer_len);

        if (got < 0) {
            if (expected == 1) {
                sendto(sock, (const char *)ack, ack_len, 0, (const struct sockaddr *)client, sizeof(*client));
                continue;
            }
            fclose(fp);
            return 1;
        }

        if (!same_peer(client, &peer)) {
            send_error_packet(sock, &peer, ERR_UNKNOWN_ID, "Unknown transfer ID");
            continue;
        }

        tftp_packet data;
        if (parse_packet(recvbuf, got, &data) != 0 || data.opcode != OP_DATA) {
            send_error_packet(sock, client, ERR_ILLEGAL, "Illegal TFTP operation");
            fclose(fp);
            return 1;
        }

        if (data.block == expected) {
            if (data.data_len > 0 && fwrite(data.data, 1, data.data_len, fp) != (size_t)data.data_len) {
                send_error_packet(sock, client, ERR_DISK_FULL, "Disk full or allocation exceeded");
                fclose(fp);
                return 1;
            }
            ack_len = make_ack(ack, data.block);
            sendto(sock, (const char *)ack, ack_len, 0, (const struct sockaddr *)client, sizeof(*client));
            expected++;
            if (data.data_len < TFTP_DATA_SIZE) {
                break;
            }
        } else if (data.block == (unsigned short)(expected - 1)) {
            ack_len = make_ack(ack, data.block);
            sendto(sock, (const char *)ack, ack_len, 0, (const struct sockaddr *)client, sizeof(*client));
        }
    }

    fclose(fp);
    return 0;
}

static THREAD_RET worker_main(void *arg) {
    worker_job *job = (worker_job *)arg;
    socket_t sock = udp_socket_bind(job->worker_port);
    if (sock == INVALID_SOCKET) {
        fprintf(stderr, "worker bind failed on port %u: %s\n", job->worker_port, socket_error_text());
        free(job);
#ifdef _WIN32
        return 1;
#else
        exit(1);
#endif
    }
    socket_set_timeout(sock, TFTP_TIMEOUT_SECONDS);

    printf("worker port %u handling %s %s\n", job->worker_port,
           job->request.opcode == OP_RRQ ? "RRQ" : "WRQ", job->request.filename);

    if (!valid_filename(job->request.filename)) {
        send_error_packet(sock, &job->client, ERR_ACCESS, "Access violation");
    } else if (strcmp(job->request.mode, "octet") != 0 && strcmp(job->request.mode, "netascii") != 0) {
        send_error_packet(sock, &job->client, ERR_ILLEGAL, "Unsupported transfer mode");
    } else if (job->request.opcode == OP_RRQ) {
        send_file(sock, &job->client, &job->request);
    } else if (job->request.opcode == OP_WRQ) {
        receive_file(sock, &job->client, &job->request);
    }

    CLOSESOCKET(sock);
    free(job);
#ifdef _WIN32
    return 0;
#else
    exit(0);
#endif
}

static void launch_worker(worker_job *job) {
#ifdef _WIN32
    HANDLE thread = CreateThread(NULL, 0, worker_main, job, 0, NULL);
    if (thread) {
        CloseHandle(thread);
    } else {
        fprintf(stderr, "CreateThread failed\n");
        free(job);
    }
#else
    pid_t pid = fork();
    if (pid == 0) {
        worker_main(job);
    } else if (pid < 0) {
        perror("fork");
        free(job);
    } else {
        free(job);
    }
#endif
}

int main(int argc, char **argv) {
    unsigned short port = TFTP_DEFAULT_PORT;
    if (argc > 1) {
        port = (unsigned short)atoi(argv[1]);
    }

    if (net_init() != 0) {
        fprintf(stderr, "network initialization failed\n");
        return 1;
    }

    socket_t sock = udp_socket_bind(port);
    if (sock == INVALID_SOCKET) {
        fprintf(stderr, "server bind failed on port %u: %s\n", port, socket_error_text());
        net_cleanup();
        return 1;
    }

    printf("TFTP server listening on UDP port %u\n", port);
    printf("worker ports start at %u\n", TFTP_FIRST_WORKER_PORT);

    for (;;) {
        unsigned char buf[TFTP_PACKET_SIZE];
        struct sockaddr_in client;
        socklen_t client_len = sizeof(client);
        int got = recvfrom(sock, (char *)buf, sizeof(buf), 0, (struct sockaddr *)&client, &client_len);
        if (got < 0) {
            continue;
        }

        tftp_packet request;
        if (parse_packet(buf, got, &request) != 0 || (request.opcode != OP_RRQ && request.opcode != OP_WRQ)) {
            send_error_packet(sock, &client, ERR_ILLEGAL, "Illegal TFTP operation");
            continue;
        }

        worker_job *job = (worker_job *)calloc(1, sizeof(*job));
        if (!job) {
            send_error_packet(sock, &client, ERR_UNDEFINED, "Out of memory");
            continue;
        }
        job->worker_port = next_worker_port++;
        job->client = client;
        job->request = request;
        launch_worker(job);
    }
}
