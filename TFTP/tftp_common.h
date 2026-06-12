#ifndef TFTP_COMMON_H
#define TFTP_COMMON_H

#ifdef _WIN32
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0600
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
typedef SOCKET socket_t;
#define CLOSESOCKET closesocket
#define THREAD_RET DWORD WINAPI
#else
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
typedef int socket_t;
#define INVALID_SOCKET (-1)
#define SOCKET_ERROR (-1)
#define CLOSESOCKET close
#define THREAD_RET void *
#endif

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TFTP_DEFAULT_PORT 6969
#define TFTP_FIRST_WORKER_PORT 20000
#define TFTP_DATA_SIZE 512
#define TFTP_PACKET_SIZE 516
#define TFTP_TIMEOUT_SECONDS 2
#define TFTP_MAX_RETRIES 8

#define OP_RRQ 1
#define OP_WRQ 2
#define OP_DATA 3
#define OP_ACK 4
#define OP_ERROR 5

#define ERR_UNDEFINED 0
#define ERR_NOT_FOUND 1
#define ERR_ACCESS 2
#define ERR_DISK_FULL 3
#define ERR_ILLEGAL 4
#define ERR_UNKNOWN_ID 5
#define ERR_EXISTS 6
#define ERR_NO_USER 7

typedef struct {
    unsigned short opcode;
    unsigned short block;
    unsigned short error_code;
    char filename[260];
    char mode[32];
    unsigned char data[TFTP_DATA_SIZE];
    int data_len;
    char error_msg[256];
} tftp_packet;

int net_init(void);
void net_cleanup(void);
socket_t udp_socket_bind(unsigned short port);
void socket_set_timeout(socket_t sock, int seconds);
int parse_packet(const unsigned char *buf, int len, tftp_packet *packet);
int make_request(unsigned char *buf, unsigned short opcode, const char *filename, const char *mode);
int make_data(unsigned char *buf, unsigned short block, const unsigned char *data, int len);
int make_ack(unsigned char *buf, unsigned short block);
int make_error(unsigned char *buf, unsigned short code, const char *message);
int send_error_packet(socket_t sock, const struct sockaddr_in *peer, unsigned short code, const char *message);
int same_peer(const struct sockaddr_in *a, const struct sockaddr_in *b);
void lower_string(char *s);
const char *socket_error_text(void);

#endif
