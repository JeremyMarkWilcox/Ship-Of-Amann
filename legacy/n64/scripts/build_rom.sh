#!/bin/bash
# Milestone B of the build: rebuild the Rev 1 ROM with OUR compiled C++ files in place of
# splat's asm for every finished file, and check it is byte-identical to baserom.us.z64.
#   1. compile each finished src/ file (GCC 2.95.2, scripts/eg291.sh)
#   2. its constants (.rodata) are found in the ROM (scripts/objrodata.py); the data block
#      is cut there so our .rodata can be linked into exactly that slot
#   3. split the ROM with splat (asm + binary pieces), small asm fixes, assemble
#   4. swap our objects into the linker script instead of splat's asm/bin for those ranges
#   5. scripts/objsyms.py writes the addresses that connect our objects and the asm
#   6. link, make the ROM, compare
# Runs on the Linux side in $WORK/rebuild (see env.sh; nothing in git).
set -e
# Any stop (an error, or set -e) ends with one clear line "BUILD FAILED: <step> (exit N)", so a run
# always ends with either IDENTICAL ROM or BUILD FAILED, never with nothing.
STEP="setup"
trap 'rc=$?; [ $rc -ne 0 ] && echo "BUILD FAILED: $STEP (exit $rc)"' EXIT
. "$(dirname "$0")/env.sh"
W=$WORK/rebuild
# Finished files say so themselves with a line  "// BUILD: <yaml file name> <ROM hex of the first function>"
# (no central list, so helpers working in parallel don't edit the same line).
DONE=$(python3 $R/scripts/done_list.py $R/src)

rm -rf $W; mkdir -p $W/build/src; cd $W
cp $R/aidyn_chronicles.rev1.yaml .
STEP="symbol file check (scripts/check_syms_notes.py)"
python3 $R/scripts/check_syms_notes.py $R/symbol_addrs.rev1.txt
STEP="symbol file for splat"
python3 $R/scripts/make_splat_syms.py $R/symbol_addrs.rev1.txt $R/scripts/decompiled_names.txt symbol_addrs.rev1.txt
ln -s $ROM baserom.us.z64

