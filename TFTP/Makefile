CC ?= gcc
CFLAGS ?= -Wall -Wextra -std=c99 -O2
COMMON = tftp_common.c

all: server client

server: server.c $(COMMON) tftp_common.h
	$(CC) $(CFLAGS) server.c $(COMMON) -o server

client: client.c $(COMMON) tftp_common.h
	$(CC) $(CFLAGS) client.c $(COMMON) -o client

clean:
	rm -f server client server.exe client.exe
