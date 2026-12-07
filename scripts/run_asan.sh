#!/bin/sh

set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT_DIR=$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)

cmake -S "$ROOT_DIR" -B "$ROOT_DIR/build-asan" \
    -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer -g"
cmake --build "$ROOT_DIR/build-asan"
"$ROOT_DIR/tests/run_tests.sh"
