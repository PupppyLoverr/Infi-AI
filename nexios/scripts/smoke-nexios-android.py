#!/usr/bin/env python3
"""ADB smoke/evidence capture for the NexiOS Android shell prototype."""
import argparse
import base64
import queue
import re
import socket
import threading
import subprocess
import sys
import time
import xml.etree.ElementTree as ET
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "artifacts" / "nexios-android"
OUT.mkdir(parents=True, exist_ok=True)

parser = argparse.ArgumentParser()
parser.add_argument("--device", default="emulator-5554")
parser.add_argument("--variant", default="phone")
args = parser.parse_args()
ADB = ["adb", "-s", args.device]
results = []



class ConnectFixture:
    """Plaintext TCP development fixture used only for emulator verification."""

    def __init__(self, port=47810):
        self.events = queue.Queue()
        self.messages = queue.Queue()
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        self.sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.sock.bind(("127.0.0.1", port))
        self.sock.listen(4)
        self.thread = threading.Thread(target=self._accept, daemon=True)
        self.thread.start()

    def _accept(self):
        while True:
            try:
                conn, _ = self.sock.accept()
            except OSError:
                return
            threading.Thread(target=self._handle, args=(conn,), daemon=True).start()

    def _handle(self, conn):
        with conn:
            stream = conn.makefile("r", encoding="utf-8", newline="\n")
            for line in stream:
                line = line.rstrip("\n")
                if line.startswith("HELLO nexios-android "):
                    ok = line.endswith("246810")
                    conn.sendall((b"PAIRED nexios-android-fixture\n" if ok else b"REJECTED\n"))
                    self.events.put("paired" if ok else "rejected")
                elif line.startswith("MSG "):
                    try:
                        self.messages.put(base64.b64decode(line[4:]).decode("utf-8"))
                    except Exception:
                        pass

    def wait_event(self, expected, timeout=5):
        deadline = time.time() + timeout
        while time.time() < deadline:
            try:
                value = self.events.get(timeout=0.25)
            except queue.Empty:
                continue
            if value == expected:
                return True
        return False

    def wait_message(self, expected, timeout=5):
        deadline = time.time() + timeout
        while time.time() < deadline:
            try:
                value = self.messages.get(timeout=0.25)
            except queue.Empty:
                continue
            if expected in value:
                return True
        return False


fixture = ConnectFixture()


def run(cmd, check=False, capture=True):
    proc = subprocess.run(cmd, text=True, stdout=subprocess.PIPE if capture else None, stderr=subprocess.STDOUT if capture else None)
    if check and proc.returncode != 0:
        raise RuntimeError(f"command failed: {' '.join(cmd)}\n{proc.stdout}")
    return (proc.stdout or "").strip()


def shell(command, check=False):
    return run(ADB + ["shell", command], check=check)


def record(name, ok):
    results.append(("PASS" if ok else "FAIL") + " " + name)
    if not ok:
        raise AssertionError(name)


def dump():
    shell("uiautomator dump /sdcard/nexios-ui.xml >/dev/null 2>&1")
    xml = run(ADB + ["pull", "/sdcard/nexios-ui.xml", "/tmp/nexios-ui.xml"])
    tree = ET.parse("/tmp/nexios-ui.xml")
    return list(tree.getroot().iter("node"))


def texts():
    return [node.attrib.get("text", "") for node in dump() if node.attrib.get("text")]


def center(bounds):
    nums = [int(x) for x in re.findall(r"\d+", bounds)]
    return (nums[0] + nums[2]) // 2, (nums[1] + nums[3]) // 2


def tap_exact(text, required=True):
    for node in dump():
        if node.attrib.get("text") == text:
            x, y = center(node.attrib["bounds"])
            run(ADB + ["shell", "input", "tap", str(x), str(y)], capture=False)
            time.sleep(0.55)
            return True
    if required:
        raise AssertionError(f"missing text {text!r}; visible={texts()[:40]}")
    return False


def tap_contains(text, required=True):
    for node in dump():
        if text in node.attrib.get("text", ""):
            x, y = center(node.attrib["bounds"])
            run(ADB + ["shell", "input", "tap", str(x), str(y)], capture=False)
            time.sleep(0.55)
            return True
    if required:
        raise AssertionError(f"missing substring {text!r}; visible={texts()[:40]}")
    return False


def tap_first_edittext():
    for node in dump():
        if node.attrib.get("class") == "android.widget.EditText":
            nums = [int(v) for v in re.findall(r"\d+", node.attrib["bounds"])]
            x, y = nums[0] + 48, nums[1] + 24
            run(ADB + ["shell", "input", "tap", str(x), str(y)], capture=False)
            time.sleep(0.35)
            return
    raise AssertionError("missing EditText")


def type_text(value):
    escaped = value.replace("%", "%25").replace(" ", "%s")
    run(ADB + ["shell", "input", "text", escaped], capture=False)
    time.sleep(0.45)



def type_first_edittext(value):
    for _ in range(3):
        tap_first_edittext()
        type_text(value)
        if visible(value):
            hide_keyboard_if_shown()
            return
    raise AssertionError(f"could not type into first EditText: {value}")


def capture(name):
    path = OUT / name
    run(ADB + ["emu", "screenrecord", "screenshot", str(path)])
    if not path.exists() or path.stat().st_size < 10000:
        raise AssertionError(f"screenshot failed: {path}")


