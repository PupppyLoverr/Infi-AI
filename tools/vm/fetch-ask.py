#!/usr/bin/env python3
"""Find and download the Linux build of the Ask browser (thisisask.com).

Runs on the CI host (which has internet). Looks at the site's pages for a
Linux download (AppImage preferred, then a tarball, then .deb), downloads it
into OUT_DIR and writes OUT_DIR/ask.json describing what was found, or why
nothing was. The VM hook installs whatever this found; if nothing was found,
Firefox stays the default browser and the report says so.

Usage: fetch-ask.py OUT_DIR
"""
import html.parser
import json
import os
import re
import sys
import urllib.parse
import urllib.request

SITE = "https://thisisask.com"
PAGES = ["/", "/download", "/downloads", "/linux", "/download/linux", "/get"]
UA = {"User-Agent": "Mozilla/5.0 (X11; Linux x86_64) nexiloopOS-image-builder"}
PREFER = [r"\.appimage$", r"\.tar\.(gz|xz|zst)$", r"\.deb$", r"\.rpm$"]


class Links(html.parser.HTMLParser):
    def __init__(self):
        super().__init__()
        self.links = []

    def handle_starttag(self, tag, attrs):
        for k, v in attrs:
            if k in ("href", "data-href", "data-url") and v:
                self.links.append(v)


def get(url, limit=4 * 1024 * 1024):
    req = urllib.request.Request(url, headers=UA)
    with urllib.request.urlopen(req, timeout=20) as r:
        return r.geturl(), r.read(limit)


def main():
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    report = {"site": SITE, "checked": [], "found": None, "error": None}
    candidates = []
    for page in PAGES:
        url = SITE + page
        try:
            final, body = get(url)
        except Exception as exc:  # noqa: BLE001 - report every failure
            report["checked"].append({"url": url, "error": str(exc)[:200]})
            continue
        report["checked"].append({"url": url, "ok": True})
        text = body.decode("utf-8", "replace")
        p = Links()
        try:
            p.feed(text)
        except Exception:  # noqa: BLE001
            pass
        raw = p.links + re.findall(r"https?://[^\s\"'<>]+", text)
        for href in raw:
            absu = urllib.parse.urljoin(final, href)
            low = absu.lower().split("?")[0]
            if ("linux" in low or any(re.search(x, low) for x in PREFER)) and absu not in candidates:
                candidates.append(absu)
    report["candidates"] = candidates[:40]

    def rank(u):
        low = u.lower().split("?")[0]
        for i, pat in enumerate(PREFER):
            if re.search(pat, low):
                return i
        return len(PREFER)

    for url in sorted(candidates, key=rank):
        if rank(url) >= len(PREFER) and "download" not in url.lower():
            continue
        try:
            final, data = get(url, limit=600 * 1024 * 1024)
        except Exception as exc:  # noqa: BLE001
            report.setdefault("download_errors", []).append({"url": url, "error": str(exc)[:200]})
            continue
        name = os.path.basename(urllib.parse.urlparse(final).path) or "ask-download"
        if len(data) < 1024 * 1024:
            continue  # an HTML page, not a build
        path = os.path.join(out, name)
        with open(path, "wb") as fh:
            fh.write(data)
        kind = ("appimage" if name.lower().endswith(".appimage") else
                "tarball" if re.search(r"\.tar\.", name.lower()) else
                "deb" if name.lower().endswith(".deb") else
                "rpm" if name.lower().endswith(".rpm") else "unknown")
        report["found"] = {"url": final, "file": name, "kind": kind, "bytes": len(data)}
        break
    if not report["found"]:
        report["error"] = "no Linux build found on " + SITE + " (see checked pages and candidates)"
    with open(os.path.join(out, "ask.json"), "w") as fh:
        json.dump(report, fh, indent=2)
    print(json.dumps(report)[:2000])


if __name__ == "__main__":
    main()
