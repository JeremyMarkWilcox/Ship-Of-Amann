#!/usr/bin/env python3
# Makes src/port/flag_names.inc (the named event flags, for the F2 panel and scripts; stage T6) from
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
