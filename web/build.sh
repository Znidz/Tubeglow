#!/bin/bash
# Builds web/engine.js, Tubeglow's engine for browsers. Needs Emscripten (tried with 3.1.6), CMake and Ninja, and the
# submodules (git submodule update --init --recursive). Then serve the web folder: index.html, engine.js, visuals.json.
set -euo pipefail
cd "$(dirname "$0")"; ROOT=..; B=build; rm -rf $B/src; mkdir -p $B
cp -r $ROOT/third_party/projectm $B/src; rm -f $B/src/.git
for p in $ROOT/tools/projectm-patches/*.patch; do (cd $B/src && GIT_CEILING_DIRECTORIES="$PWD/.." git apply "../../$p"); done
sed -i '/"SHELL:-s USE_SDL=2"/d' $B/src/CMakeLists.txt  # SDL is not used
emcmake cmake -S $B/src -B $B/lib -G Ninja -DCMAKE_BUILD_TYPE=Release -DENABLE_PLAYLIST=OFF -DENABLE_SYSTEM_PROJECTM_EVAL=OFF \
  -DENABLE_SYSTEM_GLM=OFF -DBUILD_TESTING=OFF -DCMAKE_INSTALL_PREFIX="$PWD/$B/inst"
ninja -C $B/lib install
A=$ROOT/core/src/main/cpp
em++ -std=c++17 -O3 -fexceptions -s DISABLE_EXCEPTION_CATCHING=0 -Ishim -I$A -I$B/inst/include web.cpp $A/screen_effects.cpp \
  $B/lib/src/libprojectM/libprojectM-4.a $B/lib/vendor/projectm-eval/projectm-eval/libprojectM_eval.a $B/lib/vendor/glad/libglad.a \
  -s MIN_WEBGL_VERSION=2 -s MAX_WEBGL_VERSION=2 -s ALLOW_MEMORY_GROWTH=1 -s MODULARIZE=1 -s EXPORT_NAME=TubeglowEngine -s SINGLE_FILE=1 \
  -s ENVIRONMENT=web -s EXPORTED_FUNCTIONS=_malloc,_free -s EXPORTED_RUNTIME_METHODS=cwrap,ccall -s TOTAL_STACK=1048576 -o engine.js
