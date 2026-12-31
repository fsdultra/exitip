# PortWatch

[Português (Brasil)](README.md) | English

A simple TCP server in C (POSIX sockets, `poll()`) that replies with the client's IP address. It listens on multiple test ports at once and also on a list port that returns the available test ports.

## Use Cases

- Find the outbound/egress IP of a client behind NAT or firewall.
- Check which IP is used when routing differs per destination port (multi-WAN, policy routing).
- Test whether a TCP port is reachable and collect source IPs for firewall allowlists.

## Build

```bash
make                # builds pw
sudo make install   # optional: installs to /usr/local/bin/pw
make clean          # removes build artifacts
```

## Usage

Test ports must be given either with `-p` or via a `-c` config file (not both):

```bash
pw -p <ports> [-p <ports>...] [-l <list_port>]
pw -c <config_file> [-l <list_port>]
```

Options:

- `-p, --port <ports>`: test ports — single, comma-separated, or range (repeatable; duplicates ignored)
- `-c, --config <file>`: load test ports (and optional `list-port`) from a config file
- `-l, --list-port <port>`: port that lists configured test ports (default: `65535`, overrides config)
- `-v, --version`: show program version
- `-h, --help`: show help

```bash
pw -p 8080 -p 8081 -p 9000
pw -p 8080,8081,9090
pw -p 8080-8090
pw -p 8080,9000-9010 -l 9999            # list port on 9999 instead of 65535
pw -c /etc/portwatch/portwatch.conf
```

### Configuration file

```ini
# Test ports: single, comma-separated, or ranges (one entry per line)
8080,8081
9000-9005

# Optional list port (single port, default: 65535)
list-port 9999
```

Blank lines and `#` comments are ignored. If `--list-port` is also given on the command line, it takes precedence over `list-port` in the file.

### Querying from a client

Use `nc` (or `telnet`) to query the server:

```bash
nc 192.168.1.10 65535   # list port -> outputs: 8080,8081,9000 (for pw -p 8080 -p 8081 -p 9000)
nc 192.168.1.10 8080    # test port -> outputs your outbound IP as seen by the server
```

Note: if `list-port` matches one of the test ports, connecting to it returns the port list instead of the client IP.

The protocol is raw TCP (IPv4), not HTTP: prefer `nc` or `telnet`. Plain `curl` fails with "Received HTTP/0.9"; if using `curl`, pass `--http0.9` (`curl --http0.9 http://192.168.1.10:8080`).

## Running as a Service (systemd)

`portwatch.service.example` runs `pw -c /etc/portwatch/portwatch.conf` by default. `portwatch.conf.example` is provided as a starting config:

```bash
# 1. Install binary
sudo make install

# 2. Install systemd unit
sudo cp portwatch.service.example /etc/systemd/system/portwatch.service

# 3. Install config file
sudo mkdir -p /etc/portwatch
sudo cp portwatch.conf.example /etc/portwatch/portwatch.conf

# 4. Edit ports in the config file (or edit ExecStart in the unit to use -p instead of -c)
sudoedit /etc/portwatch/portwatch.conf

# 5. Enable and start
sudo systemctl daemon-reload
sudo systemctl enable --now portwatch

# 6. Check status and logs
sudo systemctl status portwatch
sudo journalctl -u portwatch -f
```

After editing the config or unit file, run `sudo systemctl restart portwatch` (and `sudo systemctl daemon-reload` if the unit changed).

## TODO / Roadmap

The project's task list and future ideas are maintained in [IDEAS.md](IDEAS.md) (in Portuguese).

## License

MIT — see [LICENSE](LICENSE).
