# Link helper for our compiled objects (milestone B of the build).
# For one compiled object that replaces a piece of splat asm, write linker-script lines:
#   1. "<splat name> = <address>;" for every function the object defines, so the rest of the
#      (asm) game can still call it by the name splat uses.
#   2. "<symbol> = <address>;" for every outside symbol the object uses (functions it calls,
#      globals it reads/writes). The address is read from the ROM's own instructions at the
#      same place (jal target, or lui+lo pair), so it is exact even where symbol_addrs is not.
#   3. the same for outside symbols our .rodata points at (vtable entries), if RODATA_ROM is given.
# Usage: python3 objsyms.py ROM OBJ ROMSTART FUNCS_CSV SPLAT_SYMS [RODATA_ROM] > out.ld
#
# MODDED builds (docs/MODDING.md): --layout <build/layout.txt> --syms <symbol_addrs.rev1.txt>
#   The object's code may differ from the ROM now, so nothing can be read "at the same place".
#   Instead: 1. splat's name for each of our functions becomes an alias of the function's own symbol
#   ("<splat name> = <compiler name>;"), so callers follow it wherever the linker puts it; 2./3. a symbol
#   that any of our objects defines is left to the linker; every other one (libultra functions, the game's
#   globals, vtables) gets the address the identical build read from the ROM for it (the layout's "sym"
#   lines), or, for a reference no file had before, the address the symbol file gives its readable name.
#   A name neither knows stops the build (the list goes to stderr, exit 2).
import sys, struct, subprocess, csv, re

args = sys.argv[1:]
LAYOUT = SYMFILE = None
if '--layout' in args: i = args.index('--layout'); LAYOUT = args[i + 1]; del args[i:i + 2]
if '--syms' in args: i = args.index('--syms'); SYMFILE = args[i + 1]; del args[i:i + 2]
rom = open(args[0], 'rb').read(); objp = args[1]; st = int(args[2], 16)
fl = {int(r['vrom'], 16): int(r['length'], 16) for r in csv.DictReader(open(args[3]))}
splat_by_addr = {}
for l in open(args[4], encoding='utf-8'):
    m = re.match(r'\s*([^\s=/]+)\s*=\s*0x([0-9A-Fa-f]{8})\s*;', l)
    if m: splat_by_addr.setdefault(int(m.group(2), 16), m.group(1))
ROMVRAM = 0x80000400 - 0x1000
run = lambda *a: subprocess.run(list(a), capture_output=True, text=True).stdout
w = lambda b, o: struct.unpack('>I', b[o:o + 4])[0]

# our functions, in order, and where they sit in the ROM (same walk as fcmp.py)
syms = []
for l in run('mips-linux-gnu-objdump', '-t', objp).splitlines():
    p = l.split()
    if len(p) >= 6 and p[2] == 'F' and p[3] == '.text': syms.append((int(p[0], 16), int(p[4], 16), p[5]))
syms.sort()
tsize = int(run('mips-linux-gnu-objdump', '-h', objp).split('.text')[1].split()[0], 16)
syms = [(o, s if s else ((syms[i + 1][0] if i + 1 < len(syms) else tsize) - o), n) for i, (o, s, n) in enumerate(syms)]
text = subprocess.run(['mips-linux-gnu-objcopy', '-O', 'binary', '-j', '.text', objp, '/dev/stdout'], capture_output=True).stdout

