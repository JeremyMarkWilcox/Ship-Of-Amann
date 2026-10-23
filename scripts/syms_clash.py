#!/usr/bin/env python3
# Stop the build when two of our objects disagree on where one symbol lives.
# Each object's address list (build/src/<n>.syms.ld, from scripts/objsyms.py) gives every outside
# symbol it uses the address the ROM's own instructions use. If two lists give one name two
# addresses, at least one source file calls or uses the WRONG thing; its functions can still say
# MATCH (fcmp can't check calls to names that aren't in the symbol file), but the link then sends
# other files' calls to the wrong place. First seen when ContPakSliders called
# Utilities::SetWidgetBounds where the ROM calls the global SetWidgetBounds.
# Usage: syms_clash.py <list.ld> ...      exit 1 and a report if any name has two addresses
import re, sys

seen = {}   # name -> {address: [lists]}
for path in sys.argv[1:]:
    for line in open(path, encoding='utf-8'):
        m = re.match(r'(\S+) = 0x([0-9A-Fa-f]{8});', line)
        if m:
            seen.setdefault(m.group(1), {}).setdefault(int(m.group(2), 16), []).append(path)
bad = {n: a for n, a in seen.items() if len(a) > 1}
for n, addrs in sorted(bad.items()):
    where = '; '.join(f'0x{a:08X} in {", ".join(p.split("/")[-1].replace(".syms.ld", "") for p in ps)}'
                      for a, ps in sorted(addrs.items()))
    print(f'SYMBOL CLASH: {n}: {where}')
if bad:
    print(f'syms_clash: {len(bad)} symbol(s) with two addresses: a source file uses the wrong function or '
          'variable (check the call against the ROM at those addresses)')
    sys.exit(1)
