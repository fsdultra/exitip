#!/usr/bin/env python3
"""Integration tests for exitip (ExitIP). Run with `make test`."""

import json
import os
import random
import signal
import socket
import subprocess
import sys
import tempfile
import time
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BIN = os.environ.get("EXITIP_BIN", os.path.join(ROOT, "exitip"))


def free_ports(count):
    socks = []
    ports = []
    try:
        for _ in range(count):
            s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
            s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
            s.bind(("127.0.0.1", 0))
            socks.append(s)
            ports.append(s.getsockname()[1])
    finally:
        for s in socks:
            s.close()
    return ports


def contiguous_ports(count):
    for _ in range(200):
        base = random.randint(20000, 55000)
        socks = []
        try:
            for port in range(base, base + count):
                s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
                s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
                s.bind(("127.0.0.1", port))
                socks.append(s)
            return list(range(base, base + count))
        except OSError:
            continue
        finally:
            for s in socks:
                s.close()
    raise RuntimeError("could not find contiguous free ports for tests")


def run_cli(*args):
    return subprocess.run([BIN, *args], capture_output=True, text=True, timeout=5)


def recv_to_eof(sock, timeout=3.0):
    sock.settimeout(timeout)
    chunks = []
    while True:
        data = sock.recv(4096)
        if not data:
            break
        chunks.append(data)
    return b"".join(chunks)


def raw_query(port, payload=None, bind_host="127.0.0.1"):
    with socket.create_connection((bind_host, port), timeout=3) as s:
        sport = s.getsockname()[1]
        if payload is not None:
            s.sendall(payload)
        data = recv_to_eof(s)
        # Reading again after EOF must still return b'' (no TCP RST).
        s.settimeout(1)
        assert s.recv(16) == b"", "expected clean EOF after response"
    return data, sport


def http_query(port, method="GET", path="/", bind_host="127.0.0.1"):
    with socket.create_connection((bind_host, port), timeout=3) as s:
        req = f"{method} {path} HTTP/1.1\r\nHost: {bind_host}:{port}\r\nConnection: close\r\n\r\n"
        s.sendall(req.encode("ascii"))
        raw = recv_to_eof(s)
    head, sep, body = raw.partition(b"\r\n\r\n")
    assert sep, f"invalid HTTP response (no header terminator): {raw!r}"
    lines = head.decode("iso-8859-1").split("\r\n")
    status_line = lines[0]
    assert status_line.startswith("HTTP/1.1 "), f"unexpected status line: {status_line}"
    status_code = int(status_line.split(" ")[1])
    headers = {}
    for line in lines[1:]:
        if ":" in line:
            key, value = line.split(":", 1)
            headers[key.strip().lower()] = value.strip()
    return status_code, headers, body


class ServerInstance:
    def __init__(self, *args):
        self.args = args
        self.stdout_file = tempfile.TemporaryFile(mode="w+t")
        self.stderr_file = tempfile.TemporaryFile(mode="w+t")
        self.proc = None

    def __enter__(self):
        self.proc = subprocess.Popen(
            [BIN, *self.args],
            stdout=self.stdout_file,
            stderr=self.stderr_file,
        )
        deadline = time.monotonic() + 5.0
        while time.monotonic() < deadline:
            if self.proc.poll() is not None:
                self.stdout_file.seek(0)
                self.stderr_file.seek(0)
                raise AssertionError(
                    f"server exited early (rc={self.proc.returncode}): {self.args}\n"
                    f"stdout={self.stdout_file.read()}\nstderr={self.stderr_file.read()}"
                )
            self.stdout_file.seek(0)
            if "server listening ports=" in self.stdout_file.read():
                return self
            time.sleep(0.02)
        raise AssertionError(f"server did not become ready in time: {self.args}")

    def read_stdout(self):
        self.stdout_file.flush()
        self.stdout_file.seek(0)
        return self.stdout_file.read()

    def __exit__(self, exc_type, exc, tb):
        if self.proc and self.proc.poll() is None:
            self.proc.terminate()
            try:
                self.proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                self.proc.kill()
                self.proc.wait(timeout=5)
        self.stdout_file.close()
        self.stderr_file.close()


def port_listeners_ipv4_hex(port):
    """Return set of local_address hex strings listening on port (from /proc/net/tcp)."""
    if not os.path.exists("/proc/net/tcp"):
        return None
    target = f"{port:04X}"
    result = set()
    with open("/proc/net/tcp", "r", encoding="ascii") as f:
        next(f, None)
        for line in f:
            parts = line.split()
            if len(parts) > 3 and parts[3] == "0A":
                addr, port_hex = parts[1].split(":")
                if port_hex == target:
                    result.add(addr)
    return result


