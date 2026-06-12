# Test Report

Test environment:

- Windows, MinGW GCC 8.1.0
- UDP loopback: `127.0.0.1`
- Server port used for test: `6978`

Build command:

```bat
build_windows.bat
```

Result:

```text
Built server.exe and client.exe
```

Functional test:

```text
connect 127.0.0.1 6978
mode octet
get server_file.txt downloaded.txt
put client_file.txt uploaded.txt
bye
```

Result:

```text
downloaded server_file.txt to downloaded.txt
uploaded client_file.txt to uploaded.txt
DownloadMatches : True
UploadMatches   : True
DownloadedBytes : 38
UploadedBytes   : 42
```

The download and upload outputs matched their source files byte-for-byte.
