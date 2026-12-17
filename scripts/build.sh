#!/bin/sh
# Build the plugin in standalone mode.
#
# Extra CMake arguments (for example -DRIME_SOURCE_DIR=/path/to/librime) are
# passed through.
set -e

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
BUILD_DIR=${BUILD_DIR:-"$ROOT/build"}

cmake -S "$ROOT" -B "$BUILD_DIR" \
  -DCMAKE_BUILD_TYPE="${CMAKE_BUILD_TYPE:-Release}" "$@"
cmake --build "$BUILD_DIR" -j"$(nproc 2>/dev/null || echo 4)"
