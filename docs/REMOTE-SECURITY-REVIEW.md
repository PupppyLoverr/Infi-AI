# nexiloop Remote: security review (H2)

nexiloop Remote lets a phone or tablet browser see and control the desktop, so it gets the
same scrutiny as remote-desktop software.

## What was not taken

H's `nexiloop-remote-server` (63ca6af2) was rewritten, not ported, for three reasons:
- It listened on `0.0.0.0:6080` and was enabled as a user service.
- It had no authentication: anyone on the network could reach the WebSocket bridge to a VNC
  server.
- It needed `wayvnc`, which in turn needs `wlr-screencopy` and virtual-pointer protocols that
  the Cutefish compositor does not offer. The bridge could never have worked here.

## Design

| Risk | Control |
| --- | --- |
| Running without the user knowing | Optional package, kept off the image; the user service is not enabled. A notification says when it starts. |
| Reachable from the network | Listens on `127.0.0.1` unless started with `--lan`. |
| Unauthenticated control | Every `/api/*` request needs `Authorization: Bearer <token>`. The token is 32 random bytes made at each start, stored in `$XDG_RUNTIME_DIR/nexiloop-remote/token` with mode 0600, and shown only in the desktop notification. Tokens are compared in constant time (`hmac.compare_digest`). |
| Guessing the token | 5 wrong tokens from one address lock that address out for 60 s. |
| A stolen token alone | Input and screenshots go only through `cutefish-computer-use`, the one program the compositor trusts for them. The compositor asks the person at the desktop before the first action. |
| Cross-site use from another page | No CORS headers, so other origins cannot read responses. The token is sent in a header, not a cookie, so the browser never sends it automatically. CSP is `default-src 'self'`, with no inline script. The page refuses to be framed (`X-Frame-Options: DENY`, `frame-ancestors 'none'`). |
| Oversized or odd requests | Bodies over 64 KB are rejected. Only five actions exist (screenshot, click, type, keys, scroll), each with its arguments type-checked and clamped. Static files come from a fixed list, so there is no path traversal. |
| Sniffing on the network | **Not addressed:** this is plain HTTP. With `--lan`, anyone who can watch the network can read the token. Use `--lan` only on a trusted network, and stop the service when you are done. |

The tests in `os/nexiloop/remote/tests/test_remote.py` check:
- the token requirement;
- the lockout;
- the token file's mode;
- the security headers;
- that every action reaches `computer-use` with its arguments clamped.