class CliTests(unittest.TestCase):
    def test_help_and_version(self):
        for flag in ("-h", "--help"):
            r = run_cli(flag)
            self.assertEqual(r.returncode, 0, r.stderr)
            for opt in ("-p, --port", "-c, --config", "-l, --list-port", "-b, --bind", "-s, --source-port", "-j, --json", "-q, --quiet", "-r, --rate-limit"):
                self.assertIn(opt, r.stdout)

        for flag in ("-v", "--version"):
            r = run_cli(flag)
            self.assertEqual(r.returncode, 0, r.stderr)
            self.assertRegex(r.stdout.strip(), r"^exitip \d+\.\d+\.\d+$")

    def test_invalid_arguments_rejected(self):
        p1, lp = free_ports(2)
        cases = [
            (),
            ("8080",),
            ("-p", str(p1), "9000"),
            ("-p", "0"),
            ("-p", "65536"),
            ("-p", "-1"),
            ("-p", "abc"),
            ("-p", ""),
            ("-p", "9000-8000"),
            ("-p", "80-90-100"),
            ("-p", "8080,"),
            ("-p", f"{p1}", "-c", "/nonexistent/exitip.conf"),
            ("-c", "/nonexistent/exitip.conf", "-p", str(p1)),
            ("-l", "0", "-p", str(p1)),
            ("-l", "65536", "-p", str(p1)),
            ("-l", "abc", "-p", str(p1)),
            ("-p", str(p1), "-b", "not-an-ip"),
            ("-p", str(p1), "-b", "999.999.1.1"),
            ("-p", str(p1), "-b", "::1"),
            ("-p", str(p1), "-r", "-1"),
            ("-p", str(p1), "-r", "abc"),
            ("-p", str(p1), "-r", "1000001"),
            ("-c",),
            ("-b",),
        ]
        for args in cases:
            with self.subTest(args=args):
                r = run_cli(*args)
                self.assertNotEqual(r.returncode, 0, f"expected failure for {args}, got rc=0")
                self.assertNotIn("server listening", r.stdout)

    def test_bind_unassigned_local_ip_fails(self):
        p1, lp = free_ports(2)
        r = run_cli("-p", str(p1), "-l", str(lp), "-b", "192.0.2.123")
        self.assertNotEqual(r.returncode, 0)
        self.assertIn("bind", r.stderr.lower())

    def test_config_validation(self):
        p1 = free_ports(1)[0]
        bad_contents = [
            "",
            "# only comments\n\n",
            f"{p1}\nlist-port=9999\n",
            f"{p1}\nlist-port abc\n",
            f"{p1}\nlist-port\n",
            f"{p1}\nrate-limit abc\n",
            f"{p1}\nrate-limit -1\n",
            f"{p1}\nallow 300.1.1.1\n",
            f"{p1}\nallow 192.168.1.0/33\n",
            f"{p1}\nallow 192.168.1.0/\n",
            "not-a-port\n",
        ]
        with tempfile.TemporaryDirectory() as tmpdir:
            path = os.path.join(tmpdir, "exitip.conf")
            for content in bad_contents:
                with self.subTest(content=content):
                    with open(path, "w", encoding="utf-8") as f:
                        f.write(content)
                    r = run_cli("-c", path)
                    self.assertNotEqual(r.returncode, 0)


