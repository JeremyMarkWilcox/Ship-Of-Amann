# Keep symbol_addrs.rev1.txt's function names in step with our C++ (builder). Run in WSL after build_rom.sh:
#   python3 scripts/sym_names.py $WORK/rebuild/build symbol_addrs.rev1.txt [--apply] [--add]
# It reads the build's rom.elf and rom.map and looks only at addresses inside our own objects (build/src/*.o):
#   - a line whose name differs from what our C++ calls that function is listed; --apply renames it to the
#     C++ name and keeps "(was <old name>)" in its note, so a search for the old name still finds it
#   - a function of ours with no line at all is listed; --add adds it (with its exact address) at the end
#   - a vtable our objects know (_vt$..) with no "Class::vTable" line is listed; --add adds it with the globals
# Left alone: two C++ names at one address, a name already used on another line, and overloaded names (one
# name at several addresses): a plain name can't say which overload it means, and eg291's call check
# (scripts/fcmp.py) looks calls up by plain name. The symbol file only names things (objects link by
# address), but splat's asm shows these names and fcmp checks calls against them, so run both checks after.
import re, subprocess, sys
bd, symfile = sys.argv[1:3]
ROMVRAM = 0x80000400 - 0x1000

def gcc2_name(mangled):
    # GCC 2.x names -> the symbol file's form (as scripts/fcmp.py, plus constructors)
    m = re.fullmatch(r'_[$.]_(\d+)([A-Za-z_]\w*)', mangled)          # _$_10WidgetMenu: a destructor
    if m and len(m.group(2)) == int(m.group(1)):
        return m.group(2) + '::~' + m.group(2)
    m = re.match(r'__(\d+)([A-Za-z_]\w*)', mangled)                   # __10WidgetMenu: a constructor
    if m and len(m.group(2)) >= int(m.group(1)):
        cls = m.group(2)[:int(m.group(1))]; return cls + '::' + cls
    m = re.match(r'__ns_([A-Za-z0-9]+)_(\w+?)__F', mangled)
    if m: return m.group(1) + '::' + m.group(2)
    m = re.match(r'(\w+?)__(\d+)([A-Za-z_]\w*)', mangled)             # GetHRes__8Graphics
    if m and len(m.group(3)) >= int(m.group(2)):
        cls = m.group(3)[:int(m.group(2))]; fn = m.group(1)
        return cls + '::' + (('~' + cls) if fn == '_' else fn)
    m = re.match(r'(\w+?)__F', mangled)                                # foo__Fi
    if m: return m.group(1)
    return mangled

ranges = []
for m in re.finditer(r'^ \.text\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+build/src/(\S+)\.o', open(f'{bd}/rom.map').read(), re.M):
    a, size = int(m.group(1), 16), int(m.group(2), 16)
    if size: ranges.append((a, a + size, m.group(3)))
def ours(a):
    return next((r[2] for r in ranges if r[0] <= a < r[1]), None)

names = {}   # address -> C++ names there
for l in subprocess.run(['mips-linux-gnu-nm', f'{bd}/rom.elf'], capture_output=True, text=True).stdout.splitlines():
    p = l.split()
    # T/t: defined in our object; A: an exact address objsyms.py gave (only C++ mangled names, not splat's labels)
    if len(p) == 3 and (p[1] in 'Tt' or (p[1] == 'A' and gcc2_name(p[2]) != p[2])) \
            and p[2] not in ('gcc2_compiled.', '__gnu_compiled_cplusplus') and ours(int(p[0], 16)):
        names.setdefault(int(p[0], 16), set()).add(gcc2_name(p[2]))
count = {}   # C++ name -> how many of our functions have it (more than 1 = overloads)
for a in names:
    for x in names[a]: count[x] = count.get(x, 0) + 1

SYM = re.compile(r'\s*([^\s=/]+)\s*=\s*0x([0-9A-Fa-f]{8})\s*;')
FUNC = re.compile(r'\s*([^\s=/]+)\s*=\s*0x([0-9A-Fa-f]{8})\s*;.*type:func')
lines = open(symfile, encoding='utf-8').read().split('\n')
used = {m.group(1) for m in map(SYM.match, lines) if m}
def note(s):   # splat reads 'word:' inside a comment as a setting, so a note must not contain ':'
    return s.replace('::', '.').replace(':', '.')
