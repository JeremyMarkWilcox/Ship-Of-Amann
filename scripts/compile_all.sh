#!/bin/bash
# Compile every finished file (the "// BUILD:" list, scripts/done_list.py) with scripts/eg291.sh, several at the
# same time: AIDYN_JOBS at once (default 6; WSL has 16 cores, shared by all sessions). The sources are copied
# for the compiler once (EG291_PREP), and every compile reads that copy (EG291_TREE_READY).
#   bash compile_all.sh <outdir> [<earlier outdir>]
#     writes <outdir>/<name>.cmp (eg291.sh's output), <name>.rc (its exit code) and <name>.o (the object),
#     and <outdir>/inputs.md5: a checksum of everything a compile reads (src/, include/, scripts/, ultra's
#     headers, the function list). If <earlier outdir> has the same checksum (e.g. eg291_all.sh just compiled
#     these same sources), its results are copied instead of compiling again.
# eg291_all.sh and build_rom.sh call it, then read the results in the list's order, so their output is as before.
. "$(dirname "$0")/env.sh"
OUT=${1:?usage: compile_all.sh <outdir> [<earlier outdir>]}; PREV=$2
mkdir -p "$OUT"; rm -f "$OUT"/*.cmp "$OUT"/*.rc "$OUT"/*.o "$OUT"/inputs.md5
SUM=$( (cd $R && find src include scripts -type f -not -path '*/__pycache__/*' | sort | xargs md5sum; cd $MAIN && find ultra/include -type f | sort | xargs md5sum; md5sum $FUNCS) | md5sum | cut -d' ' -f1)
if [ -n "$PREV" ] && [ "$(cat "$PREV"/inputs.md5 2>/dev/null)" = "$SUM" ]; then
  cp "$PREV"/*.cmp "$PREV"/*.rc "$OUT"/; cp "$PREV"/*.o "$OUT"/ 2>/dev/null
  echo "$SUM" > "$OUT"/inputs.md5
  echo "compile_all.sh: same sources as $PREV, its compile results are reused"
  exit 0
fi
DONE=$(python3 $R/scripts/done_list.py $R/src)
# the results are named by file name, so two finished files may not share one
dup=$(for d in $DONE; do r=${d#*:}; s=${r%%:*}; basename $s; done | sort | uniq -d)
[ -n "$dup" ] && { echo "compile_all.sh: two finished files share a name: $dup"; exit 1; }
EG291_PREP=1 bash $R/scripts/eg291.sh || { echo "compile_all.sh: setting up the source copy failed"; exit 1; }
export EG291_TREE_READY=1
for d in $DONE; do echo $d; done | xargs -P ${AIDYN_JOBS:-6} -I{} bash -c '
  d={}; rest=${d#*:}; src=${rest%%:*}; start=${rest##*:}; n=$(basename $src)
  F=$src START=$start Q=-q bash "$0"/scripts/eg291.sh > "$1"/$n.cmp 2>&1; echo $? > "$1"/$n.rc
  if [ -s "$2"/match/$n.gcc2.95.2.o ]; then cp "$2"/match/$n.gcc2.95.2.o "$1"/$n.o; fi' "$R" "$OUT" "$WORK"
echo "$SUM" > "$OUT"/inputs.md5
