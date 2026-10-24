#!/usr/bin/env python3
"""Generate the start-up fill of the game's data-block globals (stage A3, task D4).

Finds every global marked "TODO(A3): initial values" in src/, reads its type's N64 and PC layouts with
libclang (layouts.py), reads its bytes from the player's ROM to decide what the code must do, and writes
include/port/data/<file>.inc for each source file that owns such globals. The .inc holds C++ that copies the
values from the data-block image at start-up (port/data_image.h): numbers are read from the ROM at run time,
never written into the source. Pointers are decided here (which global, function or text they point at),
because that's structure, not data. Then it updates the comments in the source and adds the #include.

Run on Linux from the repo root:  python3 tools/port/gen_data_table.py [--dry-run]
Needs: pip install libclang; baserom.us.z64 in the repo root.
"""
import bisect
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(__file__))
import layouts as L  # noqa: E402

REPO = L.REPO
DATA_START, DATA_END, DATA_ROM = 0x800CCEB0, 0x800E6660, 0xCDAB0
ROM = open(os.path.join(REPO, 'baserom.us.z64'), 'rb').read()
DRY = '--dry-run' in sys.argv

# Globals the symbol file has no Rev 1 address for, found in the ROM (A3 D4; see compile-log.md).
EXTRA_ADDR = {
    'gWhiteLight': 0x800E4778,      # its colour 0xFFFFFF; just before gDefaultRenderModeDL
    'gBlackLight': 0x800E4788,
    'D_800ef6e0': 0x800E0BB0,       # v1.0 name; v1.0 -> Rev 1 data shift -0xEB30
    'D_800ef6e8': 0x800E0BB8,
    'gFlycamSequences': 0x800E0A1C, # read by flycam_func; the symbol file calls it flycam_sequences
}

# Which member of a union to fill through (see Gen.union_member).
UNION_MEMBER = {'Light': 'l', 'FlycamTable': 'entries'}

# ---- symbols ----
SYMS = {}
for line in open(os.path.join(REPO, 'docs/reference/symbol_addrs.rev1.txt'), encoding='utf-8', errors='replace'):
    m = re.match(r'\s*([\w:~]+)\s*=\s*0x([0-9A-Fa-f]+);', line)
    if m:
        SYMS.setdefault(int(m.group(2), 16), m.group(1))
SYM_ADDRS = sorted(SYMS)


def rom_u32(a):
    return struct.unpack_from('>I', ROM, a - DATA_START + DATA_ROM)[0]


def rom_bytes(a, n):
    o = a - DATA_START + DATA_ROM
    return ROM[o:o + n]


# ---- find the globals ----
# The marker the T6 placeholders carry, and the two this script writes (so it can be run again).
TODO_RE = re.compile(r'TODO\(A3\): initial values(?: from ROM 0x([0-9A-F]+))?(?: \(no Rev 1 address known yet\))?'
                     r'|initial values from ROM 0x([0-9A-F]+), filled at start-up \(port/data_image\.h\)'
                     r'|zero in the ROM too \(0x([0-9A-F]+)\)')


def find_targets():
    out = []
    for root, _, files in os.walk(os.path.join(REPO, 'src')):
        for fn in sorted(files):
            if not fn.endswith('.cpp'):
                continue
            path = os.path.join(root, fn)
            for ln, line in enumerate(open(path, encoding='utf-8').read().split('\n'), 1):
                m = TODO_RE.search(line)
                if not m:
                    continue
                decl = line.split(';')[0].strip()
                names = re.findall(r'([A-Za-z_]\w*)\s*((?:\[[^\]]*\])*)\s*(?:,|$)', decl)
                for name, _ in names[-1:] if ',' not in decl else names:
                    if name in ('u8', 'u16', 'u32', 's8', 's16', 's32', 'int', 'float'):
                        continue
                    rom = m.group(1) or m.group(2) or m.group(3)
                    addr = int(rom, 16) + 0x7FFFF400 if rom else EXTRA_ADDR.get(name)
                    out.append(dict(file=path, line=ln, name=name, addr=addr))
    return out


