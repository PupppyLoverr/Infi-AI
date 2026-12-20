#!/usr/bin/env bash
set -euo pipefail

has_serial_login_prompt() {
    # Match a standalone agetty prompt, even before a newline has arrived.
    # A serial capture can include CRs and terminal reset sequences.
    local prompt=$'^[\r]*([\e]\\[[0-9;?]*[ -/]*[@-~])*[[:alnum:]][[:alnum:]._-]*[ \t]+login:[ \t\r]*$'
    LC_ALL=C grep -aEq -- "$prompt" "$1"
}

if [[ ${1:-} == --check-log ]]; then
    log=${2:?expected serial log path}
    has_serial_login_prompt "$log"
    exit
fi

disk=${1:?expected raw disk image}
log=${2:?expected serial log path}
firmware=/usr/share/OVMF/OVMF_CODE_4M.fd
[[ -r "$firmware" ]] || firmware=/usr/share/OVMF/OVMF_CODE.fd
[[ -f "$disk" && -r "$disk" ]] || { echo "Expected a readable regular disk image" >&2; exit 1; }
if [[ "$disk" -ef "$log" || -L "$log" || ( -e "$log" && ! -f "$log" ) ]]; then
    echo "Expected a separate regular serial log path" >&2
    exit 1
fi
[[ -r "$firmware" ]] || { echo "Missing OVMF firmware" >&2; exit 1; }
command -v qemu-system-x86_64 >/dev/null || { echo "Missing qemu-system-x86_64" >&2; exit 1; }
: > "$log"
qemu-system-x86_64 -machine accel=kvm:tcg -m 2048 -smp 2 -display none -monitor none -nic none \
    -drive "if=pflash,format=raw,readonly=on,file=$firmware" \
    -drive "file=$disk,format=raw,if=virtio,snapshot=on" -serial "file:$log" &
pid=$!
trap 'kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true' EXIT
for ((i=0; i<180; ++i)); do
    if has_serial_login_prompt "$log"; then
        echo "UEFI disk reached the serial login prompt."
        exit 0
    fi
    kill -0 "$pid" 2>/dev/null || break
    sleep 1
done
tail -40 "$log" >&2
echo "UEFI disk did not reach login" >&2
exit 1
