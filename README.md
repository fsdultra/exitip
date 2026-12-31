# PortWatch

English | [Português (Brasil)](README.pt-BR.md)

A simple TCP server in C (POSIX sockets) that listens on one or more ports, accepts connections, and replies with the client's IP address.

This version uses `poll()` to monitor multiple listening sockets in a single process.

## Use Cases

PortWatch is useful when you need to confirm how a remote service sees your connection:

- **Discover your outbound IP address**: find the public/egress IP used by a client behind NAT or a firewall.
- **Check per-port or per-service routing**: when different ports or destinations may exit through different links (for example, multi-WAN or policy routing), connect to each listening port to see which source IP is used.
- **Validate firewall/NAT behavior**: confirm whether a specific TCP port is reachable from a client network and which source IP reaches the server.
- **Collect the source IP for allowlisting**: quickly determine the IP address that must be permitted on a remote service or firewall rule.

## Project Structure

```text
PortWatch/
├── src/
│   ├── main.c      # argument parsing and program entry point
│   ├── server.c    # creates sockets, poll() loop, and client handling
│   ├── logger.c    # timestamped logs
│   ├── utils.c     # port validation/parsing
│   └── config.c    # loads ports from a configuration file
├── include/
│   ├── server.h
│   ├── logger.h
│   ├── utils.h
│   └── config.h
├── Makefile
├── LICENSE
├── README.md
└── portwatch.conf.example
```

## Build

```bash
make
```

This produces the `./pw` binary.

## Usage

```bash
./pw [options] <port1> [port2] [port3]...
```

Options:

- `-c, --config <file>`: load ports from a configuration file
- `-h, --help`: show help

Examples:

```bash
./pw 8080 8081 9000
./pw -c /etc/portwatch/portwatch.conf
./pw --config /etc/portwatch/portwatch.conf
./pw -c ports.conf 9000            # combine config and extra port(s)
```

Example `portwatch.conf` (one port per line):

```ini
8080
8081
9000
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

## TODO

- [ ] Add IPv6 support (dual-stack listening and client address reporting)
- [ ] Add UDP support (report source IP/port over UDP)

## License

This project is licensed under the MIT License — see the [LICENSE](LICENSE) file.
