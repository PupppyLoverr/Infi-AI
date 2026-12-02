#!/usr/bin/env bash
# Measures the installer's copy step both ways on this machine, into an image file (loop device):
#   unsquashfs (the stock path) and nexiloop fast mode (zstd block image -> partition, e2fsck,
#   resize2fs, new UUID: the exact commands of plan::imageCopyCommands).
#   sudo ci/bench/install-copy.sh ISO_WORKDIR OUTDIR
set -Eeuo pipefail
WORK=${1:-/workspace/infi-ai-iso/work}; OUT=${2:-/workspace/infi-ai-bench}
SQ=$WORK/binary/live/filesystem.squashfs; CHROOT=$WORK/chroot
mkdir -p "$OUT"; cd "$OUT"
size=$(( $(du -sb --exclude=proc --exclude=sys --exclude=dev "$CHROOT" | cut -f1) * 12 / 10 / 1048576 + 512 ))M
echo "root image size $size"
# the fast-mode image, built once at ISO time
if [[ ! -f rootfs.img.zst ]]; then
  t0=$(date +%s.%N)
  truncate -s "$size" rootfs.img
  mkfs.ext4 -q -F -L Cutefish -d "$CHROOT" rootfs.img
  e2fsck -fy rootfs.img >/dev/null || true
  resize2fs -M rootfs.img >/dev/null 2>&1
  zstd -q -T0 -3 --sparse rootfs.img -o rootfs.img.zst -f
  echo "build image: $(echo "$(date +%s.%N) - $t0" | bc) s, $(du -h rootfs.img.zst | cut -f1) compressed"
  rm -f rootfs.img
fi
target() { rm -f disk.img; truncate -s 16G disk.img; DEV=$(losetup -f --show disk.img); }
# stock: mkfs + mount + unsquashfs
target
t0=$(date +%s.%N)
mkfs.ext4 -q -F "$DEV"; mkdir -p mnt; mount "$DEV" mnt
unsquashfs -f -q -d mnt "$SQ" >/dev/null; sync
t1=$(date +%s.%N); umount mnt; losetup -d "$DEV"
echo "unsquashfs copy: $(echo "$t1 - $t0" | bc) s"
# fast mode
target
t0=$(date +%s.%N)
bash -c "set -o pipefail; zstd -dc -T0 rootfs.img.zst | dd of=$DEV bs=16M conv=sparse,fsync iflag=fullblock status=none"
e2fsck -fy "$DEV" >/dev/null || true
resize2fs "$DEV" >/dev/null 2>&1
tune2fs -U random -L Cutefish "$DEV" >/dev/null
t1=$(date +%s.%N)
mount -o ro "$DEV" mnt; n=$(ls mnt/usr/bin | wc -l); umount mnt; losetup -d "$DEV"
echo "fast-mode image copy: $(echo "$t1 - $t0" | bc) s ($n programs in /usr/bin of the copy)"
rm -f disk.img
