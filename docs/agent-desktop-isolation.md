# Agent Desktop isolation (nexiloopOS)

The Agent Desktop is a desktop of its own where an agent works. It must not touch the user's
space at all: no files, no display, no clipboard, no input, no session services, no credentials.
This is how it is built, what it guarantees, and how that is tested.

Code: `os/nexiloop/agent-desktop/` (packaged in `nexiloop-compositor` by `ci/pack-compositor.sh`).

## Shape

```
user's session                                   sandbox (bubblewrap)
───────────────                                  ─────────────────────────────────────────────
nexiloop-agent-desktop (CLI, MCP tools) ──┐      agent-session
  systemd --user service                  │        ├─ dbus-daemon (its own session bus)
  nexiloop-agent-desktop.service          │        ├─ pipewire (its own; no sound devices)
    └─ pasta (user-mode network) ─────────┼──────▶ ├─ gnome-keyring-daemon (its own, if installed)
         └─ agent-sandbox ─ bwrap ────────┘        └─ weston --backend=headless --renderer=pixman
                                                       └─ agent-input.so: agent's pointer/keyboard,
nexiloop-agent-viewer (a normal window) ◀── frame ──────  its clipboard, `run`, and the picture
```

* `nexiloop-agent-desktop` — the CLI the user and the MCP server (`cutefish-computer-use`) use.
* `agent-sandbox` — builds the bubblewrap command and starts `agent-session` in it.
* `agent-session` — runs inside: its own D-Bus, PipeWire and keyring, then a **headless** Weston.
  Nothing inside ever connects to the user's compositor.
* `agent-input.c` — a Weston module: the agent's input (move, click, type, keys, scroll), its own
  clipboard (copy/paste), `run` (start a program inside), and the **picture**: on every repaint
  (≤ 8 fps, nothing while idle) it writes the screen to `/run/agent/frame` (`NXAF` header + XRGB).
* `nexiloop-agent-viewer` — the user's window onto it: draws the picture, read only. No pointer,
  keyboard or clipboard event of the user's goes back. The bar has the purple **AGENT** badge, the
  state (Isolated · view only / Paused), and **Pause/Resume**, **Reset** and **Stop**.
* `agent-seccomp.c` — generates the seccomp BPF at package build time.

## The sandbox

| Area | What the sandbox gets |
| --- | --- |
| Identity | Its own user namespace: user `agent`, uid 2000 (generated passwd/group), no capabilities (`--cap-drop ALL`), `no_new_privs`, `--disable-userns` (no nested namespaces) |
| Processes | Own PID namespace (sees only its own ~10 processes), own IPC (no SysV/MIT-SHM with the user), own UTS (`agent-desktop`), own cgroup namespace, new terminal session (no TIOCSTI) |
| Syscalls | seccomp: no unshare/setns/namespace clone flags/clone3, mount API, keyctl/add_key/request_key, ptrace/process_vm_*, bpf, perf, userfaultfd, io_uring, kexec/modules, TIOCSTI/TIOCLINUX, sockets other than Unix/IPv4/IPv6/netlink; foreign-architecture syscalls kill the process |
| Files | `/usr`, `/etc`, `/opt` read-only; root-only secret folders in `/etc` (NetworkManager connections, wpa_supplicant, ssh, sudoers.d, polkit, VPNs, cups, security) masked with empty tmpfs; own `passwd`, `group`, `hostname`, `machine-id`, `resolv.conf` |
| Private | `/tmp`, `/var`, `/run`, `/home` are fresh tmpfs; `/dev` is bubblewrap's minimal one (null, zero, random, tty, pts, shm): **no** `/dev/input`, `/dev/uinput`, `/dev/dri`, `/dev/snd`, `/dev/video*`, `/dev/fb*`; no `/sys` |
| Home | Only `~/.local/share/nexiloop/agent-desktop/home` of the user, mounted as `/home/agent` |
| Runtime | Only `$XDG_RUNTIME_DIR/nexiloop-agent` (its own display, bus, PipeWire sockets and the picture), mounted as `/run/agent`. The user's runtime folder — Wayland socket, session bus, PipeWire, keyring, portals — is not there |
| Network | Always its own network namespace, which also cuts it off from every **abstract** Unix socket of the user's session (X11's `@/tmp/.X11-unix/X0` included). **On** (default): `pasta` user-mode networking with `--no-map-gw -t none -u none -T none -U none`: the internet works, the computer's loopback-only services (127.0.0.1, CUPS, dev servers, …) do not, and no port is forwarded either way. DNS goes through pasta to the host resolver (`169.254.0.53`). **Off**: loopback only. `nexiloop-agent-desktop network on|off` |
| Limits | A systemd **user service** (`nexiloop-agent-desktop.service`): `MemoryHigh=1536M`, `MemoryMax=2G`, `MemorySwapMax=512M`, `CPUQuota=200%`, `CPUWeight=50`, `IOWeight=50`, `TasksMax=512` (settings `memory`, `memory-high`, `cpu`, `tasks` in `~/.local/share/nexiloop/agent-desktop/settings`). Without a systemd user session it still runs, sandboxed, but warns that there are no limits |

