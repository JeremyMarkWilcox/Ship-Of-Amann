# Small fixes to splat's output so the modern GNU tools give the original bytes.
#   - asm: "div rs, rt" / "divu rs, rt" (2 operands) is a GNU as *macro* that adds
#     divide-by-zero checks; the real machine instruction is written "div $zero, rs, rt".
#   - undefined_*_auto*.txt: a symbol named like a linker-script keyword (e.g. VERSION,
#     a libultra name) can't be defined there; such lines are turned into comments
#     (only if no asm file uses the name).
# Usage: python3 fix_splat_asm.py <asm folder> [undefined_syms files...]
import os, re, sys

asm_dir, sym_files = sys.argv[1], sys.argv[2:]
pat = re.compile(r'^(\s+)(div|divu)(\s+)(\$\w+),\s*(\$\w+)\s*$')
changed = 0; all_asm = []
for root, _, files in os.walk(asm_dir):
    for f in files:
        if not f.endswith('.s'):
            continue
        p = os.path.join(root, f)
        text = open(p, encoding='utf-8').read()
        lines = []
        for l in text.split('\n'):
            m = pat.match(l)
            if m:
                l = f'{m.group(1)}{m.group(2)}{m.group(3)}$zero, {m.group(4)}, {m.group(5)}'
                changed += 1
            lines.append(l)
        text = '\n'.join(lines)
        all_asm.append(text)
        open(p, 'w', encoding='utf-8', newline='\n').write(text)
print(f'fix_splat_asm: {changed} div/divu lines fixed')

LD_KEYWORDS = {'VERSION', 'ORIGIN', 'LENGTH', 'ENTRY', 'INPUT', 'OUTPUT', 'SECTIONS', 'MEMORY',
               'PROVIDE', 'ASSERT', 'GROUP', 'FILL', 'ALIGN', 'ABSOLUTE', 'ADDR', 'SIZEOF',
               'DEFINED', 'LOADADDR', 'KEEP', 'SORT', 'NEXT', 'INCLUDE', 'TARGET', 'SEARCH_DIR'}
everything = '\n'.join(all_asm)
for p in sym_files:
    out = []; n = 0
    for l in open(p, encoding='utf-8').read().split('\n'):
        m = re.match(r'\s*(\w+)\s*=', l)
        if m and m.group(1) in LD_KEYWORDS:
            if re.search(r'\b%s\b' % m.group(1), everything):
                sys.exit(f'{m.group(1)} is a linker keyword but used in asm: rename it in the symbol file')
            l = f'/* {l.strip()}  (a linker-script keyword; not used) */'; n += 1
        out.append(l)
    open(p, 'w', encoding='utf-8', newline='\n').write('\n'.join(out))
    if n: print(f'fix_splat_asm: {p}: {n} keyword symbol(s) commented out')
