# Where does this object's .rodata (constants: floats, jump tables, strings, and with
# -fno-weak also vtables) sit in the ROM?
# Read from the ROM's own instructions: for each lui+lo pair that points into our .rodata,
# ROM address - our offset = the start of our .rodata. Prints "<rom offset hex> <size hex>",
# or nothing if the object has no .rodata.
# A pair can point at the section itself (".rodata" + offset) or at a symbol defined in it
# (a vtable "_vt$Name" + offset); the symbol's own offset is added in the second case.
# Usage: python3 objrodata.py ROM OBJ ROMSTART(of the object's .text)
import sys, struct, subprocess

rom = open(sys.argv[1], 'rb').read(); objp = sys.argv[2]; st = int(sys.argv[3], 16)
run = lambda *a: subprocess.run(list(a), capture_output=True, text=True).stdout
w = lambda b, o: struct.unpack('>I', b[o:o + 4])[0]
sx = lambda x: x - 0x10000 if x & 0x8000 else x
size = 0
for l in run('mips-linux-gnu-objdump', '-h', objp).splitlines():
    p = l.split()
    if len(p) > 2 and p[1] == '.rodata': size = int(p[2], 16)
if size == 0:
    sys.exit(0)
# symbols defined in .rodata: name -> offset inside .rodata
in_rodata = {'.rodata': 0}
for l in run('mips-linux-gnu-objdump', '-t', objp).splitlines():
    p = l.split()
    if len(p) >= 5 and '.rodata' in p and all(c in '0123456789abcdef' for c in p[0]):
        name = p[-1]
        if name != '.rodata': in_rodata[name] = int(p[0], 16)
text = subprocess.run(['mips-linux-gnu-objcopy', '-O', 'binary', '-j', '.text', objp, '/dev/stdout'], capture_output=True).stdout
starts = set(); pending = []
for l in run('mips-linux-gnu-objdump', '-r', '-j', '.text', objp).splitlines():
    p = l.split()
    if len(p) < 3 or not all(c in '0123456789abcdef' for c in p[0]) or p[2] not in in_rodata: continue
    k, typ, base = int(p[0], 16), p[1], in_rodata[p[2]]
    if typ == 'R_MIPS_HI16': pending.append(k); continue
    if typ == 'R_MIPS_LO16':
        for h in pending:
            v_rom = (w(rom, st + h) & 0xFFFF) * 0x10000 + sx(w(rom, st + k) & 0xFFFF)
            v_our = (w(text, h) & 0xFFFF) * 0x10000 + sx(w(text, k) & 0xFFFF) + base
            starts.add((v_rom - v_our) & 0xFFFFFFFF)
        pending = []
if not starts:
    # No matched function uses a constant (all users are parked attempts): if the .rodata
    # needs no relocation (plain floats/strings), find its exact bytes in the ROM's code
    # and data, and use it when it appears exactly once.
    relocs = [l for l in run('mips-linux-gnu-objdump', '-r', '-j', '.rodata', objp).splitlines() if 'R_MIPS' in l]
    if not relocs:
        data = subprocess.run(['mips-linux-gnu-objcopy', '-O', 'binary', '-j', '.rodata', objp, '/dev/stdout'],
                              capture_output=True).stdout
        hits = []
        i = rom.find(data)
        while i >= 0 and len(hits) < 2:
            if i % 4 == 0: hits.append(i)
            i = rom.find(data, i + 1)
        if len(hits) == 1:
            print(f'{hits[0]:x} {size:x}')
            sys.exit(0)
if len(starts) != 1:
    sys.exit(f'objrodata: could not place .rodata (candidates: {sorted(hex(s) for s in starts)})')
vram = starts.pop()
print(f'{vram - 0x80000400 + 0x1000:x} {size:x}')
