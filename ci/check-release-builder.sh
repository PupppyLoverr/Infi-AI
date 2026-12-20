#!/usr/bin/env bash
# Read-only exact-source preflight. Does not build, call Docker, contact a
# remote, run a VM, acquire a device, or change the checkout.
set -euo pipefail

usage() {
    cat <<'EOF'
Usage: bash ci/check-release-builder.sh --arch amd64|arm64 --sha FULL_SHA
       [--mode native|docker] [--debs DIRECTORY]

Use native for a disposable Debian 13 builder, docker for a disposable
same-architecture Linux host that can run a privileged Debian 13 container.
--debs checks a staged manifest and its package contents without installing.
Without --debs, the package input remains unverified.

Exit 0: static ISO inputs passed; runtime still unverified.
Exit 1: an ISO prerequisite is missing or invalid.
Exit 2: usage error or no package input supplied.
VM prerequisites are reported separately and do not block ISO construction.
EOF
}

arch= mode=native expected= debs=
while (( $# )); do
    case "$1" in
        -h|--help) usage; exit 0 ;;
        --arch|--sha|--mode|--debs)
            if (( $# < 2 )) || [[ -z "$2" || "$2" == --* ]]; then
                printf 'Missing value for %s\n' "$1" >&2
                exit 2
            fi
            case "$1" in
                --arch) arch=$2 ;;
                --sha) expected=$2 ;;
                --mode) mode=$2 ;;
                --debs) debs=$2 ;;
            esac
            shift 2 ;;
        *) printf 'Unknown option: %s\n' "$1" >&2; usage >&2; exit 2 ;;
    esac
done
if [[ "$arch" != amd64 && "$arch" != arm64 ]] ||
   [[ "$mode" != native && "$mode" != docker ]] ||
   [[ ! "$expected" =~ ^[0-9a-f]{40}$ ]]; then
    usage >&2
    exit 2
fi

repo="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
blocked=0
source_valid=0
block() { printf 'BLOCKED: %s\n' "$1"; blocked=1; }
note() { printf '%s\n' "$1"; }
missing_tools() {
    local cmd
    for cmd in "$@"; do
        if ! command -v "$cmd" >/dev/null 2>&1; then printf ' %s' "$cmd"; fi
    done
}
read_git() {
    # Fail rather than download a missing object from a partial clone.
    GIT_OPTIONAL_LOCKS=0 GIT_NO_LAZY_FETCH=1 GIT_TERMINAL_PROMPT=0 \
        git -C "$repo" -c core.fsmonitor=false -c core.hooksPath=/dev/null "$@"
}

note "ISO build preflight: $mode, $arch, $expected"
if ! command -v git >/dev/null 2>&1 || ! head="$(read_git rev-parse --verify 'HEAD^{commit}' 2>/dev/null)"; then
    block 'No readable Git checkout with a local HEAD commit.'
elif [[ "$head" != "$expected" ]]; then
    block "Expected $expected, but HEAD is $head."
elif ! untracked="$(read_git ls-files --others --exclude-standard)" ||
     ! read_git diff-index --cached --no-ext-diff --quiet HEAD -- ||
     ! read_git diff-files --no-ext-diff --quiet -- || [[ -n "$untracked" ]]; then
    block 'Checkout is dirty or could not be checked; use a clean separate checkout of the pinned commit.'
else
    source_valid=1
    note 'OK: clean checkout at exact expected SHA.'
fi

if [[ "$(uname -s)" != Linux ]]; then
    block 'Run the builder on Linux, or inside an isolated Linux builder VM.'
fi
case "$(uname -m)" in
    x86_64) native_arch=amd64 ;;
    aarch64|arm64) native_arch=arm64 ;;
    *) native_arch=unsupported ;;
esac
if [[ "$native_arch" != "$arch" ]]; then
    block "The build plan needs a same-architecture host; found $native_arch, requested $arch."
fi

