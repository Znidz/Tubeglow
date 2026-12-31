#!/bin/bash
# Writes public/tubeglow-source.tar.gz: everything that public/engine.js is built from, for the site's visitors (LGPL 2.1).
# Needs the submodules at their clean, pinned state.
set -euo pipefail
cd "$(dirname "$0")/.."; T=$(mktemp -d); D=$T/tubeglow-source; mkdir -p $D/third_party/projectm $D/core/src/main/cpp $D/tools
P=${PROJECTM:-third_party/projectm}
git -C "$P" archive HEAD | tar -x -C $D/third_party/projectm
git -C "$P/vendor/projectm-eval" archive --prefix=vendor/projectm-eval/ HEAD | tar -x -C $D/third_party/projectm
cp -r tools/projectm-patches $D/tools/; cp core/src/main/cpp/screen_effects.* $D/core/src/main/cpp/
rm -rf $D/third_party/projectm/{docs,background.png}  # pictures and manual pages, 38 MB, not used by the build
mkdir $D/web; cp -r web/{build.sh,make-source.sh,web.cpp,engine,shim,wrangler.jsonc} $D/web/; mkdir $D/web/public; cp web/public/{index.html,visuals.json,_headers,icon.png,share.jpg} $D/web/public/
cp LICENSE docs/THIRD_PARTY.md README.md $D/
tar --sort=name --owner=0 --group=0 --mtime=2026-12-31 -czf web/public/tubeglow-source.tar.gz -C $T tubeglow-source; rm -rf "$T"
