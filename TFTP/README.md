# TFTP Project

This is a compact Trivial File Transfer Protocol implementation based on RFC 1350.

## Features

- UDP TFTP RRQ and WRQ.
- Packet opcodes 1 through 5: RRQ, WRQ, DATA, ACK, ERROR.
- 512-byte DATA blocks with block numbers.
- Final DATA packet shorter than 512 bytes ends a download/upload.
- Timeout and retransmission support.
- Error packets for file not found, access violation, disk full, illegal operation, unknown transfer ID, and file exists.
- Interactive client commands: `connect`, `get`, `put`, `mode`, `bye`, `quit`.
- Server runs continuously.
- Server worker transfer ports start at UDP port `20000`.
- On Linux/macOS the server uses `fork()` for each transfer. On Windows it uses a worker thread because Windows does not provide POSIX `fork()`.

## Build

Linux/macOS:

```sh
make
```

Windows with MinGW GCC:

```bat
build_windows.bat
```

## Run

Start the server:

```sh
./server 6969
```

On Windows:

```bat
server.exe 6969
```

Start the client:

```sh
./client
```

On Windows:

```bat
client.exe
```

Client commands:

```text
connect 127.0.0.1 6969
mode octet
get server_file.txt local_copy.txt
put local_file.txt uploaded_file.txt
bye
```

`mode netascii` is also accepted. For `netascii`, files are opened in text mode; for `octet`, files are opened in binary mode.

## Notes

For safety, the server only allows filenames in its current directory. Paths containing `/`, `\`, or `..` are rejected as access violations.
