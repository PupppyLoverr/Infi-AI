#!/usr/bin/env python3
"""Drives a QEMU guest for the surface screenshots.

The guest's probe writes requests to the serial log; this follows the log and
answers each over QMP:
  NXP shot NAME     a screendump to OUTDIR/NAME.ppm
  NXP click X Y     a left click at X,Y (screen pixels; NXP_W x NXP_H, default 1920x1080)
  NXP key K[+K]     keys, QEMU qcode names, pressed together
It stops when the probe writes "NXP done", or the guest goes away.
Usage: vm-driver.py SERIAL_LOG QMP_SOCKET OUTDIR
"""
import json, os, socket, sys, time

log_path, qmp_path, out = sys.argv[1:4]
W, H = int(os.environ.get("NXP_W", 1920)), int(os.environ.get("NXP_H", 1080))
os.makedirs(out, exist_ok=True)


class Qmp:
    def __init__(self, path):
        for _ in range(120):
            try:
                self.s = socket.socket(socket.AF_UNIX)
                self.s.connect(path)
                break
            except OSError:
                time.sleep(1)
        self.f = self.s.makefile("rw")
        self.f.readline()
        self.cmd("qmp_capabilities")

    def cmd(self, name, **args):
        self.f.write(json.dumps({"execute": name, "arguments": args} if args else {"execute": name}) + "\n")
        self.f.flush()
        while True:
            line = self.f.readline()
            if not line:
                raise EOFError
            msg = json.loads(line)
            if "return" in msg or "error" in msg:
                return msg


def abs_event(axis, value, size):
    return {"type": "abs", "data": {"axis": axis, "value": int(value * 32767 / size)}}


def main():
    q = Qmp(qmp_path)
    pos = 0
    done = False
    while not done:
        try:
            with open(log_path, "rb") as f:
                f.seek(pos)
                chunk = f.read()
        except FileNotFoundError:
            chunk = b""
        if not chunk:
            time.sleep(0.5)
            continue
        text = chunk.decode(errors="replace")
        complete = text.rsplit("\n", 1)
        if len(complete) == 1:
            time.sleep(0.2)
            continue
        pos += len(complete[0].encode(errors="replace")) + 1
        for line in complete[0].splitlines():
            parts = line.strip().split()
            if len(parts) < 2 or parts[0] != "NXP":
                continue
            try:
                if parts[1] == "shot" and len(parts) >= 3:
                    r = q.cmd("screendump", filename=os.path.join(out, parts[2] + ".ppm"))
                    print("shot", parts[2], "ok" if "return" in r else r, flush=True)
                elif parts[1] == "click" and len(parts) >= 4:
                    x, y = float(parts[2]), float(parts[3])
                    q.cmd("input-send-event", events=[abs_event("x", x, W), abs_event("y", y, H)])
                    time.sleep(0.15)
                    for down in (True, False):
                        q.cmd("input-send-event", events=[{"type": "btn", "data": {"down": down, "button": "left"}}])
                        time.sleep(0.08)
                    print("click", x, y, flush=True)
                elif parts[1] == "key" and len(parts) >= 3:
                    keys = [{"type": "qcode", "data": k} for k in parts[2].split("+")]
                    q.cmd("send-key", keys=keys)
                    print("key", parts[2], flush=True)
                elif parts[1] == "done":
                    done = True
            except (EOFError, OSError):
                return


if __name__ == "__main__":
    main()
