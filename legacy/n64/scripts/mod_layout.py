#!/usr/bin/env python3
"""mod_layout.py: the layout of the identical build, kept for MODDED builds (docs/MODDING.md).

  mod_layout.py write <out> <yaml> <funcs.csv> "<ITEMS>" "<RODATA>"
      Run by build_rom.sh after IDENTICAL ROM (cwd: the rebuild folder). ITEMS is build_rom's list
      "<splat name>:<object>:<rom start hex> ...", RODATA its ".rodata" list "<object>:<rom hex>:<size hex> ...".
      Writes one "file" line per object (its code slot: ROM start, and end = the next yaml subsegment;
      its constants slot) and one "func" line per function (compiler name, RAM address).
  mod_layout.py plan <layout> "<ITEMS>"
      Run by build_rom.sh with MODDED=1 (cwd: the rebuild folder). Checks every object's .text and .rodata
      against its slots. Prints "rodata <object> <rom> <slot size>" lines (the constants slot to cut, as in the
      identical build) and "pad <object> <text end offset> <rodata end offset|->" lines (offsets inside the
      code section, for the linker script), or "ERROR ..." lines and exit 1 when something does not fit.
"""
import csv, re, struct, subprocess, sys

ROMVRAM = 0x80000400 - 0x1000   # RAM address - ROM offset for the code segment
run = lambda *a: subprocess.run(list(a), capture_output=True, text=True).stdout

def sections(obj):
    s = {}
    for l in run('mips-linux-gnu-objdump', '-h', obj).splitlines():
        p = l.split()
        if len(p) > 2 and p[1].startswith('.'): s[p[1]] = int(p[2], 16)
    return s

def functions(obj):
    syms = []
    for l in run('mips-linux-gnu-objdump', '-t', obj).splitlines():
        p = l.split()
        if len(p) >= 6 and p[2] == 'F' and p[3] == '.text': syms.append((int(p[0], 16), int(p[4], 16), p[5]))
    syms.sort()
    tsize = sections(obj).get('.text', 0)
    return [(o, s if s else ((syms[i + 1][0] if i + 1 < len(syms) else tsize) - o), n) for i, (o, s, n) in enumerate(syms)]

def write(out, yaml, funcs_csv, items, rodata):
    rom = open('baserom.us.z64', 'rb').read()
    fl = {int(r['vrom'], 16): int(r['length'], 16) for r in csv.DictReader(open(funcs_csv))}
    starts = sorted({int(m.group(1), 16) for l in open(yaml, encoding='utf-8')
                     for m in [re.match(r'\s*-\s*\[\s*0x([0-9A-Fa-f]+)', l)] if m})
    ro = {}
    for it in rodata.split():
        n, r, s = it.split(':'); ro[n] = (int(r, 16), int(s, 16))
    lines = ['# layout of the identical build (scripts/mod_layout.py); read by build_rom.sh with MODDED=1',
             '# file <object> <splat name> text <rom start> <rom end> rodata <rom start|-> <size|->',
             '# func <compiler name> <RAM address>',
             '# sym <name> <address>   (every outside symbol the objects used, as the ROM\'s own instructions place it)']
    nf = 0; symaddr = {}
    for it in items.split():
        splat, n, start = it.split(':'); start = int(start, 16)
        end = min(s for s in starts if s > start)
        r = ro.get(n)
        sec = sections(f'build/src/{n}.o')
        vars_ = sum(sec.get(s, 0) for s in ('.data', '.sdata', '.bss', '.sbss'))   # a few files carry unused statics
        lines.append(f'file {n} {splat} text {start:x} {end:x} rodata ' + (f'{r[0]:x} {r[1]:x}' if r else '- -') + f' vars {vars_:x}')
        o = start
        for off, size, name in functions(f'build/src/{n}.o'):
            lines.append(f'func {name} {o + ROMVRAM:08x}'); nf += 1
            o += fl.get(o, size)
            while o not in fl and struct.unpack('>I', rom[o:o + 4])[0] == 0: o += 4
        for l in open(f'build/src/{n}.syms.ld', encoding='utf-8'):
            m = re.match(r'(\S+) = 0x([0-9A-Fa-f]+);', l)
            if m: symaddr.setdefault(m.group(1), int(m.group(2), 16))
    lines += [f'sym {s} {a:08x}' for s, a in sorted(symaddr.items())]
    open(out, 'w', encoding='utf-8', newline='\n').write('\n'.join(lines) + '\n')
    print(f'layout written: {out} ({len(items.split())} files, {nf} functions, {len(symaddr)} outside symbols)')

def plan(layout, items):
    slots = {}
    for l in open(layout, encoding='utf-8'):
        p = l.split()
        if p and p[0] == 'file':
            slots[p[1]] = (int(p[4], 16), int(p[5], 16), None if p[7] == '-' else (int(p[7], 16), int(p[8], 16)),
                           int(p[10], 16) if len(p) > 10 and p[9] == 'vars' else 0)
    errors = []; out = []
    for it in items.split():
        splat, n, start = it.split(':')
        if n.startswith('libgcc_'): continue
        if n not in slots:
            errors.append(f'ERROR: {n}: not in the layout (a new finished file?): run an identical build first'); continue
        ts, te, ro, vars0 = slots[n]
        sec = sections(f'build/src/{n}.o')
        tsize, rsize = sec.get('.text', 0), sec.get('.rodata', 0)
        if int(start, 16) != ts:
            errors.append(f'ERROR: {n}: ROM start {start} differs from the layout ({ts:x})'); continue
        glob = sum(sec.get(s, 0) for s in ('.data', '.sdata', '.bss', '.sbss'))
        if glob > vars0:
            errors.append(f'ERROR: {n}: defines {glob - vars0} bytes of new variables (.data/.bss): a modded file has no place for '
                          f'new globals; use the game\'s existing variables (declared in include/), or a const table (docs/MODDING.md)')
        if tsize > te - ts:
            errors.append(f'ERROR: {n}: its code is {tsize} bytes, but the file\'s slot in the ROM holds {te - ts} '
                          f'({tsize - (te - ts)} bytes too many): shrink something in this file (docs/MODDING.md)')
        if rsize:
            if ro is None:
                errors.append(f'ERROR: {n}: has constants (.rodata, {rsize} bytes) now but had none in the identical build: no slot for them')
            elif rsize > ro[1]:
                errors.append(f'ERROR: {n}: its constants are {rsize} bytes, but their slot holds {ro[1]} '
                              f'({rsize - ro[1]} bytes too many): fewer or shorter strings/floats/switch tables in this file')
            else:
                out.append(f'rodata {n} {ro[0]:x} {ro[1]:x}')
        out.append(f'pad {n} {te - 0x1000:x} ' + (f'{ro[0] + ro[1] - 0x1000:x}' if ro and rsize else '-'))
    print('\n'.join(errors + out))
    if errors: sys.exit(1)

if __name__ == '__main__':
    if len(sys.argv) >= 7 and sys.argv[1] == 'write': write(*sys.argv[2:7])
    elif len(sys.argv) == 4 and sys.argv[1] == 'plan': plan(sys.argv[2], sys.argv[3])
    else: print(__doc__); sys.exit(2)
