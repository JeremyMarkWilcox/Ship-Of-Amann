# The builder's half of scripts/rename_func.py: put renamed functions into symbol_addrs.rev1.txt.
# Run in WSL after a build_rom.sh of a checkout that has the renames (its build/rom.elf knows every
# function's real Rev 1 address):
#   python3 scripts/apply_renames.py $WORK/rebuild/build/rom.elf symbol_addrs.rev1.txt \
#       build/renames_pending.txt      (what scripts/rename_func.py wrote)
# For each "OLD NEW who" line in pending.txt: find NEW in the ELF (as NEW, NEW__F..., or NEW__<n>Class for a
# member), take its address, and write "NEW = 0x...; // type:func rom:0x..." into the symbol file. A line that
# already names that address is renamed in place; otherwise the line is added under "renamed functions".
# Done lines move to renames/done.txt; lines whose NEW isn't in the ELF yet stay in pending.txt.
import os, re, subprocess, sys

elf, symfile, pending = sys.argv[1:4]
ROMVRAM = 0x80000400 - 0x1000

def gcc2_name(mangled):
    # same as fcmp.py: GetHRes__8Graphics -> Graphics::GetHRes, foo__Fi -> foo
    m = re.match(r'__ns_([A-Za-z0-9]+)_(\w+?)__F', mangled)
    if m: return m.group(1) + '::' + m.group(2)
    m = re.match(r'(\w+?)__(\d+)([A-Za-z_]\w*)', mangled)
    if m and len(m.group(3)) >= int(m.group(2)):
        cls = m.group(3)[:int(m.group(2))]; fn = m.group(1)
        return cls + '::' + (('~' + cls) if fn == '_' else fn)
    m = re.match(r'(\w+?)__F', mangled)
    if m: return m.group(1)
    return mangled

addrs = {}   # symbol-file style name -> set of addresses
for l in subprocess.run(['mips-linux-gnu-nm', elf], capture_output=True, text=True).stdout.splitlines():
    p = l.split()
    if len(p) == 3 and p[1] in 'TtA':   # A = exact address objsyms.py read from the ROM's calls
        addrs.setdefault(gcc2_name(p[2]), set()).add(int(p[0], 16))

lines = open(symfile, encoding='utf-8').read().rstrip('\n').split('\n')
SYM = re.compile(r'\s*([^\s=/]+)\s*=\s*0x([0-9A-Fa-f]{8})\s*;')
by_addr = {}
by_name = {}
for i, l in enumerate(lines):
    m = SYM.match(l)
    if m:
        by_addr.setdefault(int(m.group(2), 16), i)
        by_name.setdefault(m.group(1), int(m.group(2), 16))

def note(s):
    # splat reads 'word:' inside a comment as a setting, so a note must not contain ':'
    return s.replace('::', '.').replace(':', '.')

def entry(name, a):
    extra = f' filename:{name.replace("::", "__").replace("~", "Dtor_")}' if '::' in name else ''
    return f'{name} = 0x{a:08x}; //{extra} type:func rom:0x{a - ROMVRAM:x}'

keep, done, added = [], [], []
added_at = {}   # address -> index in added
plines = [l for l in open(pending, encoding='utf-8').read().splitlines() if l.strip()]
for n, l in enumerate(plines):
    old, new, who = (l.split() + ['?'])[:3]
    if any(p.split()[0] == new for p in plines[n + 1:]):   # renamed again later (A -> B, then B -> C)
        print(f'{new}: renamed again later in pending; skipped'); done.append(l); continue
    hits = sorted(a for n, s in addrs.items() if n == new or n.endswith('::' + new) for a in s)
    if len(hits) != 1:
        print(f'{new}: {len(hits)} addresses in the ELF ({[hex(a) for a in hits]}); left in pending'); keep.append(l); continue
    a = hits[0]
    name = next(n for n, s in addrs.items() if a in s and (n == new or n.endswith('::' + new)))
    if name in by_name and by_name[name] != a:
        print(f'{name}: already in the symbol file at {by_name[name]:#x}, not {a:#x}; left in pending'); keep.append(l); continue
    if a in by_addr:
        i = by_addr[a]
        print(f'{name} = {a:#x}: renamed in place (was: {lines[i].split("=")[0].strip()})')
        lines[i] = entry(name, a) + f' (was {note(old)}, {note(who)})'
    elif a in added_at:   # the same address queued twice in this run: update the line added before
        added[added_at[a]] = entry(name, a) + f' (was {note(old)}, {note(who)})'
        print(f'{name} = {a:#x}: added line updated')
    else:
        added_at[a] = len(added)
        added.append(entry(name, a) + f' (was {note(old)}, {note(who)})')
        print(f'{name} = {a:#x}: added')
    by_name[name] = a
    done.append(l)
if added:
    head = '// renamed functions (scripts/apply_renames.py)'
    if head not in lines:
        lines += ['', head]
    lines += sorted(added, key=lambda s: int(SYM.match(s).group(2), 16))
open(symfile, 'w', encoding='utf-8', newline='\n').write('\n'.join(lines) + '\n')
open(pending, 'w', encoding='utf-8').write(''.join(k + '\n' for k in keep))
with open(os.path.join(os.path.dirname(pending), 'done.txt'), 'a', encoding='utf-8') as f:
    f.write(''.join(d + '\n' for d in done))
print(f'{len(done)} done, {len(keep)} left in pending')
