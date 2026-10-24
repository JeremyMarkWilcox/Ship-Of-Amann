#!/usr/bin/env python3
"""List the game's data-block globals that have non-zero bytes in the ROM but no start-up fill (A4 M5).
A3 D4's generator (gen_data_table.py) fills only globals marked "TODO(A3)"; a definition written without the marker
(the A2 T6 globals/ files) stays zero on PC. This finds them from the symbol file and the ROM. Each line: file,
line, name, N64 address, bytes up to the next known symbol, how many of those are non-zero. A global defined with
a value in the source is listed too (check the value matches); one defined without a value needs the TODO(A3)
marker, then run gen_data_table.py. Bytes past the global's own size belong to its neighbours.
Run from the repo root: python3 tools/port/find_unfilled_globals.py   (needs baserom.us.z64)
"""
import re, os, glob, struct, bisect
REPO='.'
DATA_START, DATA_END, DATA_ROM = 0x800CCEB0, 0x800E6660, 0xCDAB0
ROM=open('baserom.us.z64','rb').read()
SYMS={}
for line in open('docs/reference/symbol_addrs.rev1.txt',encoding='utf-8',errors='replace'):
    m=re.match(r'\s*([\w:~]+)\s*=\s*0x([0-9A-Fa-f]+);',line)
    if m: SYMS.setdefault(m.group(1), int(m.group(2),16))
addrs=sorted(set(SYMS.values()))
filled=set()
for f in glob.glob('include/port/data/*.inc'):
    filled |= set(re.findall(r'\b([A-Za-z_]\w*)\b', open(f).read()))
# top-level definitions: "type name[...]... ;" or "= ..." at column 0, not extern, not functions
defs={}
for f in glob.glob('src/**/*.cpp', recursive=True):
    for ln,line in enumerate(open(f,encoding='utf-8',errors='replace')):
        if not line or line[0] in ' \t#/{}' or line.startswith('extern') or '(' in line.split('=')[0]: continue
        m=re.match(r'(?:static\s+)?(?:const\s+)?[\w:<>\*\s]+?[\s\*]([A-Za-z_]\w*)\s*(\[[^\]]*\])*\s*(=|;)',line)
        if m: defs.setdefault(m.group(1),(f,ln+1))
out=[]
for name,(f,ln) in defs.items():
    a=SYMS.get(name)
    if a is None or not (DATA_START<=a<DATA_END): continue
    if name in filled: continue
    i=bisect.bisect_right(addrs,a); nxt=addrs[i] if i<len(addrs) else DATA_END
    nxt=min(nxt,DATA_END, a+0x4000)
    b=ROM[a-DATA_START+DATA_ROM : nxt-DATA_START+DATA_ROM]
    nz=sum(1 for x in b if x)
    if nz: out.append((f,ln,name,hex(a),nxt-a,nz))
for o in sorted(out): print(*o)
print(len(out),'globals with non-zero ROM bytes and no filler')
