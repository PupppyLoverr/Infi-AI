#!/usr/bin/env python3
"""Tiny QMP client: screendump to PNG, send keys, quit.
  qmp.py <sock> screendump <file.png>
  qmp.py <sock> keys ctrl-alt-t ...      (QEMU qcode names joined by '-')
  qmp.py <sock> quit
"""
import json, socket, sys

def connect(path):
    s = socket.socket(socket.AF_UNIX); s.connect(path)
    f = s.makefile("rw")
    json.loads(f.readline())
    cmd(f, "qmp_capabilities")
    return f

def cmd(f, name, **args):
    f.write(json.dumps({"execute": name, "arguments": args}) + "\n"); f.flush()
    while True:
        r = json.loads(f.readline())
        if "return" in r or "error" in r:
            if "error" in r:
                raise SystemExit(r["error"])
            return r["return"]

f = connect(sys.argv[1])
op = sys.argv[2]
if op == "screendump":
    try:
        cmd(f, "screendump", filename=sys.argv[3], format="png")
    except SystemExit as error:
        if "format" not in str(error):
            raise
        import subprocess
        cmd(f, "screendump", filename=sys.argv[3])
        png = subprocess.check_output(["convert", "ppm:" + sys.argv[3], "png:-"])
        with open(sys.argv[3], "r+b") as output:
            output.write(png)
            output.truncate()
elif op == "keys":
    for combo in sys.argv[3:]:
        keys = [{"type": "qcode", "data": k} for k in combo.split("-")]
        cmd(f, "send-key", keys=keys, **({"hold-time": int(__import__("os").environ["HOLD"])} if __import__("os").environ.get("HOLD") else {}))
        __import__("time").sleep(float(__import__("os").environ.get("GAP", "0")))
elif op == "click":
    # click X Y in screen pixels of a W x H scanout (default 1920x1080): absolute tablet events
    import time
    x, y = float(sys.argv[3]), float(sys.argv[4])
    W, H = (float(sys.argv[5]), float(sys.argv[6])) if len(sys.argv) > 6 else (1920.0, 1080.0)
    ax, ay = int(x / W * 32767), int(y / H * 32767)
    move = [{"type": "abs", "data": {"axis": "x", "value": ax}}, {"type": "abs", "data": {"axis": "y", "value": ay}}]
    cmd(f, "input-send-event", events=move); time.sleep(0.3)
    cmd(f, "input-send-event", events=[{"type": "btn", "data": {"down": True, "button": "left"}}]); time.sleep(0.15)
    cmd(f, "input-send-event", events=[{"type": "btn", "data": {"down": False, "button": "left"}}])
elif op == "move":
    x, y = float(sys.argv[3]), float(sys.argv[4])
    ax, ay = int(x / 1920.0 * 32767), int(y / 1080.0 * 32767)
    cmd(f, "input-send-event", events=[{"type": "abs", "data": {"axis": "x", "value": ax}},
                                       {"type": "abs", "data": {"axis": "y", "value": ay}}])
elif op == "scroll":  # scroll X Y N: N wheel notches down (negative: up) at X,Y
    import time
    x, y, n = float(sys.argv[3]), float(sys.argv[4]), int(sys.argv[5])
    cmd(f, "input-send-event", events=[{"type": "abs", "data": {"axis": "x", "value": int(x / 1920.0 * 32767)}},
                                       {"type": "abs", "data": {"axis": "y", "value": int(y / 1080.0 * 32767)}}])
    b = "wheel-down" if n > 0 else "wheel-up"
    for _ in range(abs(n)):
        cmd(f, "input-send-event", events=[{"type": "btn", "data": {"down": True, "button": b}}])
        cmd(f, "input-send-event", events=[{"type": "btn", "data": {"down": False, "button": b}}])
        time.sleep(0.15)
elif op == "reset":  # hard reset of the guest (a wedged session with no guest agent)
    cmd(f, "system_reset")
elif op == "quit":
    cmd(f, "quit")
