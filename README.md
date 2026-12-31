# PortWatch

English | [Português (Brasil)](README.pt-BR.md)

A simple TCP server in C (POSIX sockets, `poll()`) that replies with the client's IP address. It listens on multiple test ports at once and also on a list port that returns the available test ports.

## Use Cases

- Find the outbound/egress IP of a client behind NAT or firewall.
- Check which IP is used when routing differs per destination port (multi-WAN, policy routing).
- Test whether a TCP port is reachable and collect source IPs for firewall allowlists.

## Build

```bash
make                # builds ./pw
sudo make install   # optional: installs to /usr/local/bin/pw
make clean          # removes build artifacts
```

## Usage

```bash
./pw [options] <ports...>
```

Options:

- `-c, --config <file>`: load ports (and optional `list-port`) from a config file
- `-l, --list-port <port>`: port that lists configured test ports (default: `65535`)
- `-h, --help`: show help

Test ports accept single ports, comma-separated lists, and ranges. Duplicates are ignored.

```bash
./pw 8080 8081 9000
./pw 8080,8081,9090
./pw 8080-8090
./pw 8080,9000-9010 10000 -l 9999   # list port on 9999 instead of 65535
```

### Configuration file

```ini
# Test ports: single, comma-separated, or ranges (one entry per line)
8080,8081
9000-9005

# Optional list port (default: 65535)
list-port 9999
```

- Blank lines and `#` comments are ignored. `list-port=9999` and `--list-port 9999` also work.
- `list-port` must be a single port. CLI `--list-port` overrides the config file.

### Querying from a client

Use `nc` (or `telnet`) to query the server:

```bash
nc 192.168.1.10 65535   # list port -> outputs: 8080,8081,9000 (for ./pw 8080 8081 9000)
nc 192.168.1.10 8080    # test port -> outputs your outbound IP as seen by the server
```

Note: if `list-port` matches one of the test ports, connecting to it returns the port list instead of the client IP.

## Running as a Service (systemd)

`portwatch.service.example` and `portwatch.conf.example` are provided as starting points:

```bash
# 1. Install binary
sudo make install

# 2. Install systemd unit
sudo cp portwatch.service.example /etc/systemd/system/portwatch.service

# 3. (Optional) Install config file (needed if ExecStart uses -c)
sudo mkdir -p /etc/portwatch
sudo cp portwatch.conf.example /etc/portwatch/portwatch.conf

# 4. Review ports and ExecStart in the unit file
sudoedit /etc/systemd/system/portwatch.service

# 5. Enable and start
sudo systemctl daemon-reload
sudo systemctl enable --now portwatch

# 6. Check status and logs
sudo systemctl status portwatch
sudo journalctl -u portwatch -f
```

After changing the config or unit file, run `sudo systemctl daemon-reload` (unit changes only) and `sudo systemctl restart portwatch`.

## TODO

- [ ] IPv6 support
- [ ] UDP support

## License

MIT — see [LICENSE](LICENSE).
