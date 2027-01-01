#!/bin/bash
# Run by GitHub on main after every test has passed: publishes the version in app/build.gradle if it is not out yet, with Tubeglow.apk beside it.
set -e; V=$(sed -n 's/^def baseVersionName = "\(.*\)"/\1/p' app/build.gradle); fail() { echo "::error::$1"; exit 1; }
[ -n "$V" ] || fail "no version in app/build.gradle"; [ -s Tubeglow.apk ] || fail "Tubeglow.apk is missing"
if gh release view "v$V" > /dev/null 2>&1; then echo "v$V is out already: nothing to do"; exit 0; fi
[ "$SIGNED" = yes ] || fail "not published: the secrets ANDROID_KEYSTORE_B64 and ANDROID_KEYSTORE_PASS are not set"
grep -qF "New in $V:" docs/release-notes.md || fail "docs/release-notes.md does not say what is new in $V"
gh release create "v$V" Tubeglow.apk --latest --target "$GITHUB_SHA" --title "Tubeglow $V" --notes-file docs/release-notes.md; echo "v$V is out"
