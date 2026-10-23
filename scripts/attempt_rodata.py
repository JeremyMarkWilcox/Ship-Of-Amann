#!/usr/bin/env python3
# Third way of parking (include/include_rom.h, PARKED_ATTEMPT): for a function that uses
# constants AND whose best C++ attempt is not the ROM's size. Its code comes from the ROM
# (INCLUDE_ROM), and the attempt is compiled under another name into section .text.attempt,
# which the link drops, so the file's constants still come out in the right order.
# Words of our .rodata that point INTO the dropped attempt (switch jump tables) would make the
# link fail ("defined in discarded section"). This script writes the ROM's own word into each of
# them (the ROM's table points at the ROM's code, which INCLUDE_ROM puts at the same place)
# and drops those relocations.
# Usage: attempt_rodata.py <rom.z64> <object.o> <ROM offset of the object's .rodata>  (edits it)
import struct, sys

rom_path, obj, ro_rom = sys.argv[1], sys.argv[2], int(sys.argv[3], 16)
rom = open(rom_path, 'rb').read()
b = bytearray(open(obj, 'rb').read())
u32 = lambda o: struct.unpack_from('>I', b, o)[0]
u16 = lambda o: struct.unpack_from('>H', b, o)[0]
shoff, shentsize, shnum, shstrndx = u32(0x20), u16(0x2E), u16(0x30), u16(0x32)
secs = []
for i in range(shnum):
    h = shoff + i * shentsize
    secs.append(dict(name=u32(h), type=u32(h + 4), off=u32(h + 16), size=u32(h + 20),
                     link=u32(h + 24), info=u32(h + 28), entsize=u32(h + 36), hdr=h))
strtab = secs[shstrndx]['off']
name = lambda s: bytes(b[strtab + s['name']:b.index(0, strtab + s['name'])]).decode()
idx = {name(s): i for i, s in enumerate(secs)}
if '.text.attempt' not in idx or '.rodata' not in idx:
    sys.exit(0)
att, rod = idx['.text.attempt'], secs[idx['.rodata']]
fixed = 0
for s in secs:
    if s['type'] != 9 or s['info'] != idx['.rodata']:      # SHT_REL for .rodata
        continue
    symtab = secs[s['link']]
    keep = []
    for k in range(s['off'], s['off'] + s['size'], 8):
        r_off, r_info = u32(k), u32(k + 4)
        sym = symtab['off'] + (r_info >> 8) * 16             # Elf32_Sym is 16 bytes
        if u16(sym + 14) == att:                              # st_shndx: points into the attempt
            b[rod['off'] + r_off:rod['off'] + r_off + 4] = rom[ro_rom + r_off:ro_rom + r_off + 4]
            fixed += 1
        else:
            keep.append(bytes(b[k:k + 8]))
    data = b''.join(keep)
    b[s['off']:s['off'] + len(data)] = data
    struct.pack_into('>I', b, s['hdr'] + 20, len(data))
open(obj, 'wb').write(bytes(b))
if fixed:
    print(f'attempt_rodata: {fixed} .rodata word(s) that pointed into a parked attempt now hold the ROM value')
