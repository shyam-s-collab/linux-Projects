@echo off
set CFLAGS=-Wall -Wextra -std=c99 -O2
gcc %CFLAGS% server.c tftp_common.c -lws2_32 -o server.exe
if errorlevel 1 exit /b 1
gcc %CFLAGS% client.c tftp_common.c -lws2_32 -o client.exe
if errorlevel 1 exit /b 1
echo Built server.exe and client.exe
