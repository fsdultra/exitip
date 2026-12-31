# ExitIP

[Português (Brasil)](README.md) | English

Find out **which outbound IP** your traffic uses **for each destination port** — built for multi-WAN, policy-based routing (routing by port/destination), NAT, and firewall diagnostics, where traditional "what is my IP" services (answering only on ports 80/443 via the default route) cannot show the alternate path. ExitIP is a C server (POSIX sockets, `poll()`) that listens on multiple test ports at once and replies with the client IP seen by the server, plus a list port that reports the active test ports.

## Use Cases

- Find the outbound/egress IP of a client behind NAT/CGNAT or firewall.
- Check which IP is used when routing differs per destination port (multi-WAN, policy routing, DNAT).
- Inspect how NAT maps source ports (`-s` or `-j`).
- Test whether a TCP port is reachable and collect source IPs for firewall allowlists.

## Build

```bash
make                # builds exitip
sudo make install   # optional: installs to /usr/local/bin/exitip
make clean          # removes build artifacts
```

## Usage

Test ports must be given either with `-p` or via a `-c` config file (not both). All other options can be combined freely:

```bash
exitip -p <ports> [-p <ports>...] [options]
exitip -c <config_file> [options]
```

Options:

- `-p, --port <ports>`: test ports — single, comma-separated, or range (repeatable; duplicates ignored)
- `-c, --config <file>`: load test ports (and optional `list-port`) from a config file
- `-l, --list-port <port>`: port that lists configured test ports (default: `65535`, overrides config)
- `-b, --bind <ip>`: local IPv4 address to listen on (default: `0.0.0.0`, all interfaces)
- `-s, --source-port`: include client source port in plain text output (`ip:port`)
- `-j, --json`: output responses in JSON format
- `-q, --quiet`: quiet mode — suppress per-connection logs (startup and error logs are still written)
- `-r, --rate-limit <n>`: limit connections per client IP in a 60-second window (`0` disables; CLI overrides config)
- `-v, --version`: show program version
- `-h, --help`: show help

```bash
exitip -p 8080 -p 8081 -p 9000
exitip -p 8080,8081,9090
exitip -p 8080-8090
exitip -p 8080,9000-9010 -l 9999        # list port on 9999 instead of 65535
exitip -p 8080,8081 -b 192.168.1.10     # listen only on 192.168.1.10 (e.g., a single WAN link)
exitip -c /etc/exitip/exitip.conf -s    # load ports from config and include source port
```

### Configuration file

```ini
# Test ports: single, comma-separated, or ranges (one entry per line)
8080,8081
9000-9005

# Optional list port (single port, default: 65535)
list-port 9999
```

Blank lines and `#` comments are ignored. If `--list-port` is also given on the command line, it takes precedence over `list-port` in the file. Options `-b`, `-s`, `-j`, and `-r` can be combined with `-c` (including in the systemd `ExecStart`).

The file also accepts `rate-limit N` and `allow IP` or `allow CIDR` rules. If at least one `allow` rule exists, only matching clients are accepted. Without `allow` rules, all clients are allowed:

```ini
rate-limit 60
allow 192.168.1.0/24
allow 10.0.0.5
```

### Querying from a client

ExitIP automatically detects whether a client speaks **raw TCP** or **HTTP** on the same port (IPv4). There is no mode switch needed on the server:

**Raw TCP (`nc` or `telnet`):**

```bash
nc 192.168.1.10 8080    # test port -> outputs: 203.0.113.10
nc 192.168.1.10 65535   # list port -> outputs: 8080,8081,9000
```

- With `-s`, test ports reply `ip:port` (e.g. `203.0.113.10:51234`).
- With `-j`, test ports reply `{"ip":"203.0.113.10","sport":51234,"dport":8080}` and the list port replies `{"ports":[8080,8081,9000]}`.

**HTTP (`curl` or a browser):**

```bash
curl http://192.168.1.10:8080/     # HTTP/1.1 200 OK, Content-Type: text/plain -> body: your IP
curl http://192.168.1.10:65535/    # on the list port -> body: port list
```

Or open `http://192.168.1.10:8080/` directly in a browser. HTTP requests receive `200 OK` with `Content-Type: text/plain` (or `application/json` when `-j` is enabled).

Note: if `list-port` matches one of the test ports, connecting to it returns the port list instead of the client IP.

## Tests

Requires Python 3 (standard library only, no extra packages):

```bash
make test
```

The tests start the server on automatically chosen free ports (so they do not clash with running services) and cover `-p` parsing (lists/ranges/duplicates), `-c`, `list-port` precedence, `-b`/`--bind`, `-s`, `-j`, `-q`/`--quiet`, `--rate-limit`, IPv4/CIDR ACLs, raw TCP, HTTP (`GET`/`HEAD`), TCP/HTTP coexistence, clean connection close (no TCP RST), and CLI/config error cases.

In addition, GitHub Actions (`.github/workflows/ci.yml`) builds with `-Werror` and runs `make test` on every push and pull request — once normally and once under AddressSanitizer + UndefinedBehaviorSanitizer.

## Running as a Service (systemd)

Without `-p` or `-c`, ExitIP automatically loads `/etc/exitip/exitip.conf`. `exitip.service.example` uses this behavior. `exitip.conf.example` is provided as a starting config:

```bash
# 1. Install binary
sudo make install

# 2. Install systemd unit
sudo cp exitip.service.example /etc/systemd/system/exitip.service

# 3. Install config file
sudo mkdir -p /etc/exitip
sudo cp exitip.conf.example /etc/exitip/exitip.conf

# 4. Edit ports in the config file
sudoedit /etc/exitip/exitip.conf

# 5. Enable and start
sudo systemctl daemon-reload
sudo systemctl enable --now exitip

# 6. Check status and logs
sudo systemctl status exitip
sudo journalctl -u exitip -f
```

After editing the config, apply it without interrupting the service with `sudo systemctl reload exitip`. If the unit changed, run `sudo systemctl daemon-reload`. To use extra options such as `-b`, `-s`, `-j`, `-q`, or `-r` (reduces log volume and connection load on exposed servers), add them to `ExecStart` in `/etc/systemd/system/exitip.service`.

The `SIGHUP` reload reopens ports and updates `list-port`, `rate-limit`, and `allow` rules. If the new file is invalid or a new port cannot be opened, the current configuration remains active.

## TODO / Roadmap

The project's task list and future ideas are maintained in [IDEAS.md](IDEAS.md) (in Portuguese).

## License

MIT — see [LICENSE](LICENSE).
