#!/usr/bin/env python3
# Parked functions that use constants (.rodata), the second kind of parking (the first is
# INCLUDE_ROM, which only works for functions WITHOUT constants).
# The function's best C++ attempt stays in the file and is compiled, so all of the file's
# constants are emitted in the right order. After assembling, this script puts the ROM's own
# bytes into the object in place of that function's code, and drops the relocations inside it
# (the ROM bytes already hold the final addresses, since the file sits at its ROM address).
# Mark the function with a comment line above it (and NOT MATCHING YET, and a STUCK.md row):
#     // PARKED: <mangled name> 0x<ROM offset> 0x<size in bytes>
# The C++ attempt must compile to the same size as the ROM function; if not, use INCLUDE_ROM
# (no constants) or keep working on it.
# Usage: parked_patch.py <rom.z64> <source.cpp> <object.o>   (edits the object in place)
import re, struct, subprocess, sys

rom_path, src, obj = sys.argv[1:4]
marks = re.findall(r'^\s*//\s*PARKED:\s*(\S+)\s+(0x[0-9A-Fa-f]+)\s+(0x[0-9A-Fa-f]+)',
                   open(src, encoding='utf-8', errors='replace').read(), re.M)
if not marks:
    sys.exit(0)
rom = open(rom_path, 'rb').read()
b = bytearray(open(obj, 'rb').read())
u32 = lambda o: struct.unpack_from('>I', b, o)[0]
u16 = lambda o: struct.unpack_from('>H', b, o)[0]

# ELF32 big-endian section headers
shoff, shentsize, shnum, shstrndx = u32(0x20), u16(0x2E), u16(0x30), u16(0x32)
secs = []
for i in range(shnum):
    h = shoff + i * shentsize
    secs.append(dict(name=u32(h), type=u32(h + 4), off=u32(h + 16), size=u32(h + 20),
                     link=u32(h + 24), info=u32(h + 28), hdr=h))
strtab = secs[shstrndx]['off']
name = lambda s: bytes(b[strtab + s['name']:b.index(0, strtab + s['name'])]).decode()
text_i = next(i for i, s in enumerate(secs) if name(s) == '.text')
text = secs[text_i]

# where each parked function sits in our .text (from the symbol table)
syms = {}
for l in subprocess.run(['mips-linux-gnu-objdump', '-t', obj], capture_output=True, text=True).stdout.splitlines():
    p = l.split()
    if len(p) >= 6 and p[3] == '.text' and p[2] == 'F':
        syms[p[5]] = (int(p[0], 16), int(p[4], 16))

ranges = []
for sym, rom_off, size in marks:
    rom_off, size = int(rom_off, 16), int(size, 16)
    if sym not in syms:
        sys.exit(f'parked_patch: {sym} not found in {obj} (check the mangled name)')
    off, our_size = syms[sym]
    if our_size != size:
        sys.exit(f'parked_patch: {sym}: our C++ is {our_size:#x} bytes, the ROM function {size:#x}. '
                 'Only same-size functions can be parked this way (or use INCLUDE_ROM if it has no constants).')
    b[text['off'] + off:text['off'] + off + size] = rom[rom_off:rom_off + size]
    ranges.append((off, off + size))
    print(f'parked: {sym} = ROM {rom_off:#x}, {size // 4} words (ROM bytes; the C++ attempt only keeps the constants in order)')

# drop the relocations of .text that fall inside a parked function (SHT_REL = 9, 8-byte entries)
for s in secs:
    if s['type'] == 9 and s['info'] == text_i:
        keep = []
        for k in range(s['off'], s['off'] + s['size'], 8):
            r_off = u32(k)
            if not any(a <= r_off < e for a, e in ranges):
                keep.append(bytes(b[k:k + 8]))
        data = b''.join(keep)
        b[s['off']:s['off'] + len(data)] = data
        struct.pack_into('>I', b, s['hdr'] + 20, len(data))   # new sh_size
open(obj, 'wb').write(bytes(b))
