#!/usr/bin/env bash
# Fetches the public AOSP platform test key and packs it as keys/platform.p12.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p keys
base="https://android.googlesource.com/platform/build/+/refs/heads/android16-release/target/product/security"
for f in platform.pk8 platform.x509.pem; do
  [ -s "keys/$f" ] || curl -fsSL "$base/$f?format=TEXT" | base64 -d > "keys/$f"
done
openssl pkcs8 -inform DER -nocrypt -in keys/platform.pk8 -out keys/platform.key.pem
openssl pkcs12 -export -in keys/platform.x509.pem -inkey keys/platform.key.pem \
  -name platform -passout pass:android -out keys/platform.p12
rm -f keys/platform.key.pem
echo "keys/platform.p12 ready"
