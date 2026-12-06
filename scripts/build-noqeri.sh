#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
if [ "$#" -ne 2 ]; then echo "usage: build-noqeri.sh COMPILER OUTPUT" >&2; exit 2; fi
COMPILER=$1
OUT=$2
mkdir -p "$OUT"
"$COMPILER" emit-c "$ROOT/src/abi_entry.noqeri" "$OUT/core.c" -O3
cc -std=c11 -O3 -fPIC -DNOQERI_NO_MAIN -c "$OUT/core.c" -o "$OUT/core.o"
cc -std=c11 -O3 -fPIC -I"$ROOT/include" -c "$ROOT/native/noqeri_abi.c" -o "$OUT/abi.o"
cc -shared "$OUT/core.o" "$OUT/abi.o" -lm -o "$OUT/libnqonl.so"
c++ -std=c++17 -O3 -pthread -DNQONL_ZSTD=1 -DNQONL_NQSV=1 -DNQONL_TOOLS=1 -I"$ROOT/include" "$ROOT/native/cli.cpp" "$ROOT/native/nqsv.cpp" "$ROOT/native/tools.cpp" "$OUT/core.o" "$OUT/abi.o" -lm -lzstd -lsimdjson -lcrypto -o "$OUT/nqonl"
c++ -std=c++17 -O2 -I"$ROOT/include" "$ROOT/tests/native_abi.cpp" "$OUT/core.o" "$OUT/abi.o" -lm -o "$OUT/abi-test"
"$OUT/abi-test"
