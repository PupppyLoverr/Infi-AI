# nexiloopOS shared worker brief (read fully)
Product: nexiloopOS (nL) — Debian 13 + Cutefish fork with Rust "Cupertino" compositor/shell. Owner: Aarav.
Repo: /workspace/infi-ai. Push target branch: grok-consolidation-of-branches-rewrite. Make your OWN git worktree
(e.g. /workspace/nx-<topic>/wt on a local branch nx-<topic>), commit there, then `git pull --rebase` onto
grok-consolidation-of-branches-rewrite and push. NEVER force-push. NEVER touch antigravity* branches or grok-master-rewrite.
Work locally only (no cloud agents). Never message other bots.
Other workers are pushing in parallel (Finder, traffic lights, dock modes, agent desktop, Spotlight, desktops, App Store,
browser choice, perf, bug fixes) — rebase carefully, keep changes scoped, don't revert others' work.

Rules from Aarav:
- Visible branding is nexiloopOS / nL only; no "Cutefish" text the user sees. Internal names (cutefish apps, reef, packages) stay.
- Real frosted glass blur everywhere (VMs included); never remove glass. NEXILOOP_REDUCE_EFFECTS=1 opts out.
- macOS-style dock is default; traffic lights are red square / yellow triangle / green circle, glyphs on hover.
- Must be light and snappy; idle memory target is very low — don't add always-running daemons unless they are
  socket/dbus-activated or idle at ~0 CPU and a few MB.
- Settings panels go in the existing Settings app, styled like the rest (Cupertino look).

Testing (warm-build loop): incremental build, inject files into a COW overlay qcow2 backed by
/workspace/nexiloop-usertest/vm/disk.qcow2 (qemu-storage-daemon FUSE + loop mount), boot QEMU TCG + OVMF, QMP screenshots.
VM slots: flock /workspace/nexiloop-vm-slot-{A,B,C}.lock; max 2.5 GB RAM, 3 vCPU per VM; box has 8 cores/15 GB. If no slot
is free, keep doing code/unit tests and retry later; don't start VMs without a slot. Release slots promptly.
Look at /workspace/nexiloop-fix/PROGRESS.md and other /workspace/nx-*/PROGRESS.md for how peers do this.
Hardware you can't emulate (real NVIDIA, trackpad, phone, printer): implement properly, unit/integration test with mocks or
emulated devices (e.g. virtual uinput, CUPS-PDF, ippeveprinter), and say plainly what was only mock-tested.

Keep /workspace/nx-<topic>/PROGRESS.md updated; save screenshots (JPG if big) in /workspace/nx-<topic>/shots/.
Research facts: /workspace/nx-research/linux-wants.md.
Report back: what shipped (commits pushed), what's verified vs only mock-tested, screenshot paths, any open issue or
decision needed from Aarav. Be honest; don't claim things you didn't verify.
