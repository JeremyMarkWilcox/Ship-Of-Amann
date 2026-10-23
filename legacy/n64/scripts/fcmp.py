# fcmp.py ROM OBJ ROMSTART_OF_FIRST_FUNC FUNCS_CSV [-q] : per-function compare with the ROM, side-by-side disasm.
# Calls (jal) must go to the right function: checked by position for functions in this file,
# and by name in symbol_addrs.rev1.txt (env SYMS) for others.
import sys,struct,subprocess,rabbitizer
rom=open(sys.argv[1],'rb').read(); objp=sys.argv[2]; st=int(sys.argv[3],16)
ROMVRAM=0x80000400-0x1000
# function symbols from object
syms=[]
for l in subprocess.run(['mips-linux-gnu-objdump','-t',objp],capture_output=True,text=True).stdout.splitlines():
    p=l.split()
    if len(p)>=6 and p[2]=='F' and p[3]=='.text': syms.append((int(p[0],16),int(p[4],16),p[5]))
syms.sort()
# Some object converters (psyq-obj-parser) give every function size 0:
# then a function runs up to the next one (the last one to the end of .text).
tsize=int(subprocess.run(['mips-linux-gnu-objdump','-h',objp],capture_output=True,text=True).stdout.split('.text')[1].split()[0],16)
syms=[(off,size if size else ((syms[i+1][0] if i+1<len(syms) else tsize)-off),name) for i,(off,size,name) in enumerate(syms)]
# Relocations in .text: offset -> kind (26-bit jump target, or 16-bit hi/lo part of an address)
rel26={}; rel16=set(); sec=None   # rel26: offset -> name of the called symbol
for l in subprocess.run(['mips-linux-gnu-objdump','-r',objp],capture_output=True,text=True).stdout.splitlines():
    if l.startswith('RELOCATION RECORDS FOR'): sec=l.split('[')[1].split(']')[0]; continue
    p=l.split()
    if sec=='.text' and len(p)>=3 and all(c in '0123456789abcdef' for c in p[0]):
        if p[1]=='R_MIPS_26': rel26[int(p[0],16)]=p[2]
        else: rel16.add(int(p[0],16))

# Rev 1 addresses by name, to check calls into other files.
import os,re
symaddr={}
for l in open(os.environ.get('SYMS',os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','symbol_addrs.rev1.txt')),encoding='utf-8',errors='replace'):
    m=re.match(r'\s*([^\s=/]+)\s*=\s*0x([0-9A-Fa-f]{8})\s*;',l)
    if m: symaddr.setdefault(m.group(1),int(m.group(2),16))
def gcc2_name(mangled):
    # Turn simple GCC 2.x names into the symbol file's form:
    #   GetHRes__8Graphics -> Graphics::GetHRes,  __ns_SaveParty_Init__F.. -> SaveParty::Init,  foo__Fi -> foo
    #   _$_10WidgetMenu -> WidgetMenu::~WidgetMenu (a class has one destructor, so the name can't be ambiguous;
    #   constructors are left unchecked: a plain name can't tell overloaded constructors apart)
    #   __builtin_new / __builtin_delete (GCC's operator new/delete) -> new / delete, as the symbol file names them
    if mangled in ('__builtin_new','__builtin_delete'): return mangled[10:]
    m=re.fullmatch(r'_[$.]_(\d+)([A-Za-z_]\w*)',mangled)
    if m and len(m.group(2))==int(m.group(1)): return m.group(2)+'::~'+m.group(2)
    m=re.match(r'__ns_([A-Za-z0-9]+)_(\w+?)__F',mangled)
    if m: return m.group(1)+'::'+m.group(2)
    m=re.match(r'(\w+?)__(\d+)([A-Za-z_]\w*)',mangled)
    if m and len(m.group(3))>=int(m.group(2)):
        cls=m.group(3)[:int(m.group(2))]; fn=m.group(1)
        return cls+'::'+(('~'+cls) if fn=='_' else fn)
    m=re.match(r'(\w+?)__F',mangled)
    if m: return m.group(1)
    return mangled
text=subprocess.run(['mips-linux-gnu-objcopy','-O','binary','-j','.text',objp,'/dev/stdout'],capture_output=True).stdout
# ROM functions: walk ROM from st, assume same order; ROM func size from funcs.csv
import csv
fl={int(r['vrom'],16):int(r['length'],16) for r in csv.DictReader(open(sys.argv[4]))}
# First pass: the ROM offset of each of our functions (same order as in the ROM).
romof={}; byoff={off:name for off,size,name in syms}; o=st
for off,size,name in syms:
    romof[name]=o; o+=fl.get(o,size)
    while o not in fl and struct.unpack('>I',rom[o:o+4])[0]==0: o+=4
o=st; total=0; unchecked=set()
def dis(w,v): return rabbitizer.Instruction(w,vram=v).disassemble()
for off,size,name in syms:
    rs=fl.get(o,size)
    a=[struct.unpack('>I',text[off+i:off+i+4])[0] for i in range(0,size,4)]
    b=[struct.unpack('>I',rom[o+i:o+i+4])[0] for i in range(0,rs,4)]
    # drop trailing nops (alignment padding) from ours
    while len(a)>1 and a[-1]==0 and a[-2]!=0x03E00008: a.pop()
    while len(b)>1 and b[-1]==0 and b[-2]!=0x03E00008: b.pop()
    # Words with a relocation hold an address the linker fills in later, so
    # compare only their opcode/register bits (the low 16 or 26 bits are blank in ours).
    def eq(x,y,i=None):
        k=off+4*i if i is not None else None
        if k in rel26:   # a call: same opcode AND the ROM must call the right function
            if (x>>26)!=(y>>26): return False
            target=((y&0x3FFFFFF)<<2)|0x80000000
            t=rel26[k]
            if t=='.text':   # SN objects: "call .text + offset", the offset is in our instruction
                t=byoff.get((x&0x3FFFFFF)<<2,'.text+0x%x'%((x&0x3FFFFFF)<<2))
            if t in romof: return target==romof[t]+ROMVRAM          # function in this file
            n=gcc2_name(t)
            if n in symaddr: return target==symaddr[n]               # function in another file
            unchecked.add(t); return True                            # unknown name: report it
        if k in rel16: return (x>>16)==(y>>16)
        return x==y or ((x>>26)==3 and (y>>26)==3)
    ok=len(a)==len(b) and all(eq(x,y,i) for i,(x,y) in enumerate(zip(a,b)))
    total+=not ok
    print('%-28s rom %06x  ours %3d words, rom %3d words  %s'%(name,o,len(a),len(b),'MATCH' if ok else 'DIFF'))
    if not ok and '-q' not in sys.argv:
        for i in range(max(len(a),len(b))):
            x=a[i] if i<len(a) else None; y=b[i] if i<len(b) else None
            print('   %s %-34s | %-34s'%(' ' if x is not None and y is not None and eq(x,y,i) else '*', dis(x,0) if x is not None else '', dis(y,0) if y is not None else ''))
    o+=rs
    while o in fl and False: pass
    # skip padding nops between ROM functions
    while o not in fl and struct.unpack('>I',rom[o:o+4])[0]==0: o+=4
print('functions not matching:',total)
if unchecked: print('calls NOT checked (name not in the symbol file):',', '.join(sorted(unchecked)))
