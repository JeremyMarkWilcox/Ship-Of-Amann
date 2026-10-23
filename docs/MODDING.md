# Changing the code: MODDED builds

The normal build proves that the source compiles to the original game, byte for byte, and stops on any
difference. `MODDED=1` builds whatever the sources compile to instead, within the rules below, and writes a
ROM with a valid header checksum.

## Steps

1. Build once unchanged (README, "Setup, build, check"): `bash scripts/build_rom.sh` must end with
   `IDENTICAL ROM`. Besides checking your setup, this writes `build/layout.txt`: where every file and every
   function sits in the ROM. MODDED builds need it.
2. Edit the code in `src/` (and `include/`).
3. Optional: see what changed against the original, function by function:
   `F=<system>/<Name> START=<rom hex> bash scripts/eg291.sh` (the two values are in the file's `// BUILD:` line).
4. Build:
   ```bash
   MODDED=1 bash scripts/build_rom.sh
   ```
   It prints `MODDED: <file>: N function(s) differ from the original` for every changed file and ends with
   `MODDED ROM built: <n> byte(s) differ from the original (header checksum recomputed)` and
   `ROM written to .../build/rom.z64`.
5. Run `build/rom.z64` in an emulator or on a flash cart. The header checksum (which the console's boot code
   verifies) is recomputed by `scripts/n64crc.py`; most emulators do not check it, real hardware does.

Never share the ROM. Share the source change (a fork or a patch).

## The rules

The game was linked at fixed addresses: every function, every constant and every variable has the address
the original has, and the asset files on the cartridge are found through offsets stored in the ROM. The
MODDED build keeps all of that in place and only lets each source file's contents change:

- **A file keeps its slot.** The code of a file may not grow beyond the size the original file had in the
  ROM (the slot is the whole file, so a function may grow if another in the same file shrinks). A shorter file
  is padded. Functions may move inside their file: callers elsewhere in the game follow them.
- **Constants (`.rodata`: strings, floats, `switch` tables, vtables) keep their slot too.** They may not grow
  beyond the file's original constants, and a file that had no constants cannot gain any.
- **No new global variables.** A modded file cannot define new `.data`/`.bss` variables: there is no free
  RAM slot to give them. Use the game's existing variables (declared in `include/`), or a `const` table (which
  lives in the constants slot).
- **New functions are fine** as long as the file still fits; nothing outside the file calls them unless you
  make it so.
- **Calls into code or data no file used before** (a libultra function, a global the C++ never touched) are
  resolved through `symbol_addrs.rev1.txt`. If the name is missing there, the build stops with
  `objsyms (MODDED): ... name(s) not in symbol_addrs.rev1.txt`: add a line `name = 0x80xxxxxx;` with its address.
- Everything else (the data block, libultra, the assets) is the original's, untouched.

When a rule is broken the build stops before linking with an `ERROR:` line naming the file and the numbers,
for example:
```
ERROR: Entity: its code is 32804 bytes, but the file's slot in the ROM holds 32768 (36 bytes too many): shrink something in this file
```

## How it works (and why the limits)

`build_rom.sh` with `MODDED=1`:

1. compiles every finished file as usual and reports the functions that differ instead of stopping;
2. `scripts/mod_layout.py plan` checks each object's `.text` and `.rodata` against the slots recorded in
   `build/layout.txt` (made by the last identical build: file slots, every function's address, and the
   address of every outside symbol as the ROM's own instructions place it);
3. `scripts/objsyms.py --layout` writes the link addresses by name instead of by position: splat's name for
   each of our functions becomes an alias of the function's own symbol (so callers follow it), symbols our
   objects define are left to the linker, and every other symbol gets the address the identical build found
   for it (or, for a new reference, the symbol file's);
4. the linker script pads each of our objects up to the end of its slot, so nothing after it moves;
5. links, skips the identity check, recomputes the header checksum (`scripts/n64crc.py --fix`) and copies the
   ROM to `build/rom.z64`.

A build that lets files grow would need a different model: all of the game's code and data linked
relocatably (today the data block is binary and every reference into it is an absolute address), and the
cartridge's asset table rewritten whenever the code segment changes size. That is possible but it is a
project of its own; until then the slot rules apply.

## Planned, not there yet

What the tools have today: the mod switch, the per-file slot checks, the name-based link and the header
checksum fix. What a full mod project still needs, in the order we intend to do it:

1. **Patches instead of ROMs.** A script that makes a `.bps` patch from the original ROM and `build/rom.z64`
   (and checks it applies back), and a release step that emits one patch per preset. Mods are then shared
   as patches players apply to their own ROM; ROMs are never shared.
2. **Named flags and presets.** Every change behind a flag (`FIX_...`, `QOL_...`) in one header, `#if`
   blocks in the sources, and presets built from groups of flags: `vanilla` (all off), `fixes`, `enhanced`.
3. **Vanilla stays provable.** With the flags in place, the `vanilla` preset is the normal build and must
   still end with `IDENTICAL ROM`, so no change can leak into the original unnoticed.
4. **Room to grow.** Code that outgrows its file's slot. This needs the link to become relocatable (data by
   name, the data block and libultra shifting as a unit) and the cartridge's asset table rewritten when the
   code segment changes size; or, as a first step, a reserved free area at the end of the code segment
   that grown files spill into. The biggest item; it comes last.

## Keeping the layout current

`build/layout.txt` belongs to the unchanged sources it was made from. After pulling new commits, run an
identical build again before the next MODDED build (put your changes aside with `git stash`, build, `git
stash pop`). A MODDED build refuses a file the layout does not know (a new finished file) and a file whose
ROM start moved.
