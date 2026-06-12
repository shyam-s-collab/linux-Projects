# Mini Shell

## Introduction
Mini Shell is a Linux system programming project developed in C that simulates the basic functionality of a Unix shell. It allows users to execute Linux commands and demonstrates process creation and management using system calls.

## Features
- Execute Linux commands
- Foreground and background process handling
- Input and output redirection
- Pipe implementation
- Built-in shell commands

## Technologies Used
- C Programming
- Linux System Calls
- Process Management
- Inter-Process Communication (IPC)

## Key System Calls
- fork()
- exec()
- wait()
- pipe()
- dup2()

## Compilation and Execution
```bash
gcc *.c -o minishell
./minishell
```

## Learning Outcomes
- Process creation and management
- Command execution in Linux
- Pipe and redirection handling
- Shell architecture understanding

## Applications
- Command Line Interpreters
- Operating System Learning
- Process Management Systems

## Conclusion
Mini Shell provides practical experience with Linux system programming and demonstrates how command-line interpreters work.

---

# TFTP (Trivial File Transfer Protocol)

## Introduction
TFTP is a networking project developed in C that enables file transfer between a client and server using the Trivial File Transfer Protocol over UDP.

## Features
- File upload and download
- Client-server communication
- UDP socket programming
- Packet-based data transfer
- Error handling

## Technologies Used
- C Programming
- Socket Programming
- UDP Protocol
- Linux Networking APIs

## Project Components

### Client
- Sends file transfer requests
- Receives files from server
- Handles acknowledgments

### Server
- Processes client requests
- Sends requested files
- Manages file transfers

## Compilation and Execution

### Server
```bash
gcc server.c -o server
./server
```

### Client
```bash
gcc client.c -o client
./client
```

## Learning Outcomes
- Socket programming
- UDP communication
- Client-server architecture
- Network protocol implementation

## Applications
- File Transfer Systems
- Embedded Device Updates
- Network Boot Services

## Conclusion
The TFTP project demonstrates file transfer using UDP and provides hands-on experience with networking and protocol implementation.
