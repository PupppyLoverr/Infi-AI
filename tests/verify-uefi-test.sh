#!/usr/bin/env bash
set -euo pipefail

verify="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)/ci/verify-uefi.sh"
tmp=$(mktemp -d)
trap 'rm -r -- "$tmp"' EXIT
log="$tmp/serial.log"
disk="$tmp/disk.img"

check_prompt() {
    local label=$1 expected=$2 capture=$3 result
    printf '%s' "$capture" > "$log"
    if bash "$verify" --check-log "$log"; then
        result=found
    else
        result=missing
    fi
    if [[ "$result" != "$expected" ]]; then
        printf '%s: expected %s, got %s\n' "$label" "$expected" "$result" >&2
        return 1
    fi
}

check_prompt 'normal getty prompt without final newline' found $'Debian GNU/Linux 13 nexi ttyS0\r\n\r\nnexi login: '
check_prompt 'terminal reset and CRLF' found $'\e[H\e[2Jnexiloop-1 login:\r\n'
check_prompt 'partially written prompt' missing 'nexi log'
check_prompt 'boot-log prose with login: substring' missing $'[   3.121] Failed to provide login: unexpected\r\n'
check_prompt 'extra text after prompt' missing $'nexi login: unavailable\r\n'
check_prompt 'getty started, no prompt' missing $'[  OK  ] Started Serial Getty on ttyS0.\r\n'
check_prompt 'empty log' missing ''

printf '%s' 'keep the disk image intact' > "$disk"
ln -- "$disk" "$tmp/alias.log"
if output=$(bash "$verify" "$disk" "$tmp/alias.log" 2>&1) || [[ "$output" != *'separate regular serial log path'* ]]; then
    printf 'Did not reject the disk/log alias: %s\n' "$output" >&2
    exit 1
fi
[[ "$(cat "$disk")" == 'keep the disk image intact' ]]

ln -s -- "$log" "$tmp/symlink.log"
if output=$(bash "$verify" "$disk" "$tmp/symlink.log" 2>&1) || [[ "$output" != *'separate regular serial log path'* ]]; then
    printf 'Did not reject the symlinked log path: %s\n' "$output" >&2
    exit 1
fi

if output=$(bash "$verify" /dev/null "$log" 2>&1) || [[ "$output" != *'readable regular disk image'* ]]; then
    printf 'Did not reject a non-image input: %s\n' "$output" >&2
    exit 1
fi

printf 'UEFI verifier log/readiness and file-safety checks passed (no VM boot).\n'
