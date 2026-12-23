import os
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LLVM_BIN = Path(os.environ.get("LLVM_MINGW_BIN", r"E:\PS5\Toolchain\llvm-mingw-20261215-ucrt-x86_64\bin"))
CC = str(LLVM_BIN / "clang.exe")
LD = str(LLVM_BIN / "ld.lld.exe")
OC = str(LLVM_BIN / "llvm-objcopy.exe")

out_dir = ROOT / "build-ps5"
out_dir.mkdir(parents=True, exist_ok=True)
obj = out_dir / "card_stub.o"
elf = out_dir / "card_stub.elf"
binf = out_dir / "card_stub.bin"
hdr = ROOT / "ps5/card_stub_bin.h"

subprocess.check_call([
    CC, "-target", "x86_64-unknown-none-elf", "-Oz",
    "-fno-pic", "-fno-pie", "-fno-stack-protector", "-mno-red-zone", "-ffreestanding",
    "-fno-asynchronous-unwind-tables", "-fmerge-all-constants",
    "-I", str(ROOT / "ps5"),
    "-c", str(ROOT / "ps5/card_stub.c"), "-o", str(obj)
])
subprocess.check_call([LD, "-T", str(ROOT / "ps5/card_stub.ld"), str(obj), "-o", str(elf)])
subprocess.check_call([OC, "-O", "binary", str(elf), str(binf)])

data = binf.read_bytes()
# CAVE_B04 is 4,832 bytes (0x12e0); CardState lives in RW BSS (0x0e4dc000) so 100% is code.
assert len(data) <= 4832, f"card_stub.bin too big for CAVE_B04: {len(data)} > 4832"

lines = [
    "// Auto-generated from ps5/card_stub.c — Generic GFx Microkernel",
    "#pragma once",
    "#include <cstddef>",
    "#include <cstdint>",
    '#include "gfx_protocol.h"',
    "constexpr uint64_t kCardCaveAddr   = VH_CAVE_B04_ADDR;",
    "constexpr uint64_t kCardMboxAddr   = VH_MBOX_ADDR;",
    "constexpr uint64_t kCardStateAddr  = VH_STATE_ADDR;",
    f"constexpr uint8_t kCardStubBytes[{len(data)}] = {{",
]
for i in range(0, len(data), 16):
    chunk = ", ".join(f"0x{b:02x}" for b in data[i:i+16])
    lines.append(f"    {chunk},")
lines.append("};")
hdr.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(f"Generated {hdr} ({len(data)} / 4832 bytes, {4832 - len(data)} bytes free!)")
