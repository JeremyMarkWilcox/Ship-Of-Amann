# Make the symbol file that splat uses for building, from the readable symbol_addrs.rev1.txt.
#   - C++ names like "SaveParty::Init" can't be assembler labels, so "::" becomes "__"
#     and "~" becomes "Dtor_" (other unusual characters become "_").
#   - Functions that are already written in src/ get their real compiler (GCC 2.x mangled)
#     name from scripts/decompiled_names.txt, so our objects and splat's asm link together.
# Usage: python3 make_splat_syms.py symbol_addrs.rev1.txt decompiled_names.txt out.txt
import re, sys

src, names_file, out = sys.argv[1:4]
mangled = {}                     # readable name -> mangled name
try:
    for l in open(names_file, encoding='utf-8'):
        l = l.split('#')[0].strip()
        if l:
            readable, m = l.split()
            mangled[readable] = m
except FileNotFoundError:
    pass

used = set(); lines = []
for l in open(src, encoding='utf-8'):
    m = re.match(r'(\s*)([^\s=/]+)(\s*=\s*0x[0-9A-Fa-f]+\s*;.*)', l.rstrip('\n'))
    if not m:
        lines.append(l.rstrip('\n')); continue
    ind, name, rest = m.groups()
    if name in mangled:
        new = mangled[name]
    else:
        new = re.sub(r'[^A-Za-z0-9_.$]', '_', name.replace('::', '__').replace('~', 'Dtor_'))
    base, k = new, 2
    while new in used:
        new = f'{base}_{k}'; k += 1
    used.add(new)
    lines.append(ind + new + rest)
open(out, 'w', encoding='utf-8', newline='\n').write('\n'.join(lines) + '\n')
print(f'{out}: {len(used)} symbols, {sum(1 for n in mangled)} with compiler names')
