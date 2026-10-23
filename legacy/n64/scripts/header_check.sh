#!/bin/bash
# Check that every header in include/ compiles on its own with the game's compiler and flags (GCC 2.95.2,
# as in eg291.sh). Each is included twice, so its include guard (#pragma once) is tested too. Finished
# files only compile the headers they include, so a header nobody includes yet can break silently until
# a helper first uses it.
#   bash scripts/header_check.sh            every header
#   bash scripts/header_check.sh <name.h>.. only these (paths under include/)
# Prints one FAIL line per header with its first error; the last line is "HEADERS: OK (<n>)" or
# "HEADERS: <f> of <n> FAIL". AIDYN_JOBS headers at once (default 6).
. "$(dirname "$0")/env.sh"
EG291_PREP=1 bash $R/scripts/eg291.sh >/dev/null || { echo "HEADERS: eg291.sh could not prepare the tree"; exit 1; }
T=$WORK/tree; H=$WORK/headers; rm -rf $H; mkdir -p $H
G=$TOOLS/gcc-2.95.2
# eg291.sh's language flags (no code is made, so the code flags don't matter)
FL="-meb -G 0 -mips2 -O2 -fno-exceptions -funsigned-char -fno-rtti -fno-weak -fpermissive -fsyntax-only -S -o /dev/null"   # -S -o /dev/null: GCC 2.95 would still call an assembler after -fsyntax-only
FL="$FL -I$T/include -I$T/ultra/include/2.0I -I$T/ultra/include/2.0I/PR -DGAME_VERSION=VER_01_02_16"
FL="$FL -DF3DEX_GBI_2 -DF3DEX_GBI_2x -D_FINALROM -DTARGET_N64 -D_MIPS_SZINT=32 -D_MIPS_SZLONG=32 -D_MIPS_SZPTR=32"
if [ $# -gt 0 ]; then printf '%s\n' "$@"; else (cd $T/include && find . -name '*.h' | sed 's|^\./||' | sort); fi > $H/list
export T H G FL
xargs -P ${AIDYN_JOBS:-6} -I{} bash -c '
  h={}; n=$(echo "$h" | tr / _); printf "#include \"%s\"\n#include \"%s\"\n" "$h" "$h" > $H/$n.cpp   # twice: the include guard must work too
  cd $T && COMPILER_PATH=$G $G/gcc -B$G/ $FL $H/$n.cpp > $H/$n.err 2>&1 \
    || echo "FAIL $h: $(grep -v -m1 "In file included\|^ *from\|At top level\|In function\|: warning: " $H/$n.err | sed "s|$T/include/||")"' < $H/list | sort > $H/fails
cat $H/fails
N=$(wc -l < $H/list); F=$(wc -l < $H/fails)
if [ $F = 0 ]; then echo "HEADERS: OK ($N)"; else echo "HEADERS: $F of $N FAIL"; exit 1; fi