def visible(text):
    return any(text in value for value in texts())


def keyboard_visible():
    return "mInputShown=true" in shell("dumpsys input_method")


def hide_keyboard_if_shown():
    if keyboard_visible():
        shell("input keyevent KEYCODE_BACK")
        time.sleep(0.35)


def wait_visible(text, timeout=4.0):
    deadline = time.time() + timeout
    while time.time() < deadline:
        if visible(text):
            return True
        time.sleep(0.35)
    return False


def go_home():
    shell("am start -a android.intent.action.MAIN -c android.intent.category.HOME >/dev/null 2>&1")
    time.sleep(0.8)


def close_app():
    tap_exact("Close")
    time.sleep(0.3)


try:
    # Complete setup only when this emulator is fresh.
    if visible("Finish setup"):
        capture(f"{args.variant}-01-setup.png")
        tap_exact("Finish setup")
    if visible("Swipe up to unlock"):
        capture(f"{args.variant}-02-lock.png")
        tap_exact("Swipe up to unlock")
    record("home launcher renders", visible("Local-first"))
    capture(f"{args.variant}-03-home.png")

    resolution = shell("cmd package resolve-activity --brief -a android.intent.action.MAIN -c android.intent.category.HOME | tail -1")
    record("Android HOME intent resolves to NexiOS shell", "com.nexiloop.nexios/.MainActivity" in resolution)

    tap_exact("Settings")
    record("Settings surface opens", wait_visible("Network and connectivity"))
    capture(f"{args.variant}-04-settings.png")
    close_app()

    tap_exact("Controls")
    record("control centre opens", wait_visible("Control centre"))
    capture(f"{args.variant}-05-control-centre.png")
    tap_exact("Controls")
    time.sleep(0.3)

    tap_exact("Nexi AI")
    tap_first_edittext()
    type_text("summarise NexiOS protects privacy. It uses explicit permissions.")
    tap_exact("Send")
    time.sleep(1.6)
    record("deterministic AI answer appears on Android", visible("Summary: NexiOS protects privacy"))
    capture(f"{args.variant}-06-nexi-ai.png")
    close_app()

    tap_exact("Connect")
    tap_first_edittext()
    type_text("000000")
    hide_keyboard_if_shown()
    tap_exact("Pair")
    record("wrong pairing code is rejected locally", not visible("paired in local fixture state"))
    tap_first_edittext()
    shell("input keyevent KEYCODE_MOVE_HOME")
    for _ in range(12):
        shell("input keyevent KEYCODE_FORWARD_DEL")
    type_text("246810")
    hide_keyboard_if_shown()
    tap_exact("Pair")
    record("correct fixture code pairs over TCP fixture", fixture.wait_event("paired") and wait_visible("paired in local fixture state"))
    capture(f"{args.variant}-07-connect.png")
    close_app()

    tap_exact("Direct")
    type_first_edittext("AndroidTCPsmoke")
    tap_exact("Send")
    time.sleep(0.6)
    record("Direct sends message over development TCP fixture", visible("sent over plaintext TCP fixture") and fixture.wait_message("AndroidTCPsmoke"))
    capture(f"{args.variant}-08-direct.png")
    close_app()

    tap_exact("Files")
    edits = [n for n in dump() if n.attrib.get("class") == "android.widget.EditText"]
    if len(edits) >= 2:
        x, y = center(edits[0].attrib["bounds"])
        run(ADB + ["shell", "input", "tap", str(x), str(y)], capture=False)
        type_text("nexi-evidence.txt")
        x, y = center(edits[1].attrib["bounds"])
        run(ADB + ["shell", "input", "tap", str(x), str(y)], capture=False)
        type_text("Android private file evidence")
    tap_exact("Create private file")
    time.sleep(0.7)
    record("real app-private file is created", visible("nexi-evidence.txt"))
    capture(f"{args.variant}-09-files.png")
    close_app()

    tap_exact("Controls")
    tap_exact("Post test notification", required=False)
    time.sleep(0.8)
    if visible("Allow NexiOS Shell to send you notifications?"):
        capture(f"{args.variant}-10-notification-permission.png")
        tap_exact("Allow")
        tap_exact("Post test notification", required=False)
        time.sleep(0.8)
    record("Android notification path responds", visible("Notification posted") or visible("Notification permission requested"))
    capture(f"{args.variant}-11-notification-path.png")
    tap_exact("Controls", required=False)

    if args.variant == "tablet":
        go_home()
        tap_exact("Settings")
        tap_exact("Files")
        time.sleep(0.8)
        record("tablet split view renders two app surfaces", wait_visible("Split view"))
        capture("tablet-12-split-view.png")
        tap_exact("Close")
        tap_exact("Close", required=False)

    # Persistence across process death.
    shell("am force-stop com.nexiloop.nexios")
    time.sleep(0.5)
    shell("am start -n com.nexiloop.nexios/.MainActivity >/dev/null 2>&1")
    time.sleep(1.5)
    if visible("Swipe up to unlock"):
        tap_exact("Swipe up to unlock")
    tap_exact("Connect", required=False)
    record("Connect trust persists across process death", wait_visible("paired in local fixture state"))

    fixture.sock.close()
    print("\n".join(results))
    if any(item.startswith("FAIL") for item in results):
        sys.exit(1)
except Exception as exc:
    print("\n".join(results))
    print("ERROR", exc)
    sys.exit(1)
