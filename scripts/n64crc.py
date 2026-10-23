#!/usr/bin/env python3
"""n64crc.py <rom.z64> [--fix]

Compute the two checksum words an N64 ROM header carries at 0x10 and 0x14 (the boot code checks them
over the first 1 MiB of the game, ROM 0x1000-0x101000). Without --fix it prints the stored and the
computed values and exits 1 if they differ; with --fix it writes the computed values into the file.
The algorithm depends on the boot code (CIC) the cartridge uses; it is detected from the boot code's
CRC32 (6101, 6102/7101, 6103, 6105, 6106). Aidyn Chronicles uses CIC-6102.

A ROM rebuilt byte for byte already has the right words; a modified ROM needs them recomputed, or a real
console (and some flash carts) will not boot it. Most emulators do not check.
The routine is the header-checksum algorithm documented by chksum64 (Andreas Sterbenz, 1997) and
n64crc.c (Parasyte, 2005), rewritten here in Python.
"""
import struct, sys, zlib

CIC_BY_CRC = {0x6170A4A1: 6101, 0x90BB6CB5: 6102, 0x0B050EE0: 6103, 0x98BC2C86: 6105, 0xACC8580A: 6106}
SEED = {6101: 0x3F, 6102: 0x3F, 6103: 0x78, 6105: 0x91, 6106: 0x85}

def rol(v, n):
    return ((v << n) | (v >> (32 - n))) & 0xFFFFFFFF

def checksum(rom, cic):
    seed = (SEED[cic] * 0x5D588B65 + 1) & 0xFFFFFFFF
    t1 = t2 = t3 = t4 = t5 = t6 = seed
    w = lambda o: struct.unpack('>I', rom[o:o + 4])[0]
    M = 0xFFFFFFFF
    for i in range(0x1000, 0x101000, 4):
        d = w(i)
        if ((t6 + d) & M) < t6:
            t4 = (t4 + 1) & M
        t6 = (t6 + d) & M
        t3 ^= d
        r = rol(d, d & 0x1F)
        t5 = (t5 + r) & M
        if t2 > d:
            t2 ^= r
        else:
            t2 ^= t6 ^ d
        if cic == 6105:
            t1 = (t1 + (w(0x40 + 0x0710 + (i & 0xFF)) ^ d)) & M
        else:
            t1 = (t1 + (t5 ^ d)) & M
    if cic == 6103:
        return ((t6 ^ t4) + t3) & M, ((t5 ^ t2) + t1) & M
    if cic == 6106:
        return ((t6 * t4) + t3) & M, ((t5 * t2) + t1) & M
    return (t6 ^ t4 ^ t3) & M, (t5 ^ t2 ^ t1) & M

def main():
    if len(sys.argv) < 2:
        print(__doc__); sys.exit(2)
    path = sys.argv[1]; fix = '--fix' in sys.argv
    rom = bytearray(open(path, 'rb').read())
    if rom[:4] != b'\x80\x37\x12\x40':
        sys.exit('n64crc: not a big-endian (.z64) ROM')
    if len(rom) < 0x101000:
        sys.exit('n64crc: the ROM is shorter than 1 MiB + header')
    boot_crc = zlib.crc32(rom[0x40:0x1000]) & 0xFFFFFFFF
    cic = CIC_BY_CRC.get(boot_crc)
    if cic is None:
        sys.exit(f'n64crc: unknown boot code (CRC32 {boot_crc:08X}); cannot pick the checksum algorithm')
    stored = struct.unpack('>II', rom[0x10:0x18])
    crc = checksum(rom, cic)
    same = stored == crc
    print(f'CIC-{cic}: header {stored[0]:08X} {stored[1]:08X}, computed {crc[0]:08X} {crc[1]:08X}'
          + (' (ok)' if same else ' (DIFFERENT)'))
    if fix and not same:
        rom[0x10:0x18] = struct.pack('>II', *crc)
        open(path, 'wb').write(rom)
        print(f'written to {path}')
    elif not same:
        sys.exit(1)

main()
