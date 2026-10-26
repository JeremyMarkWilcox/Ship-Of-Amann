#!/usr/bin/env python3
# Makes src/port/flag_names.inc (the named event flags; stage T6) and src/port/entity_names.inc (stage T7) from
# include/game/Flagindecies.h. Run from the repo root: python3 tools/port/flag_names.py
import re
names = []
for line in open('include/game/Flagindecies.h', encoding='utf-8'):
    m = re.match(r'#define FLAG_(\w+)\s+(\d+)', line)
    if m and m.group(1) not in ('Total', 'CountB', 'BitCount', 'False', 'True', '2'):
        names.append((int(m.group(2)), m.group(1)))
names.sort()
seen, out = set(), []
for n, name in names:
    if n not in seen:
        seen.add(n)
        out.append((n, name))
with open('src/port/flag_names.inc', 'w', newline='\n') as f:
    f.write("// PORT: the named event flags (include/game/Flagindecies.h), for the F2 panel and scripts (stage T6).\n"
            "// Made by tools/port/flag_names.py from that header; make it again when the header changes.\n")
    for n, name in out:
        f.write('    { %d, "%s" },\n' % (n, name))
print(len(out), 'flags')

# The entities, the same way (src/port/entity_names.inc): the EntInd enum of include/gameclasses/itemIDList.h.
lines = open('include/gameclasses/itemIDList.h', encoding='utf-8').read().split('\n')
start = next(i for i, l in enumerate(lines) if l.startswith('enum EntInd'))
ents = []
for l in lines[start + 1:]:
    if l.startswith('}'):
        break
    m = re.match(r'\s*EntInd_(\w+)\s*,?', l)
    if m:
        ents.append(m.group(1))
with open('src/port/entity_names.inc', 'w', newline='\n') as f:
    f.write("// PORT: the entities by name (include/gameclasses/itemIDList.h, enum EntInd), for the encounter tool and scripts\n"
            "// (stage T7). Made by tools/port/flag_names.py from that header; make it again when the header changes.\n")
    for n in ents:
        f.write('    { "%s", EntInd_%s },\n' % (n, n))
print(len(ents), 'entities')
