"""Read C++ type layouts with libclang, as the N64 had them and as the PC has them.

N64 layout: i386 with -malign-double (4-byte pointers, 8-byte aligned doubles and long longs), which matches
the MIPS o32 ABI the game was built for. PC layout: x86-64. Used by gen_data_table.py.
Needs: pip install libclang. Run on Linux (the Linux side of the dev machine).
"""
import os
import clang.cindex as ci

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
COMMON = ['-x', 'c++', '-std=c++20', '-w', '-I' + os.path.join(REPO, 'include'),
          '-I' + os.path.join(REPO, 'libultraship/include'), '-I' + os.path.join(REPO, 'libultraship/include/libultraship'),
          '-DF3DEX_GBI_2', '-DGAME_VERSION=VER_01_02_16', '-DNOMINMAX', '-Wno-c++11-narrowing',
          # pip's libclang has no built-in headers (stddef.h...): use GCC 11's, and its C++ library
          '-isystem', '/usr/include/c++/11', '-isystem', '/usr/lib/gcc/x86_64-linux-gnu/11/include']
# An empty gnu/stubs-32.h (the 32-bit glibc headers aren't installed); per user, as /tmp may hold another's.
FAKE32 = os.path.join(os.path.expanduser('~'), '.cache', 'gwernia-fake32')
ARGS = {
    'pc': COMMON + ['-target', 'x86_64-pc-linux-gnu', '-isystem', '/usr/include/x86_64-linux-gnu/c++/11',
                    '-isystem', '/usr/include/x86_64-linux-gnu'],
    'n64': COMMON + ['-target', 'i386-pc-linux-gnu', '-malign-double', '-I' + FAKE32,
                     '-idirafter', '/usr/include/x86_64-linux-gnu', '-idirafter', '/usr/include/x86_64-linux-gnu/c++/11'],
}
os.makedirs(os.path.join(FAKE32, 'gnu'), exist_ok=True)
open(os.path.join(FAKE32, 'gnu', 'stubs-32.h'), 'a').close()

_index = ci.Index.create()
_tu_cache = {}
# Files to read as empty while parsing (gen_data_table.py: its own generated .inc files).
UNSAVED = []


def parse(path, abi):
    key = (path, abi)
    if key not in _tu_cache:
        tu = _index.parse(path, args=ARGS[abi], unsaved_files=[(p, '') for p in UNSAVED])
        errs = [d for d in tu.diagnostics if d.severity >= ci.Diagnostic.Error]
        if errs:
            raise RuntimeError('%s (%s): %s' % (path, abi, '; '.join(str(e) for e in errs[:3])))
        _tu_cache[key] = tu
    return _tu_cache[key]


def find_var(tu, name):
    """The variable definition (or declaration) called name at file scope."""
    found = None
    for c in tu.cursor.walk_preorder():
        if c.kind == ci.CursorKind.VAR_DECL and c.spelling == name and c.semantic_parent.kind in (
                ci.CursorKind.TRANSLATION_UNIT, ci.CursorKind.NAMESPACE):
            if c.is_definition():
                return c
            found = found or c
    return found


def describe(t, depth=0):
    """A layout tree: ('int', size, signed) | ('float', size) | ('ptr', pointee spelling) |
    ('array', count, elem) | ('struct', name, size, [(field, offset_bytes, layout)]) | ('union', name, size, members)
    | ('fnptr',) | ('bool',) | ('enum', size)."""
    t = t.get_canonical()
    k = t.kind
    K = ci.TypeKind
    if k in (K.BOOL,):
        return ('int', 1, False)
    if k in (K.CHAR_S, K.SCHAR):
        return ('int', 1, True)
    if k in (K.CHAR_U, K.UCHAR):
        return ('int', 1, False)
    if k in (K.SHORT,):
        return ('int', 2, True)
    if k in (K.USHORT,):
        return ('int', 2, False)
    if k in (K.INT, K.LONG):
        return ('int', t.get_size(), True)
    if k in (K.UINT, K.ULONG):
        return ('int', t.get_size(), False)
    if k in (K.LONGLONG,):
        return ('int', 8, True)
    if k in (K.ULONGLONG,):
        return ('int', 8, False)
    if k == K.FLOAT:
        return ('float', 4)
    if k == K.DOUBLE:
        return ('float', 8)
    if k == K.ENUM:
        return ('int', t.get_size(), True)
    if k == K.POINTER:
        p = t.get_pointee().get_canonical()
        if p.kind in (K.FUNCTIONPROTO, K.FUNCTIONNOPROTO):
            return ('fnptr',)
        return ('ptr', p.spelling, p)   # p: the pointee type (libclang), for describe() on demand
    if k == K.MEMBERPOINTER:
        return ('memberptr',)
    if k == K.CONSTANTARRAY:
        return ('array', t.get_array_size(), describe(t.get_array_element_type(), depth + 1))
    if k == K.RECORD:
        decl = t.get_declaration()
        is_union = decl.kind == ci.CursorKind.UNION_DECL
        fields = []
        for f in t.get_fields():
            # get_field_offsetof, not t.get_offset(name): anonymous unions have no usable name
            fields.append((f.spelling, f.get_field_offsetof() // 8, describe(f.type, depth + 1), f.is_bitfield()))
        has_vtable = any(c.kind == ci.CursorKind.CXX_METHOD and c.is_virtual_method() for c in decl.get_children())
        bases = [c for c in decl.get_children() if c.kind == ci.CursorKind.CXX_BASE_SPECIFIER]
        return ('union' if is_union else 'struct', t.spelling, t.get_size(), fields, has_vtable, len(bases))
    return ('unknown', t.spelling, k.name)


def var_layout(path, name, abi):
    tu = parse(path, abi)
    c = find_var(tu, name)
    if c is None:
        raise KeyError('%s not found in %s' % (name, path))
    return c.type.get_size(), describe(c.type)
