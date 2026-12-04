"""Security checks for nexiloop-remote-server: binding, token file and token checks."""
import importlib.machinery
import importlib.util
import os
import pathlib
import tempfile
import unittest

HERE = pathlib.Path(__file__).resolve().parent
_loader = importlib.machinery.SourceFileLoader("remote_server", str(HERE / "nexiloop-remote-server"))
_spec = importlib.util.spec_from_loader("remote_server", _loader)
rs = importlib.util.module_from_spec(_spec)
_loader.exec_module(rs)


class Binding(unittest.TestCase):
    def test_loopback_only_without_lan(self):
        self.assertTrue(rs.bind_allowed("127.0.0.1", False))
        self.assertTrue(rs.bind_allowed("::1", False))
        self.assertFalse(rs.bind_allowed("0.0.0.0", False))
        self.assertFalse(rs.bind_allowed("192.168.1.2", False))

    def test_lan_never_public(self):
        for ok in ("0.0.0.0", "10.0.0.5", "192.168.1.2", "172.16.3.4", "169.254.1.1"):
            self.assertTrue(rs.bind_allowed(ok, True), ok)
        for bad in ("8.8.8.8", "1.1.1.1", "example.com", ""):
            self.assertFalse(rs.bind_allowed(bad, True), bad)


class Token(unittest.TestCase):
    def test_token_file_is_private_and_stable(self):
        path = pathlib.Path(tempfile.mkdtemp()) / "nexiloop" / "remote-token"
        token = rs.load_or_create_token(path)
        self.assertGreaterEqual(len(token), 32)
        self.assertEqual(path.stat().st_mode & 0o777, 0o600)
        self.assertEqual(rs.load_or_create_token(path), token)

    def test_requests_need_the_token(self):
        t = "a" * 43
        self.assertTrue(rs.token_ok(t, "/api/status?token=" + t, {}))
        self.assertTrue(rs.token_ok(t, "/websockify", {"Authorization": "Bearer " + t}))
        self.assertFalse(rs.token_ok(t, "/api/status", {}))
        self.assertFalse(rs.token_ok(t, "/api/status?token=" + "b" * 43, {}))
        self.assertFalse(rs.token_ok("", "/api/status?token=", {}))


if __name__ == "__main__":
    unittest.main()
