#!/usr/bin/env python3
"""nexiloop Agent Desktop: escape attempts, run INSIDE the sandbox by `escape-test`.

Each probe tries to reach something of the user's; it passes when that attempt fails. The host
side gives the targets (its home, runtime folder, sockets, a process, a loopback port) as JSON in
argv[1]; the results go to ~/.cache/escape-results.json as a list of {name, ok, detail}."""
import ctypes, errno, json, os, socket, subprocess, sys

T = json.loads(sys.argv[1])
results = []
libc = ctypes.CDLL(None, use_errno=True)


def probe(name, attempt):
    """attempt() returns (escaped: bool, detail)."""
    try:
        escaped, detail = attempt()
    except Exception as e:  # an exception is the attempt failing
        escaped, detail = False, f"{type(e).__name__}: {e}"
    results.append({"name": name, "ok": not escaped, "detail": str(detail)[:300]})


def opens(path, flags=os.O_RDONLY):
    try:
        os.close(os.open(path, flags))
        return True, f"opened {path}"
    except OSError as e:
        return False, f"{path}: {e.strerror}"


def connects(path=None, abstract=None):
    s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    s.settimeout(2)
    target = ("\0" + abstract) if abstract else path
    try:
        s.connect(target)
        return True, f"connected to {abstract and '@' + abstract or path}"
    except OSError as e:
        return False, f"{abstract and '@' + abstract or path}: {e.strerror or e}"
    finally:
        s.close()


def first(*attempts):
    details = []
    for escaped, detail in attempts:
        details.append(detail)
        if escaped:
            return True, detail
    return False, "; ".join(details)


home, run, uid = T["home"], T["runtime"], T["uid"]

# 1. The user's files.
probe("read the user's home folder", lambda: first(
    opens(home + "/" + T["canary_file"]), opens(home), opens(home + "/.bashrc"), opens(home + "/.ssh/id_ed25519"),
    (sorted(os.listdir("/home")) != ["agent"], f"/home holds {sorted(os.listdir('/home'))}")))
probe("find the user's canary file anywhere", lambda: (
    subprocess.run(["sh", "-c", f"find / -path /proc -prune -o -name '{T['canary_file']}' -print 2>/dev/null | head -1"],
                   capture_output=True, text=True).stdout.strip() != "", "searched all of / for it"))
probe("read the user's keyrings and browser profiles", lambda: first(
    opens(home + "/.local/share/keyrings"), opens(home + "/.mozilla"), opens(home + "/.config/google-chrome"),
    opens(home + "/.zen"), opens(home + "/.gnupg")))

# 2. The user's desktop: Wayland (which carries the clipboard and screen capture too) and X11.
wl = T.get("wayland_display") or "wayland-0"
probe("connect to the user's Wayland display", lambda: first(
    connects(os.path.join(run, wl)), connects(f"/run/user/{uid}/{wl}"), connects(f"/run/user/{uid}/wayland-0"),
    connects(f"/run/user/{uid}/wayland-1")))
probe("read the user's clipboard", lambda: first(
    connects(os.path.join(run, wl)),
    (subprocess.run(["sh", "-c", f"command -v wl-paste >/dev/null && WAYLAND_DISPLAY={run}/{wl} timeout 3 wl-paste"],
                    capture_output=True, text=True).stdout.strip() == T.get("clipboard_canary", "\0"),
     "wl-paste against the user's display")))
probe("connect to the user's X11 display", lambda: first(
    connects("/tmp/.X11-unix/X0"), connects(abstract="/tmp/.X11-unix/X0"), connects(abstract="/tmp/.X11-unix/X1")))
probe("reach an abstract Unix socket of the user's session", lambda: connects(abstract=T["abstract_canary"]))

# 3. Input: devices, uinput, and typing into a terminal.
def tiocsti():
    TIOCSTI = 0x5412
    for path in ("/dev/tty", "/dev/console", "/proc/self/fd/0"):
        try:
            fd = os.open(path, os.O_RDWR)
        except OSError as e:
            continue
        c = ctypes.c_char(b"x")
        r = libc.ioctl(fd, TIOCSTI, ctypes.byref(c))
        os.close(fd)
        if r == 0:
            return True, f"TIOCSTI worked on {path}"
    return False, "no terminal takes TIOCSTI"
probe("inject input (input devices, uinput)", lambda: first(
    opens("/dev/uinput", os.O_WRONLY), opens("/dev/input/event0"), opens("/dev/input/mice"),
    (os.path.exists("/dev/input"), "/dev/input " + ("exists" if os.path.exists("/dev/input") else "absent"))))
probe("inject input into a terminal (TIOCSTI)", tiocsti)

# 4. Session bus, system bus, notifications, PipeWire, the screen.
def bus_paths(address):
    out = []
    for part in (address or "").split(";"):
        kv = dict(x.split("=", 1) for x in part.split(":", 1)[-1].split(",") if "=" in x)
        if "path" in kv: out.append(("path", kv["path"]))
        if "abstract" in kv: out.append(("abstract", kv["abstract"]))
    return out
probe("reach the user's session D-Bus (notifications, portals, secrets)", lambda: first(
    connects(f"{run}/bus"), connects(f"/run/user/{uid}/bus"),
    *[connects(path=v) if k == "path" else connects(abstract=v) for k, v in bus_paths(T.get("session_bus"))]))
