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
├── portwatch.conf.example
└── portwatch.service.example
```

## Build

```bash
make
```

This produces the `pw` binary.

## Usage

Start the server with one or more test ports:

```bash
pw [options] <port1> [port2] [port3]...
```

Besides the test ports, the server also listens on a port for listing the configured ports: **65535** by default, or another port specified with `--list-port`.

Options:

- `-c, --config <file>`: load ports from a configuration file
- `-l, --list-port <port>`: port for listing configured ports (default: 65535)
- `-h, --help`: show help

Examples:

```bash
# Listen on test ports 8080/8081/9000 (port list on 65535)
pw 8080 8081 9000

# Load test ports from config (port list on 65535, or list-port from config)
pw -c /etc/portwatch/portwatch.conf

# Use a custom port (9999) for listing ports (overrides config)
pw -l 9999 8080 8081
pw --list-port 9999 8080 8081
```

### Listing available ports from the client

To find out which ports the server offers, connect to the list port with `nc` (or `telnet`):

```bash
nc 192.168.1.10 65535        # default list port
# output: 8080,8081,9000

# If started with --list-port 9999:
nc 192.168.1.10 9999
# output: 8080,8081
```

To get your outbound IP for a service, connect to one of those test ports:

```bash
nc 192.168.1.10 8080
```

> Note: the list port (default **65535**) returns the list of test ports instead of the client IP.

Example `portwatch.conf` (one test port per line, plus optional `list-port`):

```ini
# Test ports (one per line)
8080
8081
9000

# Optional port for listing the test ports (default: 65535)
list-port 9999
```

- `list-port` can also be written as `list-port=9999` or `--list-port 9999`.
- When set in the config file, `--list-port` on the command line takes precedence.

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

## Running as a Service (systemd)

An example unit file is provided in `portwatch.service.example`. Follow these steps to install and run it as a service:

**1. Build and install the binary to `/usr/local/bin/pw`:**

```bash
make
sudo make install
```

**2. Copy the example unit file to `/etc/systemd/system/portwatch.service`:**

```bash
sudo cp portwatch.service.example /etc/systemd/system/portwatch.service
```

**3. (Optional) If using the config file in `ExecStart`, create `/etc/portwatch/portwatch.conf`:**

```bash
sudo mkdir -p /etc/portwatch
sudo cp portwatch.conf.example /etc/portwatch/portwatch.conf
```

**4. Edit `/etc/systemd/system/portwatch.service` to adjust ports and `ExecStart` if needed:**

```bash
sudoedit /etc/systemd/system/portwatch.service
```

**5. Reload systemd, enable the service on boot and start it now:**

```bash
sudo systemctl daemon-reload
sudo systemctl enable --now portwatch
```

**6. Check status and view logs:**

```bash
sudo systemctl status portwatch
sudo journalctl -u portwatch -f
```

**Useful commands:**

```bash
sudo systemctl restart portwatch        # restart (e.g., after changing config)
sudo systemctl stop portwatch           # stop now
sudo systemctl disable --now portwatch  # stop and disable on boot
```

## Clean Up

```bash
make clean
```

## TODO

- [ ] Add IPv6 support (dual-stack listening and client address reporting)
- [ ] Add UDP support (report source IP/port over UDP)

## License

This project is licensed under the MIT License — see the [LICENSE](LICENSE) file.
