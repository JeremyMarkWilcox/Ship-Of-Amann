#!/bin/bash
# Make the function list (build/funcs.csv, or $AIDYN_FUNCS): where each function of the game's code starts
# and how long it is. fcmp.py cuts the ROM into functions with it, and objsyms.py reads outside addresses
# with it. spimdisasm finds the function borders in the code segment (ROM 0x3300-0xCDAB0, RAM 0x80002700);
# the very first function (SaveParty::Init at ROM 0x32F0, 4 instructions) sits before that start and is
# added by hand. Made from the user's ROM at setup time, never in git.
# The list must be the one the project was matched with, so its checksum is compared (spimdisasm 1.42.4);
# another spimdisasm version may cut some functions differently, which only changes how eg291 reports them.
set -e
. "$(dirname "$0")/../env.sh"
command -v spimdisasm > /dev/null || { echo "spimdisasm is not in the venv ($VENV): pip install -r requirements.txt"; exit 1; }
S=$WORK/spim; rm -rf "$S"; mkdir -p "$S" "$(dirname "$FUNCS")"
spimdisasm singleFileDisasm "$ROM" "$S/aidyn" --start 0x3300 --end 0xCDAB0 --vram 0x80002700 \
  --function-info "$S/raw.csv" > "$S/log.txt" 2>&1 || { tail -5 "$S/log.txt"; echo "spimdisasm failed"; exit 1; }
{ head -1 "$S/raw.csv"; echo "0x0032F0,0x800026F0,SaveParty_Init,,0x10,,,,,"; tail -n +2 "$S/raw.csv"; } > "$FUNCS"
n=$(( $(wc -l < "$FUNCS") - 1 )); sum=$(md5sum "$FUNCS" | cut -d' ' -f1)
if [ "$sum" = eb05cd153b830654f22c8db85661675a ]; then
  echo "   ok: $n functions in $FUNCS"
else
  echo "   WARNING: $FUNCS has $n functions, md5 $sum; expected eb05cd153b830654f22c8db85661675a (3807 functions, spimdisasm 1.42.4)."
  echo "   Some function borders may differ, so eg291's per-function report can be off; the ROM build is not affected."
fi
