#!/usr/bin/env python3
"""Host side of the scenario: queue a bash step in the guest and wait for it.
  vmstep.py <share> <name> <script-text> [timeout]
"""
import os, sys, time
share, name, text = sys.argv[1], sys.argv[2], sys.argv[3]
timeout = float(sys.argv[4]) if len(sys.argv) > 4 else 300
for d in ("queue", "done", "shots"):
    os.makedirs(os.path.join(share, d), exist_ok=True)
rc = os.path.join(share, "done", name + ".rc")
for f in (rc, os.path.join(share, "done", name + ".log")):
    if os.path.exists(f): os.remove(f)
tmp = os.path.join(share, "queue", "." + name)
open(tmp, "w").write("export PATH=/mnt/share/bin:$PATH\n" + text + "\n")
os.rename(tmp, os.path.join(share, "queue", name + ".sh"))
end = time.time() + timeout
while time.time() < end:
    if os.path.exists(rc):
        time.sleep(0.2)
        print(open(os.path.join(share, "done", name + ".log")).read(), end="")
        sys.exit(int(open(rc).read().strip() or 1))
    time.sleep(0.5)
print("TIMEOUT", name); sys.exit(124)
