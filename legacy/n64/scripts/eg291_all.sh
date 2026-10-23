#!/bin/bash
# Compare every finished source file with the ROM, function by function (scripts/eg291.sh).
# Finished files are the ones with a "// BUILD:" line (see scripts/done_list.py).
# Exits 1 if any finished file doesn't compile or has a DIFF (a file that fails to compile
# shows no functions at all, so the TOTAL alone can look fine: found by research).
. "$(dirname "$0")/env.sh"
DONE=$(python3 $R/scripts/done_list.py $R/src)
# compile them all first, several at once (scripts/compile_all.sh), then report in the list's order
OUT=$WORK/all; bash $R/scripts/compile_all.sh $OUT || exit 1
total=0; ok=0; broken=""; diffs=""
for d in $DONE; do
  rest=${d#*:}; src=${rest%%:*}; start=${rest##*:}
  out=$(cat $OUT/$(basename $src).cmp 2>/dev/null)
  echo "== $src"
  echo "$out" | grep -E " MATCH$| DIFF$" | sed -E 's/ +rom [0-9a-f]+ +ours/ /'
  echo "$out" | grep -iE "error|failed" | grep -v warning | head -5
  n=$(echo "$out" | grep -cE " MATCH$| DIFF$")
  if [ "$n" = 0 ]; then
    broken="$broken $src"
    echo "COMPILE FAILED: $src (no functions compared). Last lines:"; echo "$out" | tail -3
  fi
  [ "$(echo "$out" | grep -c " DIFF$")" != 0 ] && diffs="$diffs $src"
  ok=$((ok + $(echo "$out" | grep -c " MATCH$"))); total=$((total + n))
done
parked=$(grep -hE "^\s*INCLUDE_ROM\(|^\s*//\s*PARKED:" $(for d in $DONE; do r=${d#*:}; echo $R/src/${r%%:*}.cpp; done) 2>/dev/null | wc -l)
# the headline counts our own C++ separately from parked functions (built from the ROM's bytes)
# every header compiles on its own (scripts/header_check.sh, about 3 s): shown, not yet part of the verdict
bash $R/scripts/header_check.sh 2>&1 | grep -E "^FAIL|^HEADERS"
note=""; [ -n "$broken" ] && note=" -- NOT COMPLETE: $(echo $broken | wc -w) finished file(s) do not compile"
echo "TOTAL: $ok of $total functions byte-identical: $((ok - parked)) matched in C++ + $parked parked (built from the ROM)$note"
# the last line is the verdict (strict check): RESULT: OK or RESULT: FAILED (...)
if [ -n "$broken" ] || [ -n "$diffs" ]; then
  echo "RESULT: FAILED ($( [ -n "$broken" ] && echo -n "COMPILE FAILED:$broken" )$( [ -n "$broken" ] && [ -n "$diffs" ] && echo -n "; " )$( [ -n "$diffs" ] && echo -n "DIFF in:$diffs" ))"
  exit 1
fi
echo "RESULT: OK (every finished file compiles and matches)"
