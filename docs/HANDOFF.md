# nexiloopOS Debian/Cutefish rewrite — handoff

Branch: `devin-nexiloopOS-rewrite`  
User-requested base: `consolidation/solyra-master`

This repository state is the Debian 13 + Cutefish rewrite. Do not follow the older Solyra Arch/Hyprland/Quickshell or Fedora/niri handoffs for this branch; they are historical background only.

Start with:

1. `MASTERPLAN-DEBIAN-CUTEFISH.md` for the target architecture and acceptance surfaces.
2. `docs/REPORT-DEVIN-REWRITE.md` for what is implemented, verified evidence, measurements and explicit remaining gaps.
3. `.github/workflows/nexiloop-debian.yml` for the executable CI contract.
4. `docs/shots/debian/` and `docs/shots/vm/` for visual evidence.

High-priority continuation work:

- Implement the full Spotlight search controller and Ask handoff.
- Finish the Stage Manager visual strip as a live-thumbnail scene/input surface.
- Add true desktop widgets and deepen notification reply/Focus filtering.
- Reduce idle RAM and installed rootfs to the masterplan budgets.
- Capture a final virgl/GPU run so application client pixels are fully represented.

Do not regress the verified checks: Python compatibility tests, C++ headless shell suite, setup assistant 16-page build, Ask browser build, Rust crate tests and Wine compatibility smoke tests.
