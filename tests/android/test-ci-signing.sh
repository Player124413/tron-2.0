#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export RUNNER_TEMP="$tmp" GITHUB_ENV="$tmp/env"
unset ANDROID_SIGNING_KEYSTORE_BASE64 ANDROID_SIGNING_STORE_PASSWORD ANDROID_SIGNING_KEY_ALIAS ANDROID_SIGNING_KEY_PASSWORD
"$root/platform/android/scripts/prepare-ci-signing.sh" >/dev/null
grep -Fx 'TRON_CI_SIGNING_KIND=ephemeral' "$GITHUB_ENV" >/dev/null
if REQUIRE_STABLE_SIGNING=true "$root/platform/android/scripts/prepare-ci-signing.sh" >/dev/null 2>&1; then echo 'missing signing key accepted for release' >&2; exit 1; fi
export ANDROID_SIGNING_KEYSTORE_BASE64=invalid
if "$root/platform/android/scripts/prepare-ci-signing.sh" >/dev/null 2>&1; then echo 'partial signing accepted' >&2; exit 1; fi
export ANDROID_SIGNING_KEYSTORE_BASE64=dGVzdA== ANDROID_SIGNING_STORE_PASSWORD=pass ANDROID_SIGNING_KEY_ALIAS=alias ANDROID_SIGNING_KEY_PASSWORD=pass
: > "$GITHUB_ENV"
"$root/platform/android/scripts/prepare-ci-signing.sh"
grep -Fx 'TRON_CI_SIGNING_KIND=persistent' "$GITHUB_ENV" >/dev/null
[ "$(cat "$RUNNER_TEMP/tron-android-signing.keystore")" = test ]
[ "$(stat -c '%a' "$RUNNER_TEMP/tron-android-signing.keystore")" = 600 ]
export ANDROID_SIGNING_KEYSTORE_BASE64='!invalid'
if "$root/platform/android/scripts/prepare-ci-signing.sh" >/dev/null 2>&1; then echo 'invalid base64 accepted' >&2; exit 1; fi
[ ! -e "$RUNNER_TEMP/tron-android-signing.keystore" ]
echo 'CI signing setup: OK'
