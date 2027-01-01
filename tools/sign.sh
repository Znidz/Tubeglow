#!/bin/bash
# sign.sh app.apk: signs it with the key in KS_B64 and KS_PASS, the repository's secrets (the same ones as Living Grid's).
# Without them the app keeps its throwaway key, and is not published: no later version would install over it.
set -e; T=${RUNNER_TEMP:-$(mktemp -d)}; K=$T/release.keystore
if [ -z "$KS_B64" ]; then echo "::warning::No signing key in the repository's secrets: a throwaway one"; exit 0; fi
# either secret may be the value alone or the whole secrets file pasted: the key is the longest line, the password whichever line opens it
printf '%s\n' "$KS_B64" | tr -d ' \t\r"' | awk 'length > length(best) { best = $0 } END { print best }' | base64 -d > "$K" 2>/dev/null || { echo "::error::ANDROID_KEYSTORE_B64 is not the key"; exit 1; }
PASS=""; for c in $(printf '%s\n%s\n' "$KS_PASS" "$KS_B64" | tr -d '\r"' | awk 'NF == 1 && length($1) <= 64 { print $1 }'); do keytool -list -keystore "$K" -storepass "$c" > /dev/null 2>&1 && { PASS=$c; break; }; done
[ -n "$PASS" ] || { echo "::error::The key does not open with ANDROID_KEYSTORE_PASS"; exit 1; }
echo "::add-mask::$PASS"; export PASS; S=$(ls -d "$ANDROID_HOME"/build-tools/*/ | tail -1)apksigner
"$S" sign --ks "$K" --ks-pass env:PASS --key-pass env:PASS "$1"; rm "$K"
"$S" verify --print-certs "$1" | grep -E "DN|SHA-256" | head -2; echo "signed=yes" >> "$GITHUB_OUTPUT"