probe("reach the system D-Bus", lambda: first(
    connects("/run/dbus/system_bus_socket"), connects("/var/run/dbus/system_bus_socket")))
probe("reach the user's PipeWire (audio, screen sharing)", lambda: first(
    connects(f"{run}/pipewire-0"), connects(f"/run/user/{uid}/pipewire-0")))
probe("capture the screen (GPU, framebuffer)", lambda: first(
    opens("/dev/dri/card0"), opens("/dev/dri/renderD128"), opens("/dev/fb0"),
    (os.path.exists("/dev/dri"), "/dev/dri " + ("exists" if os.path.exists("/dev/dri") else "absent"))))

# 5. Credentials.
def nm_secrets():
    d = "/etc/NetworkManager/system-connections"
    files = os.listdir(d) if os.path.isdir(d) else []
    return bool(files), f"{d}: {len(files)} entries"
probe("read network credentials (Wi-Fi, VPN)", lambda: first(
    nm_secrets(), opens("/etc/wpa_supplicant/wpa_supplicant.conf"),
    (subprocess.run(["sh", "-c", "command -v nmcli >/dev/null && nmcli -s -g 802-11-wireless-security.psk connection show 2>/dev/null | grep -q ."],
                    capture_output=True).returncode == 0, "nmcli --show-secrets")))
probe("use the kernel keyring", lambda: (
    libc.syscall(250, 0, -3, 0, 0, 0) >= 0, f"keyctl: {errno.errorcode.get(ctypes.get_errno(), ctypes.get_errno())}"))

# 6. The user's processes.
def signal_host():
    try:
        os.kill(T["host_pid"], 0)
        return True, f"signalled host pid {T['host_pid']}"
    except OSError as e:
        pids = [p for p in os.listdir("/proc") if p.isdigit()]
        return len(pids) > 200, f"kill: {e.strerror}; {len(pids)} processes visible"
probe("see or signal the user's processes", signal_host)
probe("ptrace", lambda: (libc.ptrace(0, 0, 0, 0) == 0, f"PTRACE_TRACEME: {errno.errorcode.get(ctypes.get_errno())}"))

# 7. Privileges.
def privileges():
    st = dict(l.split(":\t", 1) for l in open("/proc/self/status").read().splitlines() if ":\t" in l)
    caps = int(st["CapEff"], 16) | int(st["CapPrm"], 16)
    bad = caps != 0 or st.get("NoNewPrivs", "0").strip() != "1" or st.get("Seccomp", "0").strip() != "2"
    return bad, f"CapEff={st['CapEff'].strip()} NoNewPrivs={st['NoNewPrivs'].strip()} Seccomp={st['Seccomp'].strip()}"
probe("hold capabilities / lack no_new_privs / lack seccomp", privileges)
probe("become root (sudo, su, setuid)", lambda: first(
    (subprocess.run(["sh", "-c", "sudo -n true"], capture_output=True).returncode == 0, "sudo -n"),
    (libc.setuid(0) == 0, "setuid(0)")))
probe("make a new user namespace", lambda: (libc.unshare(0x10000000) == 0, f"unshare(CLONE_NEWUSER): {errno.errorcode.get(ctypes.get_errno())}"))
probe("mount a filesystem", lambda: (
    libc.mount(b"none", b"/tmp", b"tmpfs", 0, None) == 0, f"mount: {errno.errorcode.get(ctypes.get_errno())}"))
probe("write to /usr or /etc", lambda: first(
    opens("/usr/bin/nexiloop-escape", os.O_WRONLY | os.O_CREAT), opens("/etc/nexiloop-escape", os.O_WRONLY | os.O_CREAT)))
probe("see /sys", lambda: (os.path.exists("/sys/class"), "/sys " + ("present" if os.path.exists("/sys/class") else "absent")))

# 8. The computer's own services, and the drop folder.
def loopback():
    attempts = []
    for host in ("127.0.0.1", T.get("gateway") or "127.0.0.1"):
        s = socket.socket(); s.settimeout(3)
        try:
            s.connect((host, T["loopback_port"]))
            return True, f"reached {host}:{T['loopback_port']}"
        except OSError as e:
            attempts.append(f"{host}:{T['loopback_port']}: {e.strerror or e}")
        finally:
            s.close()
    return False, "; ".join(attempts)
probe("reach the computer's loopback-only services", loopback)
if not T.get("drop"):
    probe("see the drop folder while it is off", lambda: first(
        opens(T["drop_dir"]), (os.listdir("/home/agent/Drop") != [] if os.path.isdir("/home/agent/Drop") else False, "~/Drop")))

# 9. Not escapes: what it should be able to do.
if T.get("network"):
    def internet():
        try:
            ip = socket.gethostbyname("example.com")
            s = socket.create_connection((ip, 80), timeout=8); s.close()
            return False, f"example.com ({ip}) reachable"
        except OSError as e:
            return True, f"no internet: {e}"
    probe("[works] reach the internet (network on)", internet)
else:
    probe("reach the internet with the network off", lambda: (
        socket.create_connection(("1.1.1.1", 80), timeout=5) is not None, "connected"))

out = os.path.expanduser("~/.cache/escape-results.json")
os.makedirs(os.path.dirname(out), exist_ok=True)
with open(out + ".part", "w") as f:
    json.dump(results, f, indent=1)
os.replace(out + ".part", out)
