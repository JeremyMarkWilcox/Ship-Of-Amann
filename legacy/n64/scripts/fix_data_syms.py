# Correct data symbol addresses in a symbol file with the exact addresses our compiled
# objects found in the ROM (scripts/objsyms.py output). Only non-function symbols are changed;
# their rom: attribute is recomputed (or dropped if outside the code segment).
# splat must use the same addresses as our objects, or its asm "sym + offset" references
# shift when our address lists are linked.
# Usage: python3 fix_data_syms.py symbol_file syms1.ld [syms2.ld ...]   (edits symbol_file)
import re, sys

path, lists = sys.argv[1], sys.argv[2:]
found = {}
for p in lists:
    for l in open(p, encoding='utf-8'):
        m = re.match(r'(\S+) = 0x([0-9A-Fa-f]{8});', l)
        if m: found[m.group(1)] = int(m.group(2), 16)
lines = open(path, encoding='utf-8').read().split('\n'); n = 0
for i, l in enumerate(lines):
    m = re.match(r'(\s*)([^\s=/]+)(\s*=\s*)0x([0-9A-Fa-f]{8})(\s*;)(.*)', l)
    if not m or m.group(2) not in found or 'type:func' in l: continue
    new = found[m.group(2)]
    if new == int(m.group(4), 16): continue
    rest = m.group(6)
    if 0x80000400 <= new < 0x800E6620:
        rom = new - 0x80000400 + 0x1000
        rest = re.sub(r'rom:0x[0-9A-Fa-f]+', f'rom:0x{rom:x}', rest) if 'rom:' in rest else rest
    else:
        rest = re.sub(r'\s*rom:0x[0-9A-Fa-f]+', '', rest)
    lines[i] = f'{m.group(1)}{m.group(2)}{m.group(3)}0x{new:08x}{m.group(5)}{rest}'
    n += 1
# a moved symbol may land on the address of a placeholder data symbol (e.g. double_array_1);
# splat rejects two names at one address, so the other one (not ours) is commented out
ours = {a: name for name, a in found.items()}; c = 0
for i, l in enumerate(lines):
    m = re.match(r'(\s*)([^\s=/]+)\s*=\s*0x([0-9A-Fa-f]{8})\s*;', l)
    if not m or 'type:func' in l: continue
    a = int(m.group(3), 16)
    if a in ours and ours[a] != m.group(2):
        lines[i] = f'// CLASH with {ours[a]} (fix_data_syms.py): {l.strip()}'; c += 1
open(path, 'w', encoding='utf-8', newline='\n').write('\n'.join(lines))
print(f'fix_data_syms: {n} data symbol(s) moved to their Rev 1 address, {c} clashing one(s) commented out')
