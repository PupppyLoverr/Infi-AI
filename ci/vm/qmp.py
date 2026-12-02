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
    cmd(f, "screendump", filename=sys.argv[3], format="png")
elif op == "keys":
    for combo in sys.argv[3:]:
        keys = [{"type": "qcode", "data": k} for k in combo.split("-")]
        cmd(f, "send-key", keys=keys)
elif op == "quit":
    cmd(f, "quit")
