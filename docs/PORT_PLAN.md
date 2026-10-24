# Gwernia Reborn: port plan, stage A2

Stage A2 turns the decomp into a 64-bit Windows program that **compiles, links and opens a window**
on [libultraship](https://github.com/Kenix3/libultraship). It doesn't play yet: assets (A3), the main
loop and saves (A4), graphics (A5) and audio (A6) come next. The full stage list is in the A1 decision doc.

How to use this file: do one task at a time, in order. In CLion, give the AI assistant this prompt:

> Read `docs/PORT_PLAN.md`, the "Rules" section and task **T<n>**. Do task T<n> only. Stop when its
> "Done when" checks pass, then list what you changed and anything you weren't sure about.

Review the changes, build, commit (`A2 T<n>: <short title>`), tick the box, move on.

## Rules (for every task)

1. **Don't change what the game does.** A2 is about building, not behaviour. If a fix would change
   gameplay, leave a `// PORT TODO:` comment instead.
2. **Mark every port change** to game code (`src/`, `include/`) with a short `// PORT:` comment saying why,
   e.g. `// PORT: pointer doesn't fit in u32 on 64-bit`.
3. **Pointers are 64-bit now.** Never store a pointer in `u32`/`s32`; use `uintptr_t` or the pointer type.
   Leave structs that mirror ROM data alone for now (A3 converts them); just note them in the log.
4. **No N64 code paths.** This repo is PC only. Don't add `#ifdef` for N64; the original decomp
   (archived) is the reference for the N64 version.
5. **Small steps.** One kind of fix per batch, so each commit is easy to review.
6. **Ask before deleting** anything that isn't listed in the task.
7. **Keep `docs/port/compile-log.md` updated**: what kinds of errors came up, how they were fixed,
   and what was left for later.

## Tools

- **CLion** with the **Visual Studio 2022 Build Tools**: "Desktop development with C++" workload, MSVC v143
  and a Windows 10/11 SDK. Plus standalone **Git**, **Python 3** and **CMake**.
- Toolchain: **MSVC v143, x64** (CLion's "Visual Studio" toolchain). It's the toolchain libultraship and
  Ship of Harkinian document for Windows. The decomp has a few GNU-only constructs MSVC rejects
  (statement expressions `({ ... })`, case ranges `case 1 ... 5:`, `typeof`, zero-length arrays); task T5
  rewrites them in plain C++, which also keeps the Linux build simple.
- Build on Windows, not WSL.

## Tasks

- [X] **T1. Retire the N64 build**
- [X] **T2. Compile out the matching tricks**
- [X] **T3. Add libultraship and open a window**
- [X] **T4. Switch to libultraship's libultra headers; first game files compile**
- [X] **T5. Compile all of `src/`**
- [X] **T6. Define the missing data**
- [x] **T7. Map or stub the Nintendo library calls; link**

---

### T1. Retire the N64 build

**Why:** the N64 build tools (splat, GCC 2.95, ROM layout and matching scripts) aren't used any more.
Moving them out of the way keeps the repo readable. The archived decomp keeps the originals.

**Do:**
- Create `legacy/n64/` and use `git mv` to move into it: `scripts/` (all of it), `requirements.txt`,
  `docs/BUILD.md`, `docs/MODDING.md`, `tools/README.md`.
- **Keep** `aidyn_chronicles.rev1.yaml` and `symbol_addrs.rev1.txt`, moved to `docs/reference/`. A3 and
  T6 need them (ROM offsets of the asset files and the addresses of the data globals).
- Remove the `ultra` submodule (`.gitmodules` entry and the `ultra/` folder). libultraship replaces it in T4.
- In `.gitignore`, drop the N64-only lines (splat, asm, `.ld`, `undefined_*`, `/tools/*`) and add `/build*/`,
  `/cmake-build-*/` and `/.idea/`. Keep the ROM lines (`*.z64` etc.).
- Rewrite `README.md`: what the project is (a native PC port of *Aidyn Chronicles: The First Mage* built
  from the decomp; players supply their own US Rev 1 ROM; no game data in this repo), the credits from the
  original README (TallGaming, blackgamma7 and the people they thank), and "Building: see docs/PORT_PLAN.md
  for now".
- Fix links in `src/README.md` and `include/README.md` that point at moved files.

**Done when:** the tree has `src/`, `include/`, `docs/`, `legacy/`, `LICENSE`, `README.md`,
`THIRD_PARTY.md`; no file in `src/` or `include/` changed except the README links.

---

### T2. Compile out the matching tricks

**Why:** the decomp contains tricks that only exist to make GCC 2.95 produce the ROM's exact bytes. On PC
they're meaningless, and MIPS register names (`"$4"`) won't compile.

**Do:**
- In `include/typedefs.h`: make `STACK_PAD(var)` expand to nothing (536 uses: `STACK_PAD(x);` becomes an
  empty statement), `IN_REG(reg)` expand to nothing, and `COMPILER_BARRIER()` expand to nothing.
- In `include/include_rom.h`: make `INCLUDE_ROM(...)` and `PARKED_ATTEMPT` expand to nothing
  (no functions are parked now; check with a search for `INCLUDE_ROM(` and `PARKED:` in `src/`).
- Remove the inline `__asm__`/`asm(...)` lines in `src/` (about 21 files; `src/borg/Anim.cpp` has the most).
  They are empty register hints like `__asm__("" : "+r"(x));` and register pins like
  `register u32 flags asm("$4") = ...;` → `u32 flags = ...;`. Keep the surrounding C++ exactly as is.
- Remove `register` keywords that are left (C++17 rejects them).
- Comments that say "written this way to match the original" can stay.

**Done when:** a search for `asm(`, `__asm__` and `"$` in `src/` and `include/` finds nothing; the
diff only removes tricks, never changes logic.

---

### T3. Add libultraship and open a window

**Why:** prove the toolchain and libultraship work before any game code is involved.

**Do:**
- Add libultraship as a git submodule at `libultraship/`, pinned to its latest tagged release.
- Write a top-level `CMakeLists.txt` (C++20, C17, x64) that builds libultraship and an executable
  `gwernia-reborn` from `port/main.cpp`. Use the CMake of a libultraship port as the model:
  [Starship](https://github.com/HarbourMasters/Starship) or
  [SpaghettiKart](https://github.com/HarbourMasters/SpaghettiKart).
- `port/main.cpp`: start libultraship with a window titled "Gwernia Reborn", run an empty frame loop,
  shut down cleanly.
- Add a short "Building" section to `README.md`: prerequisites (above), open the folder in CLion, pick the
  Visual Studio (MSVC v143) x64 toolchain, build `gwernia-reborn`.

**Done when:** it builds on Windows and opens an empty libultraship window that closes cleanly.

---

### T4. Switch to libultraship's libultra headers; first game files compile

**Why:** the game's headers include the N64 SDK headers from the removed `ultra/` folder
(`include/typedefs.h` includes `../ultra/include/2.0I/ultra64.h` and `PR/sched.h`). libultraship has its own
libultra headers and an F3DEX2 GBI with 64-bit-safe display-list commands.

**Do:**
- Point `include/typedefs.h` at libultraship's libultra headers (check how Starship or SpaghettiKart include
  them). Select the F3DEX2 GBI (`F3DEX_GBI_2`).
- The game's `OSScTask` has `startTime`/`totalTime` fields (see the comment in `typedefs.h`); if
  libultraship's scheduler types differ, add a small `include/port/sched_compat.h` with the game's version.
- Add a CMake target `aidyn` (static library) and start it with a few files that need little:
  `src/lib/CRC.cpp`, `CRCTable.cpp`, `Quicksort.cpp`, `String.cpp`, `StringDecrypt.cpp`, `LZ01.cpp`, `LZB.cpp`,
  `src/engine/Random.cpp`, `src/engine/Math.cpp`. Link it into `gwernia-reborn`.
- Start `docs/port/compile-log.md`.

**Done when:** those files compile with no errors, and the window from T3 still opens.

---

### T5. Compile all of `src/`

**Why:** find every piece of 1999-era or 32-bit-only C++ and fix it in batches.

**Do:**
- Add every `.cpp` in `src/` **except** `src/**/globals/` (those are T6) to the `aidyn` target. Use
  `file(GLOB_RECURSE)` with an exclude, or an explicit list; your call.
- Build with "keep going" and sort the errors by kind in the compile log. Fix one kind at a time, one
  commit per kind. Expected kinds:
  - old C++ (missing return types, `for`-scope, implicit conversions, string literals to `char*`)
  - pointers cast to `u32`/`s32` (use `uintptr_t`; Rule 3)
  - display-list helpers that write `words.w0`/`w1` by hand (`borg/Image.cpp`, `engine/Gfx.cpp`,
    `engine/PlaneObj.cpp`): switch to libultraship's GBI macros where possible, else note for A5
  - GNU extensions MSVC rejects: statement expressions `({ ... })` (5), case ranges (5), `typeof`,
    zero-length arrays `[0]` (about 100; most become flexible-array or `[1]`-style members, check each)
- Don't fix link errors yet (T6, T7). Don't touch the Borg loaders' data layout (A3).

**Done when:** every file in `src/` (outside `globals/`) compiles; the log lists what kinds came up and
what was left for A3/A5.

---

### T6. Define the missing data

**Why:** on N64 many globals live in the ROM's data block, which was never turned into C++. The
`globals/` folders hold definitions waiting for their real file. On PC, the linker needs all of them.

**Do:**
- Add the `src/**/globals/*.cpp` files (68 files) to the build. Fix compile errors as in T5.
- Link. For each remaining undefined **data** symbol, add a definition in `src/port/data_placeholders.cpp`,
  zero-initialised, with a `// PORT TODO(A3): initial values from the ROM` comment. Use the type from the
  header that declares it; its N64 address is in `docs/reference/symbol_addrs.rev1.txt`.
- List the placeholders by system in the compile log. A3 fills in the real values (tables, strings) by reading
  them from the player's ROM or writing them as C++.

**Done when:** no undefined data symbols remain; only Nintendo library functions are missing.

---

### T7. Map or stub the Nintendo library calls; link

**Why:** about 45 `os*` functions, 13 `gu*` maths functions, the audio library (`al*`) and a few C helpers
came from the ROM as assembly. Each needs libultraship's version or a stub.

**Do:**
- For each undefined function: use libultraship's implementation if it has one (many `gu*` and some `os*`).
  Otherwise add a stub in `port/ultra_stubs.cpp` that logs its name once and returns a safe value.
- Group the stubs by what replaces them later: threads and messages (A4), controller (A4), Controller Pak
  `osPfs*` (A4), video and RSP tasks (A5), audio `al*` and `osAi*` (A6).
- Keep `main.cpp` as in T3: the game doesn't run yet. Optionally call one pure function (for example a CRC)
  to prove the game library is linked.

**Done when:** `gwernia-reborn` links with the whole game library, opens the window, and the stub list
in the compile log shows which stage replaces each one. **That's the end of A2.**

---

## Stage A3: data

**Goal:** every piece of game data comes out of the player's ROM in the shape the PC code expects: the
14,585 asset files (Borg), the database and string tables, and the ~220 global tables the N64 kept in its
data block. **Done when** a check mode (`gwernia-reborn --check-data`) loads and converts all of it without an
error and its spot checks match the real game. Nothing is drawn or played yet: that's A4 (main loop), A5
(graphics) and A6 (audio).

**Status: done** (2026-10-24). `--check-data` runs 168 checks in about 4 s: the ROM, the heap, the data block, every
database and table, and all 14,585 Borg files, with no errors and no leaks. What later stages inherit is listed under
"A3 result" below.

**How we work now:** Claude writes the code and checks it with g++ on the Linux side of your PC; Jeremy builds
on Windows (`build/dev44`, command line with MSVC 14.44) and runs the check mode. Claude reads
`build/dev44/build-log.txt` and the check report directly.

### What the ROM holds (US Rev 1)

| Kind | Where | How the game reads it | What A3 must do |
|---|---|---|---|
| Asset files (Borg types 1–13) | listing 0x1F89C50 (14,585 entries), files from 0xE7260; 96% LZB-compressed | `getBorgItem` → `decompressBorg` (RomCopy + unpack) → the type's `func_a` (offsets to pointers) → `func_b` | convert each file from N64 layout (big-endian, 32-bit offsets) into the runtime structs, between unpacking and `func_a` |
| Database and string tables | 15 blocks after the Borg files (EntityDB, ItemDB, strings, cinematic text...) | ~20 `ROMCOPYS` calls copy records straight into structs | byte-swap each record after it's copied |
| The data block | ROM 0xCDAB0–0xE7260 (N64 0x800CCEB0–0x800E6660) | was part of the program on the N64 | fill the ~220 `TODO(A3)` definitions at start-up |

### Decisions

- **Read the ROM at run time; ship no game data.** The ROM is loaded into memory at start-up and checked
  against SHA-1 `f80e135e7e962308f51bb9f7600b25213549c688`. Nothing from it is written into the source.
  (An `.o2r` extraction for mods comes later, reusing the same converters.)
- **Convert at load time, in one place per kind.** Asset converters sit at the single point every asset passes
  through; the game's own loaders and free functions stay as they are.
- **The runtime structs are the ones in `include/`.** Converters read the file bytes by offset (the tables in
  `docs/formats/`) and write the runtime struct; no big-endian copies of the structs are needed.
- **Leave what Fast3D reads in N64 byte order alone.** Fast3D reads texture pixels and palettes byte by byte
  in N64 order, so texture data is not converted. Vertices, matrices, display lists, numbers and offsets are.
- **Display lists in model files:** each 8-byte N64 command becomes one libultraship `Gfx` (16 bytes on PC);
  segment addresses (0x0A, 0x0B, 0x0C, 0x0E) stay segment addresses, resolved by Fast3D at draw time.
- **The game heap gets a large arena.** The game's own heap code is kept, on a 256 MB block (PC structs are
  bigger than the N64's), so its allocation behaviour and memory monitor still work.
- **The data block is loaded as an image.** The 104 KB block is read from the ROM once; each `TODO(A3)` global
  is filled from it with a converter for its type. Pointers in it are translated: to the PC address of the
  global they point at, or into the image itself (strings).

### Tasks

- [x] **D1. The ROM.** `port/rom.cpp`: find the ROM (`--rom <path>`, else `baserom.us.z64` next to the exe or
  in the working folder), load it, check its SHA-1, explain clearly if it's missing or wrong. `osPiStartDma`
  copies from it (address = ROM offset; the `0xB0000000` cartridge bit is masked off). `RomCopy::Copy` copies
  at once on PC (no worker thread). *Check:* the report shows the ROM's internal name.
- [x] **D2. The game heap.** Start-up sets up the game's heap on a 256 MB arena with its own init code.
  *Check:* HALLOC and HFREE round-trip in the report; the memory monitor shows the arena.
- [x] **D3. The check mode.** `gwernia-reborn --check-data`: no window; runs every check, writes
  `logs/check-data.txt`, prints a summary, exits non-zero on failure. Later tasks add their checks to it.
- [x] **D4. The data block.** A script (`tools/port/gen_data_table.py`) lists every `TODO(A3)` global with its
  N64 address and type; start-up fills them from the data-block image. Per-type converters for the ~70 types
  (most are plain numbers); a pointer map for the pointer fields. Remove each `TODO(A3)` comment as it's filled.
  *Check:* known tables match the ROM (experience table, potion prices, the Controller Pak character set,
  map lists).
- [x] **D5. Database and string tables.** Byte-swap after each `ROMCOPYS` of a record (EntityDB, ItemDB,
  WeaponDB, ArmorDB, SpellDB, ShopDB, ChestDB, DialogEntityDB, the string tables, cinematic text, game-state
  funnel, audio keys, camp ambushes, journal, theatre). *Check:* every database loads; names and stats of a
  few known items, spells and monsters are right.
- [x] **D6. The asset pipeline.** A conversion hook in `getBorgItem`/`decompressBorg` with one converter per
  type, and a sweep check: load and free every file of a type through the game's own `getBorgItem`, with
  sanity checks (counts, offsets inside the file, pointers inside the block) and a leak check (heap back to
  where it started). *Done with the lights converter (type 4) as the first, so the sweep runs for real.*
- [x] **D7. Pictures** (type 8, 560 files): `src/port/borg/convert_b8.cpp`.
- [x] **D8. Textures** (type 1, 2,183 files): `src/port/borg/convert_b1.cpp`; pixels de-interleaved from TMEM order
  (confirm on screen in A5).
- [x] **D9. Samples** (type 11, 149 files): `src/port/borg/convert_b11.cpp`. Wave data kept in N64 order: **A6's
  synthesizer must read 16-bit samples big-endian** (8-bit samples are signed).
- [x] **D10. Music** (type 12, 476 files): `src/port/borg/convert_b12.cpp`; the instrument list widened to 8-byte slots.
- [x] **D11. Dialogue** (type 13, 892 files): `src/port/borg/convert_b13.cpp`.
- [x] **D12. Cameras** (type 3, 5 files): `src/port/borg/convert_b3.cpp`.
- [x] **D13. Animations** (type 6, 1,988 files): `src/port/borg/convert_b6.cpp`. (Swapped with animated objects:
  `borg7_func_b` loads an animation, so type 6 must be converted first.)
- [x] **D14. Animated objects** (type 7, 203 files): `src/port/borg/convert_b7.cpp`.
- [x] **D15. Geometry and display lists** (type 2, 5,636 files): `src/port/borg/convert_b2.cpp`. (Swapped with
  models: `borg5_func_b` loads geometry, textures, cameras and lights, so type 2 must be converted first.) **For A5:**
  Fast3D treats an address as segmented only when bit 0 is set: display lists the game builds at run time with
  segment addresses (gSPVertex, gSPDisplayList with 0x0A/0x0E...) will need the same marking.
- [x] **D16. Models** (type 5, 1,402 files): `src/port/borg/convert_b5.cpp`.
- [x] **D17. Maps** (type 9, 584 files): `src/port/borg/convert_b9.cpp`. All 12 used Borg types are converted.
- [x] **D18. Everything.** The full sweep: all 14,585 files and all tables in one run, no errors, no leaks. One pass
  over every file in listing order, each loaded as the game loads its type and freed (0.6 s); `getBorgItem` now
  refuses a type without a converter (CRASH); the unreachable `PORT TODO (A3)` lines are notes.

### A3 result: what later stages inherit

- **Every asset is in its PC layout when the game gets it.** `getBorgItem` → `Port_LoadBorgFile`
  (`src/port/borg_convert.cpp`) unpacks and converts each file; one converter per type in `src/port/borg/`. The
  game's own set-up and free functions are unchanged except where noted in the compile log.
- **For A5 (graphics):**
  - Fast3D treats an address as segmented only when bit 0 is set. Converted display lists mark their segment
    addresses (`| 1`); display lists the game builds at run time with segment addresses need the same.
  - Texture pixels (Borg 1) are de-interleaved from TMEM order by the converter, and `moveBitmap16/32` scroll plain
    rows. Confirm on screen (odd rows of textures).
  - Pixel bytes and palettes keep N64 byte order (Fast3D reads them big-endian). `Vtx`, `Vp`, `Mtx` are native.
- **For A6 (audio):** sample wave data (Borg 11) keeps N64 byte order: the synthesizer must read 16-bit samples
  big-endian; 8-bit samples are signed. Music channel data is read byte by byte (no conversion).
- **For A4 (main loop, saves):** the event flag table and other ROM records are converted at load
  (`src/port/rom_records.cpp`). Save data that stores game structs will need its own byte order and layout decision.
- **Original bugs fixed in A3:** `borg1_free` leaked RGBA32 procedural bitmap copies (D8).
- **Noted for the bug-fix stage:** `Font::SetupBorg8` cuts blank cells to width 0 or 0xFFFF (same on the N64).
- **Unknown or unused data kept as it is:** maps' `someint`/`someInt_2` (not offsets), geometry `unk0x3c` (never
  set), animation track type 0 (none in the ROM). The converters reject what they don't handle, naming the file.

### Already known for A3 (from the compile log)

- `gCloudData` must be filled before clouds run (its end marker).
- The 8 `PORT TODO (A3)` lines in `BorgMain.cpp`/`GameStates.cpp` are exactly the in-place offset-to-pointer
  writes the converters replace. *(Done: all unreachable on the ROM's data; now notes.)*
- `Borgindecies.h` defines four asset names twice with different values (two different assets share a name).
- `SetPointer` in `n64Borg.h` adds the address of the pointer variable, not its value (unused; check before use).
- `Borg6Struct1::borgInd` holds a file number that is later overwritten with a pointer (widened in T5).
