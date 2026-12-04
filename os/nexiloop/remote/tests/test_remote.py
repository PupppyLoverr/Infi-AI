#!/usr/bin/env python3
"""nexiloop-remote: pairing, lockout, the computer-use bridge. python3 tests/test_remote.py"""
import importlib.machinery, importlib.util, json, os, sys, tempfile, threading, unittest, urllib.request, urllib.error
from pathlib import Path

HERE = Path(__file__).resolve().parent
loader = importlib.machinery.SourceFileLoader("remote", str(HERE.parent / "nexiloop-remote"))
spec = importlib.util.spec_from_loader("remote", loader)
remote = importlib.util.module_from_spec(spec)
loader.exec_module(remote)
TOKEN = "t0k3n-for-tests-only"


class Remote(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        cls.log = Path(cls.tmp.name) / "calls.jsonl"
        os.environ["FAKE_CU_LOG"] = str(cls.log)
        desktop = remote.Desktop([sys.executable, str(HERE / "fake_computer_use.py")])
        cls.server = remote.serve("127.0.0.1", 0, desktop, TOKEN)
        cls.port = cls.server.server_address[1]
        threading.Thread(target=cls.server.serve_forever, daemon=True).start()

    @classmethod
    def tearDownClass(cls):
        cls.server.shutdown()
        cls.tmp.cleanup()

    def req(self, path, body=None, token=TOKEN, method=None):
        r = urllib.request.Request(f"http://127.0.0.1:{self.port}{path}", method=method or ("POST" if body is not None else "GET"),
                                   data=None if body is None else json.dumps(body).encode())
        if token:
            r.add_header("Authorization", "Bearer " + token)
        try:
            with urllib.request.urlopen(r, timeout=10) as resp:
                return resp.status, resp.read(), resp.headers
        except urllib.error.HTTPError as e:
            return e.code, e.read(), e.headers

    def calls(self):
        return [json.loads(l) for l in self.log.read_text().splitlines()] if self.log.exists() else []

    def test_the_page_is_public_and_locked_down(self):
        code, body, headers = self.req("/", token=None)
        self.assertEqual(code, 200)
        self.assertIn(b"nexiloop Remote", body)
        self.assertIn("default-src 'self'", headers["Content-Security-Policy"])
        self.assertNotIn("Access-Control-Allow-Origin", headers)
        self.assertEqual(self.req("/../nexiloop-remote", token=None)[0], 404)

    def test_every_desktop_request_needs_the_token(self):
        before = len(self.calls())
        self.assertEqual(self.req("/api/screenshot", {}, token=None)[0], 401)
        self.assertEqual(self.req("/api/click", {"x": 1, "y": 1}, token="wrong")[0], 401)
        self.assertEqual(len(self.calls()), before)

    def test_tap_type_keys_scroll_and_screenshot_reach_computer_use(self):
        self.assertEqual(self.req("/api/click", {"x": 10, "y": 20, "count": 9, "button": "evil"})[0], 200)
        self.assertEqual(self.req("/api/type", {"text": "hello"})[0], 200)
        self.assertEqual(self.req("/api/keys", {"keys": "ctrl+s"})[0], 200)
        self.assertEqual(self.req("/api/scroll", {"x": 5, "y": 6, "vertical": 99})[0], 200)
        code, body, _ = self.req("/api/screenshot", {})
        self.assertEqual(code, 200)
        self.assertTrue(json.loads(body)["image"].startswith("data:image/png;base64,"))
        calls = self.calls()
        self.assertIn(["click", {"x": 10, "y": 20, "button": "left", "count": 3}], calls)
        self.assertIn(["type_text", {"text": "hello"}], calls)
        self.assertIn(["press_keys", {"keys": "ctrl+s"}], calls)
        self.assertIn(["scroll", {"x": 5, "y": 6, "vertical": 20}], calls)

    def test_bad_input_and_tool_errors_are_reported(self):
        self.assertEqual(self.req("/api/click", {"x": "a", "y": 1})[0], 400)
        self.assertEqual(self.req("/api/format_disk", {})[0], 404)
        code, body, _ = self.req("/api/keys", {"keys": "nope"})
        self.assertEqual(code, 502)
        self.assertIn("No such key", json.loads(body)["error"])

    def test_guessing_locks_the_address_out(self):
        gate = remote.Gate("secret")
        for _ in range(remote.MAX_FAILURES):
            self.assertEqual(gate.check("10.0.0.9", "Bearer guess"), "denied")
        self.assertEqual(gate.check("10.0.0.9", "Bearer secret"), "locked")
        self.assertEqual(gate.check("10.0.0.8", "Bearer secret"), "ok")

    def test_the_token_file_is_private(self):
        os.environ["XDG_RUNTIME_DIR"] = self.tmp.name
        path = remote.write_token("abc")
        self.assertEqual(path.stat().st_mode & 0o777, 0o600)
        self.assertEqual(path.read_text().strip(), "abc")


if __name__ == "__main__":
    unittest.main()
