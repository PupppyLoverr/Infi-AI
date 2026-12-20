#!/usr/bin/env bash
set -euo pipefail

parent="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
temp="$(mktemp -d)"
trap 'rm -r -- "$temp"' EXIT
mkdir -p "$temp/ci" "$temp/staged"
cp "$parent/ci/check-release-builder.sh" "$temp/ci/"
printf 'fixture\n' > "$temp/fixture"
case "$(uname -m)" in
    aarch64|arm64) arch=arm64 ;;
    *) arch=amd64 ;;
esac
git -C "$temp" init -q
git -C "$temp" add ci/check-release-builder.sh fixture
git -C "$temp" -c commit.gpgsign=false -c user.name=Fixture \
    -c user.email=fixture@example.invalid -c core.hooksPath=/dev/null \
    commit -qm fixture
sha="$(git -C "$temp" rev-parse HEAD)"
preflight="$temp/ci/check-release-builder.sh"

expect() {
    local expected_code=$1 phrase=$2 output code=0
    shift 2
    output=$(bash "$preflight" "$@" 2>&1) || code=$?
    if [[ "$code" != "$expected_code" || "$output" != *"$phrase"* ]]; then
        printf 'Expected status %s with %s; got %s\n%s\n' "$expected_code" "$phrase" "$code" "$output" >&2
        return 1
    fi
}

expect 0 'no package input supplied' --help
expect 2 'Missing value' --sha
expect 2 'FULL_SHA' --arch "$arch" --sha deadbeef
expect 2 'amd64|arm64' --arch riscv64 --sha "$sha"
expect 1 'but HEAD is' --arch "$arch" --sha 0000000000000000000000000000000000000000
expect 1 'OK: clean checkout at exact expected SHA.' --arch "$arch" --sha "$sha" --debs "$temp/staged"
expect 1 "Missing readable manifest-$arch.json" --arch "$arch" --sha "$sha" --debs "$temp/staged"
printf 'modified\n' > "$temp/fixture"
expect 1 'Checkout is dirty' --arch "$arch" --sha "$sha"

printf 'Builder preflight argument, identity and package-input fixtures passed. No build or VM boot.\n'
