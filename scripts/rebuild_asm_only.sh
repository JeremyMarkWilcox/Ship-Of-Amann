#!/bin/bash
# Milestone A of the build: rebuild the ROM only from splat's output (asm + binary pieces),
# without any of our C++ files, and check it is byte-identical to the ROM.
# Everything happens in $WORK/rebuild_asm (see env.sh; nothing in git).
set -e
. "$(dirname "$0")/env.sh"
W=$WORK/rebuild_asm
rm -rf $W; mkdir -p $W; cd $W
cp $R/aidyn_chronicles.rev1.yaml .
python3 $R/scripts/make_splat_syms.py $R/symbol_addrs.rev1.txt $R/scripts/decompiled_names.txt symbol_addrs.rev1.txt
ln -s $ROM baserom.us.z64
python -m splat split aidyn_chronicles.rev1.yaml > split.log 2>&1 || { tail -20 split.log; exit 1; }
echo "split: $(find asm -name '*.s' | wc -l) asm files, $(find assets -type f | wc -l) binary pieces"
python3 $R/scripts/fix_splat_asm.py asm undefined_syms_auto.rev1.txt undefined_funcs_auto.rev1.txt
AS="mips-linux-gnu-as -EB -mabi=32 -march=vr4300 -G0 -no-pad-sections -Iinclude"  # -no-pad-sections: GNU as would round each file up to 16 bytes
n=0
for s in $(find asm -name '*.s'); do
  mkdir -p build/$(dirname $s)
  $AS $s -o build/$s.o 2> build/as.err || { echo "as failed: $s"; grep -v Warning build/as.err | head -5; exit 1; }
  n=$((n+1))
done
for b in $(find assets -type f); do mkdir -p build/$(dirname $b); mips-linux-gnu-objcopy -I binary -O elf32-tradbigmips -B mips $b build/$b.o; done
echo "assembled $n files"
mips-linux-gnu-ld -T aidyn_chronicles_rev1.ld -T undefined_syms_auto.rev1.txt -T undefined_funcs_auto.rev1.txt \
   -Map build/rom.map --no-check-sections -o build/rom.elf 2> build/ld.err || { echo "link failed"; head -20 build/ld.err; exit 1; }
mips-linux-gnu-objcopy -O binary --pad-to=0x2000000 --gap-fill=0x00 build/rom.elf build/rom.z64
sha1sum build/rom.z64 baserom.us.z64
if cmp -s build/rom.z64 baserom.us.z64; then echo "IDENTICAL ROM"; else echo "differs:"; cmp -l build/rom.z64 baserom.us.z64 | head -5; cmp -l build/rom.z64 baserom.us.z64 | wc -l; fi
