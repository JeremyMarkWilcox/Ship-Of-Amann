#!/bin/bash
# Compile a C or C++ file with GCC 2.95.2 (decompals/old-gcc release 0.17, with cc1plus; the
# game's compiler family) and compare each function with the ROM. GCCV=2.91.66 selects EGCS 1.1.2.
#   F=<path under src/, no .cpp>  or  SRC=<file.c|file.cpp> (an experiment file anywhere)
#   START=<ROM hex of the file's first function>   FLAGS=<extra flags>   Q=-q (summary only)
#   ASM=gas  use the old GNU assembler instead of the SN-style one (modern-asn64.py)
# The 32-bit compiler can't read /mnt/d, so sources and headers are copied to this
# checkout's work folder ($WORK, see env.sh) first. The object is $WORK/match/<name>.gcc<ver>.o
set -e
. "$(dirname "$0")/env.sh"
V=${GCCV:-2.95.2}; G=$TOOLS/gcc-$V
[ -x $G/gcc ] && [ -x $G/cc1plus ] || { echo "eg291.sh: compiler missing in $G (run: bash scripts/setup.sh <rom> <gcc-2.95.2.tar.gz>; see tools/README.md)"; exit 1; }
T=$WORK/tree
# The copy of the sources the compiler reads. scripts/compile_all.sh makes it once (EG291_PREP=1) and
# then compiles many files at the same time with EG291_TREE_READY=1, so they share it.
if [ "$EG291_TREE_READY" != 1 ]; then
[ -d $MAIN/ultra/include ] || { echo "eg291.sh: ultra/include missing: the libreultra submodule is empty (git submodule update --init)"; exit 1; }
rm -rf $T; mkdir -p $T/ultra
cp -r $R/src $R/include $T/; cp -r $MAIN/ultra/include $T/ultra/
# libreultra's gbi.h has a bare "ERROR!! gSPInsertMatrix ..." line under F3DEX_GBI_2x; Nintendo's
# header wraps it in the macro, so it only fails when the macro is used. Do the same in our copy.
sed -i 's/^ERROR!! gSPInsertMatrix is no longer supported\.$/#define gSPInsertMatrix(pkt, where, num) ERROR!! gSPInsertMatrix is no longer supported./' $T/ultra/include/2.0I/PR/gbi.h
# ...and the rest of the F3DEX2 details 2.0I's gbi.h lacks (geometry bits, gDma2p, lights, lookat)
python3 $R/scripts/patch_gbi.py $T/ultra/include/2.0I/PR/gbi.h
python3 $R/scripts/patch_gbi_extra.py $T/ultra/include/2.0I/PR/gbi.h
fi
[ "$EG291_PREP" = 1 ] && exit 0
if [ -n "$F" ]; then SRCF=$T/src/$F.cpp; else SRCF=$T/$(basename "${SRC:?set SRC or F}"); cp "$SRC" $SRCF; fi
# parked functions (INCLUDE_ROM in include/include_rom.h): the ROM's own bytes, made from the ROM
python3 $R/scripts/parked_rom.py $ROM $SRCF $T/parked
N=$(basename $SRCF); N=${N%.*}; mkdir -p $WORK/match; O=$WORK/match/$N.gcc$V.o
rm -f $O ${O%.o}.s   # never compare or link a stale object after a failed compile (strict check)
INC="-I$T/include -I$T/ultra/include/2.0I -I$T/ultra/include/2.0I/PR -DGAME_VERSION=VER_01_02_16 -DF3DEX_GBI_2 -DF3DEX_GBI_2x -D_FINALROM -DTARGET_N64 -D_MIPS_SZINT=32 -D_MIPS_SZLONG=32 -D_MIPS_SZPTR=32"
# -DF3DEX_GBI_2x: gbi.h only uses the F3DEX2 command layouts (gSPSegment, SetOtherMode, G_MTX
# flags) with it; the ROM's display lists are F3DEX2.
# The game's flags (see CLAUDE.md "THE COMPILER"); -meb: the N64 is big-endian.
BASE="-meb -G 0 -fno-PIC -mno-abicalls -mgp32 -mfp32 -mcpu=4300 -mips2 -O2 -msplit-addresses -fno-exceptions -funsigned-char -fstrict-aliasing -fno-rtti -fno-weak"
# -funsigned-char: "char" is 0..255 in this game (lbu, not lb; also in the original makefile).
# -fstrict-aliasing: GCC 2.95/2.95.1 had it on at -O2 (2.95.2 turned it off). Needed by
# AllocAllocQueueItem (store order); the other files match with or without it.
# -fno-rtti: the ROM's vtables have no type-info entry (slot 0 is 0); all 195 functions match with it.
# -fno-weak: compiler-made destructors go to .text (after the file's functions) and vtables to
# .rodata (after its constants), as in the ROM, instead of .gnu.linkonce sections.
# GCC 2.95 rejects the headers' anonymous structs in unions; -fpermissive makes that a warning (C++ only).
case "$SRCF" in *.cpp) BASE="$BASE -fpermissive";; esac
cd $T
if [ "$ASM" = gas ]; then   # an old GNU as (not provided) at $G/as
  [ -x $G/as ] || { echo "ASM=gas needs an old GNU as at $G/as"; exit 1; }
  COMPILER_PATH=$G $G/gcc -B$G/ -c $BASE $INC $FLAGS $SRCF -o $O
else                        # default: SN-style assembly (li.s from rodata, nop after float compares)
  COMPILER_PATH=$G $G/gcc -B$G/ -S $BASE $INC $FLAGS $SRCF -o ${O%.o}.s
  # SN's asn64 puts the code of GCC's divide-by-zero "break 7" in the low field (0x000001CD)
  sed -i 's/^\tbreak\t7$/\tbreak\t0,7/' ${O%.o}.s
  # GCC 2.95 names local labels $L18; modern-asn64 turns jump-table entries (.word $L18) into
  # .L18 (SN's style), so rename the labels themselves to .L too, or the table can't link
  sed -i 's/\$L\([0-9]\)/.L\1/g' ${O%.o}.s
  # a nop between a float compare and its branch, also when a label sits between them (SN does)
  python3 $R/scripts/fix_fpu_nop.py ${O%.o}.s
  python3 $ASN64 mips-linux-gnu-as -G0 -EB -mabi=32 -march=vr4300 -o $O ${O%.o}.s
fi
# parked functions WITH constants ("// PARKED:" comments): the ROM's bytes replace their code
python3 $R/scripts/parked_patch.py $ROM $SRCF $O || exit 1
SYMS=$R/symbol_addrs.rev1.txt python3 $R/scripts/fcmp.py $ROM $O ${START:?set START=romhex} $FUNCS $Q
