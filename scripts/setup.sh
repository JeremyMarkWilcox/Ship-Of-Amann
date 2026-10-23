#!/bin/bash
# One-time setup, run in WSL/Linux from the checkout:
#   bash scripts/setup.sh [<your ROM>] [<gcc-2.95.2.tar.gz>]
# Checks the host tools, the ROM (US Rev 1 only; copied here as baserom.us.z64 in .z64 byte order), the
# compiler download (sha256, unpacked to tools/gcc-2.95.2), the Python packages (a venv at .venv; made and
# filled from requirements.txt if missing), the libreultra submodule, and makes the function list the checks
# need (build/funcs.csv) from the ROM. Either argument can be left out once its file is in place.
# Nothing is downloaded by this script except, if you let it create the venv, the free Python packages
# from PyPI. Everything it writes is git-ignored. Stops at the first problem with a clear message.
set -e
export AIDYN_SETUP=1
. "$(dirname "$0")/env.sh"
ROMIN=$1; GCCTGZ=$2
fail() { echo; echo "SETUP FAILED: $*"; exit 1; }

echo "== host tools"
for t in python3 rsync flock cmp sha1sum sha256sum tar mips-linux-gnu-as mips-linux-gnu-ld mips-linux-gnu-objcopy mips-linux-gnu-objdump; do
  command -v $t > /dev/null || fail "$t not found (Ubuntu: sudo apt install binutils-mips-linux-gnu rsync util-linux diffutils python3 python3-venv)"
done
python3 -c 'import sys; sys.exit(0 if sys.version_info >= (3, 10) else 1)' || fail "python3 >= 3.10 needed, found $(python3 --version)"
echo "   ok: $(mips-linux-gnu-as --version | head -1); $(python3 --version)"

echo "== ROM (Aidyn Chronicles, US Rev 1)"
if [ -n "$ROMIN" ]; then
  [ -f "$ROMIN" ] || fail "$ROMIN not found"
  python3 "$CHECKOUT/scripts/setup/check_rom.py" "$ROMIN" "$ROM" || fail "the ROM was not accepted (above)"
fi
[ -f "$ROM" ] || fail "no ROM at $ROM. Run: bash scripts/setup.sh <your US Rev 1 ROM> [<gcc-2.95.2.tar.gz>]"
python3 "$CHECKOUT/scripts/setup/check_rom.py" "$ROM" || fail "the ROM at $ROM was not accepted (above)"

echo "== compiler (GCC 2.95.2 from decompals/old-gcc release 0.17; tools/README.md)"
GDIR=${AIDYN_TOOLS:-$CHECKOUT/tools}/gcc-2.95.2
if [ -n "$GCCTGZ" ]; then
  [ -f "$GCCTGZ" ] || fail "$GCCTGZ not found"
  want=23da2192d39a6b829e8c5a26a1c8d211c4aa24849b71da088bc9a76e2e7ab781
  have=$(sha256sum "$GCCTGZ" | cut -d' ' -f1)
  [ "$have" = "$want" ] || fail "sha256 of $GCCTGZ is $have, expected $want (gcc-2.95.2.tar.gz from decompals/old-gcc release 0.17)"
  mkdir -p "$GDIR"; tar -xzf "$GCCTGZ" -C "$GDIR"
  echo "   unpacked to $GDIR"
fi
for f in gcc cc1plus cpp; do
  [ -x "$GDIR/$f" ] || fail "$GDIR/$f missing. Run: bash scripts/setup.sh [<rom>] <gcc-2.95.2.tar.gz>  (tools/README.md says where to get it)"
done
out=$(echo 'int x;' | "$GDIR/cpp" - 2>&1) || fail "the compiler does not run here: $out
   It is a 32-bit x86 Linux program (static): it needs an x86-64 Linux kernel with 32-bit support (WSL2 Ubuntu has it)."
echo "   ok: $GDIR (gcc $("$GDIR/gcc" -dumpversion 2>/dev/null || echo 2.95.2))"

echo "== Python packages (splat, spimdisasm, rabbitizer) in $VENV"
if [ ! -f "$VENV/bin/activate" ]; then
  echo "   no venv there: creating it and installing requirements.txt from PyPI (needs network)"
  python3 -m venv "$VENV" || fail "python3 -m venv failed (Ubuntu: sudo apt install python3-venv)"
  "$VENV/bin/pip" install -q -r "$CHECKOUT/requirements.txt" || fail "pip install -r requirements.txt failed"
fi
. "$VENV/bin/activate"
python3 "$CHECKOUT/scripts/setup/check_pkgs.py" "$CHECKOUT/requirements.txt" || fail "Python packages (fix: $VENV/bin/pip install -r requirements.txt)"

echo "== libreultra headers (ultra/ submodule)"
[ -f "$CHECKOUT/ultra/include/2.0I/PR/gbi.h" ] || fail "ultra/include is empty. Run: git submodule update --init   (n64decomp/libreultra)"
echo "   ok: $(git -C "$CHECKOUT" submodule status -- ultra 2>/dev/null | awk '{print $1}')"

echo "== function list"
bash "$CHECKOUT/scripts/setup/make_funcs.sh" || fail "function list"

echo
echo "SETUP OK. Next:"
echo "  bash scripts/eg291_all.sh    every finished file compiles and matches (last line RESULT: OK)"
echo "  bash scripts/build_rom.sh    the whole ROM (last line IDENTICAL ROM; result in build/rom.z64)"
