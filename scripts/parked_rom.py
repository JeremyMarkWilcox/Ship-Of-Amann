#!/usr/bin/env python3
# Parked functions: write the ROM's own bytes of every INCLUDE_ROM(...) function in a source file as
# an assembler file, so a finished file can keep 1-2 stuck functions while the rest is our C++.
#   INCLUDE_ROM("<mangled name>", 0x<ROM offset>, 0x<size in bytes>)   (include/include_rom.h)
# Output: <outdir>/<mangled name>.s with the function's words as .word lines. It is made at build time
# from the user's ROM in the build's own tree (never in git). The function sits at its original address
# in the identical ROM, so its absolute jal/lui addresses stay right.
# usage: parked_rom.py <rom.z64> <source.cpp> <outdir>
import os, re, sys

rom_path, src, outdir = sys.argv[1:4]
text = open(src, encoding="utf-8", errors="replace").read()
uses = re.findall(r'^\s*INCLUDE_ROM\(\s*"([^"]+)"\s*,\s*(0x[0-9A-Fa-f]+)\s*,\s*(0x[0-9A-Fa-f]+)\s*\)', text, re.M)
if uses:
    rom = open(rom_path, "rb").read()
    os.makedirs(outdir, exist_ok=True)
for sym, start, size in uses:
    start, size = int(start, 16), int(size, 16)
    assert size % 4 == 0 and size > 0, f"{sym}: size must be a positive multiple of 4"
    words = [int.from_bytes(rom[start + k:start + k + 4], "big") for k in range(0, size, 4)]
    lines = ["\t.section .text", "\t.align 2", f"\t.globl {sym}", f"\t.type {sym}, @function", f"{sym}:"]
    lines += [f"\t.word 0x{w:08X}" for w in words]
    lines += [f"\t.size {sym}, . - {sym}", ""]
    open(os.path.join(outdir, sym + ".s"), "w").write("\n".join(lines))
    print(f"parked: {sym} = ROM 0x{start:X}, {size // 4} words (built from the ROM, not C++)")
