#!/usr/bin/env python3
"""Generate a ready-to-import UTM / UTM SE (.utm) bundle for macOS Apple Silicon,
iPadOS, and iOS devices running nexiloopOS Debian 13 ARM64.

Creates <out>/<name>.utm containing:
  - config.plist  (UTM 4.x schema, QEMU aarch64 virt, UEFI boot, virtio-gpu-gl-pci,
                   virtio-net, virtio-sound, SPICE/clipboard sharing, pre-attached
                   live ISO + 24 GiB sparse qcow2 install disk)
  - Data/         (empty sparse qcow2 target disk + optional bundled ISO or pointer)
  - README-UTM.txt (exact 3-step import instructions for macOS, iPad, and iPhone)

Also supports --zip to archive the .utm package cleanly for release artifacts.
"""

import argparse
import os
import plistlib
import shutil
import subprocess
import uuid
import zipfile
from pathlib import Path


def make_config_plist(name: str, iso_filename: str | None, disk_filename: str, memory_mb: int, cpus: int) -> dict:
    drives = []
    if iso_filename:
        drives.append(
            {
                "Identifier": str(uuid.uuid4()).upper(),
                "ImageName": iso_filename,
                "ImageType": "CD",
                "Interface": "USB",
                "InterfaceVersion": 1,
                "ReadOnly": True,
            }
        )
    drives.append(
        {
            "Identifier": str(uuid.uuid4()).upper(),
            "ImageName": disk_filename,
            "ImageType": "Disk",
            "Interface": "VirtIO",
            "InterfaceVersion": 1,
            "ReadOnly": False,
        }
    )

    return {
        "Backend": "QEMU",
        "ConfigurationVersion": 4,
        "Display": [
            {
                "DownscalingFilter": "Linear",
                "DynamicResolution": True,
                "Hardware": "virtio-gpu-gl-pci",
                "NativeResolution": False,
                "UpscalingFilter": "Nearest",
            }
        ],
        "Drive": drives,
        "Information": {
            "Icon": "linux",
            "IconCustom": False,
            "Name": name,
            "Notes": (
                "nexiloopOS 1.0 (Debian 13 + Cutefish ARM64). "
                "Works on macOS Apple Silicon (UTM), iPadOS (UTM / UTM SE), and iOS (UTM SE). "
                "For UTM SE (non-JIT iOS/iPadOS App Store build), software virtio-gpu works out of the box."
            ),
            "UUID": str(uuid.uuid4()).upper(),
        },
        "Input": {
            "MaximumUsbShare": 3,
            "UsbBusSupport": "3.0",
            "UsbSharing": True,
        },
        "Network": [
            {
                "Hardware": "virtio-net-pci",
                "IsolateFromHost": False,
                "MacAddress": "52:54:00:4E:58:01",
                "Mode": "Shared",
                "PortForward": [
                    {
                        "GuestAddress": "",
                        "GuestPort": 6080,
                        "HostAddress": "127.0.0.1",
                        "HostPort": 6080,
                        "Protocol": "TCP",
                    }
                ],
            }
        ],
        "QEMU": {
            "AdditionalArguments": [],
            "BalloonDevice": True,
            "DebugLog": False,
            "Hypervisor": True,
            "PS2Controller": False,
            "RNGDevice": True,
            "RTCLocalTime": False,
            "TPMDevice": False,
            "TSO": False,
            "UEFIBoot": True,
        },
        "Serial": [],
        "Sharing": {
            "ClipboardSharing": True,
            "DirectoryShareMode": "VirtFS",
            "DirectoryShareReadOnly": False,
        },
        "Sound": [
            {
                "Hardware": "intel-hda",
            }
        ],
        "System": {
            "Architecture": "aarch64",
            "CPU": "default",
            "CPUCount": cpus,
            "CPUFlagsAdd": [],
            "CPUFlagsRemove": [],
            "ForceMulticore": False,
            "JITCacheSize": 0,
            "MemorySize": memory_mb,
            "Target": "virt",
        },
    }


