#!/usr/bin/env bash
# login.sh: signs "nexi" in at cutefish-dm (click the password field, type, Enter) and waits for the guest agent.
set -e; cd "$(dirname "$0")"; S=/workspace/infi-ai-vm/qmp.sock; rm -f /workspace/infi-ai-vmshare/agent-ready
sudo python3 qmp.py $S click 960 960; sleep 1
sudo HOLD=10 GAP=0.3 python3 qmp.py $S keys ctrl-a backspace; sleep 1
sudo HOLD=10 GAP=0.3 python3 qmp.py $S keys n e x i; sleep 3; sudo HOLD=10 python3 qmp.py $S keys ret
for i in $(seq 1 60); do [ -f /workspace/infi-ai-vmshare/agent-ready ] && exit 0; sleep 5; done; exit 1