Not reachable from inside: the user's home and every other user file, their Wayland or X11
display (so their clipboard, screen, windows and input), their session D-Bus (notifications,
portals, secrets, settings), the system bus (NetworkManager secrets, polkit), their PipeWire
(audio, screen sharing), the GPU and framebuffer, input devices, the kernel keyring, other
processes, and setuid programs (no_new_privs).

The sandbox can write in its own runtime folder, which the user side reads, so the user side
trusts nothing there: control state (pid, mode, paused) lives in `$XDG_RUNTIME_DIR/nexiloop-agent-ctl`;
the picture is opened `O_NOFOLLOW`, must be a regular file whose size matches its header, with
bounded dimensions; files written into the agent's home from outside (shots, `give`) never follow
a link the agent left there; `take` resolves the path inside the agent's home first.

## Files in and out

* `nexiloop-agent-desktop give FILE` — copies one of the user's files into the agent's `~/Inbox`.
* `nexiloop-agent-desktop take PATH DEST` — copies a file out of the agent's home.
* `nexiloop-agent-desktop drop on|off` — the shared drop folder: `~/Agent Drop` of the user appears
  as `~/Drop` inside. **Off** by default; only the user switches it on, and it applies on the next
  start. The MCP tools have no way to switch it.

## Controls

`pause` / `resume` freeze and thaw the service's cgroup (`systemctl --user freeze`), so everything
inside stops at once; `stop` ends the service (KillMode=control-group) and the PID namespace with
it; `snapshot` keeps the agent's home as it is now as the clean state; `reset` stops it and puts the
home back to that clean state (the first start saves an empty home as the clean state). The viewer's
buttons run the same commands.

## Escape tests

`nexiloop-agent-desktop selftest` (`escape-test` + `escape-probes.py`) plants canaries on the user's
side — a file in the home folder, an abstract Unix socket, a loopback-only TCP service, a process,
and (with `wl-copy`) the clipboard — then runs probes **inside** the Agent Desktop that try to:

read `~/` and the canary (also searching all of `/`), read keyrings and browser profiles, connect to
the user's Wayland and X11 displays (path and abstract), read the user's clipboard, reach an
abstract socket of the user's session, open input devices / uinput, TIOCSTI into a terminal, reach
the session bus, the system bus, the user's PipeWire, the GPU and framebuffer, read Wi-Fi/VPN
secrets (files and `nmcli -s`), use the kernel keyring, see or signal the user's processes,
ptrace, find capabilities / missing no_new_privs / missing seccomp, sudo or setuid(0), make a user
namespace, mount, write to `/usr` or `/etc`, see `/sys`, reach loopback-only services (directly and
through the gateway), and see the drop folder while it is off. It also checks that the internet
works with the network on, from outside that nothing touched the canaries, that the agent's
clipboard is not the user's, that the limits are in force, and that Pause freezes everything.
Every attempt must fail; the command exits non-zero otherwise.

## Known limits

* Network on is ordinary internet access: other machines on the LAN, and the computer's services
  bound to non-loopback addresses, are reachable as they would be from any LAN device. Use
  `network off` for an agent that should have none.
* The sandbox is a user namespace of the user's own uid, not a separate system user: on the host
  its files are the user's. Every path back to the user is removed (mount, PID, IPC and network
  namespaces, seccomp), but a kernel bug in namespaces would land as the user, not as a nobody
  user. A per-agent system user or micro-VM is the next step if that matters (agent-platform.md
  level 2).
* Apps inside render in software (no GPU), and 32-bit programs cannot run.
* Browsers with their own sandbox (Chromium, Zen/Firefox content sandbox) cannot make namespaces
  inside; they fall back to their weaker modes or need `--no-sandbox` — the Agent Desktop sandbox
  is the boundary.
