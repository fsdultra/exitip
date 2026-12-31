# PortWatch

A simple TCP server in C (POSIX sockets) that listens on one or more ports, accepts connections, and replies with the client's IP address.

This version uses `poll()` to monitor multiple listening sockets in a single process.

## Project Structure

```text
PortWatch/
├── src/
│   ├── main.c      # validates arguments and starts the server
│   ├── server.c    # creates sockets, poll() loop, and client handling
│   ├── logger.c    # timestamped logs
│   └── utils.c     # port validation/parsing
├── include/
│   ├── server.h
│   ├── logger.h
│   └── utils.h
├── Makefile
├── LICENSE
└── README.md
```

## Build

```bash
make
```

This produces the `./pw` binary.

## Usage

Provide one or more ports:

```bash
./pw 8080
./pw 8080 8081 9000
```

Example output:

```text
[2026-12-30 22:10:00] server listening ports=8080,8081
[2026-12-30 22:10:05] tcp src=127.0.0.1 sport=54321 dport=8080
```

## Quick Test

In another terminal, run:

```bash
nc 127.0.0.1 8080
```

The server logs the connection and sends back the client's IP address.

## Clean Up

```bash
make clean
```

## License

This project is licensed under the MIT License — see the [LICENSE](LICENSE) file.