# ---- layouts ----
def size_of(d):
    k = d[0]
    if k in ('int', 'float'):
        return d[1]
    if k in ('ptr', 'fnptr', 'memberptr'):
        return 4
    if k == 'array':
        return d[1] * size_of(d[2])
    return d[2]


def all_bytes(d):
    if d[0] == 'int' and d[1] == 1:
        return True
    if d[0] == 'array':
        return all_bytes(d[2])
    return False


def has_ptr(d):
    k = d[0]
    if k in ('ptr', 'fnptr', 'memberptr'):
        return True
    if k == 'array':
        return has_ptr(d[2])
    if k == 'struct':
        return any(has_ptr(f[2]) for f in d[3])
    return False


class Gen:
    def __init__(self):
        self.lines = []
        self.n = 0
        self.problems = []
        self.boundaries = []  # N64 addresses where a pointed-at region may end

    def tmp(self, prefix):
        self.n += 1
        return '%s%d' % (prefix, self.n)

    def emit(self, ind, lv, d, addr, concrete):
        """Write code filling lvalue lv (layout d, N64 layout) from N64 address expression addr. concrete: addr is
        an int (needed for pointers, whose targets are decided here)."""
        k = d[0]
        a = ('0x%08X' % addr) if concrete else addr
        if k == 'int':
            fn = {1: 'Read8', 2: 'Read16', 4: 'Read32', 8: 'Read64'}[d[1]]
            self.lines.append('%s%s = (std::remove_reference_t<decltype(%s)>)im.%s(%s);' % (ind, lv, lv, fn, a))
        elif k == 'float':
            self.lines.append('%s%s = im.%s(%s);' % (ind, lv, 'ReadF32' if d[1] == 4 else 'ReadF64', a))
        elif k == 'array':
            if all_bytes(d):
                self.lines.append('%sim.ReadBytes(&%s, %s, %d);' % (ind, lv, a, size_of(d)))
                return
            es = size_of(d[2])
            if has_ptr(d[2]):
                for i in range(d[1]):
                    self.emit(ind, '%s[%d]' % (lv, i), d[2], addr + i * es, True)
            else:
                i = self.tmp('i')
                self.lines.append('%sfor (int %s = 0; %s < %d; %s++) {' % (ind, i, i, d[1], i))
                base = (('0x%08X' % addr) if concrete else '(%s)' % addr)
                self.emit(ind + '    ', '%s[%s]' % (lv, i), d[2], '%s + %s * %d' % (base, i, es), False)
                self.lines.append('%s}' % ind)
        elif k == 'struct':
            name, sz, fields, vt, nbases = d[1], d[2], d[3], d[4], d[5]
            if vt or nbases:
                self.problems.append('%s: %s has a vtable or base class' % (lv, name))
                return
            for f, off, sub, bitfield in fields:
                if off is None or off < 0:
                    self.problems.append('%s.%s: no offset' % (lv, f))
                    continue
                if bitfield:
                    self.problems.append('%s.%s: bitfield' % (lv, f))
                    continue
                sub_addr = (addr + off) if concrete else '%s + %d' % (a, off)
                if f == '' or '(anonymous' in f:
                    if sub[0] == 'union':
                        f = self.union_member(sub, lv)
                        if f is None:
                            continue
                        sub = sub[3][0][2]
                    else:
                        self.problems.append('%s: unnamed field' % lv)
                        continue
                self.emit(ind, '%s.%s' % (lv, f), sub, sub_addr, concrete)
        elif k == 'union':
            if d[1] == 'Gfx':
                if concrete:
                    self.check_gfx(addr, lv)
                self.lines.append('%sPort_ConvertGfx(&%s, %s);' % (ind, lv, a))
            else:
                f = self.union_member(d, lv)
                if f is not None:
                    sub = next(m[2] for m in d[3] if m[0] == f)
                    self.emit(ind, '%s.%s' % (lv, f), sub, addr, concrete)
        elif k in ('ptr', 'fnptr'):
            assert concrete
            self.pointer(ind, lv, d, addr)
        else:
            self.problems.append('%s: %s' % (lv, d))

    def union_member(self, d, lv):
        # Unions: the member to fill through. Light: the light itself (the other member only forces alignment).
        # FlycamTable: entries (its named fields; the code reads those, not the 16-bit rows view, since A3 D4).
        chosen = UNION_MEMBER.get(d[1])
        if chosen:
            for m in d[3]:
                if m[0] == chosen:
                    return m[0]
        # A union of same-sized numbers (vec3f's x/r/... aliases): fill the first member.
        members = d[3]
        kinds = {(m[2][0], size_of(m[2])) for m in members}
        if len(kinds) == 1 and members[0][2][0] in ('int', 'float') and members[0][0]:
            return members[0][0]
        self.problems.append('%s: union %s' % (lv, d[1]))
        return None

    def check_gfx(self, addr, lv):
        w0, w1 = rom_u32(addr), rom_u32(addr + 4)
        if (w0 >> 24) in (0x01, 0xDA, 0xDC, 0xDE, 0xFD, 0xFE, 0xFF) and w1 >= 0x80000000:
            self.problems.append('%s: display-list command %08X %08X holds a RAM address' % (lv, w0, w1))

    def pointer(self, ind, lv, d, addr):
        v = rom_u32(addr)
        if v == 0:
            self.lines.append('%s%s = nullptr;' % (ind, lv))
            return
        if d[0] == 'fnptr':
            if v in SYMS:
                self.lines.append('%s%s = &%s;' % (ind, lv, SYMS[v]))
            else:
                self.problems.append('%s: function pointer 0x%08X with no symbol' % (lv, v))
            return
        pointee = d[2]
        pd = L.describe(pointee)
        if pd[0] == 'int' and pd[1] == 1 or pointee.spelling in ('void', 'const void'):
            if DATA_START <= v < DATA_END:
                self.lines.append('%s%s = (std::remove_reference_t<decltype(%s)>)im.Ptr(0x%08X);   // text / bytes'
                                  % (ind, lv, lv, v))
                return
        tgt = TARGET_AT.get(v)
        if tgt is not None:
            self.lines.append('%s%s = (std::remove_reference_t<decltype(%s)>)&%s;' % (ind, lv, lv, tgt))
            return
        if not (DATA_START <= v < DATA_END):
            self.problems.append('%s: pointer 0x%08X outside the data block' % (lv, v))
            return
        # Points into a region typed differently: convert that slice as its real type into its own buffer.
        es = size_of(pd)
        later = [b for b in BOUNDARIES if b > v]
        end = min(later) if later else DATA_END
        count = max(1, (end - v) // es)
        buf = self.tmp('sPortSlice')
        self.pre.append('// %s: 0x%08X-0x%08X as %d x %s' % (lv, v, v + count * es, count, pointee.spelling))
        self.pre.append('static std::remove_pointer_t<std::remove_reference_t<decltype(%s)>> %s[%d];' % (lv, buf, count))
        i = self.tmp('i')
        self.lines.append('%sfor (int %s = 0; %s < %d; %s++) {' % (ind, i, i, count, i))
        self.emit(ind + '    ', '%s[%s]' % (buf, i), pd, '0x%08X + %s * %d' % (v, i, es), False)
        self.lines.append('%s}' % ind)
        self.lines.append('%s%s = %s;' % (ind, lv, buf))


def main():
    inc_dir = os.path.join(REPO, 'include/port/data')
    if os.path.isdir(inc_dir):
        L.UNSAVED = [os.path.join(inc_dir, f) for f in os.listdir(inc_dir) if f.endswith('.inc')]
    targets = find_targets()
    missing = [t['name'] for t in targets if t['addr'] is None]
    if missing:
        sys.exit('no address for: %s' % ', '.join(missing))
    # layouts and bytes
    for t in targets:
        n64size, d = L.var_layout(t['file'], t['name'], 'n64')
        t['n64size'], t['layout'] = n64size, d
        t['zero'] = not any(rom_bytes(t['addr'], n64size))
    global TARGET_AT, BOUNDARIES
    TARGET_AT = {t['addr']: t['name'] for t in targets}
    BOUNDARIES = sorted(set(TARGET_AT) | {a for a in SYM_ADDRS if DATA_START <= a < DATA_END})
    # pointer targets also bound regions
    for t in targets:
        if t['zero']:
            continue
        out = []

        def walk(d, a):
            if d[0] == 'ptr':
                v = rom_u32(a)
                if DATA_START <= v < DATA_END:
                    out.append(v)
            elif d[0] == 'array' and has_ptr(d[2]):
                for i in range(d[1]):
                    walk(d[2], a + i * size_of(d[2]))
            elif d[0] == 'struct':
                for f in d[3]:
                    walk(f[2], a + (f[1] or 0))
        walk(t['layout'], t['addr'])
        BOUNDARIES = sorted(set(BOUNDARIES) | set(out))

    by_file = {}
    for t in targets:
        by_file.setdefault(t['file'], []).append(t)

    problems = []
    report = []
    for path, ts in sorted(by_file.items()):
        rel = os.path.relpath(path, os.path.join(REPO, 'src'))
        stem = rel.replace('/', '_').replace('.cpp', '')
        g = Gen()
        g.pre = []
        fills = []
        for t in ts:
            if t['zero']:
                report.append('zero    %-34s 0x%08X  %s' % (t['name'], t['addr'], rel))
                continue
            g.lines.append('    // %s: 0x%08X (ROM 0x%X), %d bytes on the N64' % (
                t['name'], t['addr'], t['addr'] - 0x7FFFF400, t['n64size']))
            g.emit('    ', t['name'], t['layout'], t['addr'], True)
            fills.append(t['name'])
            report.append('filled  %-34s 0x%08X  %s' % (t['name'], t['addr'], rel))
        problems += ['%s: %s' % (rel, p) for p in g.problems]
        t_inc = os.path.join(REPO, 'include/port/data', stem + '.inc')
        if fills:
            text = ['// GENERATED by tools/port/gen_data_table.py: do not edit. Included at the end of src/%s.' % rel,
                    '// Fills this file\'s data-block globals from the ROM at start-up (port/data_image.h).',
                    '', '#include <type_traits>', '#include "port/data_image.h"', ''] + g.pre + [
                    '', 'static void PortFill_%s() {' % stem, '    const PortDataImage& im = Port_DataImage();'] + \
                g.lines + ['}', 'static PortDataFiller sPortFiller_%s(&PortFill_%s, "%s");' % (stem, stem, rel), '']
            if not DRY:
                os.makedirs(os.path.dirname(t_inc), exist_ok=True)
                open(t_inc, 'w', newline='\n').write('\n'.join(text))
        if not DRY:
            update_source(path, ts, stem if fills else None)
    for r in report:
        print(r)
    print('%d filled, %d zero in the ROM' % (sum(r.startswith('filled') for r in report),
                                           sum(r.startswith('zero') for r in report)))
    if problems:
        print('\nPROBLEMS:')
        for p in problems:
            print('  ' + p)
        sys.exit(1)


def update_source(path, ts, stem):
    text = open(path, encoding='utf-8').read()
    lines = text.split('\n')
    for t in ts:
        i = t['line'] - 1
        rom = t['addr'] - 0x7FFFF400
        if t['zero']:
            new = 'zero in the ROM too (0x%X)' % rom
        else:
            new = 'initial values from ROM 0x%X, filled at start-up (port/data_image.h)' % rom
        lines[i] = TODO_RE.sub(new, lines[i], count=1)
        lines[i] = lines[i].replace(' (size from the N64 layout; confirm in A3)', ' (size from the N64 layout)')
    text = '\n'.join(lines)
    inc = '#include "port/data/%s.inc"' % stem if stem else None
    if inc and inc not in text:
        text = text.rstrip('\n') + '\n\n// PORT: fills this file\'s data-block globals at start-up (generated; see port/data_image.h).\n' \
               + inc + '\n'
    open(path, 'w', encoding='utf-8', newline='\n').write(text)


if __name__ == '__main__':
    main()