# 1+2: compile, and find where each file's constants go
STEP="compile our files (eg291.sh)"
RODATA=""; ITEMS=""   # ITEMS: <splat name>:<object name>:<ROM start> for every object we swap in
# all at once (several in parallel): build/src/<name>.cmp, .rc and .o; eg291_all.sh's results ($WORK/all) are
# reused when they were made from exactly these sources (compile_all.sh checks)
bash $R/scripts/compile_all.sh $W/build/src $WORK/all
for d in $DONE; do
  rest=${d#*:}; src=${rest%%:*}; start=${rest##*:}; n=$(basename $src)
  [ "$(cat build/src/$n.rc 2>/dev/null)" = 0 ] || { tail -5 build/src/$n.cmp; echo "COMPILE FAILED: $src"; exit 1; }
  [ -s build/src/$n.o ] || { echo "COMPILE FAILED: $src (no object file)"; exit 1; }
  if grep -q " DIFF$" build/src/$n.cmp; then
    if [ "$MODDED" = 1 ]; then echo "MODDED: $src: $(grep -c ' DIFF$' build/src/$n.cmp) function(s) differ from the original"
    else grep " DIFF$" build/src/$n.cmp; echo "DIFF: $src does not match yet"; exit 1; fi
  fi
  ITEMS="$ITEMS ${d%%:*}:$n:$start"
done
# MODDED=1 (docs/MODDING.md): build whatever the sources compile to. Each file keeps the slot its original
# had in the ROM (code and constants), known from the last identical build (build/layout.txt).
LAYOUT=$CHECKOUT/build/layout.txt; MODSYMS=""
if [ "$MODDED" = 1 ]; then
  STEP="MODDED: the layout of an identical build"
  [ -f $LAYOUT ] || { echo "MODDED=1 needs the layout of an identical build ($LAYOUT): run build_rom.sh once without MODDED first"; exit 1; }
  STEP="MODDED: check every file against its slot (mod_layout.py plan)"
  python3 $R/scripts/mod_layout.py plan $LAYOUT "$ITEMS" > build/mod_plan.txt || { cat build/mod_plan.txt; exit 1; }
  RODATA=$(awk '$1=="rodata"{printf " %s:%s:%s", $2, $3, $4}' build/mod_plan.txt)
  export MODSYMS="--layout $LAYOUT --syms $R/symbol_addrs.rev1.txt"
fi
# where each file's constants are (objrodata.py, into build/src/<name>.ro), AIDYN_JOBS files at once; parked
# attempts (PARKED_ATTEMPT): jump-table words pointing into the dropped attempt get the ROM's (attempt_rodata.py)
STEP="find our constants in the ROM (objrodata.py, attempt_rodata.py)"
if [ "$MODDED" != 1 ]; then   # (MODDED: the slots come from the layout, see above)
for it in $ITEMS; do rest=${it#*:}; echo "${rest%%:*} ${rest##*:}"; done | xargs -P ${AIDYN_JOBS:-6} -n 2 bash -c '
  set -e; r=$(python3 "$0"/scripts/objrodata.py baserom.us.z64 build/src/$1.o $2); echo "$r" > build/src/$1.ro
  if [ -n "$r" ]; then python3 "$0"/scripts/attempt_rodata.py baserom.us.z64 build/src/$1.o ${r% *}; fi' "$R"
for it in $ITEMS; do
  rest=${it#*:}; n=${rest%%:*}; r=$(cat build/src/$n.ro)
  if [ -n "$r" ]; then RODATA="$RODATA $n:${r% *}:${r#* }"; fi
done
fi
# 1b (optional): the game's three libgcc pieces (64-bit division), built from GCC's libgcc2.c with the
# original SN toolchain, as prebuilt objects in $TOOLS/libgcc (not provided). Used when present;
# otherwise those three functions stay as splat's asm from the ROM, and the ROM is identical either way.
for item in udivdi3:udivdi3:b4820 os/divdi3:divdi3:caca0 os/umoddi3:umoddi3:cb4e0; do
  splat=${item%%:*}; rest=${item#*:}; lib=${rest%%:*}; start=${rest##*:}; n=libgcc_$lib
  [ -e $TOOLS/libgcc/$lib.o ] || { echo "note: no $TOOLS/libgcc/$lib.o (optional), $splat stays asm from the ROM"; continue; }
  # SN's tools name the constants section .rdata; the link script wants .rodata
  mips-linux-gnu-objcopy --rename-section .rdata=.rodata $TOOLS/libgcc/$lib.o build/src/$n.o
  python3 $R/scripts/fcmp.py baserom.us.z64 build/src/$n.o $start $FUNCS -q > build/src/$n.cmp
  grep -q " DIFF$" build/src/$n.cmp && { echo "libgcc $lib does not match:"; cat build/src/$n.cmp; exit 1; }
  r=$(python3 $R/scripts/objrodata.py baserom.us.z64 build/src/$n.o $start)
  [ -n "$r" ] && RODATA="$RODATA $n:${r% *}:${r#* }"
  ITEMS="$ITEMS $splat:$n:$start"
done
# the exact Rev 1 addresses our objects use go into splat's symbol file too, so both sides agree
STEP="address lists (objsyms.py, syms_clash.py, fix_data_syms.py)"
# (objsyms.py for each object, AIDYN_JOBS at once)
LISTS=""
for it in $ITEMS; do rest=${it#*:}; LISTS="$LISTS build/src/${rest%%:*}.syms.ld"; done
for it in $ITEMS; do
  rest=${it#*:}; n=${rest%%:*}; start=${rest##*:}
  ro=$(echo "$RODATA" | tr ' ' '\n' | grep "^$n:" | cut -d: -f2)   # where our .rodata sits, if any
  echo "$n $start${ro:+ $ro}"   # (no trailing space: xargs -L would join the next line on)
done | xargs -P ${AIDYN_JOBS:-6} -L 1 bash -c '
  python3 "$0"/scripts/objsyms.py $MODSYMS baserom.us.z64 build/src/$2.o $3 "$1" symbol_addrs.rev1.txt $4 > build/src/$2.syms.ld' "$R" "$FUNCS"
# two objects that disagree on a symbol's address = a wrong call or variable in some source file
python3 $R/scripts/syms_clash.py $LISTS || exit 1
python3 $R/scripts/fix_data_syms.py symbol_addrs.rev1.txt $LISTS
# cut the data block: a "bin" piece for each file's constants, and one for what follows
[ -n "$RODATA" ] && python3 - "$RODATA" <<'PY'
import sys, re
y = open('aidyn_chronicles.rev1.yaml', encoding='utf-8').read().split('\n')
add = []
for item in sys.argv[1].split():
    n, rom, size = item.split(':'); rom, size = int(rom, 16), int(size, 16)
    add += [(rom, f'    - [0x{rom:x}, "bin", rodata_{n}]  # constants of src {n} (build_rom.sh)'),
            (rom + size, f'    - [0x{rom+size:x}, "bin", RAM_DAT_after_{n}]')]
i = next(k for k, l in enumerate(y) if '"bin",RAM_DAT]' in l)
starts = {int(re.search(r'0x([0-9a-fA-F]+)', l).group(1), 16) for l in y if l.strip().startswith('- [0x')}
def at(rom): return next((k for k, l in enumerate(y) if l.strip().startswith('- [0x') and int(re.search(r'0x([0-9a-fA-F]+)', l).group(1), 16) == rom), None)
for rom, line in sorted(add, reverse=True):
    if rom not in starts: y.insert(i + 1, line); starts.add(rom)
    elif 'rodata_' in line:
        # a file's constants start exactly where the data block (or the piece after another file's constants)
        # starts: that piece IS the slot, so it gets the slot's name and our .rodata is linked there
        k = at(rom)
        if k is not None and re.search(r'RAM_DAT(_after_\w+)?\]', y[k]): y[k] = line
# keep the code segment's subsegments sorted: re-sort the block after RAM_DAT
j = i + 1
while j < len(y) and y[j].strip().startswith('- [0x'): j += 1
blk = sorted(y[i:j], key=lambda l: int(re.search(r'0x([0-9a-fA-F]+)', l).group(1), 16))
y[i:j] = blk
open('aidyn_chronicles.rev1.yaml', 'w', encoding='utf-8', newline='\n').write('\n'.join(y))
print('data block cut for:', sys.argv[1].strip())
PY

# 3: split and assemble
STEP="splat split (see split.log)"
python -m splat split aidyn_chronicles.rev1.yaml > split.log 2>&1 || { tail -20 split.log; exit 1; }
# splat's warnings about the symbol file (overlapping symbols, wrong rom addresses): there are none since a7d86c72,
# so show any new one (the build goes on; the ROM is not affected, only splat's asm names)
grep -A1 "^WARNING\|^Warning: User" split.log | grep -v "^--" | sed 's/^/splat: /' || true
python3 $R/scripts/fix_splat_asm.py asm undefined_syms_auto.rev1.txt undefined_funcs_auto.rev1.txt
STEP="assemble splat asm"
AS="mips-linux-gnu-as -EB -mabi=32 -march=vr4300 -G0 -no-pad-sections -Iinclude"
# (AIDYN_JOBS files at once; each keeps its own error file)
find asm -name '*.s' | xargs -P ${AIDYN_JOBS:-6} -I{} bash -c 'mkdir -p build/$(dirname {})
  $0 {} -o build/{}.o 2> build/{}.err || { echo "as failed: {}"; grep -v Warning build/{}.err | head -5; exit 1; }' "$AS"
find assets -type f | xargs -P ${AIDYN_JOBS:-6} -I{} bash -c 'mkdir -p build/$(dirname {})
  mips-linux-gnu-objcopy -I binary -O elf32-tradbigmips -B mips {} build/{}.o'

# 4+5: swap in our objects, write the connecting addresses
LDEXTRA=""; cp aidyn_chronicles_rev1.ld build/rom.ld
for it in $ITEMS; do
  splat=${it%%:*}; rest=${it#*:}; n=${rest%%:*}
  grep -q "build/asm/$splat.s.o(.text)" build/rom.ld || { echo "no asm piece $splat in the linker script"; exit 1; }
  sed -i "s#build/asm/$splat.s.o(.text)#build/src/$n.o(.text)#" build/rom.ld
  # SN's linker padded each libgcc object to 16 bytes (zero words after the function)
  case $n in libgcc_*) sed -i "s#build/src/$n.o(.text);#build/src/$n.o(.text); . = ALIGN(0x10);#" build/rom.ld;; esac
  # the asm piece's (empty) data-section lines would still load it, with its function names
  sed -i "\#build/asm/$splat.s.o(\.\(data\|rodata\|bss\))#d" build/rom.ld
  if grep -q "build/assets/rodata_$n.bin.o(.data)" build/rom.ld; then
    sed -i "s#build/assets/rodata_$n.bin.o(.data)#build/src/$n.o(.rodata)#" build/rom.ld
  fi
  if [ "$MODDED" = 1 ]; then   # the file fills its original slot exactly: pad code and constants up to the slot's end
    pad=$(awk -v n=$n '$1=="pad" && $2==n {print $3, $4}' build/mod_plan.txt)
    if [ -n "$pad" ]; then
      te=${pad% *}; re=${pad#* }
      sed -i "s#build/src/$n.o(.text);#build/src/$n.o(.text); . = 0x$te;#" build/rom.ld
      [ "$re" != - ] && sed -i "s#build/src/$n.o(.rodata)#build/src/$n.o(.rodata); . = 0x$re#" build/rom.ld
    fi
  fi
  LDEXTRA="$LDEXTRA -T build/src/$n.syms.ld"
  echo "using our $n for $splat ($(grep -c ' MATCH$' build/src/$n.cmp) functions match)"
done

STEP="link"
# 6: link and compare. Our address lists come last so they win over splat's
# (whose data addresses are partly still v1.0).
mips-linux-gnu-ld -T build/rom.ld -T undefined_syms_auto.rev1.txt -T undefined_funcs_auto.rev1.txt $LDEXTRA \
   -Map build/rom.map --no-check-sections -o build/rom.elf 2> build/ld.err || { echo "link failed"; head -20 build/ld.err; exit 1; }
mips-linux-gnu-objcopy -O binary --pad-to=0x2000000 --gap-fill=0x00 build/rom.elf build/rom.z64
sha1sum build/rom.z64 baserom.us.z64
STEP="compare with baserom.us.z64"
if [ "$MODDED" = 1 ]; then
  nd=$(cmp -l build/rom.z64 baserom.us.z64 | wc -l)
  STEP="header checksum (n64crc.py)"
  python3 $R/scripts/n64crc.py build/rom.z64 --fix
  echo "MODDED ROM built: $nd byte(s) differ from the original (header checksum recomputed; not an identical ROM)"
elif cmp -s build/rom.z64 baserom.us.z64; then
  echo "IDENTICAL ROM (with our C++ files built in)"
  # remember this layout (each file's slot, every function's address) for MODDED builds (docs/MODDING.md)
  STEP="write the layout (mod_layout.py)"
  mkdir -p $CHECKOUT/build
  python3 $R/scripts/mod_layout.py write $CHECKOUT/build/layout.txt $R/aidyn_chronicles.rev1.yaml $FUNCS "$ITEMS" "$RODATA"
else echo "differs:"; cmp -l build/rom.z64 baserom.us.z64 | wc -l; exit 1; fi

# the finished ROM for the user: build/rom.z64 in the checkout (the build itself ran in $W)
STEP="copy the ROM to $CHECKOUT/build/rom.z64"
mkdir -p $CHECKOUT/build && cp build/rom.z64 $CHECKOUT/build/rom.z64 && echo "ROM written to $CHECKOUT/build/rom.z64"
