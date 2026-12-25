#!/usr/bin/env python3
"""Telefon-Terminal gegen den echten Webserver am PC (out/pc/termsim, nur 127.0.0.1)."""
import http.client
import os
import re
import shutil
import socket
import subprocess
import tempfile
import time
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SIM = ROOT / "out" / "pc" / "termsim"


def free_port():
    s = socket.socket()
    s.bind(("127.0.0.1", 0))
    p = s.getsockname()[1]
    s.close()
    return p


class Phone(unittest.TestCase):
    def setUp(self):
        self.port = free_port()
        self.p = subprocess.Popen([str(SIM), str(self.port), "90"], stdout=subprocess.PIPE, text=True)
        self.key = self.p.stdout.readline().strip().split("#")[1]
        self.cookie = None

    def tearDown(self):
        self.p.kill()
        self.p.wait()
        self.p.stdout.close()

    def req(self, method, path, body=None, headers=None, origin=True):
        c = http.client.HTTPConnection("127.0.0.1", self.port, timeout=20)
        h = dict(headers or {})
        if method == "POST" and origin:
            h.setdefault("Origin", f"http://127.0.0.1:{self.port}")
        if self.cookie:
            h.setdefault("Cookie", self.cookie)
        c.request(method, path, body=body if body is not None else ("" if method == "POST" else None), headers=h)
        r = c.getresponse()
        data = r.read()
        c.close()
        return r, data

    def pair(self):
        r, _ = self.req("POST", "/api/pair", self.key)
        self.assertEqual(r.status, 200)
        sc = r.getheader("Set-Cookie")
        self.assertIn("HttpOnly", sc)
        self.assertIn("SameSite=Strict", sc)
        self.cookie = sc.split(";")[0]

    def run_cmd(self, cmd, limit=40):
        r, d = self.req("POST", "/api/run", cmd.encode())
        self.assertEqual(r.status, 200, d)
        out, pos, end = b"", 0, time.time() + limit
        while time.time() < end:
            r, d = self.req("GET", f"/api/out?from={pos}")
            out += d
            pos = int(r.getheader("X-Next"))
            if r.getheader("X-State") != "running" and pos >= int(r.getheader("X-Total")):
                return out, r.getheader("X-State"), int(r.getheader("X-Exit"))
            time.sleep(0.02)
        self.fail("Befehl endet nicht")

    def test_page(self):
        r, d = self.req("GET", "/")
        self.assertEqual(r.status, 200)
        self.assertEqual(d, (ROOT / "apps/telefon/page.html").read_bytes())
        self.assertIn("default-src 'none'", r.getheader("Content-Security-Policy"))
        self.assertFalse(re.search(rb"https?://", d))  # keine fremden Adressen

    def test_needs_pairing(self):
        for m, p in (("POST", "/api/run"), ("GET", "/api/out"), ("POST", "/api/file"), ("GET", "/dl/0000000000000000"), ("POST", "/api/stop"), ("POST", "/api/bye")):
            self.assertEqual(self.req(m, p, "id" if m == "POST" else None)[0].status, 401, p)
        self.cookie = "cic=" + "0" * 32
        self.assertEqual(self.req("POST", "/api/run", "id")[0].status, 401)

    def test_key_once_and_lock(self):
        self.pair()
        self.assertEqual(self.req("POST", "/api/pair", self.key)[0].status, 403)

    def test_lock_after_wrong_keys(self):
        for _ in range(5):
            self.assertEqual(self.req("POST", "/api/pair", "0" * 16)[0].status, 403)
        r, d = self.req("POST", "/api/pair", self.key)
        self.assertEqual((r.status, d), (403, b"locked"))

    def test_foreign_site(self):
        self.pair()
        self.assertEqual(self.req("POST", "/api/run", "id", {"Origin": "http://evil.example"})[0].status, 403)
        self.assertEqual(self.req("POST", "/api/run", "id", origin=False)[0].status, 403)
        self.assertEqual(self.req("GET", "/", headers={"Host": "evil.example"})[0].status, 400)

    def test_run(self):
        self.pair()
        self.assertEqual(self.run_cmd("echo hallo; echo fehler >&2; exit 3"), (b"hallo\nfehler\n", "done", 3))
        self.assertEqual(self.run_cmd("printf 'a\\nb' | tr a z")[0], b"z\nb")
        self.assertEqual(self.run_cmd("head -c 50000 /dev/zero | tr '\\0' x"), (b"x" * 50000, "done", 0))

    def test_output_limit(self):
        self.pair()
        out, state, _ = self.run_cmd("yes")
        self.assertEqual((len(out), state), (61440, "limit"))
        self.assertEqual(self.run_cmd("echo ok")[0], b"ok\n")

    def test_busy_stop_kills_children(self):
        self.pair()
        with tempfile.TemporaryDirectory() as d:
            f = os.path.join(d, "kind")
            self.assertEqual(self.req("POST", "/api/run", f"(sleep 2; touch {f}) | cat")[0].status, 200)
            self.assertEqual(self.req("POST", "/api/run", "id")[0].status, 409)
            self.assertEqual(self.req("POST", "/api/stop")[0].status, 200)
            time.sleep(2.5)
            self.assertFalse(os.path.exists(f))
        self.assertEqual(self.run_cmd("echo ok")[0], b"ok\n")

    def test_background_job_does_not_block(self):
        self.pair()
        t = time.time()
        self.assertEqual(self.run_cmd("sleep 6 & echo los")[0], b"los\n")
        self.assertLess(time.time() - t, 3)

    def test_blocked(self):
        self.pair()
        for c in ("cp x /dev/fs0", "slay HmiMain", "codingtool set a b", "flashctl -p /dev/fs0", "mount -uw /mnt/EFS_RO", "shutdown"):
            r, d = self.req("POST", "/api/run", c)
            self.assertEqual(r.status, 403, c)
            self.assertTrue(d.startswith(b"blocked"))

    def test_file(self):
        self.pair()
        with tempfile.TemporaryDirectory() as d:
            data = os.urandom(300001)
            f = Path(d) / 'log "1".txt'
            f.write_bytes(data)
            r, k = self.req("POST", "/api/file", str(f))
            self.assertEqual(r.status, 200)
            r, got = self.req("GET", "/dl/" + k.decode())
            self.assertEqual((r.status, got == data), (200, True))
            self.assertEqual(r.getheader("Content-Disposition"), 'attachment; filename="log__1_.txt"')
            self.assertEqual(self.req("GET", "/dl/" + k.decode())[0].status, 404)  # gilt einmal
            self.assertEqual(self.req("POST", "/api/file", d)[0].status, 404)
        self.assertEqual(self.req("POST", "/api/file", "/dev/zero")[0].status, 404)
        self.assertEqual(self.req("POST", "/api/file", "/gibt/es/nicht")[0].status, 404)

    def test_bye(self):
        self.pair()
        self.assertEqual(self.req("POST", "/api/bye")[0].status, 200)
        self.assertEqual(self.req("POST", "/api/run", "id")[0].status, 401)

    def test_page_script(self):
        node = shutil.which("node")
        if not node:
            self.skipTest("node fehlt")
        r = subprocess.run([node, str(ROOT / "tests/page_test.cjs"), f"http://127.0.0.1:{self.port}/#{self.key}"], capture_output=True, text=True, timeout=60)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)

    def test_garbage(self):
        for raw in (b"\0\0\0\0", b"GET / HTTP/1.1\r\n" + b"X: " + b"a" * 5000, b"POST /api/run HTTP/1.1\r\nHost: 1.1.1.1\r\nContent-Length: -5\r\n\r\n",
                    b"POST /api/run HTTP/1.1\r\nHost: 1.1.1.1\r\nContent-Length: 99999999\r\n\r\n", b"BLA\r\n\r\n"):
            s = socket.create_connection(("127.0.0.1", self.port), timeout=5)
            s.sendall(raw)
            try:
                s.recv(4096)
            except ConnectionResetError:
                pass
            s.close()
        idle = [socket.create_connection(("127.0.0.1", self.port)) for _ in range(3)]
        self.assertEqual(self.req("GET", "/")[0].status, 200)  # drei stumme Verbindungen blockieren nicht
        for s in idle:
            s.close()


if __name__ == "__main__":
    unittest.main()
