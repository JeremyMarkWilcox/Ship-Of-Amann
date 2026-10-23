# How the build works

Everything runs in WSL/Linux from the checkout; `scripts/README.md` lists the scripts, `README.md` the setup.
Nothing the build makes goes into git: it all lives in the work folder (`scripts/env.sh`: `build/work/`, or
`~/.cache/aidyn-build/<checkout>/` for a checkout on a Windows drive).

## The compiler and its flags

- **GCC 2.95.2** (decompals/old-gcc release 0.17), the game's compiler family. The tell: the ROM schedules the
  function prologue and epilogue into the body, which only EGCS/2.95-era GCC does. Ruled out by the matching
  work: SN's GCC 2.7.2 and 2.8.1 builds, EGCS 1.1.2 (gcc 2.91.66), GCC 2.95, 2.95.1, 2.95.3 and PsyQ 4.6.
- **Flags** (`scripts/eg291.sh`, each one explained there): `-meb -G 0 -fno-PIC -mno-abicalls -mgp32 -mfp32
  -mcpu=4300 -mips2 -O2 -msplit-addresses -fno-exceptions -funsigned-char -fstrict-aliasing -fno-rtti
  -fno-weak`, plus `-fpermissive` for C++. They are settled; every function matches with them.
- **Assembler:** GCC emits assembly (`-S`); `scripts/modern-asn64.py` (RocketRet's modern-asn64, with small
  changes marked `aidyn:`) rewrites it the way SN's `asn64` did (`li.s` from `.rodata`, a `nop` after float
  compares, `break 0,7`) and runs the system's `mips-linux-gnu-as`. `scripts/fix_fpu_nop.py` adds the
  float-compare `nop` where a label sits between the compare and its branch.
- **libultra headers:** from the `ultra/` submodule (libreultra, 2.0I). The build's copy of `gbi.h` is
  patched to give F3DEX2 commands (`scripts/patch_gbi.py`, `patch_gbi_extra.py`; the game's display lists
  are F3DEX2). Defines: `-DGAME_VERSION=VER_01_02_16 -DF3DEX_GBI_2 -DF3DEX_GBI_2x -D_FINALROM -DTARGET_N64
  -D_MIPS_SZINT=32 -D_MIPS_SZLONG=32 -D_MIPS_SZPTR=32`.

## Comparing one file: `scripts/eg291.sh`

`F=<system>/<Name> START=<rom hex> bash scripts/eg291.sh` copies `src/`, `include/` and the libultra
headers to the work folder's `tree/` (the 32-bit compiler can't read a Windows drive), compiles the file,
assembles it, and `scripts/fcmp.py` compares the object with the ROM function by function: it walks the ROM
from `START` using the function list (`build/funcs.csv`, made by setup with spimdisasm) for each function's
length, and prints `MATCH` or `DIFF` per function with a side-by-side disassembly for a `DIFF`. Calls (`jal`)
are checked too: by position for functions in the same file, by name in `symbol_addrs.rev1.txt` for others.
`Q=-q` gives the summary only.

`scripts/eg291_all.sh` does this for every finished file (`scripts/compile_all.sh` compiles `AIDYN_JOBS` at
once) and ends with `RESULT: OK` or `RESULT: FAILED (...)`; it also runs `scripts/header_check.sh`, which
compiles every header on its own, included twice, so a header nobody includes yet can't break unseen.

A file is **finished** when it carries `// BUILD: <yaml segment name> <rom hex of its first function>` under
its header block (`scripts/done_list.py` collects these lines; there is no central list).

Functions that did not match yet used to be **parked**: `include/include_rom.h` lets a file take a function's
bytes from the ROM (`INCLUDE_ROM`, `scripts/parked_rom.py`) or patch them over a same-size attempt
(`// PARKED:`, `scripts/parked_patch.py`). No function is parked any more; the mechanism stays for future work.

## Rebuilding the ROM: `scripts/build_rom.sh`

1. The symbol file for splat is made from `symbol_addrs.rev1.txt` (`make_splat_syms.py`, after
   `check_syms_notes.py` has checked its notes).
2. Every finished file is compiled (as above); a `DIFF` or compile error stops the build.
3. `objrodata.py` finds where each file's constants (`.rodata`: floats, strings, jump tables) sit in the
   ROM's data block, and the yaml gets a `bin` piece cut out there so our `.rodata` can be linked into exactly
   that slot.
4. splat splits the ROM with `aidyn_chronicles.rev1.yaml`: assembly for code, binary pieces for data, the
   boot code, libultra's data and the cartridge assets. `fix_splat_asm.py` makes small fixes so modern GNU
   `as` gives the original bytes; everything is assembled with `-no-pad-sections`.
5. `objsyms.py` writes, for each of our objects, the addresses that connect it to the rest of the ROM: our
   functions get splat's names; outside symbols get the address read from the ROM's own instructions, so
   the link does not depend on the symbol file's data addresses. `syms_clash.py` stops the build if two
   objects disagree on an address (`SYMBOL CLASH`: a call goes to the wrong function). `fix_data_syms.py`
   keeps splat's symbol file in step with our objects.
6. In the linker script, our objects replace splat's assembly for their segments (`.text`, and `.rodata`
   into the cut slot). With `-fno-weak`, vtables go to the file's `.rodata` and compiler-made destructors to
   `.text`, as in the ROM.
7. Link (`mips-linux-gnu-ld`), `objcopy` to a 32 MiB binary, `sha1sum` both ROMs, `cmp`. The last line is
   `IDENTICAL ROM (with our C++ files built in)` or `BUILD FAILED: <step> (exit N)`; the result is copied to
   `build/rom.z64` in the checkout.

Optional: if `tools/libgcc/{udivdi3,divdi3,umoddi3}.o` exist (the game's libgcc pieces built with the original
SN toolchain, not provided), they are linked in place of those three assembly pieces; otherwise the ROM's own
bytes are used and the ROM is still identical.

`scripts/rebuild_asm_only.sh` rebuilds the ROM from splat's output alone, without any of our C++ (the first
milestone of the project; useful to check the yaml and the tools).

After `IDENTICAL ROM`, `scripts/mod_layout.py write` records the build's layout in `build/layout.txt` (each file's
code and constants slot, every function's address, every outside symbol's address). `MODDED=1 build_rom.sh` builds
changed code against that layout: see `docs/MODDING.md`.

## The Rev 1 mapping

The base project's yaml and symbol file describe the v1.0 ROM. `aidyn_chronicles.rev1.yaml` and
`symbol_addrs.rev1.txt` were made from them (function addresses mapped to Rev 1 function starts, data
addresses shifted where the two builds differ: -0x10 to +0x40 in RAM, +0x40 to +0x270 in the cartridge data)
and are maintained by hand. Symbol-file rules: no `:` inside a note (splat reads `word:` in a comment as a
setting) and exactly one `;` per line; `check_syms_notes.py` names offending lines. The `os/` segments follow
libreultra's source files, so libultra's assembly is split the way Nintendo's library was.

## Addresses

RAM address to ROM offset: `address - 0x80000400 + 0x1000` (the code segment loads at 0x80000400 from ROM
0x1000). The game's code runs from ROM 0x32F0 to 0xCDAB0 (3,807 functions); the data block follows, then the
cartridge data (Borg asset files, databases, strings) from 0xE7260.