def filename(nm):
    return f' filename:{nm.replace("::", "__").replace("~", "Dtor_")}' if '::' in nm else ''
def usable(a):
    nm = next(iter(names[a]))
    return len(names[a]) == 1 and nm not in used and count[nm] == 1

differ = renamed = 0
for i, l in enumerate(lines):
    m = FUNC.match(l)
    if not m: continue
    a = int(m.group(2), 16)
    if a in names and m.group(1) not in names[a]:
        differ += 1
        print(f'line {i + 1}: {m.group(1)} = 0x{a:08x}, but {ours(a)}.cpp calls it {" / ".join(sorted(names[a]))}')
        if '--apply' in sys.argv and usable(a):
            new = next(iter(names[a]))
            comment = re.sub(r'\s*filename:\S+', '', l.partition('//')[2])
            lines[i] = f'{new} = 0x{a:08x}; //{filename(new)}{comment.rstrip()} (was {note(m.group(1))})'
            used.add(new); renamed += 1
anyaddr = {int(m.group(2), 16) for m in map(SYM.match, lines) if m}
missing = sorted(a for a in names if a not in anyaddr)
for a in missing:
    print(f'no line: 0x{a:08x} {" / ".join(sorted(names[a]))} ({ours(a)}.cpp)')
added = []
if '--add' in sys.argv:
    for a in missing:
        if usable(a):
            nm = next(iter(names[a])); used.add(nm)
            added.append(f'{nm} = 0x{a:08x}; //{filename(nm)} type:func rom:0x{a - ROMVRAM:x}')
    HEAD = '// functions of our C++ files that the v1.0 file did not name (builder, addresses from rom.elf)'
    while lines and lines[-1] == '': lines.pop()
    if HEAD in lines:   # into the existing section, before the next section (if any) starts
        j = lines.index(HEAD) + 1
        while j < len(lines) and not lines[j].startswith('//') and lines[j] != '': j += 1
        lines[j:j] = added
    else:
        lines += ['', HEAD] + added
    lines.append('')
# vtables (_vt$<n><Class> in rom.elf: our objects' own, or read from the ROM's instructions) get "Class::vTable"
# lines ("_2", "_3" for more copies of one class's vtable: an inline class compiled into several files)
vt = {}
for l in subprocess.run(['mips-linux-gnu-nm', f'{bd}/rom.elf'], capture_output=True, text=True).stdout.splitlines():
    p = l.split()
    m = re.fullmatch(r'_vt\$(\d+)([A-Za-z_]\w*)', p[2]) if len(p) == 3 else None
    if m and len(m.group(2)) == int(m.group(1)): vt.setdefault(m.group(2), set()).add(int(p[0], 16))
byname = {m.group(1): int(m.group(2), 16) for m in map(SYM.match, lines) if m}
anyaddr = set(byname.values())
vmissing = []
for cls in sorted(vt):
    for k, a in enumerate(sorted(vt[cls])):
        nm = f'{cls}::vTable' + (f'_{k + 1}' if k else '')
        if nm in byname and byname[nm] != a:
            print(f'vtable: {nm} = 0x{byname[nm]:08x} in the symbol file, but our objects put it at 0x{a:08x}')
        elif nm not in byname and a not in anyaddr:
            print(f'no line: vtable {nm} 0x{a:08x}'); vmissing.append(f'{nm} = 0x{a:08x}; // rom:0x{a - ROMVRAM:x} (address from our C++ objects, builder)')
if '--add' in sys.argv and vmissing:
    HEAD2 = "// globals our C++ uses that the v1.0 file did not name (builder; address from the ROM's own instructions)"
    if HEAD2 in lines:
        j = lines.index(HEAD2) + 1
        while j < len(lines) and not lines[j].startswith('//') and lines[j] != '': j += 1
        lines[j:j] = vmissing
    else:
        while lines and lines[-1] == '': lines.pop()
        lines += ['', HEAD2] + vmissing + ['']
if '--apply' in sys.argv or '--add' in sys.argv:
    open(symfile, 'w', encoding='utf-8', newline='\n').write('\n'.join(lines))
print(f'{differ} names differ ({renamed} renamed); {len(missing)} functions have no line ({len(added)} added); '
      f'{len(vmissing)} vtables have no line{" (added)" if "--add" in sys.argv and vmissing else ""}')
