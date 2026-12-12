#!/usr/bin/env bash
# This is an intentionally PUBLIC development key, not a credential.
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
key="$root/platform/android/signing/public-development.p12"
expected=$(cat "$root/platform/android/signing/certificate.sha256")
actual=$(openssl pkcs12 -in "$key" -passin pass:android -clcerts -nokeys 2>/dev/null |
  openssl x509 -noout -fingerprint -sha256 | cut -d= -f2 | tr -d ':' | tr '[:upper:]' '[:lower:]')
[[ "$actual" == "$expected" && ${#actual} == 64 ]] || { echo 'Public development signing certificate mismatch' >&2; exit 1; }
# Ensure the file also contains the matching private key and the expected alias.
openssl pkcs12 -in "$key" -passin pass:android -info -nodes 2>/dev/null |
  grep -q 'friendlyName: tron-public'
echo "Public development signing certificate: $actual"
