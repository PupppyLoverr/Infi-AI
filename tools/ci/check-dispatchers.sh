#!/usr/bin/env bash
set -euo pipefail
# Verify Hyprland 0.57 Lua dispatcher hygiene across shell/ and iso/.

bad=0
if rg -n 'Hyprland\.dispatch\("focuswindow |Hyprland\.dispatch\("exit"\)|Hyprland\.dispatch\("movecursor ' shell/ iso/ 2>/dev/null; then
  echo "DISPATCHER_FAIL: legacy non-Lua Hyprland 0.57 dispatcher found"
  bad=1
fi
if rg -n 'hl\.dsp\.focus\(\{\s*address\s*=' shell/ iso/ 2>/dev/null; then
  echo "DISPATCHER_FAIL: invalid hl.dsp.focus({ address = ... }) key (use window = ...)"
  bad=1
fi
if rg -n 'hl\.dsp\.cursor\.click' shell/ iso/ 2>/dev/null; then
  echo "DISPATCHER_FAIL: nonexistent hl.dsp.cursor.click dispatcher"
  bad=1
fi

if [ "$bad" -ne 0 ]; then
  exit 1
fi
echo "check-dispatchers: PASS (all Hyprland 0.57 dispatchers valid)"
