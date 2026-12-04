#!/usr/bin/env python3
"""Build a UTM bundle (.utm, optionally zipped) that runs the nexiloopOS arm64 live ISO.

For UTM on Apple-silicon Macs and UTM SE on iPad and iPhone. On iOS this is a demo:
UTM SE emulates (no hypervisor, no JIT), so it is slow, and nothing is installed on the device
itself. The bundle holds:
  config.plist     UTM 4 configuration: QEMU aarch64 "virt", UEFI, virtio-gpu, virtio-net,
                   the ISO on a USB CD drive and an empty qcow2 disk to install to
  Data/            the qcow2 disk, and the ISO when --iso is given
  README-UTM.txt   how to open it on a Mac, an iPad or an iPhone

Adapted from nexiloop's earlier UTM generator (63ca6af2): it needs qemu-img (no hand-written
qcow2 header), always attaches the ISO it was given, and defaults to UTM SE's limits.

  build-utm-bundle.py --out DIR [--iso ISO] [--zip FILE] [--mac]
"""

import argparse
import os
import plistlib
import shutil
import subprocess
import uuid
import zipfile
from pathlib import Path

DISK = "nexiloopOS-disk.qcow2"


def config(name: str, iso: str | None, memory_mb: int, cpus: int, mac: bool) -> dict:
    drives = []
    if iso:
        drives.append({"Identifier": str(uuid.uuid4()).upper(), "ImageName": iso, "ImageType": "CD",
                       "Interface": "USB", "InterfaceVersion": 1, "ReadOnly": True})
    drives.append({"Identifier": str(uuid.uuid4()).upper(), "ImageName": DISK, "ImageType": "Disk",
                   "Interface": "VirtIO", "InterfaceVersion": 1, "ReadOnly": False})
    return {
        "Backend": "QEMU",
        "ConfigurationVersion": 4,
        "Display": [{
            "DownscalingFilter": "Linear", "DynamicResolution": True,
            # The GL variant needs the Mac's hypervisor build; plain virtio-gpu works under UTM SE.
            "Hardware": "virtio-gpu-gl-pci" if mac else "virtio-gpu-pci",
            "NativeResolution": False, "UpscalingFilter": "Nearest",
        }],
        "Drive": drives,
        "Information": {
            "Icon": "linux", "IconCustom": False, "Name": name, "UUID": str(uuid.uuid4()).upper(),
            "Notes": "nexiloopOS (Debian 13 + Cutefish, arm64) live system. On iPad and iPhone (UTM SE) "
                     "it is emulated: a demo, slow, and nothing is installed on the device.",
        },
        "Input": {"MaximumUsbShare": 3, "UsbBusSupport": "3.0", "UsbSharing": False},
        "Network": [{"Hardware": "virtio-net-pci", "IsolateFromHost": False, "Mode": "Shared",
                     "MacAddress": "52:54:00:4E:58:01", "PortForward": []}],
        "QEMU": {
            "AdditionalArguments": [], "BalloonDevice": False, "DebugLog": False,
            # UTM SE has no hypervisor; on a Mac, UTM uses it when this is on.
            "Hypervisor": mac, "PS2Controller": False, "RNGDevice": True, "RTCLocalTime": False,
            "TPMDevice": False, "TSO": False, "UEFIBoot": True,
        },
        "Serial": [],
        "Sharing": {"ClipboardSharing": True, "DirectoryShareMode": "None", "DirectoryShareReadOnly": True},
        "Sound": [{"Hardware": "intel-hda"}],
        "System": {"Architecture": "aarch64", "CPU": "default", "CPUCount": cpus, "CPUFlagsAdd": [],
                   "CPUFlagsRemove": [], "ForceMulticore": False, "JITCacheSize": 0,
                   "MemorySize": memory_mb, "Target": "virt"},
    }


README = """{name}.utm: nexiloopOS in UTM
{rule}

Mac (Apple silicon): install UTM from mac.getutm.app, open {name}.utm, press Play.
iPad / iPhone: install UTM SE from the App Store, put {name}.utm in Files (unzip
{name}.utm.zip there first), open it in UTM SE, press Play.

The live desktop starts from the ISO{iso_note}. The empty {disk_gb} GB disk is there to
try the installer inside the virtual machine. On iPad and iPhone, UTM SE emulates the
whole computer without a hypervisor: expect minutes to boot and a slow desktop. It is a
demo; iOS and iPadOS cannot install another operating system.
"""


def build(out: Path, name: str, iso: Path | None, memory_mb: int, cpus: int, disk_gb: int,
          mac: bool, zip_out: Path | None) -> Path:
    if not shutil.which("qemu-img"):
        raise SystemExit("build-utm-bundle: needs qemu-img (apt install qemu-utils)")
    bundle = out / f"{name}.utm"
    shutil.rmtree(bundle, ignore_errors=True)
    data = bundle / "Data"
    data.mkdir(parents=True)
    subprocess.run(["qemu-img", "create", "-q", "-f", "qcow2", str(data / DISK), f"{disk_gb}G"], check=True)
    iso_name = None
    if iso:
        if not iso.is_file():
            raise SystemExit(f"build-utm-bundle: no ISO at {iso}")
        iso_name = iso.name
        try:
            os.link(iso, data / iso_name)
        except OSError:
            shutil.copy2(iso, data / iso_name)
    with open(bundle / "config.plist", "wb") as fh:
        plistlib.dump(config(name, iso_name, memory_mb, cpus, mac), fh, fmt=plistlib.FMT_XML)
    iso_note = f" ({iso_name}, inside the bundle)" if iso_name else \
        " (none is inside this bundle: add the arm64 ISO as a CD drive in the VM's settings)"
    (bundle / "README-UTM.txt").write_text(
        README.format(name=name, rule="=" * (len(name) + 28), iso_note=iso_note, disk_gb=disk_gb),
        encoding="utf-8")
    if zip_out:
        zip_out.parent.mkdir(parents=True, exist_ok=True)
        with zipfile.ZipFile(zip_out, "w", compression=zipfile.ZIP_STORED, allowZip64=True) as zf:
            for path in sorted(bundle.rglob("*")):
                if path.is_file():
                    zf.write(path, path.relative_to(out))
    return bundle


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--out", required=True, type=Path)
    ap.add_argument("--name", default="nexiloopOS-1.0-debian13-arm64")
    ap.add_argument("--iso", type=Path)
    ap.add_argument("--zip", type=Path)
    ap.add_argument("--mac", action="store_true", help="for UTM on a Mac: hypervisor and GL display")
    ap.add_argument("--memory-mb", type=int, default=2048)
    ap.add_argument("--cpus", type=int, default=2)
    ap.add_argument("--disk-gb", type=int, default=16)
    a = ap.parse_args()
    a.out.mkdir(parents=True, exist_ok=True)
    bundle = build(a.out, a.name, a.iso, a.memory_mb, a.cpus, a.disk_gb, a.mac, a.zip)
    print(bundle)
    if a.zip:
        print(a.zip)


if __name__ == "__main__":
    main()
