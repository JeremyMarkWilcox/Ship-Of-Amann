# More F3DEX2 fixes for libultra 2.0I's gbi.h, run after scripts/patch_gbi.py on the BUILD's copy
# (eg291.sh does it; never on ultra/ itself). Written for the particle code:
#   1. F3DEX_GBI_2 implies F3DEX_GBI (as in Nintendo's own F3DEX2 gbi.h): gSPModifyVertex,
#      gSP2Triangles, G_MODIFYVTX etc. only check F3DEX_GBI.
#   2. gSPTexture / gsSPTexture / gSPTextureL / gsSPTextureL: F3DEX2 has "on" at bit 1 (_SHIFTL(on,1,7)).
import sys
p = sys.argv[1]
t = open(p, encoding='latin-1').read()
old = '#ifdef   F3DEX_GBI_2\n#define\tG_NOOP'
assert t.count(old) == 1, 'F3DEX_GBI_2 block'
t = t.replace(old, '#ifdef   F3DEX_GBI_2\n# ifndef F3DEX_GBI\n#  define F3DEX_GBI\n# endif\n#define\tG_NOOP')
n = t.count('_SHIFTL(on, 0, 8)')
assert n == 4, n
t = t.replace('_SHIFTL(on, 0, 8)', '_SHIFTL(on, 1, 7)')
#   3. F3DEX2 gSPVertex / gsSPVertex: w0 = G_VTX | n<<12 | (v0+n)<<1, w1 = address.
old = '#if\t(defined(F3DEX_GBI)||defined(F3DLP_GBI))\n#  define gSPVertex(pkt, v, n, v0) \\'
assert t.count(old) == 1, 'gSPVertex'
new = ('#ifdef\tF3DEX_GBI_2x\n'
       '# define gSPVertex(pkt, v, n, v0)\t\t\t\t\t\\\n'
       '{\t\t\t\t\t\t\t\t\t\\\n'
       '\tGfx *_g = (Gfx *)(pkt);\t\t\t\t\t\t\\\n'
       '\t_g->words.w0 =\t\t\t\t\t\t\t\\\n'
       '\t  _SHIFTL(G_VTX,24,8)|_SHIFTL((n),12,8)|_SHIFTL((v0)+(n),1,7);\t\\\n'
       '\t_g->words.w1 = (unsigned int)(v);\t\t\t\t\\\n'
       '}\n'
       '# define gsSPVertex(v, n, v0)\t\t\t\t\t\t\\\n'
       '{\t\t\t\t\t\t\t\t\t\\\n'
       '\t(_SHIFTL(G_VTX,24,8)|_SHIFTL((n),12,8)|_SHIFTL((v0)+(n),1,7)),\t\\\n'
       '\t(unsigned int)(v)\t\t\t\t\t\t\\\n'
       '}\n'
       '#elif\t(defined(F3DEX_GBI)||defined(F3DLP_GBI))\n#  define gSPVertex(pkt, v, n, v0) \\')
t = t.replace(old, new)
open(p, 'w', encoding='latin-1', newline='\n').write(t)
