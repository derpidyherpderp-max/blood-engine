#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CXX="${CXX:-clang++}"
AR="${AR:-ar}"

OBJ_PATH="$SCRIPT_DIR/linux_backend.o"
LIB_PATH="$SCRIPT_DIR/liblinux_backend.a"

"$CXX" -std=c++17 -Wall -Wextra -Werror -pedantic -O2 -fPIC -I"$SCRIPT_DIR" -c "$SCRIPT_DIR/linux_backend.cpp" -o "$OBJ_PATH"
rm -f "$LIB_PATH"
"$AR" rcs "$LIB_PATH" "$OBJ_PATH"
echo "Built $LIB_PATH"

VENDOR_LIB_DIR="$SCRIPT_DIR/../packages/editor/vendor/lib"
mkdir -p "$VENDOR_LIB_DIR"
cp "$LIB_PATH" "$VENDOR_LIB_DIR/liblinux_backend.a"
echo "Copied $VENDOR_LIB_DIR/liblinux_backend.a"
