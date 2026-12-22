#!/bin/bash
# Linux g++ check of the whole game, then the data check (Claude's test setup on Jeremy's PC; see HANDOFF.md).
#   tools/port/linux_check/build.sh [files.txt]   compile what is out of date (all of src/, or the listed files)
#   tools/port/linux_check/build.sh --link        link and run the check (needs baserom.us.z64 in the repo root)
#   tools/port/linux_check/build.sh --syntax      syntax-check the Windows-only program files (main, debug window, draw)
#   then: cd $HOME/lt && ./check --boot <frames> .  boot the game and run <frames> retraces (log: stderr and
#                                                    $HOME/lt/logs/ship-of-amann-port.txt; a crash prints a backtrace:
#                                                    pipe it through c++filt). PRESS="120:8000,300:1000" presses
#                                                    port 1's buttons (hex N64 bits: A 8000, Start 1000) for 5 reads.
#                                                    FILTER2D=crisp|smooth|sharp sets the 2D filter (stage F; crisp is the default).
#                                                    WIDE=1 makes the picture wide, as for a 16:9 window (stage H).
#   then: cd $HOME/lt && ./check --script <file> .   a scripted run (include/port/script.h), e.g.
#                                                    tools/port/scripts/new-game.txt; exit code 0 if it passed.
#   ./check --story-point|--try|--load-save|--play-here <frames> . <its arguments>: the program's lead-ins, built as it
#                                                    builds them (include/port/launch.h), then <frames> retraces.
#   Every run goes frame by frame as the program's (include/port/run_frame.h: a frame is the turbo's retraces).
# Objects go to $HOME/objs (the session home; it is recreated each session). Compiling stops starting new files
# after ~150 s so one call fits in a shell call's time limit: run it again until it says "left 0".
# After editing a shared header, run it with FORCE=1 to recompile everything.
set -u
REPO="$(cd "$(dirname "$0")/../../.." && pwd)"
OBJS="$HOME/objs"; LT="$HOME/lt"
FLAGS="-std=c++20 -w -fpermissive -funsigned-char -Iinclude -Ilibultraship/include -Iport -DGAME_VERSION=VER_01_02_16 -DF3DEX_GBI_2 -DGBI_FLOATS"
cd "$REPO"; mkdir -p "$OBJS" "$LT"
obj() { echo "$OBJS/$(echo "$1" | tr / _).o"; }
if [ "${1:-}" = "--syntax" ]; then
  # The program's Windows-only files (they need libultraship's headers): syntax only, with the header-only
  # libraries from the Windows build's vcpkg folder and _deps (so build/dev44 must have been configured).
  V=build/vcpkg/installed/x64-windows-static/include
  for f in port/main.cpp port/debug_window.cpp port/gfx_draw.cpp port/pad_bind.cpp; do
    g++ $FLAGS -Ilibultraship/src -I$V -Ibuild/dev44/_deps/imgui-src -Ibuild/dev44/_deps/threadpool-src/include -Ibuild/dev44/_deps/stb \
        -DNOMINMAX -fsyntax-only "$f" && echo "ok $f" || echo "FAILED $f"
  done
  exit 0
fi
if [ "${1:-}" = "--link" ]; then
  for f in port/check_data.cpp port/check_borg.cpp port/check_sched.cpp port/check_contpak.cpp port/check_gfx.cpp port/check_audio.cpp port/check_setup.cpp; do g++ $FLAGS -c "$f" -o "$OBJS/$(basename "$f" .cpp).o" || exit 1; done
  g++ $FLAGS tools/port/linux_check/main.cpp tools/port/linux_check/lus_stubs.cpp "$OBJS/check_data.o" "$OBJS/check_borg.o" "$OBJS/check_sched.o" "$OBJS/check_contpak.o" "$OBJS/check_gfx.o" "$OBJS/check_audio.o" "$OBJS/check_setup.o" \
      $(find src -name "*.cpp" | while read f; do obj "$f"; done) -no-pie -rdynamic -Wl,--unresolved-symbols=ignore-all \
      -o "$LT/check" || exit 1
  [ -f "$LT/baserom.us.z64" ] || cp baserom.us.z64 "$LT/"
  cd "$LT" && ./check .
  exit $?
fi
list="${1:-}"; [ -z "$list" ] && { find src -name "*.cpp" > "$OBJS/srcs.txt"; list="$OBJS/srcs.txt"; }
# FORCE=1: throw every object away first, so a run cut short by the shell's timeout can be finished by a plain call
# (the "left" test goes by file times: an old object newer than its source looks fresh; N7a: 99 stale objects, built
# without -DGBI_FLOATS, gave struct layouts that differed between files and a crash)
[ -n "${FORCE:-}" ] && rm -f "$OBJS"/*.o "$OBJS"/*.err
end=$((SECONDS+150)); todo=()
while read f; do o=$(obj "$f"); [ -z "${FORCE:-}" ] && [ -f "$o" ] && [ "$o" -nt "$f" ] && continue; todo+=("$f"); done < "$list"
echo "to compile: ${#todo[@]}"
i=0
for f in "${todo[@]}"; do
  [ $SECONDS -ge $end ] && break
  { g++ $FLAGS -c "$f" -o "$(obj "$f")" 2> "$(obj "$f").err" || echo "FAILED $f"; } &
  i=$((i+1)); [ $((i % $(nproc))) -eq 0 ] && wait
done; wait
left=0; while read f; do o=$(obj "$f"); { [ -f "$o" ] && [ "$o" -nt "$f" ]; } || left=$((left+1)); done < "$list"
echo "left $left"