def gcc2_name(mangled):
    # GCC 2.x names in the symbol file's form (the same rules as fcmp.py):
    #   GetHRes__8Graphics -> Graphics::GetHRes,  __ns_SaveParty_Init__F.. -> SaveParty::Init,  foo__Fi -> foo,
    #   _$_10WidgetMenu -> WidgetMenu::~WidgetMenu, __builtin_new / __builtin_delete -> new / delete
    if mangled in ('__builtin_new', '__builtin_delete'): return mangled[10:]
    m = re.fullmatch(r'_[$.]_(\d+)([A-Za-z_]\w*)', mangled)
    if m and len(m.group(2)) == int(m.group(1)): return m.group(2) + '::~' + m.group(2)
    m = re.match(r'__ns_([A-Za-z0-9]+)_(\w+?)__F', mangled)
    if m: return m.group(1) + '::' + m.group(2)
    m = re.match(r'(\w+?)__(\d+)([A-Za-z_]\w*)', mangled)
    if m and len(m.group(3)) >= int(m.group(2)):
        cls = m.group(3)[:int(m.group(2))]; fn = m.group(1)
        return cls + '::' + (('~' + cls) if fn == '_' else fn)
    m = re.match(r'(\w+?)__F', mangled)
    if m: return m.group(1)
    return mangled

if LAYOUT:
    # ---- MODDED: resolve by name ----
    funcmap = {}; symlayout = {}
    for l in open(LAYOUT, encoding='utf-8'):
        p = l.split()
        if p and p[0] == 'func': funcmap[p[1]] = int(p[2], 16)
        if p and p[0] == 'sym': symlayout[p[1]] = int(p[2], 16)   # addresses the identical build read from the ROM
    readable = {}
    for l in open(SYMFILE, encoding='utf-8', errors='replace'):
        m = re.match(r'\s*([^\s=/]+)\s*=\s*0x([0-9A-Fa-f]{8})\s*;', l)
        if m: readable.setdefault(m.group(1), int(m.group(2), 16))
    defined_all = set()
    for l in run('mips-linux-gnu-objdump', '-t', objp).splitlines():
        p = l.split()
        if len(p) >= 5 and all(c in '0123456789abcdef' for c in p[0]) and '*UND*' not in l: defined_all.add(p[-1])
    def candidates(sym):
        yield sym
        yield gcc2_name(sym)
        m = re.fullmatch(r'_vt[$.](\d+)(\w+)', sym)                    # _vt$10WidgetMenu -> WidgetMenu::vTable
        if m and len(m.group(2)) == int(m.group(1)): yield m.group(2) + '::vTable'
        m = re.fullmatch(r'_(\d+)([A-Za-z_]\w*?)[$.](\w+)', sym)        # _8Graphics$sWidth -> Graphics::sWidth
        if m and len(m.group(2)) == int(m.group(1)): yield m.group(2) + '::' + m.group(3)
        m = re.fullmatch(r'__(\d+)([A-Za-z_]\w*)', sym)                 # __6Widget... -> Widget::Widget (a constructor)
        if m and len(m.group(2)) >= int(m.group(1)):
            cls = m.group(2)[:int(m.group(1))]; yield cls + '::' + cls
    local_funcs = set()
    for l in run('mips-linux-gnu-objdump', '-t', objp).splitlines():
        p = l.split()
        if len(p) >= 6 and p[1] == 'l' and p[2] == 'F': local_funcs.add(p[5])
    out = {}; unresolved = []
    for off, size, name in syms:                                        # 1. splat's names follow our functions
        v = funcmap.get(name)
        if v is None: continue                                          # a new function: nobody outside calls it
        sp = splat_by_addr.get(v, f'func_{v:08X}')
        if sp == name: continue
        if name in local_funcs: print(f'{sp} = 0x{v:08X};')             # a file-local copy (a compiler-made destructor): the linker
        else: print(f'{sp} = {name};')                                  # can't alias it by name; it keeps its original address
    for sec in ('.text', '.rodata'):                                    # 2.+3. outside symbols
        for l in run('mips-linux-gnu-objdump', '-r', '-j', sec, objp).splitlines():
            p = l.split()
            if len(p) < 3 or not all(c in '0123456789abcdef' for c in p[0]): continue
            sym = p[2].split('+')[0].split('-')[0]
            if sym.startswith('.') or sym in defined_all or sym in funcmap or sym in out or sym in unresolved: continue
            if sym in symlayout: out[sym] = symlayout[sym]; continue   # exact: the ROM's own instructions
            for c in candidates(sym):                                   # a new reference: the symbol file's address
                if c in readable: out[sym] = readable[c]; break
            else:
                unresolved.append(sym)
    for n, v in sorted(out.items(), key=lambda x: x[1]):
        print(f'{n} = 0x{v:08X};')
    if unresolved:
        print(f'objsyms (MODDED): {objp}: {len(unresolved)} name(s) not in {SYMFILE}: ' + ', '.join(sorted(unresolved)), file=sys.stderr)
        sys.exit(2)
    sys.exit(0)