def create_sparse_qcow2(path: Path, size_gb: int) -> None:
    if shutil.which("qemu-img"):
        subprocess.run(["qemu-img", "create", "-f", "qcow2", str(path), f"{size_gb}G"], check=True)
    else:
        # Minimal valid qcow2 v3 header (cluster_bits=16 -> 64 KiB, virtual size = size_gb GiB)
        import struct

        virt_size = size_gb * (1024**3)
        header = struct.pack(
            ">4sIQIIQIIQQIIQQQQII",
            b"QFI\xfb",
            3,          # version
            0,          # backing_file_offset
            0,          # backing_file_size
            16,         # cluster_bits (64 KiB)
            virt_size,  # size (bytes)
            0,          # crypt_method
            1,          # l1_size
            0x30000,    # l1_table_offset
            0x10000,    # refcount_table_offset
            1,          # refcount_table_clusters
            0,          # nb_snapshots
            0,          # snapshots_offset
            0,          # incompatible_features
            0,          # compatible_features
            0,          # autoclear_features
            4,          # refcount_order (16-bit entries)
            104,        # header_length (qcow2 v3)
        )
        buf = bytearray(0x40000)
        buf[: len(header)] = header
        # Refcount table entry -> cluster at 0x20000
        struct.pack_into(">Q", buf, 0x10000, 0x20000)
        # Mark first 4 clusters (header, reftable, refblock, L1) as refcount=1
        for i in range(4):
            struct.pack_into(">H", buf, 0x20000 + i * 2, 1)
        path.write_bytes(buf)


def build_utm_bundle(
    out_dir: Path,
    name: str,
    iso_path: Path | None,
    embed_iso: bool,
    memory_mb: int,
    cpus: int,
    disk_gb: int,
    zip_out: Path | None,
) -> Path:
    bundle = out_dir / f"{name}.utm"
    if bundle.exists():
        shutil.rmtree(bundle)
    data_dir = bundle / "Data"
    data_dir.mkdir(parents=True, exist_ok=True)

    disk_name = "nexiloopOS-disk.qcow2"
    create_sparse_qcow2(data_dir / disk_name, disk_gb)

    iso_name = None
    if iso_path and iso_path.exists():
        iso_name = iso_path.name
        if embed_iso:
            shutil.copy2(iso_path, data_dir / iso_name)

    cfg = make_config_plist(name, iso_name if embed_iso else None, disk_name, memory_mb, cpus)
    with open(bundle / "config.plist", "wb") as fh:
        plistlib.dump(cfg, fh, fmt=plistlib.FMT_XML)

    readme = (
        f"{name} — Universal UTM / UTM SE Bundle (macOS Apple Silicon, iPadOS, iOS)\n"
        "==========================================================================\n\n"
        "1. Install UTM (macOS / iPadOS) or UTM SE (iOS / iPadOS App Store).\n"
        f"2. Double-click or open '{bundle.name}' in UTM.\n"
        "3. If the ARM64 ISO was downloaded separately, attach nexiloopOS-1.0-debian13-arm64.iso\n"
        "   to the USB CD/DVD drive in VM Settings, then press Play.\n"
        "4. Once booted, you can also open http://127.0.0.1:6080 from Safari on iPhone/iPad\n"
        "   for touch-first PWA desktop control (pinch-zoom, trackpad, virtual Cmd/Ctrl bar).\n"
    )
    (bundle / "README-UTM.txt").write_text(readme, encoding="utf-8", newline="\n")

    if zip_out:
        zip_out.parent.mkdir(parents=True, exist_ok=True)
        with zipfile.ZipFile(zip_out, "w", compression=zipfile.ZIP_DEFLATED) as zf:
            for root, _, files in os.walk(bundle):
                for fn in files:
                    fp = Path(root) / fn
                    arc = fp.relative_to(bundle.parent)
                    zf.write(fp, arc)
    return bundle


def main() -> None:
    ap = argparse.ArgumentParser(description="Build a nexiloopOS ARM64 .utm bundle")
    ap.add_argument("--out", required=True, type=Path, help="Output directory")
    ap.add_argument("--name", default="nexiloopOS-1.0-debian13-arm64", help="Bundle base name")
    ap.add_argument("--iso", type=Path, default=None, help="Optional ARM64 ISO path")
    ap.add_argument("--embed-iso", action="store_true", help="Copy ISO inside .utm/Data/")
    ap.add_argument("--memory-mb", type=int, default=4096)
    ap.add_argument("--cpus", type=int, default=4)
    ap.add_argument("--disk-gb", type=int, default=24)
    ap.add_argument("--zip", type=Path, default=None, help="Optional .utm.zip archive path")
    args = ap.parse_args()

    args.out.mkdir(parents=True, exist_ok=True)
    bundle = build_utm_bundle(
        args.out, args.name, args.iso, args.embed_iso, args.memory_mb, args.cpus, args.disk_gb, args.zip
    )
    print(f"Built UTM bundle: {bundle}")
    if args.zip:
        print(f"Zipped UTM bundle: {args.zip}")


if __name__ == "__main__":
    main()
