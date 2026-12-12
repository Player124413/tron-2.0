#!/usr/bin/env bash
# Set up a persistent key from CI secrets; never print key contents or passwords.
set -euo pipefail
: "${GITHUB_ENV:?}" "${RUNNER_TEMP:?}"
vars=(ANDROID_SIGNING_KEYSTORE_BASE64 ANDROID_SIGNING_STORE_PASSWORD ANDROID_SIGNING_KEY_ALIAS ANDROID_SIGNING_KEY_PASSWORD)
count=0
for name in "${vars[@]}"; do [[ -n ${!name:-} ]] && ((count+=1)); done
if [[ $count == 0 ]]; then
  if [[ ${REQUIRE_STABLE_SIGNING:-false} == true ]]; then
    echo '::error::A persistent Android signing key is required for releases.' >&2
    exit 1
  fi
  echo '::warning::No persistent signing key: this CI APK uses an ephemeral debug certificate and may not update an existing installation.'
  echo 'TRON_CI_SIGNING_KIND=ephemeral' >> "$GITHUB_ENV"
  exit 0
fi
if [[ $count != ${#vars[@]} ]]; then
  echo '::error::Android signing configuration is incomplete. Configure all four signing secrets.' >&2
  exit 1
fi
umask 077
keyfile="$RUNNER_TEMP/tron-android-signing.keystore"
if ! printf '%s' "$ANDROID_SIGNING_KEYSTORE_BASE64" | base64 --decode > "$keyfile" || [[ ! -s "$keyfile" ]]; then
  rm -f "$keyfile"
  echo '::error::Android signing keystore is not valid base64.' >&2
  exit 1
fi
# Environment-file values must stay on a single line.
for name in ANDROID_SIGNING_STORE_PASSWORD ANDROID_SIGNING_KEY_ALIAS ANDROID_SIGNING_KEY_PASSWORD; do
  if [[ ${!name} == *$'\n'* || ${!name} == *$'\r'* ]]; then
    rm -f "$keyfile"; echo '::error::Signing values must not contain newlines.' >&2; exit 1
  fi
done
{
  printf 'TRON_ANDROID_KEYSTORE=%s\n' "$keyfile"
  printf 'TRON_ANDROID_KEYSTORE_PASSWORD=%s\n' "$ANDROID_SIGNING_STORE_PASSWORD"
  printf 'TRON_ANDROID_KEY_ALIAS=%s\n' "$ANDROID_SIGNING_KEY_ALIAS"
  printf 'TRON_ANDROID_KEY_PASSWORD=%s\n' "$ANDROID_SIGNING_KEY_PASSWORD"
  echo 'TRON_CI_SIGNING_KIND=persistent'
} >> "$GITHUB_ENV"