out = {}
o = st; romof = {}
for off, size, name in syms:
    romof[name] = o
    v = o + ROMVRAM
    out.setdefault(splat_by_addr.get(v, f'func_{v:08X}'), v)
    o += fl.get(o, size)
    while o not in fl and w(rom, o) == 0: o += 4
text_rom = st   # our .text offset k sits at ROM st + k (same layout, checked by fcmp/IDENTICAL)

# outside symbols, from relocations
defined = {n for _, _, n in syms}
pending = {}
for l in run('mips-linux-gnu-objdump', '-r', '-j', '.text', objp).splitlines():
    p = l.split()
    if len(p) < 3 or not all(c in '0123456789abcdef' for c in p[0]): continue
    k, typ, sym = int(p[0], 16), p[1], p[2]
    if sym.startswith('.') or sym in defined: continue     # section-relative or our own
    ours, theirs = w(text, k), w(rom, text_rom + k)
    if typ == 'R_MIPS_26':
        addr = ((theirs & 0x3FFFFFF) << 2) | 0x80000000
        add = (ours & 0x3FFFFFF) << 2
        val = addr - add
    elif typ == 'R_MIPS_HI16':
        pending.setdefault(sym, []).append(k); continue
    elif typ == 'R_MIPS_LO16':
        sx = lambda x: x - 0x10000 if x & 0x8000 else x
        his = pending.pop(sym, [])
        if not his: continue
        for h in his:
            v_rom = (w(rom, text_rom + h) & 0xFFFF) * 0x10000 + sx(theirs & 0xFFFF)
            v_our = (w(text, h) & 0xFFFF) * 0x10000 + sx(ours & 0xFFFF)
            val = (v_rom - v_our) & 0xFFFFFFFF
            if sym in out and out[sym] != val: print(f'/* WARNING: {sym} seen as 0x{out[sym]:08X} and 0x{val:08X} */')
            out[sym] = val
        continue
    else:
        continue
    if sym in out and out[sym] != val: print(f'/* WARNING: {sym} seen as 0x{out[sym]:08X} and 0x{val:08X} */')
    out[sym] = val & 0xFFFFFFFF

# 3. outside symbols used by our .rodata (with -fno-weak: vtable entries pointing at base-class
#    functions in other files). The address is the ROM word at the same place in our .rodata's
#    slot (ROM offset given as the 6th argument, from objrodata.py), minus the addend we stored.
if len(args) > 5 and args[5]:
    ro_rom = int(args[5], 16)
    rodata = subprocess.run(['mips-linux-gnu-objcopy', '-O', 'binary', '-j', '.rodata', objp, '/dev/stdout'], capture_output=True).stdout
    for l in run('mips-linux-gnu-objdump', '-r', '-j', '.rodata', objp).splitlines():
        p = l.split()
        if len(p) < 3 or not all(c in '0123456789abcdef' for c in p[0]) or p[1] != 'R_MIPS_32': continue
        k, sym = int(p[0], 16), p[2]
        if sym.startswith('.') or sym in defined: continue
        val = (w(rom, ro_rom + k) - w(rodata, k)) & 0xFFFFFFFF
        if sym in out and out[sym] != val: print(f'/* WARNING: {sym} seen as 0x{out[sym]:08X} and 0x{val:08X} */')
        out[sym] = val
for n, v in sorted(out.items(), key=lambda x: x[1]):
    print(f'{n} = 0x{v:08X};')
