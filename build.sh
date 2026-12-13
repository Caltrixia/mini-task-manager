#!/bin/sh
set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
BUILD_DIR=${BUILD_DIR:-"$SCRIPT_DIR/build"}

"$SCRIPT_DIR/configure.sh"
cmake --build "$BUILD_DIR" --parallel
