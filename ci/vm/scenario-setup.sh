#!/usr/bin/env bash
# Run in the guest session once per boot before shots: keep the display on (-1 = never; TCG runs are slow and Cutefish's
# AC screen-off would blank the scanout, leaving QMP screendumps stale) and clear demo state.
P=/org/cutefish/Services/Power; I=org.cutefish.Services.Power
gdbus call --session --dest org.cutefish.Services --object-path $P --method $I.setACScreenOff -- -1 >/dev/null
gdbus call --session --dest org.cutefish.Services --object-path $P --method $I.setDimDisplayTimeout -- -1 >/dev/null
gdbus call --session --dest org.cutefish.Services --object-path $P --method $I.setACPreventSleep true >/dev/null