class NetworkTests(unittest.TestCase):
    def test_ranges_lists_dedup_and_clean_fin(self):
        block = contiguous_ports(4)
        p1, p2, p3, lp = block
        spec = f"{p1},{p2},{p1}-{p3}"
        with ServerInstance("-p", spec, "-l", str(lp)):
            expected_list = f"{p1},{p2},{p3}\n".encode()

            data, _ = raw_query(p1)
            self.assertEqual(data, b"127.0.0.1\n")

            # Client sending data before reading must still get clean FIN (no RST).
            data, _ = raw_query(p2, payload=b"\n")
            self.assertEqual(data, b"127.0.0.1\n")
            data, _ = raw_query(p3, payload=b"hello\n")
            self.assertEqual(data, b"127.0.0.1\n")

            data, _ = raw_query(lp)
            self.assertEqual(data, expected_list)

    def test_default_list_port_is_65535(self):
        # Only run if 65535 is free on the host.
        probe = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        probe.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        try:
            probe.bind(("0.0.0.0", 65535))
        except OSError:
            self.skipTest("port 65535 is already in use on this host")
        finally:
            probe.close()

        p1 = free_ports(1)[0]
        with ServerInstance("-p", str(p1)):
            data, _ = raw_query(65535)
            self.assertEqual(data, f"{p1}\n".encode())

    def test_list_port_same_as_test_port(self):
        p1 = free_ports(1)[0]
        with ServerInstance("-p", str(p1), "-l", str(p1)):
            data, _ = raw_query(p1)
            self.assertEqual(data, f"{p1}\n".encode())

    def test_http_and_raw_tcp_coexist(self):
        p1, p2, lp = free_ports(3)
        with ServerInstance("-p", f"{p1},{p2}", "-l", str(lp)):
            code, headers, body = http_query(p1, "GET", "/")
            self.assertEqual(code, 200)
            self.assertEqual(headers.get("content-type"), "text/plain")
            self.assertEqual(int(headers.get("content-length", -1)), len(body))
            self.assertEqual(body, b"127.0.0.1\n")

            code, headers, body = http_query(p2, "HEAD", "/")
            self.assertEqual(code, 200)
            self.assertEqual(headers.get("content-type"), "text/plain")
            self.assertEqual(int(headers.get("content-length", -1)), len(b"127.0.0.1\n"))
            self.assertEqual(body, b"")

            code, headers, body = http_query(lp, "GET", "/")
            self.assertEqual(code, 200)
            self.assertEqual(headers.get("content-type"), "text/plain")
            self.assertEqual(body, f"{p1},{p2}\n".encode())

            # Raw TCP still returns bare IP on the very same test port.
            data, _ = raw_query(p1)
            self.assertEqual(data, b"127.0.0.1\n")

    def test_source_port_option(self):
        p1, lp = free_ports(2)
        for flag in ("-s", "--source-port"):
            with self.subTest(flag=flag):
                with ServerInstance("-p", str(p1), "-l", str(lp), flag):
                    data, sport = raw_query(p1)
                    self.assertEqual(data, f"127.0.0.1:{sport}\n".encode())

                    code, _, body = http_query(p1)
                    self.assertEqual(code, 200)
                    self.assertTrue(body.startswith(b"127.0.0.1:"))

                    # List port output is not affected by -s.
                    data, _ = raw_query(lp)
                    self.assertEqual(data, f"{p1}\n".encode())

    def test_json_option(self):
        p1, p2, lp = free_ports(3)
        for flags in (("-j",), ("--json",), ("-j", "-s")):
            with self.subTest(flags=flags):
                with ServerInstance("-p", f"{p1},{p2}", "-l", str(lp), *flags):
                    data, sport = raw_query(p1)
                    obj = json.loads(data.decode())
                    self.assertEqual(obj, {"ip": "127.0.0.1", "sport": sport, "dport": p1})

                    code, headers, body = http_query(p2)
                    self.assertEqual(code, 200)
                    self.assertEqual(headers.get("content-type"), "application/json")
                    obj = json.loads(body.decode())
                    self.assertEqual(obj["ip"], "127.0.0.1")
                    self.assertEqual(obj["dport"], p2)
                    self.assertIsInstance(obj["sport"], int)
                    self.assertTrue(1 <= obj["sport"] <= 65535)

                    data, _ = raw_query(lp)
                    self.assertEqual(json.loads(data.decode()), {"ports": [p1, p2]})

                    code, headers, body = http_query(lp)
                    self.assertEqual(code, 200)
                    self.assertEqual(headers.get("content-type"), "application/json")
                    self.assertEqual(json.loads(body.decode()), {"ports": [p1, p2]})

    def test_quiet_option(self):
        for flag in ("-q", "--quiet"):
            with self.subTest(flag=flag):
                p1, lp = free_ports(2)
                with ServerInstance("-p", str(p1), "-l", str(lp), flag) as srv:
                    self.assertEqual(raw_query(p1)[0], b"127.0.0.1\n")
                    self.assertEqual(http_query(p1)[0], 200)
                    self.assertEqual(raw_query(lp)[0], f"{p1}\n".encode())
                    out = srv.read_stdout()
                    self.assertIn("server listening ports=", out)
                    self.assertNotIn("tcp src=", out)

        p1, lp = free_ports(2)
        with ServerInstance("-p", str(p1), "-l", str(lp)) as srv:
            self.assertEqual(raw_query(p1)[0], b"127.0.0.1\n")
            self.assertIn("tcp src=", srv.read_stdout())

    def test_bind_address_option(self):
        p1, lp = free_ports(2)
        with ServerInstance("-p", str(p1), "-l", str(lp), "-b", "127.0.0.1"):
            data, _ = raw_query(p1, bind_host="127.0.0.1")
            self.assertEqual(data, b"127.0.0.1\n")

            listeners = port_listeners_ipv4_hex(p1)
            if listeners is not None:
                self.assertEqual(listeners, {"0100007F"})
            lp_listeners = port_listeners_ipv4_hex(lp)
            if lp_listeners is not None:
                self.assertEqual(lp_listeners, {"0100007F"})

        with ServerInstance("-p", str(p1), "-l", str(lp), "--bind", "0.0.0.0"):
            listeners = port_listeners_ipv4_hex(p1)
            if listeners is not None:
                self.assertEqual(listeners, {"00000000"})

    def test_acl_allowlist(self):
        p1, lp = free_ports(2)
        with tempfile.TemporaryDirectory() as tmpdir:
            path = os.path.join(tmpdir, "exitip.conf")
            with open(path, "w", encoding="utf-8") as f:
                f.write(f"{p1}\nlist-port {lp}\nallow 127.0.0.0/8\n")
            with ServerInstance("-c", path):
                self.assertEqual(raw_query(p1)[0], b"127.0.0.1\n")
                self.assertEqual(raw_query(lp)[0], f"{p1}\n".encode())

    def test_rate_limit_cli(self):
        p1, lp = free_ports(2)
        with ServerInstance("-p", str(p1), "-l", str(lp), "-r", "2", "-q"):
            self.assertEqual(raw_query(p1)[0], b"127.0.0.1\n")
            self.assertEqual(raw_query(p1)[0], b"127.0.0.1\n")
            self.assertEqual(raw_query(p1)[0], b"")

    def test_rate_limit_config_and_cli_precedence(self):
        p1, lp, cli_lp = free_ports(3)
        with tempfile.TemporaryDirectory() as tmpdir:
            path = os.path.join(tmpdir, "exitip.conf")
            with open(path, "w", encoding="utf-8") as f:
                f.write(f"{p1}\nlist-port {lp}\nrate-limit 1\n")

            with ServerInstance("-c", path):
                self.assertEqual(raw_query(p1)[0], b"127.0.0.1\n")
                self.assertEqual(raw_query(p1)[0], b"")

            # CLI rate-limit overrides the config value.
            with ServerInstance("-c", path, "-r", "2"):
                self.assertEqual(raw_query(p1)[0], b"127.0.0.1\n")
                self.assertEqual(raw_query(p1)[0], b"127.0.0.1\n")
                self.assertEqual(raw_query(p1)[0], b"")

    def test_config_file_and_precedence(self):
        block = contiguous_ports(5)
        p1, p2, p3, cfg_lp, cli_lp = block
        with tempfile.TemporaryDirectory() as tmpdir:
            path = os.path.join(tmpdir, "exitip.conf")
            with open(path, "w", encoding="utf-8") as f:
                f.write(f"# test config\n\n{p1},{p2}\n{p3}\nlist-port {cfg_lp}\n")

            with ServerInstance("-c", path):
                self.assertEqual(raw_query(p1)[0], b"127.0.0.1\n")
                self.assertEqual(raw_query(p3)[0], b"127.0.0.1\n")
                self.assertEqual(raw_query(cfg_lp)[0], f"{p1},{p2},{p3}\n".encode())

            # CLI -l overrides config list-port regardless of argument order.
            for args in (("-l", str(cli_lp), "-c", path), ("-c", path, "-l", str(cli_lp))):
                with ServerInstance(*args):
                    self.assertEqual(raw_query(cli_lp)[0], f"{p1},{p2},{p3}\n".encode())
                    with self.assertRaises(OSError):
                        socket.create_connection(("127.0.0.1", cfg_lp), timeout=0.5).close()

            # Flags can be combined with -c (useful for systemd ExecStart).
            with ServerInstance("-c", path, "-b", "127.0.0.1", "-j"):
                data, sport = raw_query(p2)
                self.assertEqual(json.loads(data.decode()), {"ip": "127.0.0.1", "sport": sport, "dport": p2})

    def test_sighup_reloads_config_without_restart(self):
        p1, lp1, p2, lp2 = contiguous_ports(4)
        with tempfile.TemporaryDirectory() as tmpdir:
            path = os.path.join(tmpdir, "exitip.conf")
            with open(path, "w", encoding="utf-8") as f:
                f.write(f"{p1}\nlist-port {lp1}\n")

            with ServerInstance("-c", path) as server:
                original_pid = server.proc.pid
                self.assertEqual(raw_query(p1)[0], b"127.0.0.1\n")

                with open(path, "w", encoding="utf-8") as f:
                    f.write(f"{p2}\nlist-port {lp2}\n")
                os.kill(original_pid, signal.SIGHUP)

                deadline = time.monotonic() + 3
                while time.monotonic() < deadline:
                    try:
                        if raw_query(p2)[0] == b"127.0.0.1\n":
                            break
                    except OSError:
                        time.sleep(0.05)
                else:
                    self.fail("server did not accept the reloaded test port")

                self.assertEqual(server.proc.pid, original_pid)
                self.assertEqual(raw_query(lp2)[0], f"{p2}\n".encode())
                with self.assertRaises(OSError):
                    socket.create_connection(("127.0.0.1", p1), timeout=0.5).close()


if __name__ == "__main__":
    if not os.access(BIN, os.X_OK):
        print(f"Binary not found or not executable: {BIN} (run `make` first)", file=sys.stderr)
        sys.exit(2)
    unittest.main(verbosity=2)
