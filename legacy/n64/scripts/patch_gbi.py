# Make libultra 2.0I's gbi.h produce F3DEX2 commands, like the ROM.
# Run on the BUILD's copy of gbi.h (eg291.sh does it), never on ultra/ itself. Used with
# -DF3DEX_GBI_2 -DF3DEX_GBI_2x. libreultra's 2.0I header only half supports F3DEX2:
#   1. delete the "ERROR!! gSPInsertMatrix" line (inside #ifdef F3DEX_GBI_2x)
#   2. F3DEX2 geometry-mode bits (G_SHADING_SMOOTH, G_CULL_*, G_TEXTURE_ENABLE)
#   3. F3DEX2 gDma2p/gsDma2p layout (length at bit 19, offset at bit 8), used by gSPMatrix
#   4. F3DEX2 gSPLight offset ((n)*24+24) and gSPLookAtX/Y (G_MV_LIGHT + G_MVO_LOOKATX/Y)
import sys, re
p = sys.argv[1]
t = open(p, encoding='latin-1').read()
t = re.sub(r'^ERROR!! gSPInsertMatrix.*\n', '', t, flags=re.M)
for name, val in [('G_TEXTURE_ENABLE', '0x00000000'), ('G_SHADING_SMOOTH', '0x00200000'),
                  ('G_CULL_FRONT', '0x00000200'), ('G_CULL_BACK', '0x00000400'), ('G_CULL_BOTH', '0x00000600')]:
    t, n = re.subn(r'^(#define\s+%s\s+)0x[0-9A-Fa-f]+' % name, r'\g<1>' + val, t, flags=re.M)
    assert n == 1, name
old_g = "_SHIFTL((c),24,8)|_SHIFTL((ofs)/8,16,8)|\t\\\n\t\t\t_SHIFTL(((len)-1)/8,8,8)|_SHIFTL((idx),0,8));"
new_g = "_SHIFTL((c),24,8)|_SHIFTL(((len)-1)/8,19,5)|\t\\\n\t\t\t_SHIFTL((ofs)/8,8,8)|_SHIFTL((idx),0,8));"
assert old_g in t, 'gDma2p'
t = t.replace(old_g, new_g)
m = re.search(r'#define\tgsDma2p\(c, adrs, len, idx, ofs\)\t*\\\n\{\t*\\\n(.*?)\n\}', t, re.S)
assert m, 'gsDma2p'
body = m.group(1)
nb = body.replace('_SHIFTL((ofs)/8,16,8)', '_SHIFTL(((len)-1)/8,19,5)').replace('_SHIFTL(((len)-1)/8,8,8)', '_SHIFTL((ofs)/8,8,8)')
t = t.replace(body, nb)
assert t.count('G_MV_LIGHT,(n)*3+3)') == 2, 'gSPLight'
t = t.replace('G_MV_LIGHT,(n)*3+3)', 'G_MV_LIGHT,(n)*24+24)')
for a in ('X', 'Y'):
    assert t.count('G_MV_LOOKAT%s,0)' % a) == 2, 'lookat' + a
    t = t.replace('G_MV_LOOKAT%s,0)' % a, 'G_MV_LIGHT,G_MVO_LOOKAT%s)' % a)
open(p, 'w', encoding='latin-1', newline='\n').write(t)
