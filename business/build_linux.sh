#!/usr/bin/env bash
set -euo pipefail
export PS5_PAYLOAD_SDK=/home/user/Doubao/chats/38461418122489602/ps5-sdk/ps5-payload-sdk
export LLVM_CONFIG=/home/user/Doubao/chats/38461418122489602/toolchain/clang+llvm-18.1.8-x86_64-linux-gnu-ubuntu-18.04/bin/llvm-config
CC="$PS5_PAYLOAD_SDK/bin/prospero-clang"
CXX="$PS5_PAYLOAD_SDK/bin/prospero-clang++"
ROOT="$(pwd)"
OUT="$ROOT/build-ps5"
mkdir -p "$OUT"

ZLIB_SRCS="inflate.c inffast.c inftrees.c adler32.c crc32.c zutil.c uncompr.c"
ZOBJS=()
for s in $ZLIB_SRCS; do
  o="$OUT/${s%.c}.o"
  $CC -c -O2 -I"$ROOT/third_party/zlib" "$ROOT/third_party/zlib/$s" -o "$o"
  ZOBJS+=("$o")
done

OUT_ELF="$OUT/ViceHUD-Native.elf"
$CXX -nostartfiles -std=c++20 -O2 \
  -I"$ROOT/core" -I"$ROOT/third_party/zlib" -I"$ROOT/ps5" \
  "$PS5_PAYLOAD_SDK/target/lib/crt1.o" \
  "$ROOT/core/index.cpp" "$ROOT/core/scheduler.cpp" "$ROOT/ps5/main.cpp" \
  "${ZOBJS[@]}" -o "$OUT_ELF"
ls -la "$OUT_ELF"
md5sum "$OUT_ELF"
