# Common paths for the build scripts. Every script starts with:  . "$(dirname "$0")/env.sh"
#
# Everything the build needs sits inside this checkout, unless one of these variables points elsewhere
# (set them in the environment, or in aidyn.local.sh at the checkout's top, which is git-ignored):
#   AIDYN_ROM     the ROM           default baserom.us.z64 here (scripts/setup.sh checks and copies it)
#   AIDYN_TOOLS   the compiler      default tools/ (setup.sh unpacks the user's gcc-2.95.2 download there)
#   AIDYN_VENV    Python venv       default .venv (splat, spimdisasm, rabbitizer: requirements.txt)
#   AIDYN_FUNCS   function list     default build/funcs.csv (made from the ROM by setup.sh)
#   AIDYN_WORK    work folder       default build/work; for a checkout on /mnt/* (a Windows drive seen
#                                   from WSL) ~/.cache/aidyn-build/<checkout name>
#   AIDYN_JOBS    parallel compiles default 6
#   AIDYN_NO_CACHE=1  never mirror a /mnt checkout to the Linux side (see below)
R=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
if [ -z "$AIDYN_SYNCED" ]; then            # the top-level script: $R is the real checkout
  [ -f "$R/aidyn.local.sh" ] && . "$R/aidyn.local.sh"
  export AIDYN_CHECKOUT="$R"
  export AIDYN_ROM="${AIDYN_ROM:-$R/baserom.us.z64}"
  export AIDYN_FUNCS="${AIDYN_FUNCS:-$R/build/funcs.csv}"
  export AIDYN_VENV="${AIDYN_VENV:-$R/.venv}"
  [ -n "$AIDYN_TOOLS" ] && export AIDYN_TOOLS
  if [ "$AIDYN_NO_CACHE" != 1 ] && [[ "$R" == /mnt/* ]]; then
    # The 32-bit compiler can't read files on a Windows drive mounted in WSL (/mnt/*), and WSL reads
    # them about 6x slower anyway, so such a checkout is mirrored to the Linux side (changed files
    # only; git, the venv, build output and ROMs are left out) and the build reads the mirror.
    export AIDYN_WORK="${AIDYN_WORK:-$HOME/.cache/aidyn-build/$(basename "$R")}"
    mkdir -p "$AIDYN_WORK"
    ( flock 9
      rsync -a --delete --exclude .git --exclude /.venv --exclude /build --exclude /.claude \
        --exclude '*.z64' --exclude '*.n64' --exclude '*.v64' --exclude /aidyn.local.sh "$R/" "$AIDYN_WORK/checkout/"
    ) 9> "$AIDYN_WORK/.checkout.lock"
    export AIDYN_MIRROR="$AIDYN_WORK/checkout"
  else
    export AIDYN_WORK="${AIDYN_WORK:-$R/build/work}"
  fi
  export AIDYN_SYNCED=1                    # nested scripts (compile_all.sh -> eg291.sh ...) skip all this
fi
CHECKOUT=$AIDYN_CHECKOUT                   # the real checkout (results for the user go here)
[ -n "$AIDYN_MIRROR" ] && R=$AIDYN_MIRROR  # what the build reads
WORK=$AIDYN_WORK; mkdir -p "$WORK"
MAIN=$R                                    # tools/ and ultra/ are read from the same place as the sources
ROM=$AIDYN_ROM
FUNCS=$AIDYN_FUNCS                         # the ROM's function list (scripts/setup/make_funcs.sh)
TOOLS=${AIDYN_TOOLS:-$MAIN/tools}          # the compiler (tools/README.md)
ASN64=$R/scripts/modern-asn64.py           # SN-style assembler front end (our patched copy)
VENV=$AIDYN_VENV
if [ -f "$VENV/bin/activate" ]; then
  . "$VENV/bin/activate"
elif [ "$AIDYN_SETUP" != 1 ]; then
  echo "env.sh: no Python venv at $VENV (run: bash scripts/setup.sh <rom> <gcc-2.95.2.tar.gz>, or set AIDYN_VENV)"; exit 1
fi
