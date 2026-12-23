#!/usr/bin/env python3
"""Two-emulator Nexiloop Connect plaintext development-transport smoke test."""
import argparse
import re
import subprocess
import sys
import time
import xml.etree.ElementTree as ET
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "artifacts" / "nexios-android"
OUT.mkdir(parents=True, exist_ok=True)

parser = argparse.ArgumentParser()
parser.add_argument("--server", default="emulator-5556")
parser.add_argument("--client", default="emulator-5554")
args = parser.parse_args()


def run(cmd, capture=True):
    proc = subprocess.run(cmd, text=True, stdout=subprocess.PIPE if capture else None, stderr=subprocess.STDOUT if capture else None)
    return (proc.stdout or "").strip()


def adb(serial, *parts, capture=True):
    return run(["adb", "-s", serial, *parts], capture=capture)


def shell(serial, command):
    return adb(serial, "shell", command)


def dump(serial):
    shell(serial, "uiautomator dump /sdcard/nexios-peer-ui.xml >/dev/null 2>&1")
    target = f"/tmp/nexios-peer-{serial}.xml"
    adb(serial, "pull", "/sdcard/nexios-peer-ui.xml", target)
    return list(ET.parse(target).getroot().iter("node"))


def texts(serial):
    return [node.attrib.get("text", "") for node in dump(serial) if node.attrib.get("text")]


def visible(serial, text):
    return any(text in value for value in texts(serial))


def keyboard_visible(serial):
    return "mInputShown=true" in shell(serial, "dumpsys input_method")


def hide_keyboard_if_shown(serial):
    if keyboard_visible(serial):
        shell(serial, "input keyevent KEYCODE_BACK")
        time.sleep(0.35)


def wait_visible(serial, text, timeout=5):
    deadline = time.time() + timeout
    while time.time() < deadline:
        if visible(serial, text):
            return True
        time.sleep(0.35)
    return False


def center(bounds):
    nums = [int(x) for x in re.findall(r"\d+", bounds)]
    return (nums[0] + nums[2]) // 2, (nums[1] + nums[3]) // 2


def tap_exact(serial, text, required=True):
    for node in dump(serial):
        if node.attrib.get("text") == text:
            x, y = center(node.attrib["bounds"])
            adb(serial, "shell", "input", "tap", str(x), str(y), capture=False)
            time.sleep(0.6)
            return True
    if required:
        raise AssertionError(f"{serial} missing {text!r}; visible={texts(serial)[:30]}")
    return False


def tap_first_edittext(serial):
    for node in dump(serial):
        if node.attrib.get("class") == "android.widget.EditText":
            nums = [int(v) for v in re.findall(r"\d+", node.attrib["bounds"])]
            x, y = nums[0] + 48, nums[1] + 24
            adb(serial, "shell", "input", "tap", str(x), str(y), capture=False)
            time.sleep(0.35)
            return
    raise AssertionError(f"{serial} missing EditText")


def type_text(serial, value):
    adb(serial, "shell", "input", "text", value.replace(" ", "%s"), capture=False)
    time.sleep(0.4)


def hide_keyboard(serial):
    hide_keyboard_if_shown(serial)


def capture(serial, name):
    path = OUT / name
    adb(serial, "emu", "screenrecord", "screenshot", str(path))
    if not path.exists() or path.stat().st_size < 10000:
        raise AssertionError(f"screenshot failed: {path}")


def prepare(serial):
    shell(serial, "pm clear com.nexiloop.nexios >/dev/null 2>&1")
    shell(serial, "am start -n com.nexiloop.nexios/.MainActivity >/dev/null 2>&1")
    time.sleep(1.4)
    if visible(serial, "Finish setup"):
        tap_exact(serial, "Finish setup")
    if visible(serial, "Swipe up to unlock"):
        tap_exact(serial, "Swipe up to unlock")
    if not wait_visible(serial, "Local-first"):
        raise AssertionError(f"{serial} did not reach NexiOS home")


def open_app(serial, label):
    shell(serial, "am start -a android.intent.action.MAIN -c android.intent.category.HOME >/dev/null 2>&1")
    time.sleep(0.7)
    tap_exact(serial, label)


results = []
try:
    prepare(args.server)
    prepare(args.client)
    adb(args.server, "forward", "--remove", "tcp:47810")
    open_app(args.server, "Connect")
    tap_exact(args.server, "Start TCP test server")
    time.sleep(1.0)
    adb(args.server, "forward", "tcp:47810", "tcp:47810")

    open_app(args.client, "Connect")
    tap_first_edittext(args.client)
    type_text(args.client, "246810")
    hide_keyboard(args.client)
    tap_exact(args.client, "Pair")
    ok = wait_visible(args.client, "paired in local fixture state", 7) and wait_visible(args.server, "paired in local fixture state", 7)
    results.append(("PASS" if ok else "FAIL") + " cross-emulator TCP pairing")
    if not ok:
        raise AssertionError("cross-emulator pairing did not complete")
    capture(args.server, "connect-peer-01-server.png")
    capture(args.client, "connect-peer-02-client.png")

    tap_exact(args.client, "Close")
    token = "crossEmulatorTCPevidence"
    open_app(args.client, "Direct")
    tap_first_edittext(args.client)
    type_text(args.client, token)
    hide_keyboard(args.client)
    tap_exact(args.client, "Send")
    sent = wait_visible(args.client, "sent over plaintext TCP fixture", 4)
    results.append(("PASS" if sent else "FAIL") + " client Direct uses live TCP transport")
    if not sent:
        raise AssertionError("client did not report TCP delivery")

    tap_exact(args.server, "Close")
    open_app(args.server, "Direct")
    received = wait_visible(args.server, "Peer · " + token, 5)
    results.append(("PASS" if received else "FAIL") + " server receives cross-emulator Direct message")
    capture(args.server, "connect-peer-03-received.png")
    if not received:
        raise AssertionError("server did not receive Direct message")

    print("\n".join(results))
except Exception as exc:
    print("\n".join(results))
    print("ERROR", exc)
    sys.exit(1)
finally:
    adb(args.server, "forward", "--remove", "tcp:47810")