if [[ "$mode" == native ]]; then
    # Parse these two fields without executing os-release as shell code.
    os_id=$(awk -F= '$1 == "ID" {gsub(/"/, "", $2); print $2; exit}' /etc/os-release 2>/dev/null || true)
    version=$(awk -F= '$1 == "VERSION_ID" {gsub(/"/, "", $2); print $2; exit}' /etc/os-release 2>/dev/null || true)
    if [[ "$os_id" != debian || "$version" != 13 ]]; then
        block 'Native ISO build route requires Debian 13 (trixie).'
    fi
    if (( EUID != 0 )); then
        block 'Current native process is not root; live-build requires an authorized privileged context.'
    else
        caps=$(awk '$1 == "CapEff:" {print $2; exit}' /proc/self/status 2>/dev/null || true)
        if [[ "$caps" =~ ^[0-9a-fA-F]{1,16}$ ]]; then
            if (( (16#$caps & (1 << 21)) == 0 )); then
                block 'Current native process lacks the mount capability (CAP_SYS_ADMIN).'
            fi
        else
            note 'UNVERIFIED: native mount capability could not be read.'
        fi
    fi
    missing="$(missing_tools lb apt-ftparchive debootstrap xorriso mksquashfs zstd python3 dpkg-deb mount umount chroot)"
    if [[ -n "$missing" ]]; then block "Missing native ISO tools:$missing"; fi
else
    if ! command -v docker >/dev/null 2>&1; then
        block 'Docker CLI is missing for the selected container build route.'
    elif [[ -n "${DOCKER_HOST:-}" || -n "${DOCKER_CONTEXT:-}" ]]; then
        note 'UNVERIFIED: a Docker endpoint/context is configured; it was not contacted.'
    elif [[ -S /var/run/docker.sock || -S "${XDG_RUNTIME_DIR:-/run/user/$EUID}/docker.sock" ]]; then
        note 'UNVERIFIED: a Docker socket is present; daemon access and container privilege were not tested.'
    else
        note 'UNVERIFIED: no default Docker socket visible; a working authorized builder endpoint is still needed.'
    fi
    note 'Container requirements: Debian 13 image, native architecture, authorized privileged build with chroot/mount support.'
fi
note 'UNVERIFIED: package builder toolchain/mirror inputs, actual mount and chroot operations, and ISO creation. Preflight does not exercise these.'
note 'Hosted CI was not probed; a local-only SHA needs an authorized source handoff and a compatible trigger.'

if [[ -n "$debs" && "$source_valid" == 1 ]]; then
    manifest="$debs/manifest-$arch.json"
    if [[ ! -f "$manifest" || ! -r "$manifest" ]]; then
        block "Missing readable manifest-$arch.json in supplied package directory."
    elif ! command -v python3 >/dev/null 2>&1 || ! command -v dpkg-deb >/dev/null 2>&1; then
        block 'Host python3 and dpkg-deb are required for package preflight.'
    elif ! python3 -B "$repo/tools/ci/manifest.py" verify "$manifest" "$expected"; then
        block 'Staged package input failed exact-SHA architecture/contents verification.'
    else
        note 'OK: staged package manifest verified.'
    fi
elif [[ -z "$debs" ]]; then
    note 'UNVERIFIED: no staged package directory supplied; ISO inputs are not ready.'
fi

printf '\nVM checks (separate from ISO build)\n'
if [[ "$arch" == amd64 ]]; then
    qemu=qemu-system-x86_64
    firmware=(/usr/share/OVMF/OVMF_CODE_4M.fd /usr/share/OVMF/OVMF_CODE.fd)
    serial_tools="$(missing_tools losetup mount umount sgdisk mkfs.vfat mkfs.ext4 unsquashfs blkid udevadm grub-mkstandalone)"
    if [[ -n "$serial_tools" || ! -c /dev/loop-control ]]; then
        note "amd64 serial shortcut prerequisites missing: loop control and/or tools${serial_tools:+:$serial_tools}."
    else
        note 'amd64 serial shortcut: loop control present; authorized loop/mount/GRUB operations still unverified.'
    fi
    note 'The shortcut uses an x86-only fast install with autologin; a serial getty does not prove graphical installer or password behavior.'
else
    qemu=qemu-system-aarch64
    firmware=(/usr/share/AAVMF/AAVMF_CODE.fd /usr/share/qemu-efi-aarch64/QEMU_EFI.fd)
    note 'ARM64 has no repo serial shortcut; test graphical install/reboot using a separate AArch64 UEFI VM, such as Apple Silicon UTM.'
fi
fw_found=0
for file in "${firmware[@]}"; do
    if [[ -f "$file" && -r "$file" ]]; then fw_found=1; break; fi
done
if ! command -v "$qemu" >/dev/null 2>&1 || (( ! fw_found )); then
    note "Graphical VM not ready on this host: $qemu and matching UEFI firmware are required."
else
    note 'Graphical VM prerequisites detected; clean virtual disk, actual boot/install/login, and reboot remain unverified.'
fi
if [[ -c /dev/kvm && -r /dev/kvm && -w /dev/kvm && "$native_arch" == "$arch" ]]; then
    note 'KVM device visible; actual acceleration unverified.'
else
    note 'KVM unavailable on this host; software emulation can test behavior but not accelerated performance.'
fi

if (( blocked )); then
    note 'Result: ISO preflight blocked. No build or VM boot was attempted.'
    exit 1
fi
if [[ -z "$debs" ]]; then
    note 'Result: host preflight only. No package input, build, or VM boot verified.'
    exit 2
fi
note 'Result: static ISO inputs passed. No build or VM boot was attempted.'
