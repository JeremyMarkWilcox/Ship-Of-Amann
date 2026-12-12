# Ship Of Amann: port plan, stage A2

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
  `ship-of-amann` from `port/main.cpp`. Use the CMake of a libultraship port as the model:
  [Starship](https://github.com/HarbourMasters/Starship) or
  [SpaghettiKart](https://github.com/HarbourMasters/SpaghettiKart).
- `port/main.cpp`: start libultraship with a window titled "Ship Of Amann", run an empty frame loop,
  shut down cleanly.
- Add a short "Building" section to `README.md`: prerequisites (above), open the folder in CLion, pick the
  Visual Studio (MSVC v143) x64 toolchain, build `ship-of-amann`.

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
  `src/engine/Random.cpp`, `src/engine/Math.cpp`. Link it into `ship-of-amann`.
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

**Done when:** `ship-of-amann` links with the whole game library, opens the window, and the stub list
in the compile log shows which stage replaces each one. **That's the end of A2.**

---

## Stage A3: data

**Goal:** every piece of game data comes out of the player's ROM in the shape the PC code expects: the
14,585 asset files (Borg), the database and string tables, and the ~220 global tables the N64 kept in its
data block. **Done when** a check mode (`ship-of-amann --check-data`) loads and converts all of it without an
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
- [x] **D3. The check mode.** `ship-of-amann --check-data`: no window; runs every check, writes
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
- **Noted for the bug-fix stage:** `Font::SetupBorg8` cuts blank cells to width 0 or 0xFFFF (same on the N64). Fixed
  for the L and R icons in U37 (2026-11-07).
- **Unknown or unused data kept as it is:** maps' `someint`/`someInt_2` (not offsets), geometry `unk0x3c` (never
  set), animation track type 0 (none in the ROM). The converters reject what they don't handle, naming the file.

### Already known for A3 (from the compile log)

- `gCloudData` must be filled before clouds run (its end marker).
- The 8 `PORT TODO (A3)` lines in `BorgMain.cpp`/`GameStates.cpp` are exactly the in-place offset-to-pointer
  writes the converters replace. *(Done: all unreachable on the ROM's data; now notes.)*
- `Borgindecies.h` defines four asset names twice with different values (two different assets share a name).
- `SetPointer` in `n64Borg.h` adds the address of the pointer variable, not its value (unused; check before use).
- `Borg6Struct1::borgInd` holds a file number that is later overwritten with a pointer (widened in T5).

---

## Stage A4: main loop and saves

**Goal:** the game boots and runs its own main loop on PC, 60 retraces a second, with real controller input, and
saves to a Controller Pak file. Nothing is drawn or heard yet: the game builds its display lists and A5 draws them.

**Done when:**
1. `ship-of-amann` runs `InitProc` to the end on PC, then the app, controller and audio code every retrace; none of
   the A4-group stubs (console, threads, scheduler, controllers, Controller Pak) prints any more.
2. A scripted run (M8) goes region check → Controller Pak check → title → new game → the first map (app state 1),
   and keeps running for a few thousand frames with no CRASH and the heap level steady.
3. The game's pak checks find a Controller Pak; in check mode a save written through the game's own `QuestData` /
   `Controller::` code reads back to identical bytes and passes its CRC; the pak file has the standard 32 KB layout.
4. `--check-data` still passes, with the A4 checks added.

**Status: done** (2026-10-24). On Windows and Linux the game boots, runs its own main loop at 60 retraces a second
with controller input, and saves to a Controller Pak file: `--script tools/port/scripts/new-game.txt` goes from the boot
through the title and the opening to the first map (game state 1 at retrace 3585, the same on both) and passes a save
round trip; `--check-data` runs 247 checks. Nothing is drawn or heard yet (A5, A6). What later stages inherit is under
"A4 result" below. (Done in the order M1, M2, M3, M5, M6, M7, M8, M4, M9: M5 before M4, agreed.)

### What the code does now (found while planning)

- **Boot:** `bootproc` starts `InitProc` as a thread. It sets up the crash thread, `MemoryCheck`, the heap, the PI
  manager, the scheduler, graphics, the audio thread, the controller thread, RomCopy, the Borg listing and the RNG,
  starts the app thread, then spins in `while (1) {}`.
- **Threads:** app (`appProc`: RETRACE builds a frame and sends it as a task; DONE counts it and tests the lens-flare
  depth pixel; PRE_NMI stops sound and video), controller (`Controller::proc`: one read per RETRACE, two every 5th on
  PAL), audio (`audioProc`: one audio list per RETRACE, then waits for its task), crash (waits for a CPU fault).
- **App states:** 5 region check → 3 Controller Pak check (4 if no controller) → 0 intro and title → 1 game;
  2 is the Controller Pak menus.
- **Game speed comes from input reads:** each game state's `delta` is the number of controller inputs queued since
  its last frame, one per 60 Hz retrace. With 60 retraces a second the game runs at the right speed however fast frames
  are built.
- **libultraship's message queues never block:** `osRecvMesg(..., OS_MESG_BLOCK)` returns -1 when the queue is
  empty. The game's `while (true) { osRecvMesg(BLOCK) ... }` thread loops can't run as written. Outside them the game
  only waits in the controller lock (send, then receive on a one-slot queue), which works unchanged on one thread.
- **libultraship already provides** message queues, `osContInit` / `osContGetReadData` (its ControlDeck), `osGetTime`,
  `osMotor*`, a no-op PI manager and the VI calls. Ours (A2 T7 stubs): threads, the scheduler,
  `osContSetCh` / `osContStartQuery` / `osContGetQuery`, all of `osPfs*` ("no pak" for now), `osInitialize` and friends.
- **`MemoryCheck` makes N64 addresses** for the depth buffer and frame buffers (`PORT TODO (A5)`); `video_settings()`
  clears the frame buffer and the lens flare reads the depth buffer, so both need real memory before the game can boot.
- **Saves:** the party, inventory and settings go through the bit stream and the event flags byte by byte (portable).
  `SavePartyHeader` (int, item IDs, name) and `mapFloatDat` (floats, s16) are copied in as raw structs (native byte
  order). The screenshot (`QuestData::TakeSnapshot`) reads the frame buffer: real pixels come with A5.
- From the A2 log: HALLOC/HFREE use the game heap, `new`/`delete` the system allocator (TODO(A4)).

### Decisions

- **Threads become step functions on one thread** (as Ship of Harkinian does). Each thread loop is split into its
  set-up and "handle one message" (`// PORT:`). A PC scheduler (`src/port/sched.cpp`) runs each retrace in a fixed
  order: send RETRACE to its clients, run the controller, app and audio steps, take the tasks they queued and send each
  task's DONE message back. No locks, deterministic, easy to debug. `osCreateThread` only records the thread; the
  init thread runs on the main thread and returns instead of idling; the crash thread isn't run (`CRASH` already goes to
  `Port_GameCrash`).
- **A fixed 60 Hz retrace (NTSC).** The game builds a frame each retrace when it can (its own `taskTicks` rule).
  Other frame rates can be a quality-of-life toggle later.
- **Memory: still an Expansion Pak (8 MB).** The depth buffer and the two frame buffers are real allocations (320×240,
  32-bit, the largest the game uses); the heap stays the D2 arena; `MemoryCheck`'s N64 arithmetic is bypassed on PC.
- **Saves: an emulated Controller Pak.** A 32 KB `.mpk` image in `saves/` next to the exe (like `logs/`), the format
  emulators use, with `osPfs*` implemented over it. The header and map data are stored in N64 byte order (swapped at
  save and load), so a save is byte-identical to the N64's and saves can move between the port and emulators. The
  128 KB layout some emulators use (four paks in one file) can be read too.
- **Display lists in A4 are built and size-checked, then dropped.** The window draws an empty frame. A libultraship
  (ImGui) debug window shows progress: app state, game state, ticker, delta, heap use, input, stubs seen.
- **HALLOC and `new` stay separate, with a guard:** HFREE CRASHes, naming the caller, if a pointer isn't in the game
  arena. The `delete` / HFREE pairs are checked during M5.
- **Not sent or not used:** reset (pre-NMI; closing the window shuts down cleanly), the Transfer Pak (stays "none").
  Rumble through libultraship's `osMotor*` where it covers the game's calls.

### Tasks

- [x] **M1. The PC scheduler and step functions.** `osCreateScheduler` / `osScAddClient` / the command queue for real;
  `appProc`, `Controller::proc` and `audioProc` split into set-up and step. The graphics task is answered with DONE at
  once (A5 draws it), the audio task too (A6). *Check:* check mode with fake clients (message order, DONE replies).
- [x] **M2. Boot on PC.** `InitProc` on the main thread, returning instead of idling; real depth and frame buffers in
  place of `MemoryCheck`'s N64 addresses; `osInitialize` and friends as plain no-ops. `main.cpp`: ROM, data, libultraship,
  boot, then each frame: events → retrace → draw. *Check:* the log shows `appProc_init` finished.
- [x] **M3. Controllers.** `osContSetCh` / `osContStartQuery` / `osContGetQuery` from the ControlDeck; rumble.
  *Check:* `Controller::CheckStatus(0)` is true; presses show in the debug window.
- [x] **M4. The debug window** (see Decisions).
- [x] **M5. Boot to the title.** Run, fix what breaks, log each fix in the compile log. Includes the HALLOC / `new`
  check and guard.
- [x] **M6. The Controller Pak file.** `osPfs*` over the `.mpk` image: ID area, inode table, directory, repair, free
  blocks, find / allocate / delete / read / write. Each write goes to a temp file that then replaces the pak. Reads the
  32 KB and the 128 KB layouts. *Check:* create, write, read and delete through the game's `Controller::` functions;
  the pak's structure and checksums are valid.
- [x] **M7. Save byte order.** The header and map data swapped at save and load (`// PORT:`). *Check:* a constructed
  game state survives save → load → save with identical bytes, and the CRC passes.
- [x] **M8. Scripted run.** `--script <file>`: timed button presses injected at `Controller::ReadInput`, every app and
  game state change logged, exit at the end. The script: title → new game → the first map; if the menus allow it, save
  to the pak and load it back.
- [x] **M9. Wrap-up.** Only A5 / A6 stubs left; docs updated, "A4 result: what later stages inherit" written for A5.

Tested on Linux by Claude: M1, M6, M7 (and the logic of the rest). Needs Jeremy's Windows runs: M2–M5, M8 (the window
and the ControlDeck).

### A4 result: what later stages inherit

- **The game runs on one thread, one retrace per frame.** main.cpp: events, `Port_SchedRetrace(Port_GameScheduler())`
  (the game's threads as step functions, `include/port/threads.h`; the scheduler, `include/port/sched.h`), then
  `window->DrawAndRunGraphicsCommands`. 60 a second (`SetTargetFps(60)`); game speed comes from controller reads,
  one per retrace. Scripts (`include/port/script.h`) and the Linux boot test drive it the same way every time.
- **For A5 (graphics):**
  - The hook: `Port_SchedSetHandlers(sched, gfx, audio)`. Each frame the app thread sends an `M_GFXTASK` whose
    `list.t.data_ptr` is the display list it built (`Graphics::CreateTask`; two lists, `gGfxManager.GfxLists[0/1]`,
    up to 0x6400 commands, Expansion Pak size). Until A5 nothing is set, so the list is dropped and the window draws
    `emptyFrame`. The handler runs before the task's done message goes back (`RunTask`, `src/port/sched.cpp`): drawing
    there is synchronous.
  - Segment addresses: the game's run-time lists use `gSPSegment` / `gSPDisplayList` / `gSPVertex` with segments
    0x0A-0x0E (`src/borg/Anim.cpp`, `osVirtualToPhysical` returns the pointer as it is); Fast3D treats an address as
    segmented only with bit 0 set (A3 note).
  - The frame and depth buffers the game sees are its own block (`MemoryCheck`; 320x240x32-bit each): it clears them
    (`video_settings`), the lens flare reads the depth buffer for the sun's pixel (value 0xFFFC = nothing in front,
    `appProc`'s DONE branch), and `getGfxLastFrame` copies the last frame for the save's screenshot (`PORT TODO (A5)`:
    native pixels now; the texture and the file want N64 order). None of these see what Fast3D draws yet.
  - Resolution: `Graphics::SetGfxMode` / `video_settings` (320x240 16/32-bit, 512x240 16-bit with the Expansion Pak);
    the VI calls are libultraship's (no-ops). `osSpTaskYield` is a stub (the reset path only).
- **For A6 (audio):** the audio thread runs (`audioProc_Step`) and calls `CreateAudioList` each retrace: the stubs
  `alInit`, `alSynAddPlayer`, `alSynAllocVoice` (no voice), `alAudioFrame` (no commands, so no `M_AUDTASK` is sent yet)
  and libultraship's empty `osAiSetNextBuffer` / `osAiGetLength`. The audio task's handler (the same hook) and the
  output buffers are A6's. Sample wave data keeps N64 byte order (A3).
- **Saves:** `saves/controller-pak-1.mpk` next to the exe (`include/port/contpak.h`); a save is N64 bytes on the pak
  (`include/port/save_order.h`). The load menu's screenshot needs A5 (above). The autosaves (stage O) have their own
  pak beside it, `saves/autosave-pak.mpk` (`include/port/autosave.h`).
- **Testing:** `--check-data` (247 checks), `--script` (exit code 0/1), the port log (`logs/ship-of-amann-port.txt`), the
  debug window (F2). On Linux: `tools/port/linux_check/build.sh` (`--link`, `--syntax`), `./check --boot`, `--script`.
- **Port fixes in A4** (64-bit and layout traps; look for more of the same in A5/A6): an unchecked font table lookup
  below ' ' (M3); four sky tables never filled (M5; `tools/port/find_unfilled_globals.py`); N64 struct sizes in offset
  arithmetic (M5, `level * 12`); an N64 pointer slot in file data read as a PC pointer (M5, dialogue actors); shared
  file data overwritten in place (M5, Borg 6 tracks: also an original bug, fixed); a word-wise CRC over byte data
  (M7). **Original bugs fixed:** the Borg 6 re-connect (M5).
- **Not done in A4 (on purpose):** reset (no pre-NMI is sent; closing the window ends the game), the Transfer Pak
  (none), more than one controller port, a `gamecontrollerdb.txt` (SDL's built-in mappings).


---

## Stage A5: graphics

**Goal:** the game's display lists are drawn by libultraship's Fast3D, one game frame per window frame at 60 a
second, with the debug panel on top, and what the game reads back from its own buffers works: the lens flare, the
pause background and the save's screenshot. Nothing is heard yet (A6).

**Done when:**
1. On Windows the title (fly-through and menus), the name entry, the opening cinematic, dialogue, the first map, the
   pause menu and one fight are drawn right: no missing or garbled textures, no wrong colours, moving textures move.
   Judged by Jeremy (who played the game) from script screenshots and live play. F2's panel on top, 60 a second.
2. The display-list walker finds nothing over the scripted runs, on Linux and Windows: no unmarked segment address,
   no unresolved list, no list past its buffer.
3. The lens flare hides behind things; the pause background shows the last frame; a save's screenshot shows in the
   load menu (and is in N64 byte order on the pak).
4. The three video modes work from the options menu (Normal, High Resolution 512x240, 32 Bit Color).
5. `--check-data` passes with the A5 checks; `new-game.txt` passes on both, the same to the retrace.

**Status: done** (2026-10-24), one item open: the lens flare (no sun met yet on screen; its depth read is in and
checked in check mode). On Windows the game is drawn by Fast3D at 60 a second, 4:3: the title, name entry, cinematic,
dialogue, the first map, the pause menu with all its pages, saving and loading through the menus (with the save's
picture), a fight with its results and loot, and all three video modes look right to Jeremy. Six scripts pass on
Linux and Windows with the walker clean; `--check-data` runs 285 checks. Along the way the project was renamed from
Gwernia Reborn to Ship Of Amann. What later stages inherit is under "A5 result" below.

### What the code does now (found while planning)

- **The frame:** `appProc` builds one list per retrace: `StartGfxList` (segment 0 = 0, colour and depth image,
  scissor, viewport), the app state's drawing, `EndList` (black overscan borders, 18/12 pixels; full sync; end).
  `CreateTask` sends it; `taskTicks` allows two frames in flight. Measured over `new-game.txt` on Linux (a throwaway
  walker): a frame on every one of the 4,184 retraces, 10,212 commands on average, at most 14,806 (the list holds
  25,600).
- **Segment addresses at run time:** the only unmarked ones are `borganim_LoadTextureImage`'s texture image and
  palette loads (`SEGMENT_ADDR(0xB/0xC, 0)` in Anim.cpp), about 300,000 in that run, from the title on. Vertices in
  segments 0xA/0xE are all marked (converted lists); no matrix, move-memory or display-list address is unmarked.
  Pause, combat and spells weren't in that run.
- **Depth clears:** `StartDisplay` clears depth by filling the depth buffer as a colour image. Fast3D spots it (colour
  image = depth image): it skips full-screen clears and does partial ones as real depth clears.
- **Read-backs** from the game's own block: the lens flare tests one depth pixel for 0xFFFC (the DONE branch);
  `getGfxLastFrame` copies the last frame for the pause background (`GetSnapshot_`, 320x240 16-bit) and the save
  picture (`TakeSnapshot`). Both are drawn as textures (the save picture is also written to the pak), so both want N64
  byte order. Nothing else touches the frame buffers (the crash screen's CPU drawing isn't used on PC).
- **libultraship 2.0:** `DrawAndRunGraphicsCommands(list)` is a whole frame (GUI, `Run`, GUI end, swap). Fast3D treats
  an address as segmented only with bit 0 set (`SegAddr`). `GfxGetPixelDepth(x, y)` reads the last frame's depth; the
  DX11 and GL backends both give 0xFFFC for a cleared pixel, the game's own test value. `CreateFrameBuffer` /
  `gDPCopyFB` / `ReadFramebufferToCPU` read a frame back as RGBA5551 (the interpreter's members are public through
  `GetInterpreterWeak()`). `G_INVALTEXCACHE` drops a cached texture. `GfxSetNativeDimensions`. F3DEX2 is the default.
- **Traps:** Fast3D caches textures (and palettes) by address, not content: moving textures (`moveBitmap16/32` write
  the other bitmap, then swap), the pause and save pictures, and heap memory reused for a new texture after a free all
  change pixels at an address that may be cached. Fast3D reads every fill colour as RGBA5551: the game's 32-bit-mode
  fills (RGBA8888) come out wrong (black borders turn blue).

### Decisions

- **Draw inside the graphics handler, synchronously** (`port/`, Windows only: it calls `DrawAndRunGraphicsCommands`).
  The task's DONE message, and the lens-flare depth read in it, come after the frame is drawn, as on the N64. On a
  retrace with no frame from the game (rare; logged), main.cpp draws the GUI only.
- **A small wrapper list per frame** (portable code): pending texture invalidations, `gSPDisplayList(game list)`, a
  GPU copy into a "last frame" buffer, end.
- **Resolution:** Fast3D draws at the window's resolution; the game's coordinates are its mode's size (native
  dimensions follow `video_settings`). Fill colours are always packed RGBA5551 on PC (`// PORT:`); the game's colour
  depth bookkeeping stays.
- **Read-backs:** depth through `GfxGetPixelDepth` at the sun's pixel. The last frame is read on demand from the GPU
  copy into the game's own frame-buffer block, so `getGfxLastFrame` runs as it is; its 16/32-bit output is then
  swapped to N64 order (closing A4's `PORT TODO (A5)`). The game's buffer block stays; memory is unchanged.
- **Texture cache:** explicit invalidation where the game writes or frees texture memory (not hashing contents), and a
  debug switch, "clear the texture cache every frame", to spot a missing rule.
- **Vanilla first.** Not in A5 (quality-of-life toggles later): interpolation, widescreen, texture filter choice,
  removing the overscan borders (kept as on the N64 for now; a toggle later), sharper pause and save pictures.
- **Coverage:** one fight in A5; spells and effects get their own test pass later.
- **Fixing libultraship:** a bug in libultraship itself is fixed in our repo (`cmake/patch-libultraship.cmake`:
  exact one-line replacements), applied by CMake to the untouched submodule before it builds, and offered upstream
  to Kenix3/libultraship. Not a fork: a patch is easy to drop once upstream takes the fix (a fork only if patches pile
  up). Game-specific needs stay in the game's code. (Decided with Jeremy, who owns the project, 2026-10-24.)
- **Linux stays draw-less:** stubs for `GfxGetPixelDepth` (0xFFFC, nothing in front) and the frame read (black,
  logged). The checks there work on the lists themselves.

### How we check

- **The walker** (`src/port/gfx_walk.cpp`, portable) follows each frame's list as Fast3D will (segments, nested lists)
  and reports unmarked segment addresses, unresolved lists, bad segments, lists past their buffer, commands per frame,
  colour images other than the frame and depth buffers, texture invalidations. It runs in every `--script` run, on
  Linux and Windows; a finding fails the script.
- **Script screenshots** (G4): `screenshot <name>` writes the game frame to `build\dev44\screens\<name>.png` (Linux:
  logged only). Claude converts and looks at them; Jeremy looks at what stills can't show (motion, the flare, the rate).
- **`--check-data`**: the walker on constructed lists; the wrapper list; a marked texture load; the snapshot's byte
  order from a constructed frame; a moving texture invalidated before it's drawn.

### Tasks

- [x] **G1. The display-list walker.** Runs in scripts on both systems, reports in the port log. *Check:* it reports
  today's 0xB/0xC texture loads (an expected failure), with examples; check mode tests it on constructed lists.
- [x] **G2. Mark run-time segment addresses.** `SEGMENT_ADDR` in Anim.cpp `| 1`, and anything else G1 finds.
  *Check:* the walker is clean on `new-game.txt`.
- [x] **G3. Draw the frame.** The handler (`port/gfx_draw.cpp`), the wrapper list (`src/port/gfx_frame.cpp`),
  main.cpp's GUI-only frame, native dimensions from the mode. With it, the MSVC header and library pin in CMake. *Check (Windows):* the title and the first map appear; F2 on top; 60 a second; the
  script still passes.
- [x] **G3a. Fast3D's tile loads read as blocks** (found in G3: the menu font's i, l, t, I). The libultraship patch
  (Fast3D remembers a block load instead of guessing from sizes), CMake applying it, and a walker count of the tile
  loads an unpatched Fast3D would misread. *Check:* the script passes; on Windows the name entry's letters whole.
- [x] **G3b. A 4:3 picture by default.** libultraship's advanced resolution at 4:3 (pillarboxed) unless the config
  says otherwise: vanilla, and the overscan borders frame the picture as on the N64. *Check:* no box in a wide window.
- [x] **G4. Screenshots.** The `screenshot <name>` script command and F12 during play: the game's picture (no menus
  or debug panel) as `screens/<name>.png` next to the exe, logged with numbers about it (size, mean colour, how much
  is black, how much changed from the last shot). `new-game.txt` takes five: the title, the name entry, the
  cinematic, the dialogue, the map. *Check:* Jeremy looks at them and pastes any that look wrong; Claude reads the
  numbers in the log.
- [x] **G5. Texture cache rules.** Every game-heap free and every in-place pixel write (moving textures; G6 the pause
  and save pictures) queues its memory range; before each frame the program drops the cached textures whose pixels
  or palette lie in one (`port/tex_cache.h`). The debug switch (clear the cache every frame). *Check:* the ranges and
  the switch in check mode; on Windows moving textures move, and the switch changes nothing.
- [x] **G6. Read-backs.** The lens flare through Fast3D's pixel depth; `getGfxLastFrame` from the last-frame copy,
  16/32-bit output in N64 order (`port/gfx_readback.h`). *Check:* `getGfxLastFrame` from a fake frame (check mode);
  `pause.txt`; on Windows the pause background, the load menu's picture, the flare where there is a sun.
- [x] **G7. Video modes.** RGBA5551 fill colours; High Resolution and 32 Bit Color. The options menu offers only
  Normal and High (vanilla), so 32 Bit Color is reached by the debug window's "Video mode (test)" and the script
  command `video`. *Check:* fill colours in both depths (check mode); `video-modes.txt`, screenshots in all three
  modes, the map and the pause menu.
- [x] **G8. Wider coverage.** Scripts for the pause menu, the save menu and one fight; walker clean; screenshots.
  Confirms A3's notes on screen (odd texture rows, palettes, byte order). Fix what breaks. *Done:*
  `menus.txt` (the pause menu's pages, a save and a load through the menu; scripts get their own empty pak);
  `fight.txt` (a fight with a Giant Rat); libultraship fix 3 (texture cache keys with the shape); the pause background
  and the save picture (the game reads the frame buffer it draws next).
- [x] **G9. Wrap-up.** Docs; "A5 result: what later stages inherit".

Order: G1, G2, G3, G3a, G3b, G4, then G5–G8 as the screenshots show the need, then G9. One commit per task, by Jeremy.

### A5 result: what later stages inherit

- **Each game frame is drawn inside the retrace.** The app thread's `M_GFXTASK` goes to `Port_DrawTask`
  (`port/gfx_draw.cpp`, Windows; set with `Port_SchedSetHandlers(sched, Port_DrawTask, nullptr)` in `port/main.cpp`):
  it wraps the game's list (`src/port/gfx_frame.cpp`), gives Fast3D the mode's size, drops changed textures, draws the
  whole window frame (`DrawAndRunGraphicsCommands`), takes a pending screenshot, and only then does the task's done
  message go back, as on the N64. A retrace without a game frame draws the GUI alone (none seen). 60 a second, one
  retrace per frame; 4:3 by default (`gAdvancedResolution`, set when unset).
- **Fast3D and the game's memory:**
  - Segment addresses are marked with bit 0 (`| 1`): converted lists and Anim.cpp's `SEGMENT_ADDR`. New code that
    builds lists with segments must do the same; the walker reports any it misses.
  - Fast3D caches textures by address: every game-heap free and in-place pixel write is reported
    (`Port_TexMemFreed`, `Port_TexMemChanged`, `include/port/tex_cache.h`) and dropped before the next frame. New code
    that writes pixels in place must report them. The F2 switch "clear the texture cache every frame" finds a missing
    report.
  - Fill colours are RGBA5551 in every mode (`PORT_FILL_RGBA5551`).
  - Read-backs: the lens flare's depth (`Port_GfxPixelDepth`), and `getGfxLastFrame` from a copy of
    `FrameBuffers[bufferChoice]`: two copies are kept, one per game frame buffer, as the game reads the buffer it is
    about to draw into (two frames back; `include/port/gfx_readback.h`).
- **libultraship is patched, not forked** (`cmake/patch-libultraship.cmake`, applied at configure, marker
  `/* ship-of-amann fix */`): fix 1 tile loads read as block loads, fix 2 one-row tile loads, fix 3 the texture cache
  key without the texture's shape. All three are worth offering upstream (Kenix3/libultraship). A libultraship update
  that changes the patched code stops the configure and names the fix.
- **For A6 (audio):** the audio side of the same hook is still `nullptr`: the audio thread builds its lists with the
  `al*` stubs (`src/port/ultra_stubs.cpp`: `alInit`, `alSynAddPlayer`, `alAudioFrame`... `osAiSetFrequency`), so no
  `M_AUDTASK` is sent yet. A6 gives `Port_SchedSetHandlers` an audio handler and real `al*` / `osAi*`. Sample data
  keeps N64 byte order (A3). Music and sound can be checked in the same scripts (`fight.txt` has hit sounds, the
  traders' conversation, footsteps, the title music).
- **Testing tools for every later stage:**
  - `--check-data` (285 checks, `port/check_*.cpp`); scripts (`include/port/script.h`): wait, press (sequences like
    `A,A,Z`), hold/release, stick, `walk-to <x> <z>` (steers by the camera), expect and wait-until on app, game, title,
    pause, options, widgets and combat states, screenshot, video, save-test. Scripts use their own empty Controller Pak.
  - Six scripts: `new-game`, `late-skip`, `pause`, `video-modes`, `menus`, `fight` (the first map's route to a Giant
    Rat, through the traders).
  - The display-list walker runs in every script; any finding fails it.
  - Screenshots: `screens/<name>.png` and F12; Claude can view them itself (a contact sheet in
    `build/dev44/claude-view/`, staged and read). The F2 panel: states, player position, combat state, test switches.
  - Linux: `tools/port/linux_check/build.sh` (`--link`, `--syntax`), `./check --boot` / `--script`.
- **Port fixes in A5** (64-bit traps): combat radar blips written as N64 word offsets (`Gui.cpp`), `combatActors`
  read at an N64 offset (`Turn.cpp`). Expect more of the kind in code not run yet (spells, shops, camp, the journal,
  more maps): crash, traceback, fix. **Original bugs fixed:** the damage numbers' bitmap said two mip levels
  (`StatIndicator.cpp`). 2D picture edges rounded to whole N64 pixels (`N64BorgImageDraw`), as the RDP drew them.
- **Not done in A5 (on purpose, or not reached):** the lens flare seen on screen; spells and their effects (their own
  pass); quality-of-life toggles (widescreen, interpolation, texture filter choice, no overscan borders, sharper pause
  and save pictures); the options menu never offering 32 Bit Color and the save keeping the mode as one bit (vanilla:
  for the bug-fix stage).

## Stage A6: audio

**Goal:** the game's music and sound effects play on PC as on the N64, made by the game's own audio code (Audio,
DCM, Sfx, AudioKey, unchanged), with libultra's synthesizer and the RSP's audio microcode replaced by a native
synthesizer. The sound can be checked without ears: logged levels, WAV dumps and check-mode tests.

**Done when:**
1. Music and sounds play in the six scripts and in Jeremy's play, at the right pitch and tempo (Jeremy's ears).
2. No crackle or dropouts in steady play: the log shows 0 underruns after start-up.
3. The options' music and effect volumes work.
4. `--check-data` passes with the synthesizer tests (constructed samples: pitch, level, pan, loops, ends, ramps,
   player timing).
5. A script's WAV dump is the same, bit for bit, on Linux and Windows.

**Status: done** (2026-10-25). The game's music and sounds play on Windows through libultraship's player; to Jeremy
they sound as he remembers them. 313 checks; the six scripts each record their sound and check it is heard; Linux
and Windows make the same sound, bit for bit. What later stages inherit is under "A6 result" below.

### What the code does now (found while planning)

- **The game uses libultra's synthesizer directly**, not its sequence or sound players: `Sfx.cpp` (audio bubbles)
  -> `DCM.cpp` (songs) -> `Audio.cpp` (32 voices) -> `alSyn*`. The calls: `alInit`, `alClose`, `alHeapInit`,
  `alHeapAlloc`, `alSynAddPlayer`, `alSynRemovePlayer`, `alSynAllocVoice`, `alSynStartVoiceParams`,
  `alSynStopVoice`, `alSynSetPitch`, `alSynSetVol`, `alSynSetPan`, `alAudioFrame`; `osAiSetFrequency`,
  `osAiSetNextBuffer`, `osAiGetLength`. Never `alSynSetFxMix`; every voice starts with fxMix 0.
- **Raw PCM only** (no ADPCM): 16-bit samples big-endian, and the game's own 8-bit type (`AL_RAW8_WAVE`; `dmaProc`
  widens it). The synthesizer in the ROM is a libultra modified for it (ROM 0xC4210-0xC8490, asm).
- **Two players**, `DCM::VoiceHandler` and `soundVoiceHandler`, each returning 1000 us: called about every 44
  samples. **DCM's tempo is counted in these calls** (`tickLength = 125000 / (t * 50) - 1`).
- The game reads the synthesizer's voice record (`PVoice_s`: `decoder.sample`, `decoder.loop.count`) to notice an
  ended sample, and writes `decoder.sample` before a start (DCM's sample-position command).
- **Output pacing:** each frame the game makes `(736 - queued + 80) & ~15` samples, at least 736, from
  `osAiGetLength`. On the N64 that balanced at 59.83 retraces a second (about 737 samples a frame); at 60.00 Hz a
  frame uses 735, so 736 always overproduces.
- **On PC so far:** every `al*` is a stub (no voice), libultraship's `osAiGetLength` / `osAiSetNextBuffer` are
  empty, no `M_AUDTASK` is sent; the audio handler is `nullptr`.
- **libultraship 2.0:** an `Audio` component (already made in `port/main.cpp`) with WASAPI, SDL and Null players;
  `AudioPlayerPlayFrame(buf, len)` (interleaved s16 stereo), `AudioPlayerBuffered()` (frames queued). WASAPI
  resamples any rate, starts once more than 1500 frames are queued, and drops what doesn't fit. No synthesizer.

### Decisions (agreed with Jeremy, 2026-10-24)

- **A native synthesizer** for the calls above, doing what the ROM's synthesizer and the microcode did (behaviour
  read from the ROM's code, below; nothing copied), with the microcode's resampler table and libultra's pan table
  read from the ROM at run time (`include/port/audio_tables.h`). Not decompiled libultra plus an RSP interpreter
  (large, 32-bit addresses, without this game's changes, Nintendo-derived code), not an emulated RSP.
- **The mixing runs in `alAudioFrame`** (shared code, so the Linux harness makes sound too): players called by
  sample time, their changes queued with timestamps, the frame rendered into the game's buffer. It returns a
  one-command list, so the `M_AUDTASK` goes out as on the N64; the audio handler checks it and answers.
- **Rate and pacing:** `osAiSetFrequency` returns 44100 (the N64's 44095.8 was divided out by the pitch maths, so
  what is heard is the same). `osAiSetNextBuffer` -> `AudioPlayerPlayFrame`; `osAiGetLength` reports what's queued
  beyond a target latency (a setting, about 1600 frames to start). **`// PORT:` the minimum per frame drops from 736
  to 720**, so the game's own feedback loop balances at 60.00 Hz (no resampling of the output).
- **Scripts use a fixed clock:** `osAiGetLength` follows a model of the N64's audio interface (its buffers played in
  turn, exactly 44100 / 60 samples a retrace; it reports what is left of the buffer playing now, as the N64's did),
  so Linux and Windows make the same samples. Sound still plays during Windows scripts.
- **8-bit samples** are read by the synthesizer itself (signed byte << 8); `dmaProc` stays, not called
  (`GetScaleBufferUsed`, which nothing calls, reads 0).
- **No reverb unit:** the game's voices send nothing to it (S1: `eqpower[127]` is 0).
- **Vanilla first.** Master volume, a higher rate, a sharper resampler: quality-of-life toggles later.

### The ROM's synthesizer (S1: read from its code, for S2)

Offsets are libultra's records as this ROM lays them out. "Time" is in output samples.

- **Players (`alAudioFrame`):** first every player due inside the frame is called, earliest first (ties: the one
  nearer the list's head; `alSynAddPlayer` puts a new player at the head, so DCM's player, added after the voice
  handler, goes first); before each call the synthesizer's time (`paramSamples`) is rounded down to 16. A call's
  return adds `trunc((float)(us * rate) / 1e6 + 0.5)` samples to that player's next time (1000 us -> 44 at 44100).
  A player starts at the synthesizer's time when added. Then the frame is rendered in pieces of at most 160
  samples (`maxOutSamples`).
- **Changes are events** at `paramSamples` (+ the voice's offset, 0 here), applied inside the envelope mixer's pull
  when the rendering reaches their time (an event exactly at the end of a piece is applied in it). Their ramp
  lengths use `_timeToSamples`: the same conversion rounded down to 16, so the game's 1000 us is **32 samples**.
  Event kinds: 0 free voice, 7 pitch (to the resampler), 11 volume, 12 pan, 13 start (`alSynStartVoiceParams`), 14
  start (plain), 15 stop, 16 effect send.
- **Because all calls come before the rendering,** a voice the game restarts while it plays (a stolen voice) keeps
  playing until the start's time and moves `decoder.sample` on from the value the game wrote: it starts that far
  into its sample (vanilla; a faithful synthesizer does the same). The game's reads of `decoder.sample` see the
  frame's start.
- **Start (13):** the source gets the wavetable, then "start"; the envelope: playing, volume `vol * vol >> 15` (the
  game's volume is squared: its 255 -> 0x3FC0 -> 8128), pan, dry send `eqpower[fxMix]`, effect send
  `eqpower[127 - fxMix]`; with a ramp length, both channels start from 1 and ramp to their targets, else jump there.
  Then pitch (7) to the resampler.
- **Volume (11) / pan (12):** pull up to the event, take the channels' current values (`_getVol`), set the new
  target (volume squared as above), ramp over the event's length. **Stop (15):** pull up to the event, then reset:
  the envelope stops (silent, and its source isn't pulled any more, so `decoder.sample` stops moving), the loader's
  read pointer goes back to the sample's start, its loop count is reloaded.
- **Gains:** left `volume * eqpower[pan] >> 15`, right `volume * eqpower[127 - pan] >> 15`, then times the dry send
  (32767 at fxMix 0). Ramps are exponential: the CPU's `_getRate` picks a multiplier the microcode applies every 8
  samples so the gain reaches its target at the ramp's end (from 1 that is near-silent until the last steps).
- **Loader (raw):** **setting the wavetable keeps `decoder.sample`**: the read pointer is `base + sample * 2` (16-bit)
  or `base + sample` (8-bit) (stock libultra resets it; only the ADPCM branch here does). Each pull of n samples:
  - if `sample + n > loop.end` and `loop.count != 0`: read to `loop.end`, jump to `loop.start` and go on, taking 1
    off the count at each wrap unless it is -1 (forever); the game's s8 loop count -1 becomes 0xFFFFFFFF;
  - else read on to the end of the data (`len`) and give zeros after it; `sample` goes up by n while any real data
    was read, and stops once a pull is all past the end.
  - The game's sample loader is called with the type as its state (1 = 16-bit, 2 = 8-bit): that is how `dmaProc`
    knows to widen.
- **Resampler:** pitch 1.0 with unity set copies; otherwise the ratio is capped at 1.99996 and kept as
  `trunc(ratio * 32768) / 32768`; it asks the loader for `trunc(ratio * n + frac)` samples, keeping the fraction
  (float) for the next pull. The microcode interpolates 4 taps with the ROM's 64-phase table (row from the top 6
  bits of the 16-bit position fraction), keeping its last input samples and position between frames; a stop (its
  reset) clears that history, a start doesn't (the game always stops a voice before it starts it). The output lags
  the input by 3 samples (4 history taps, phase 0 weighting the second).
- **Output:** the voices' dry signals are summed into left and right (the microcode adds with saturation), the
  effect bus (silent) added, and the frame stored as interleaved left/right s16.
- **Tables:** the resampler's in the microcode data at ROM 0xD7F10 (aspMain data 0xD7E50 + 0xC0; 64 rows of 4 Q15
  taps, rows sum to 1.0, phase p mirrors phase 63 - p); `eqpower` at ROM 0xE5C50 (32767 down to 0; 23026 at 64).

### How we check

- **Check mode:** the tables' checksums (S1); the synthesizer on constructed samples (S2): a 1 kHz tone at 1 kHz,
  at pitch 0.5 at 500 Hz; levels as computed; hard pan; click-free starts; a one-shot sample's voice freed after
  its length; loop counts; player calls per 44100 samples.
- **Every script:** levels logged (peak and RMS in dBFS, clipped samples, voices and songs playing, player calls,
  buffered frames, underruns) and audio expectations that fail the script.
- **WAV dumps** (`build/dev44/audio/`, git-ignored): Claude analyses them on Linux (events, tempo, clicks, DC);
  Linux and Windows dumps of a script must match bit for bit.
- **Jeremy's ears:** tone, the mix, anything off; optionally a recording of the same moment from an accurate
  emulator (ares) for Claude to compare.

### Tasks

- [x] **S1. Reference notes from the ROM.** The synthesizer's behaviour read from the ROM's code (above); the two
  tables read from the ROM (`src/port/audio_tables.cpp`). *Check:* check mode reads them; checksums and shape.
- [x] **S2. The synthesizer** (`src/port/audio_synth.cpp`, `include/port/libaudio.h` widened): voices on the game's
  `PVoice_s`, events with times, player calls, the raw loader with loops, the resampler, ramps and pan, mixing.
  *Check:* check mode on constructed samples (above).
- [x] **S3. Output.** `osAi*` through a small port output hook (libultraship's player on Windows; null or WAV in the
  harness); the audio task handler; the 720 minimum; logs every 600 retraces; an F2 panel section. *Check
  (Windows):* the title music is heard; the buffer steady, 0 underruns.
- [x] **S4. WAV dumps and audio in scripts.** `audio-dump <name>`; `expect audio loud|silent`; the fixed script clock.
  *Check:* Linux and Windows dumps of `new-game.txt` identical; Claude's analysis of them.
- [x] **S5. Listening pass and fixes.** Audio checks in the six scripts (title music, menu sounds, footsteps, the
  traders, hits), the options' volumes; 64-bit traps in DCM / Borg12 if any. *Check:* Jeremy listens.
- [x] **S6. Wrap-up.** Docs; "A6 result: what later stages inherit".

### A6 result: what later stages inherit

- **The sound path, per retrace:** the audio thread's `CreateAudioList` calls `alAudioFrame`, and the native
  synthesizer (`src/port/audio_synth.cpp`, shared code) calls the two players by sample time, applies their timed
  changes and writes the frame straight into the game's buffer; the one-command list still goes out as an
  `M_AUDTASK`, checked and counted by `Port_AudioTask`. The next retrace hands the buffer to `Port_AiSetNextBuffer`
  (`src/port/audio_out.cpp`), which plays it through libultraship's player (`port/main.cpp`, WASAPI) and keeps the
  game's own `osAiGetLength` feedback loop in balance. The game's audio code (Audio, DCM, Sfx, AudioKey) is unchanged
  but for three `// PORT:` lines in `Audio.cpp` (the two DAC calls, the 720 minimum per frame).
- **The synthesizer follows the ROM's** (written up above, "The ROM's synthesizer"): its changes from stock libultra
  (8-bit samples; the start position kept), player timing (44 samples, ties to the list's head), 32-sample ramps, the
  squared volume and equal-power pan, the loader's loop and end rules, the 4-tap resampler with the ROM's table. Both
  tables are read from the ROM and checked by SHA-1 (`include/port/audio_tables.h`). No reverb unit: the game's voices
  send nothing to it.
- **Rules that must hold** (each broke something once):
  - the game is never told more than 816 samples queued (`kAudioOutMaxQueued`): more wraps its 16-bit length and its
    buffers overflow (the intro crash on the first Windows play);
  - the model clock reports what is left of the buffer playing, as the N64's register did, not everything queued;
  - a sample is read only inside the game's arena (`SampleInMemory`): a stale pointer reads as silence (counted,
    logged) instead of crashing, as the RSP's 24-bit DMA never crashed.
- **Pacing:** with an output, what it holds beyond a target (CVar `gAmannAudioLatency`, 1600 frames, about 36 ms);
  in a script, with no output or one that stops answering, the model of the N64's audio interface (735 samples a
  retrace). In play: buffers 720-768 samples, 0 underruns in steady play (one or two over loads). In scripts the
  output runs about 0.1 s behind (scripts only).
- **Testing tools for every later stage:**
  - Check mode: 313 checks; the audio sections (`port/check_audio.cpp`) test the tables, the synthesizer on
    constructed samples, the pacing and the levels.
  - Scripts: `audio-dump <name>` (a WAV in `build/dev44/audio/`, logged with its SHA-1: the same on Linux and
    Windows), `expect audio loud|heard|silent [last N]`, and the `music` / `effects` volumes (0-100) for `expect` and
    `wait-until`. All six scripts record their sound; `menus.txt` tests the options' volumes.
  - `tools/port/audio_report.py <wav>` (numpy): levels over time, silences, clicks, DC, bands, times in retraces.
  - The log's line every 600 retraces and F2's sound lines (levels, the queue, the output, underruns, refused reads).
- **Known and left open:**
  - A DC offset of about -7 (-73 dBFS, inaudible), most likely the mix's truncating shifts; to compare some time with
    a recording from an accurate emulator (ares), which would also confirm the microcode side (the envelope ramps and
    the resampler's rounding are from its documented behaviour, not the ROM's RSP code).
  - Not yet heard in a script: spells, other regions' area music (the first map has none: its music is an audio
    bubble's), the credits. Spells and effects get their own test pass with graphics.
- **Next (agreed with Jeremy, 2026-10-25): a pass of its own for 2D texture filtering** (icons, text and portraits
  look soft beside the sharp 3D at window resolution): a quality-of-life toggle, vanilla the default; options
  nearest-neighbour or sharp bilinear for 2D draws, perhaps per kind of 2D. Fast3D already honours the game's per-draw
  filter mode (`G_TF_POINT`), and libultraship's global choice is the CVar `gTextureFilter` (0 three-point, 1 linear,
  2 none). To be planned with Jeremy first.

## Stage F: 2D texture filtering

**Goal:** a quality-of-life toggle that makes the game's pixel-art 2D (text, icons, portraits, menu frames, the HUD,
logos) crisp beside the 3D at window resolution, without changing what is drawn. Vanilla (the N64's bilinear, Fast3D's
three-point) stays the default.

**Status: done** (2026-10-25). One setting, `gAmann2DFilter`: **crisp** (nearest-neighbour; the default) or
**smooth** (the N64 filter stretched to the window), with sharp bilinear kept as a CVar-only value. What later
stages inherit is under "F result" below.

**Done when:**
1. With the toggle off the picture is pixel-identical to A6's (screenshot diff on Windows).
2. With it on, 2D is crisp at 720p, 1080p, 1440p and 2160p, with no uneven texels or shimmer on animated or
   fractionally scaled 2D (combat portraits, the HUD's 0.8 and 0.75, item icons at 0.3); the sky is untouched.
3. All six scripts pass on Linux and Windows, the walker clean; `--check-data` passes with the prescaler's tests.
4. Docs: this section ticked, compile-log sections, HANDOFF, "F result".

### What the code does now (found while planning, 2026-10-25)

- **Every textured 2D draw goes through one function**, `N64BorgImageDraw` (`src/borg/Image.cpp`): scissored
  texture rectangles, 1-cycle, `G_TP_NONE`, the filter set once by `borg8DlistInit` to `G_TF_BILERP` and never
  changed. No 2D is drawn with triangles. The 3D materials choose point or bilinear per material (`Anim.cpp`,
  `B2S_TextFilt`): untouched. `DrawRectangle` (plain fills) stretches an 8x8 white or a 1x1 texture: the filter
  makes no difference there.
- **The kinds, by caller** (a throwaway trace of every draw over new-game, pause, menus and fight):
  text (`Font::PrintMain/printSimple/PrintChara`: 36x414 IA8 font sheets, glyphs as sub-rectangles, scale 1.0);
  menu images (`WidgetBorg8::Render`: portraits 40x40 CI8 / 52x52 IA8, buttons 114x24 RGBA32, frame pieces 16x16
  stretched up to 20x1, item icons 16x16 at 0.75 and 40x40 at 0.3, calendar and world-map pieces, 1x1 fills);
  the field HUD (`Compass::Draw`, `Sundial::Draw`, `Portraits::DrawParty`: 16-60 px, scales 1.0, 0.8, 0.75);
  combat (`WidgetBorg8Combat`, `WidgetCombatRadar`: 28x26, 40x40 CI8 animated 0.57-0.97, 60x60); logos
  (`TitleSplash`: 188x51, 149x72, 207x44, 102x9); pictures (`draw_screenshot_background`: the pause snapshot
  320x240 RGBA16; `PauseWidget`'s 320x240 CI8 painted background; `IntroMenu`'s 213x180; the 160x160 item and
  doll pictures); **the sky** (`Clouds::Render`: 133x50, 164x48, 173x72 IA8 at continuous scales 0.2-1.1;
  `Skyobjects::Render`: 32x32, 64x64), which must stay soft. The display list alone can't tell a cloud from an icon
  (both bilinear rectangles); the game code can.
- **Fast3D's filtering:** per draw, point if the mode is `G_TF_POINT`, else "linear" (`interpreter.cpp` ~1958;
  copy-mode rectangles forced to point, ~2717; no 0.5 texel offset for rectangles, ~2038). The global CVar
  `gTextureFilter` (`FILTER_THREE_POINT` the default, `LINEAR`, `NONE`) only decides what a *linear* draw becomes:
  three-point in the shader (`tex2D3PointFilter`, in the DX11, GL and Metal shaders), plain bilinear, or point. **A
  `G_TF_POINT` draw is nearest in every global mode.** No backend has a sharp-bilinear path. Fast3D doesn't enforce
  the 4 KB TMEM limit (the assert is commented out). Its replacement textures (`RawTexMetadata.h_byte_scale` /
  `v_pixel_scale`) only work for textures that come through its resource manager by name; ours are raw pointers.
- **Scales at the window** (4:3, 320x240 mode; the frame is drawn at the window's size): 720p 3.0, 1080p 4.5,
  1440p 6.0, 2160p 9.0; in the 512x240 mode the horizontal is 1.875 / 2.8125 / 3.75 / 5.625; times the game's own
  scales above. Whole numbers only at 720p, 1440p and 2160p and only for 1.0-scale draws: at 4.5x nearest-neighbour
  makes texels alternately 4 and 5 pixels wide, and animated portraits would shimmer.
- **Other libultraship ports** (Ship of Harkinian, 2S2H) offer only the global three-point / linear / none;
  sharpness there comes from HD texture packs (OoT Reloaded: replacement textures by name, through the resource
  system). Not applicable to raw pointers without a per-image naming layer (a possible later pass).
- **libultraship's "advanced resolution"**: `gAdvancedResolution.VerticalResolutionToggle` 1 with
  `VerticalPixelCount` N draws the frame N high (4:3) whatever the window, and our screenshots read that frame: a
  script can take 720/1080/1440/2160 screenshots without resizing the window. The window then resamples the frame
  once more (ImGui, linear), so in play sharpness wants the frame at the window's size (the default) or an integer
  scale.

### Decisions (agreed with Jeremy, 2026-10-25)

- **One setting with three values**, `gAmann2DFilter`: 0 vanilla (the default), 1 **sharp** (sharp bilinear:
  nearest in a texel's body, a one-pixel soft edge; the same as nearest at whole scales, even texels at 4.5x or
  0.8x), 2 **pixel** (pure nearest-neighbour: `G_TF_POINT` before the image's rectangles).
- **Sharp by CPU prescale, no libultraship patch.** Sharp bilinear is "nearest-upscale by a whole k, then bilinear",
  and the port does exactly that in game-side code: a cached k-times-replicated copy of the image (k = the final
  scale rounded, per axis, at most 8), drawn by the vanilla bilinear path with the tile coordinates times k and
  dsdx/dtdy divided by k. The copy keeps the source's format (CI stays CI with its palette; 4-bit packing handled),
  so Fast3D sees ordinary loads. The copies hang off the texture-cache hooks (`Port_TexMemFreed/Changed`): a freed
  or rewritten image (the pause snapshot) drops its copy. Rejected: a libultraship patch adding a sharp mode
  (interpreter, API header, three backends, three shaders: fragile across updates, and a feature, not a bug fix). The
  prescale path is where an HD-pack hook would go later.
- **Kinds tagged in code; one saved setting for the pixel-art kinds, one for the pictures.** A port-side "current 2D
  kind" set by the callers (`Port_Image2DScope`): text, menu, HUD, combat, logo, picture; untagged draws (the sky)
  are always vanilla. `gAmann2DFilter` covers text, menu, HUD, combat and logos; `gAmann2DPictures` (default
  vanilla) the full-screen and painted pictures, which may look better smoothed. The F2 panel has a per-kind override
  (not saved) for judging each kind by eye; whether the saved settings are merged or split is decided after the
  looking pass (F3), not before.
- **Where the code lives:** `include/port/image2d.h`, `src/port/image2d.cpp` (kinds, settings, the prescaler, the
  sharp draw path: portable, so Linux runs it and the walker checks it); short `// PORT:` hooks in `Image.cpp`; the
  kind tags at the call sites; dropdowns in `port/debug_window.cpp`; script commands.
- **Not in F:** HD texture packs; a sharper pause and save picture (captured at window resolution); the options menu
  entry (settings are CVars and the F2 panel for now, like the audio latency).

### Decided after the looking pass (Jeremy, 2026-10-25)

- **Two choices, crisp the default.** On the N64 the 2D's bilinear blur was one pixel wide (a texel was a screen
  pixel) and invisible; stretched to a window it is a smear that nobody saw on a console. So the faithful *look* is
  the crisp one, and for a filter (nothing in the game changes) the look wins over the display list's letter: the
  default is **crisp** (what F1 called pixel), the other choice **smooth** (what F1 called vanilla: the N64 filter
  as Fast3D stretches it). Jeremy, comparing every kind: "everything looks much better crisp; the portraits look
  way better as pixel art than abstract art."
- **One setting:** the pictures (the pause snapshot, painted backgrounds) looked better crisp too, so
  `gAmann2DPictures` went; the kinds stay tagged for the panel's override and the log.
- **Sharp** (the k-times copies) stays in the code and as CVar value 1 and the script word, not in the panel: tested,
  cheap, and the answer if uneven texels at a fractional scale ever bother anyone.

### How we check

- **Vanilla unchanged:** the screenshots of the six scripts, with the setting off, pixel-identical to the ones before
  this stage (PIL diff on Windows).
- **The looking pass (F3):** a script `filter-2d.txt` (the title and logos, the intro pictures, the first map's HUD
  and dialogue text, the pause pages with the snapshot, a fight) taking screenshots at 720, 1080, 1440 and 2160
  high, each at vanilla, sharp and pixel (`filter-2d` and `render` commands). Claude makes contact sheets of 1:1
  crops (text, a portrait, a frame corner, an icon at 0.3, a cloud) and checks what can be measured (the sky
  unchanged, vanilla unchanged, texel runs even); Jeremy judges the look.
- **Check mode:** the prescaler on constructed images (every format, 4-bit packing, palettes, k per axis, the
  strips).
- **Every script:** the walker (the sharp path's lists), the log's 2D line (draws per kind and filter).

### Tasks

- [x] **F1. Kinds, settings, pixel mode.** `port/image2d.h`: the kinds and the scope, the two settings, the per-kind
  override, counts; the tags at the call sites (Font, WidgetBorg8, the HUD, combat widgets, TitleSplash, PauseMenu);
  pixel mode in `N64BorgImageDraw`; the CVars read in `port/main.cpp`; F2 dropdowns; script commands
  `filter-2d <vanilla|sharp|pixel> [<kind>|pictures|2d]` and `render <height>`. *Check:* vanilla screenshots
  identical to A6's; pixel mode visibly crisp; the six scripts pass.
- [x] **F2. Sharp mode.** The prescaler (nine formats, k per axis, the cache tied to the texture hooks) and the sharp
  draw path; a check-mode section. *Check:* Linux scripts pass with sharp forced on, walker clean; Windows likewise.
- [x] **F3. The looking pass.** Done by Jeremy's eyes (2026-10-25) with the F2 panel and `filter-2d-quick.txt` at his
  window (1825x1369, 5.7x): every kind compared at vanilla, sharp and pixel, fights and pictures included. **Pixel
  wins**: "crisp; the portraits look way better as pixel art than abstract art". Contact sheets at other sizes
  (`render`): a session where Claude can view images.
- [x] **F4. Wrap-up.** Docs; "F result: what later stages inherit".

### F result: what later stages inherit

- **The setting:** CVar `gAmann2DFilter`: 2 **crisp** (nearest-neighbour; the default), 0 **smooth** (the N64
  filter stretched), 1 sharp (CVar and scripts only: a k-times copy drawn bilinear, `src/port/image2d_sharp.cpp`,
  tested by 15 checks and the six scripts). Set from the F2 panel (saved) or a script (`filter-2d crisp|smooth|sharp`,
  for the run; the old words vanilla and pixel still parse). The sky is always smooth.
- **The kinds** (`include/port/image2d.h`): text, menu, HUD, combat, logo, picture, tagged in the game code with
  `Port_Image2DScope`; untagged draws (the sky's clouds, Skyobjects) are always smooth. **New 2D code must tag
  itself** or it draws smooth (soft). `WidgetBorg8` calls an image of at least 128x128 a picture (the pause background, the
  intro and item pictures; also a page image with text baked in, which is why "Pictures" fixes some menu text).
- **The rules that hold:** one saved setting; the per-kind override is the F2 panel's and not saved; the sharp copies live in the program's heap and are reported to the texture cache
  when dropped (`Port_TexMemFreed`), the walker knows them (`Port_Image2DOwns`); a block pointer must be even (an odd
  one is a marked segment address to Fast3D).
- **Testing tools:** script commands `filter-2d` and `render <height>` (frames of a given height, for screenshots at
  several sizes); the log's 2D line every 600 retraces and at a script's end (draws per kind and filter, the copies);
  `FILTER2D=crisp|smooth|sharp` for the Linux harness; `filter-2d-quick.txt` (title, map, pause menu at the three
  values). The screenshots of the six scripts are now crisp by default: a pixel diff against `screens-a6` needs
  `filter-2d smooth` (or the CVar at 0) first.
- **Not done, for later:** screenshots at 720/1080/1440/2160 compared by Claude (needs a session with file staging);
  an options-menu entry for the setting; a sharper pause and save picture (captured at window resolution); HD texture
  packs (the sharp copy path is where a replacement would be substituted).
- **A lesson for the F2 panel:** an ImGui widget's identity is its label; never put a changing number in one.

## Stage G: the 2D filter in the options menu

**Goal:** a line on the game's settings page (from the title and the pause menu), **"2D Filter: Crisp" /
"2D Filter: Smooth"**, Left/Right flipping it, applied at once and saved to the config, so no player needs the F2
panel. Planned with Jeremy, 2026-10-25.

**Done when:** the line shows in both menus and fits the page; a flip changes the picture at once, plays the
cursor chirp and survives a restart; `menus.txt` tests it (`expect filter2d`); vanilla saves are byte-identical
(the setting is not in the save file).

**Status: done** (2026-10-25).

### What the code does now

- The settings page (`WidgetOptionsConfig`, `src/ui/menus/options/OptionsConfig.cpp`) is a column of text lines
  under three headings: Audio (sound, music with sliders), Graphics (the resolution: a text line whose words change
  with Left/Right, from `res_mode_string`), Game (rename; pause menu only). `optionTitles[4]`; Up/Down move
  `selected` (`OptionsConfigControl.cpp`), skipping the resolution without an Expansion Pak; Left/Right act per
  line. The font draws ASCII, so the line needs no ROM string.

### Decisions

- **Saved to the config (the CVar), not the save file:** a PC display setting, like the window. Shared code can't
  see libultraship, so the game calls a saver the program sets (`Port_Image2DSetSaver`, `port/main.cpp`).
- **Two values** in the menu (crisp, smooth; sharp, CVar-only, shows as "Sharp" and flips to crisp). Default crisp.
- **Placed after the resolution, before Rename** (`Options_Filter2D` = 3, `Options_Name` = 4), so the Expansion-Pak
  skip logic stays as it is. One more line, about 12 px.
- Later toggles (audio latency, overscan/widescreen) get lines the same way.

### Tasks

- [x] **G1. The line.** `OptionsConfig.cpp` (the widget, `WClipTXTSafe` as the text is replaced), `OptionsConfigControl.cpp`
  (the Left/Right cases), `optionsMenu.h` (5 lines), `port/image2d.h` (`Port_Image2DOptionText/Flip/SetSaver`),
  `port/main.cpp` (the saver), the status's `filter2D` and the script `<what>` `filter2d`; `menus.txt` walks to the
  line, flips it both ways with `expect`, and shoots `menus-05b-filter-smooth`. *Check:* Linux scripts; Windows: the
  line in both menus, the flip, a restart.
- [x] **G2. Wrap-up.** Docs; "G result".

### G result: what later stages inherit

- The settings page has five lines; a new PC setting is one more `optionTitles` entry, a `case` in `options_func_Left`
  and `_Right`, and a port hook pair (text and flip) with a saver from `port/main.cpp`. Keep the line order (sound,
  music, resolution, the port's lines, rename) so the Expansion-Pak skip and the scripts' Down counts hold.
- **The photo kind** (`PORT_2D_PHOTO`, always smooth; the panel's override still applies): a picture header marked
  with `Port_Image2DMarkPhoto` draws smooth whatever scope it is in. The one so far is the save slot's 64x32 captured
  frame in the Controller Pak menus, stretched to 104x78: the one image Jeremy found worse crisp. Mark a header where
  it is made, unmark it before it is freed.
- `menus.txt` presses three Downs from the sound line to reach the filter; its sound dump's SHA-1 changed with the
  extra presses (expected; the new Linux value is in the compile log).

## Stage H: widescreen

**Goal:** a "Picture" setting on the settings page, **4:3** (vanilla: the N64's overscan borders, pillarboxed) or
**Wide** (the 3D fills the window at its own aspect, the 2D square and anchored; fades, borders and the sky cover the
whole window). Planned with Jeremy, 2026-10-25. Wide means the window's aspect, whatever it is (a 21:9 player gets
21:9); a cap (pillarboxed beyond 21:9) only if a cutscene can't survive an extreme aspect.

**Dropped on the way (H1 as first planned): 32 Bit Color in the options.** Fast3D renders every frame in 32-bit
colour, so the mode is a no-op on PC (the first map in Normal vs 32 Bit differs by a mean of 0.5/255 over 6% of
pixels: the same as two Normal shots a few frames apart). High Resolution only stretches the game's 2D 1.6x
sideways. Both stay reachable from F2 and scripts (they exercise the game's code), and the Picture line replaces the
resolution line on the settings page. The tracker's "32 Bit Color never offered" row closes as "moot on PC".

### What the code does now (found while planning)

- **Fast3D already does most of it** (as Ship of Harkinian's widescreen): with the aspect-ratio CVar off the viewport
  and scissor scale to the whole window, every vertex's and rectangle's x is then narrowed by (4/3) / (window
  aspect) (`AdjXForAspectRatio`), so the game's picture sits 4:3-centred in a wider window. A game widens its own 3D
  by building its perspective matrix with the window's aspect; the 2D stays centred for free; a rectangle meant to
  cover the screen must be drawn with the wide variants (`gDPFillWideRectangle`, `gSPWideTextureRectangle`:
  24-bit coordinates past 0..320), or it covers the 4:3 middle only.
- **One perspective matrix:** `Anim.cpp` ~889, `guPerspectiveF(..., b3->dat.fovy, b3->dat.aspect, ...)` from the
  scene's camera data (`Scene::SetAspect`). One `// PORT:` factor there widens every 3D view.
- **Full-screen 2D:** `Graphics::EndList` (the four overscan borders), `DrawRectangle(FULL_SCREENSPACE)` fades in
  Cinematic, Game, Sky and TitleSplash, `Graphics::SomeOtherInit` fills, the sky's gradient rows (`Sky.cpp`, one
  `DrawRectangle` per row, 320 wide), the pause background (`draw_screenshot_background`, 320x240), the painted
  menu backgrounds (`PauseWidget`, 320x240 CI8).
- **Unknowns to study in H1:** how the game culls objects (its own frustum by the 4:3 fov: pop-in at the wide
  edges, as Ship of Harkinian had to widen); the last-frame copy buffers (320x240 "resize" buffers: what
  `getGfxLastFrame` returns under wide); cutscene framing at the edges.

### Decisions

- **Wide = fill the window**, 2D square and centred on the 4:3 frame; the HUD's corner pieces (sundial, portraits,
  compass, the combat radar) move to the window's corners only if they look wrong centred (judged in H3).
- **Saved to the config** (CVar `gAmannPicture`: 0 4:3, 1 wide; default 4:3, vanilla), set from the settings page
  (the line replaces the resolution line) and `picture` in scripts; the program applies it by switching
  libultraship's aspect-ratio CVars and the game's projection factor.
- **The overscan borders:** drawn in 4:3 (as on the N64), not in wide (they would be black bars in the middle).

### Tasks

- [x] **H1. The 3D and the setting.** The CVar, the Picture line, the perspective factor, borders off in wide,
  the aspect CVars switched at run time; a script command `picture 0|1`; screenshots. *Check:* the first map fills
  the window with the 2D square and centred.
- [x] **H2. Full-screen 2D in wide.** Fades, fills, the sky gradient, the pause and painted backgrounds: wide
  rectangles (a `// PORT:` helper in `Image.cpp`: a rectangle spanning the 320 width spans the window). *Check:* a
  fade covers the whole window; the sky has no bars.
- **Noted for later (Jeremy, 2026-10-25): the settings page will outgrow one column.** When it does: an "Options"
  entry that opens a page per group (Audio, Graphics, Controls, Game), side-scrolled with L and R, each group a
  scrolling list. The controller stage (I3) is the likely moment, as it adds a page of its own.
- [x] **H3. Edges.** Culling at the wide edges (pop-in), cutscenes, the HUD corners; Jeremy's eyes at 16:9 and a
  21:9-sized window. *Check:* `render` plus a wide window; screenshots. (Done through H3k, 2026-10-25: the fade
  angles widened, the pause menu composed for wide, the snapshot a photo; the HUD's corners stay on the 4:3 frame.
  Still owed from Jeremy's eyes: a fade to black and the sky's sides in wide, and a 21:9-sized window.)
- [x] **H4. Wrap-up.** Docs; "H result".
- [x] **H5. Corners in wide** (Jeremy, after H4: "wide screen needs to adjust the icons in battle (lots of space)";
  the dialogue portrait "inward as well"). The combat portraits, blips and health bars, the radar, and the caption
  and dialogue boxes' portrait and text sit at the window's sides when wide; the boxes' bands span the window. Done
  with a *side scope* (`Port_PictureSideScope`, `BaseWidget::portSide`): the positions stay the game's, the shift is
  applied to the rectangles as they are drawn, so a Picture flip takes effect at once. *Check:* fight and new-game
  pass wide and 4:3 on Linux (4:3 dumps unchanged); Jeremy's eyes on a battle, the caption box, a conversation.

### H result: what later stages inherit

- **The setting:** `gAmannPicture` (0 4:3, 1 wide; default 4:3) in the config; the "Picture: 4:3 / Wide" line on the
  settings page (in place of the resolution line) flips, applies and saves it at once; `picture 4:3|wide` in scripts;
  `WIDE=1` in the Linux harness. The program applies it by switching libultraship's advanced-resolution CVars
  (`port/main.cpp`, `ApplyPicture`) and `port/gfx_draw.cpp`'s `FollowFrameScale` tells the game the frame's shape
  (`Port_PictureSetFrame`).
- **The 3D needs no projection change:** with the aspect CVar off, Fast3D shows the wider field through the game's
  unchanged 4:3 projection (measured in H2: the factor is 1; multiplying squeezes). `Port_PictureAspectFactor()` is
  1 except inside `Port_PictureSpanScope` (the pause menu's rolls scene, 0.88 in wide) or under `--wide-camera`.
- **Culling:** the zone engine's and the actors' fade angles pass through `Port_PictureViewCos` (the angle widened
  for the frame's aspect, plus 7°): no pop-in at the wide edges.
- **Full-width 2D in wide:** `Graphics::EndList`'s borders are skipped; `SomeOtherInit`'s fills and
  `DrawRectangle`'s full-width rectangles use the wide variants (`gDPFillWideRectangle`, `gSPWideTextureRectangle`;
  pass `g++`: each evaluates `pkt` once per word); the walker knows both (`gfx_walk.cpp`).
- **The pause menu in wide:** the pages stay 4:3, centred (they are painted pictures with their labels in; a
  stretch of the whole widget tree was tried in H5 and dropped: Jeremy preferred the 4:3 pages); the rolls' scene is
  drawn through the span scope (camera factor 0.87, tuned by eye at 16:9) so the rolls sit at the window's edges;
  the paused world (the snapshot, `Port_PictureMarkSnapshot`) is stretched across the window, drawn whole, and is a
  photo (always smooth). The page pictures (the parchment) are clipped to the window's span (`PauseWidget::Render`,
  `Port_PictureWideX`), so a page slides in from under the roll; the pages' live widgets keep the 4:3 clip (a
  neighbouring page's widgets would show in the margins while idle otherwise). The last-frame read-back (`LastFrame`) takes the wide frame and crops the 4:3 middle.
- **The splash skip (Jeremy's convenience):** `gAmannSkipSplash` / `--skip-splash` (default off, out of respect for
  the original developers), the F2 checkbox; `TitleSplash` jumps past its pictures after loading.
- **Rules learned:** libultraship writes the config only on `ConsoleVariable::Save()` (every saver calls it); its
  mouse-capture shortcut defaulted to F2 (our panel key) and is set to Scroll Lock when unset; an ImGui widget's
  identity is its label (`PushID` for rows whose text changes).
- **The window's sides (H5):** a 2D piece that belongs at the screen's edge is drawn inside a side scope
  (`Port_PictureSideScope`, -1 left / +1 right, or a fraction: `Port_PictureSideOf` for a combat portrait sliding
  out from the centre), which shifts its rectangles by side x extra in wide; a widget's `portSide` sets the scope for
  it and its children when drawn (the radar +1, the combat text box -1, the dialogue box's portrait, text and
  answers -1; the combat blips and portraits by their position). A *band* (an image up to 16 wide drawn from x 0
  across 300+ pixels: the boxes' pixel backgrounds and gradients) is stretched across the window instead, like the
  snapshot. In wide every 2D rectangle is the wide kind (coordinates may lie past the 4:3 edges). The field HUD
  (sundial, compass) and the cinematic captions stay on the 4:3 frame (judged fine).
- **Open:** a 21:9-sized window not yet looked at; the settings page's second column (see the note under H2).

## Stage I0: sprinting

**Goal (Jeremy, 2026-10-25):** a sprint, as most games have: "he moves very slow around the world". Off until the
player turns it on; a toggle (the key turns it on, the key again off); the pace changes gradually, not as a switch.

**How the game moves him (found while planning):** Alaron has no speed number. `Actor.cpp` ticks each actor's
animation once per elapsed frame and moves him by the animation's own step (`borg7P->moved.z`): so a sprint is
extra ticks of the walk or run animation, and movement, animation, footsteps and the time-of-day running counter
stay in step.

- [x] **I0. Sprint** (`include/port/sprint.h`, `src/port/sprint.cpp`): `Port_SprintFrame(delta, &step)` ramps the
  pace 1 -> 2 over half a second and back, and the player's walk or run (in the world, not sneaking, not in combat)
  multiplies the animation's step by it: a longer stride at the animation's own rate (Jeremy's choice over faster
  legs; the extra-ticks way was tried and dropped). The key: Shift (read by the F2 window's update, with F2 and F12; a mappable action comes with
  stage I). CVar `gAmannSprint` 0 disables the feature. Scripts: `sprint on|off`; `tools/port/scripts/sprint.txt`
  walks the same two legs at pace and sprinting (Linux: 115 retraces vs 71 on the leg back; 2.2x on the open
  stretch). F2 shows the toggle and the pace. *Open:* collision is checked once per frame, so at 2x he covers twice
  the distance between checks: watch thin fences and slopes; the camera's follow.

## Stage I: controller

**Goal (planned with Jeremy, 2026-10-25):** an Xbox pad (his: Xbox One, Bluetooth) works out of the box: left stick
walks, **right stick turns the camera** while walking, D-pad = the C buttons, A/B = A/B, Start = Start, LT = Z
(sneak), RB/LB = R/L, left-stick click = Sprint. Every action rebindable on a **Controls page in the game's own look**
(parchment, text lines, the pause scroll), saved to the config. The keyboard keeps working (Shift stays sprint's key).

### What the code does now (found while planning)

- libultraship's `ControlDeck` turns the SDL gamepad and keyboard into an N64 pad (buttons, one stick) with a mapping
  stored in `ship-of-amann.cfg.json`; its default Xbox mapping puts the right stick on the C buttons. The game reads
  the pad through `osContGetReadData` (`src/engine/Controller.cpp`); menus take it through `BaseWidget::Control`.
- The camera in the world (`src/world/ActorMove.cpp`): **R held + stick** turns and tilts it around Alaron
  (yaw -= x x 3, pitch += y, `holdCamera`); it springs back behind him when R is released. Z + stick sneaks.
- The options page is one column (`src/ui/menus/options/`): Sound, Music, Picture, 2D Filter, Rename Character.

### Decisions

1. **libultraship's mapping layer stays** for the N64 buttons and stick (SDL, deadzones, several pads, saving); our
   Xbox defaults are written into it on first run. The port reads the right stick and the extra buttons itself for
   its own actions (the camera stick, sprint).
2. **The right-stick camera** uses the R+stick code path, fed by the right stick without stopping the walk; it
   springs back on release as vanilla R does (a "keep the camera" option can follow once it has been felt).
3. **The options menu becomes "Options" -> pages** (Audio: Sound, Music; Graphics: Picture, 2D Filter; Controls:
   the bindings; Game: Rename Character), side-scrolled with L/R, each page a scrolling list. The Controls page lists
   the actions with their bound control; A on a line waits for a press and binds it, B cancels, a "Defaults" line
   resets. Built this way from the start (Jeremy: little space, many options to come).

### Tasks

- [x] **I1. Study.** Findings: libultraship's `OSContPad` already carries `right_stick_x/y` (its stick defaults map
  the gamepad's right stick to it); a game gives the `ControlDeck` its own default mapping table
  (`ControllerDefaultMappings`: keyboard keys, pad buttons, axes, for each button bit and stick), extra button bits
  and their names; `ControllerButton::AddOrEditButtonMappingFromRawPress` is the "press a button to bind" flow and
  mappings are saved in the config by the ControlDeck itself; `ControlDeck::Init` (from the game's `osContInit`)
  loads port 1's saved mappings or, with none, the defaults. The game reads one stick and the 16 N64 bits into its
  input log (`Controller::ReadInput`); the free bits 0x0040/0x0080 of the button word can carry port actions.
- [x] **I2. Dual sticks and the sprint action.** `port/pad.h`: `Port_PadRead` takes port 1's right stick and the
  extra bits each read (`Controller.cpp`, the game sees only the N64's bits); `ActorMove.cpp` turns and tilts the
  camera from the camera stick as R + stick does, without stopping the walk, and lets it spring back when released;
  `PORT_BTN_SPRINT` (0x0040) toggles sprinting on a press. `port/main.cpp` builds the ControlDeck with the game's
  layout (keyboard: libultraship's keys plus Shift = Sprint; pad: A/B, LB/RB = L/R, LT = Z, Start, D-pad = the C
  buttons, left-stick click = Sprint, the right stick the camera) and `MigratePadLayout` replaces a config saved
  before stage I once (CVar `gAmannPadLayout`). Scripts: `camera <x> <y> [for N]`; `camera.txt`. *Check:* Jeremy's
  pad in the world.
- [x] **I3. The Options pages.** The settings page shows one group at a time (`OptionsConfig.cpp`: a table of
  groups and lines; kinds slider / toggle / action), its header between the arrows to the groups beside it;
  **C-left / C-right** switch groups (the D-pad on the pad, the arrow keys: L/R page the pause menu itself), Up/Down
  move, Left/Right change, A acts, B leaves. Groups: Audio (Sound, Music), Graphics (Picture, 2D Filter), Controls
  (Sprint: On/Off, CVar `gAmannSprint`; the bindings come in I4), Game (Rename Character, pause only). The port's
  line texts are upper case like the game's. The title screen's version follows (its shadow box, C buttons).
  `menus.txt` walks the groups. *Check:* menus.txt passes; Jeremy's eyes on both versions.
- [x] **I4. The Controls page.** The Controls group lists Sprint On/Off, the 15 actions (A, B, Z, Start, L, R, the
  C and D buttons, Sprint) as "A: SOUTH / X" (the pad button / the key), and DEFAULTS; the rows scroll with the
  selection (8 shown). A on an action listens for the next key or pad press for five seconds ("PRESS A BUTTON"):
  the press replaces that device's binding for the action (the other device's stays), saved by libultraship at
  once; while listening the widgets ignore the pad (`BaseWidget::Control`), so the press is not a command. Program
  side `port/pad_bind.cpp` (libultraship's raw-press binding, names, defaults); game side `src/port/pad.cpp`; the
  Linux harness never binds (stand-ins). *Check:* menus.txt (listen times out, Defaults); Jeremy: rebind, restart,
  still bound; the pad in menus, combat and dialogue.
- [ ] **I4h. Header pictures** (later; Jeremy makes the art): the group headers as word pictures in the style of the
  game's "Menu" title (transparent PNGs, about 256x64, one per group: AUDIO, GRAPHICS, CONTROLS, GAME), loaded by the
  port into the game's 32-bit image format from `assets/port/` (our own art, so it belongs in the repo) and drawn
  as the old "Options" picture was. Until then the header is the font's imitation (a purple outline, gold over
  bronze).
- [x] **I5. Wrap-up.** Docs; "I result".

### I result: what later stages inherit

- **The pad:** libultraship's ControlDeck maps the keyboard and the gamepad to the N64 pad with the game's own
  layout (`MakePadDefaults` in `port/main.cpp`: A/B, LB/RB = L/R, LT = Z, Start, D-pad = the C buttons, left-stick
  click = Sprint; Shift = Sprint on the keyboard); `gAmannPadLayout` versions the layout (bumping it resets port 1
  once). Beyond the N64's: `port/pad.h` reads the right stick (the camera stick, `ActorMove.cpp`) and the extra
  button bit `PORT_BTN_SPRINT` each pad read, and masks the extra bits from what the game sees.
- **Rebinding:** the Controls group of the settings page (`OptionsConfig.cpp`, table-driven: groups of lines of
  kinds slider / toggle / action / bind). A on an action listens through libultraship's raw-press binding
  (`port/pad_bind.cpp`): arms once every button is up, View / Escape cancel, five seconds' timeout; the press
  *swaps* with whichever action had it (one physical button per action, nothing left empty); DEFAULTS restores the
  layout under a held config save (libultraship fix 4: `Config::HoldSaves/ReleaseSaves`, the file written once).
- **The options page:** one group a page (Audio, Graphics, Controls, Game), C-left/right between them (L/R too on
  the title screen; in game L/R page the pause menu), rows scrolling past 8, a help line for every option at the
  foot, the header in an imitation of the title style until I4h's word pictures. Adding an option is one table line
  (text, flip, help). The port's option texts are upper case like the game's.
- **Sprint (I0):** `port/sprint.h`; a toggle; the stride (the animation's step x the pace, ramped 1 -> 2) on the
  player's walk or run in the world; CVar `gAmannSprint` (the Controls group's line) disables it.
- **Scripts:** `sprint on|off`, `camera <x> <y> [for N]`; `sprint.txt`, `camera.txt`; `menus.txt` walks the groups
  and the Controls page (listening times out on Linux; Defaults). The Linux harness has stand-ins for the pad's
  program side (`lus_stubs.cpp`).
- **Open:** I4h (the header pictures, Jeremy's art); the title screen's shadow box is sized for the tallest group;
  a stick-mapping page (dead zones, sensitivity) if anyone asks; the pad in combat and dialogue got Jeremy's pass
  with the new layout (fine).

## Stage J: bug and crash reports

**Goal (Jeremy, 2026-10-26, before the bug pass):** a crash tells us everything by itself: one folder per crash with
what died, the stack, the game's state and the logs; and a key that makes the same report, with a screenshot,
while playing, for the bugs he will file from the tracker.

### What the code did before

libultraship's `CrashHandler` wrote a symbolised stack for access violations into its own log (`logs/Ship Of
Amann.log`, `CrashHandler.cpp:82`) and showed its own box; our `std::terminate` hook logged uncaught exceptions
with the retrace and phase into the port log; the game's `CRASH()` went through `Port_GameCrash` to the port log
and `abort()`. Debug-CRT and ImGui assertions showed a dialog and logged nothing. The port log is overwritten each
run.

### Tasks

- [x] **J1. The crash report.** `include/port/report.h`, `src/port/report.cpp`: `Port_ReportWrite(kind, what,
  stack)` makes `crashes/<date-time>/` (or `reports/`) next to the exe with `report.txt` (what, build commit, the
  game's state from `Port_GetGameStatus` and the settings, the script line, the stack, the last 120 port-log lines
  kept in a ring by `Port_Log`, the tail of libultraship's log) and copies of the port log and the config. All three
  crash paths feed it: the game's CRASH (`src/port/crash.cpp`), an uncaught exception (`OnTerminate`), an access
  violation (libultraship's handler callback `OnLusCrash`, which also writes the report's folder into its log). On
  Windows a box says where the report is. The build's commit comes from CMake (`AMANN_BUILD`).
- [x] **J2. F11, a bug report while playing.** The same folder under `reports/` plus `screen.png` (the frame drawn
  next); the script command `report`.
- [x] **J3. Assertions into the report.** `_CrtSetReportHook` (Windows, Debug CRT): a CRT or ImGui assertion is
  logged and reported, then breaks (libultraship's handler takes the stack from there) instead of a dialog.
- [x] **J4. A hang watchdog** (done in P5, 2026-10-31; first planned "if a hang ever needs it"): a frame stuck for N seconds -> a report with the main
  thread's stack.

## Stage T: test tools

**Goal (Jeremy, 2026-10-26, before the bug pass):** tools that make a testing playthrough and the tracker's bugs
cheap to reach. All debug-only: keys and the F2 panel, never in the options menu; each one a script command too, so
the Linux harness and the scripts use them. Order agreed: T1-T3 first, then the rest.

### Tasks

- [x] **T1. Turbo** (hold F5): four game retraces per drawn frame (`port/main.cpp` loops `Port_SchedRetrace`, the draw
  skips all but the last: `Port_DrawSetSkip`), the audio output drops its samples meanwhile; `turbo <n>`.
- [x] **T2. Skip** (hold F6): a press every eight reads (`Port_ToolsSkipPad` in `Controller::ReadInput`): Start in a
  cinematic, A in a dialogue, B and A in turn after a battle (the results pages, then the loot); `skip on|off`.
- [x] **T3. Win the battle** (F7 in combat; Shift+F7 loses): the other side's fighters get the game's finishing blow
  (`Entity::DoubleTap`: HP is level + endurance + stamina, so all three to 0) and `CombatEntity::Death`, the waiting
  reinforcements are given up, then Z every half second until the game's own ending runs; `win-battle`,
  `lose-battle`. `tools-fight.txt`: the rat battle won and skipped through in 80 s of game time.
- [x] **T4. Warp** (F2: map, cell, position, and the current map's cells as a clickable grid; `warp <map> <cellX>
  <cellY> [<x> <z>]`): the player is teleported as a loaded game places him (`set_teleport_obj_loadgame`, the game's
  fade and `TeleportPlayer`, snapped to the ground). A cell the current map lacks is refused (the game CRASHes on
  one: found the hard way, and the crash report came out). Another map's cells can't be checked before loading it.
  Verification only: the walk's story flags are skipped. (A warp within the current cell doesn't move him; use a
  neighbouring cell or walk.)
- [x] **T5. Quick save / quick load** (F9 / F10) and the **save library** (F2: a name, Save / Load, the files;
  `saves/library/<name>.sav` next to the exe: the game's save record, `QuestData::InitSaveFile`, with a magic header);
  loading is the pause menu's Load Game path (`QuestData::LoadFromMemPak`, then the trek's reload state
  `GameStateB_4`). Only while walking on a map. `save-as <name>`, `load <name>`; `tools-save-warp.txt`.
- [x] **T6. Flag and party editor** (F2 "Party and flags": each member's seven base stats editable, a recruit combo
  and Join, the named flags (`src/port/flag_names.inc`, made from Flagindecies.h by `tools/port/flag_names.py`) as
  a filtered list of checkboxes, any flag by number). `flag <n|name> on|off`, `recruit <name>`, `stat <member>
  <stat> <n>` (the raw base, no cap), `expect stat`, `expect flag`. The reports list the party's stats. **First
  use:** `bug-b01.txt` reproduces B01 on the first map in 70 s (Sholeh joins, INT 35, save, load: INT 3); it fails
  until B01 is fixed.
- [x] **T7. Start an encounter** (F2 "Encounter": enemies by name, a name finder; `encounter <name> [<name>...]`, up
  to 12): the encounter record filled as a camp ambush's is (`load_camp_ambush`'s fields, the spot's terrain, the
  chosen entities, flee allowed, no map object, no guaranteed loot) and the trek's combat state set; the game's own
  battle runs. The entities by name: `src/port/entity_names.inc` (made from itemIDList.h's `EntInd` enum by
  `tools/port/flag_names.py`). `tools-encounter.txt`: a rat and a wolf on the first map, won and skipped through.
- [x] **T8. The game's own cheats** (F2 "Cheats and the world": a button per word; `cheat <name> [<n>]`): the name
  entry's cheat functions (`Cheats::_balloon` ... `_tweety`) called directly: balloon, bigw, flea (A jumps),
  slashing, darkside, crawdaddy / fatboy / tweety (the player's model; again: Alaron). `version` toggles the
  position display only (no version box). `exp [n]` and `gold [n]` do what cheater and bingo do (500000 exp for
  every member, 100000 gold) but repeatably, without the once-per-game flags and without the pause-menu widgets
  those two write to (they'd crash outside the doll page).
- [x] **T9. God mode** (`god on|off`): `Entity::DamageToLevel` and `DecreaseHP` return for a party member
  (`Port_ToolsGodProtects`: on, and the sheet is one of `PARTY->Members`; not `Party::HasEntity`, which answers
  true for anyone). Instant deaths that call `DoubleTap` / `Death` directly are not covered.
- [x] **T10. Time of day and weather** (F2: hour, minute, Set time, a button per weather; `time <hour>[:<minute>]`,
  `weather clear|fog|rain|snow [<scale>]`): the clock through the calendar (`World::GetCalendarDate`, hour and
  minute set, `World::SetTimeFromCalendar`: the part of the day, the time flags, the sky; the game rolls its own
  weather when the part changes), the weather as the game's roll sets it (`World::SetWithWeatherTemp` with the
  wind byte: storm for rain and snow, fog for fog; the terrain's usual precipitation scale unless given). The
  game's next part-of-day change may roll the weather away again.
- [x] **T11. Noclip** (`noclip on|off`): the player's collision sphere gets `CSPHERE_NoVoxels` while
  `ProcessCollisionSphere` moves it and its height is put back after (`Actor.cpp`), so he walks through walls and
  into hills at a fixed height; the voxels' triggers (teleporters, cameras, dialogues) don't fire meanwhile. No free
  camera: the right stick's camera (stage I) and `camera` cover looking around. `tools-world.txt`: the cheats, each
  weather at noon and at night (screenshots), a noclip walk, a god-mode rat battle; 90 s.
- [x] **T12. Wrap-up.** Docs; "T result".

### T result: what later stages inherit

- **One place for the tools:** `include/port/tools.h` / `src/port/tools.cpp` hold the shared state; each tool's
  action sits where it acts (the main loop for turbo, the draw for its skip, the audio output, `Controller::
  ReadInput` for the pad-fed and once-a-read tools: skip, battle, save, warp, encounter; `Entity.cpp` for god;
  `Actor.cpp` for noclip). Every tool: keys / the F2 panel, a script command, a log line; none in the options menu.
- **Keys:** F5 turbo x4 (held), F6 skip (held), F7 win / Shift+F7 lose, F9 quick save, F10 quick load; F2 sections
  Cheats and the world, Encounter, Party and flags, Warp, Save library.
- **Script commands:** `turbo`, `skip`, `win-battle`/`lose-battle`, `warp`, `save-as`/`load`, `flag`, `recruit`,
  `stat`, `expect stat`/`expect flag`, `encounter`, `cheat`, `god`, `time`, `weather`, `noclip`. Scripts:
  `tools-fight`, `tools-save-warp`, `tools-encounter`, `tools-world`, `bug-b01` (fails until B01 is fixed).
- **For the bug pass:** a tracker row becomes a script that reaches the spot (warp, recruit, stat, flag, encounter)
  and `expect`s the right outcome: the fix is done when the script passes. The save library is the game's own
  record, so a save made by a tool is a real save (B01's 5-bit stats show up in it).
- **Limits to remember:** warp within the current cell doesn't move; god misses direct deaths; noclip holds the
  height and mutes the voxel triggers; `exp`/`gold` skip the cheat words' once-per-game flags; a tool-made
  encounter has no map object behind it (no guaranteed loot, flee allowed).


## Stage K: the bug pass

**Goal (Jeremy, 2026-10-26):** work through the bug tracker (the Google Sheet "Aidyn_B1_Bug_Tracker", Tracker tab:
B01-B31, E01-E07, Q01-Q19, each with a code location and a Preset column) in the top-10 order, with the stage T tools
doing the legwork: a row becomes a script that reaches the spot and `expect`s the right outcome; the fix is done
when the script passes. **Order:** B01, B03, B02, B06, E02, E07, then (Jeremy, 2026-10-26: every bug before quality of life) B17 with
E04, the rest of the `fixes` rows by severity, and only then the `enhanced` rows (Q02, Q01, B07, E01, E03, E05,
E06 and the other QoL rows) as toggles.

**Done when:** the ten have a script each, their fixes are in, `docs/BUGS.md` mirrors the tracker with our status
and script names, and the sheet's Status column says the same.

**Decisions**
- The sheet's Preset column decides the shape: `fixes` rows are fixed outright (a bug is a bug, the standing rule);
  `enhanced` rows are toggles with vanilla the default (an options line and a CVar, as Sprint), each with a script
  command so the harness can test both ways.
- A save-layout change (B01) carries a version in the save record; old saves still load (the old layout read when
  the version says so). One bump, planned to leave room (the stat bits, B02's safety, the theatre flag together).
- Nothing in these fixes depends on the ROM's bugs being present: the Linux harness and Windows run the same code.
- A fix that needs a place deep in the game is reached with `warp` (map and cell from the tracker's "Where in
  game"; the map table `gLoadedMapIndecies` and `docs/reference/` name the maps), `recruit`, `stat`, `flag`,
  `encounter`, and a save from the library; no playthrough.

### Tasks

- [x] **K0. `docs/BUGS.md`**: the tracker mirrored (ID, title, type, preset, severity, where, repro, code location,
  flag name, our status, script), one line per row, kept in step with the sheet (Claude writes the sheet's Status
  column back after each fix, through the Sheets connector; Jeremy's sheet stays the source).
  Done 2026-10-26: 57 rows (B01-B31, E01-E07, Q01-Q19; B07 and B18 are typed QoL, Q19 is a new blank row), three tables
  plus a Details section (repro, code location, sources verbatim); only B01 has a script so far.
- [x] **K1. B01 stats saved in 5 bits.** `SaveBits_StatOther` 5 -> 6 (max 63; `base_stat_cap` is 30, items push a
  few above 31, nothing near 64) with a save version byte; `CharStats::Save/Load` read the old layout for old saves.
  `bug-b01.txt` passes (INT 35 survives save and load). Check every other 5-bit field in `savefiles.h` for the same
  wrap while there.
  Done 2026-10-26: `include/port/save_layout.h` + `src/port/save_layout.cpp` (the version byte in
  `SaveDatStruct::unk0x20[0]`, 0 = the N64's layout, 1 = ours; `SaveToFile` writes it, `LoadFile` reads it around
  `Load`); `SaveBits_StatOther` is `Port_SaveBitsStatOther()` (5 or 6), so every size built from it follows, and
  `SaveParty` / `CharStats` are untouched. The stream is a fixed 14957 bits of 15872 (now 15029). Audit: END and LV
  are 6 bits (caps 40), STAM 8 (cap 90/120), `SpellVarA` masked to 5 on purpose, skills and spell levels nibbles:
  nothing else wraps. Data check 329: the 14 recruitable characters' starting INT/WIL/DEX/STR fit 6 bits; Sholeh's
  INT 35 is the only one above 31. An old-layout save loads as the N64 would read it (its wrapped values are gone
  for good; the flags and the rest are fine). Also fixed: a tool `load` with no `save-as` earlier in the run crashed
  (the CRC table uninitialised).
- [x] **K2. B03 the Giant Rat battle crash.** `Combat_GetSpawnPoint`'s `get_refpoint_by_name` without a NULL check:
  reproduce by warping to the road's map near the signposts (the map and cell found from the tracker's description
  and the map list) and `encounter GiantRat GiantRat GiantRat`; if the crash is a missing reference point, a
  fallback spawn point and a log line; if the respawn theory is right, the party's beaten flag. Script
  `bug-b03.txt`.
  Done 2026-10-26, **no code fix: the cause isn't in the port.** Three data checks cleared the theories: 330 every
  one of the 28 battlefield maps has all 40 spawn points (good/bad, rows 0-4, a-d); 331 every cell's terrain (543
  cells, 17 regions) is 0-27, so `get_battle_terrain` always picks a battlefield; 332 every dialogue's battle
  commands (112 in 21 dialogues) have usable values. The check also lists every monster party per cell and every
  dialogue's battle commands (for later warps). The two rat parties of the pine cells near the signposts (Overworld
  (12,7): 2 rats with a dialogue; (13,8): 10 rats) fight clean on Linux. Likeliest cause: the N64's 4 MB without an
  Expansion Pak (the port's heap is 256 MB, a 10-rat fight uses 3 MB): **moot on PC**. `bug-b03.txt` keeps the
  10-rat fight (reinforcements included) as a regression test.
- [x] **K3. B02 saves corrupted / the pak erased.** On PC the pak is a file: write it to a temp file and rename it
  over the old one (never a half-written pak), keep `saves/<pak>.bak` of the last good pak, never erase on a check
  failure without a backup, and log every pak repair. Candidates in `ContPakInit.cpp` (`check_controller_filestate`,
  still ROM bytes) read for a real cause. Script: a save, a simulated interrupted write (a tool that truncates the
  file), a load that recovers from the backup.
  Done 2026-10-26 (`src/port/contpak.cpp`, no game code): A4 M6 already wrote the pak through a temp file and a
  rename, restored a damaged ID from its copies and the page table from its backup; K3 adds `<pak>.bak` (the previous
  image, rotated on every write), recovery at start-up when the file isn't a usable pak (wrong size, all IDs bad,
  both tables bad, a broken note chain: `ImageUsable`) and `.bak` is, with the bad file kept as `<pak>.bad`, and a
  log line for every repair and note erase. Checks 333-336 (the backup after a write; a truncated pak and one with
  both tables damaged recovered from the backup; no backup: the game's repair box as before). The game's own code
  never formats a pak and erases only one note at a time, so nothing more to guard; the N64 reports (third-party
  paks, 100 h saves lost) can't happen on a file. Done in the check harness rather than a script.
- [x] **K4. B06 the ending never unlocks in Theatre.** `Cinematic::EndCase` sets the flag in RAM and goes to the
  credits; nothing saves after. Fix: after the credits, write the theatre flags back into the save the game was
  loaded from (a quiet save of the flag bits only, or the flag kept in a port-side file per pak). Reproduce with
  `flag` + the credits state (`gameStateA` 19) + a title Theatre check; script `bug-b06.txt`.
  Done 2026-10-26, the port-side file: `include/port/theatre.h`, `src/port/theatre.cpp`. `setEventFlag(flag, true)`
  notes any of the four cinematic flags (3, 569, 590, 601: "Gabrion's Search", "Shadow Self Merge", "Rooughah
  Naming", "Coronation of Alaron") in `<pak>.theatre` beside the pak at once; `TheatreMenu::AddAvailableCinematics`
  shows an entry when the save's flag or the list says so. Saves untouched (additive). Checks 337-338 (the titles
  name Cinematic0-3; the ending's flag noted and read back by a new run, other flags not). No script: a script can't
  reboot; Jeremy's test is F2 `Cinematic3` on, restart, Theatre.
- [x] **K5. E02 the buy/sell loop.** `Party::Barter` floored so the sell price never beats the buy price (-1/3);
  preset `fixes`. Script: `recruit` a merchant, `stat` the skill, a shop visit with `expect` on the prices (needs a
  status line for the shop's prices, or the log).
  Done 2026-10-26: `Port_BarterFloor` in `Party.cpp` floors the factor at -0.30 (a 30% discount at most; the shop
  buys back at 65%); check 339 sweeps every skill pair (0-20 x 0-20) and price (1-30000) through `GetGoldPrice`'s
  two formulas: no loop floored, 3.1 million unfloored. No script (the check covers the arithmetic).
- [x] **K4b. The title menus move with C-up / C-down too** (Jeremy: the arrow keys): `IntroMenu` routes them to
  Up / Down; `menus.txt` presses them on the title (its sound SHA-1 is now `9223ae1e27112894489c183a640397c2b335197b`).
- [x] **K6. E07 equipping on a buffed Strength.** `canEquipWeapon` / `GearMinStatCheck` test the trained `Base`,
  not `getBase` (which adds `magicMod`); and when a buff ends (`RemoveStatBuff`) gear the base no longer allows is
  moved to the inventory with a message. Preset `fixes`. Script: `stat` STR low, a Strength potion / `cheat`, equip,
  wait, `expect` the slot empty.
  Done 2026-10-26: `CharStats::getTrained` (the trained value, capped) in `canEquipWeapon` and `GearMinStatCheck`
  in place of `getBase` (which is the trained value plus spell and potion buffs; equipment bonuses never counted,
  they live in `Modded`). No unequip on expiry: nothing illegal can be equipped any more. Check 340-341 (Alaron,
  STR 15, and the Cyclops Club, needs 25: too weak; +10 by magic still too weak, where vanilla allowed it; +10
  trained allowed) in check mode with an `Entity::Init` sheet (the flag table loaded for it). No script.
- [x] **K7. Q02 attacks miss too often** (moved to Reimagined R07, 2026-10-31: the remaster keeps the shipped hit
  chances; the plan below kept for R07): measure first (`encounter` x N with a hit/miss counter
  logged by the tool: `Port_ToolsHitStats`), then a CVar `gAmannAccuracy` scaling the hit chances in `AttackCalc1`
  and the ranged/thrown formulas (and the night x0.7 / moving x0.8 factors softened); the options line on the Game
  group; planned numbers with Jeremy from the measurement.
- [x] **K8. Q01 combat is slow** (covered for this version by L7's ENEMY TURNS and BATTLE FADES, 2026-10-31;
  Reimagined R06 goes further; the plan below as written): a CVar `gAmannFastCombat`: the enemy turns' animation and
  camera waits shortened (`Turn.cpp`, `GameCombat.cpp`, `CombatCamera.cpp`), measured with `tools-fight.txt`'s
  retrace counts; the options line.
- [x] **K9. B07 dead members gone for good** (covered for this version by the REVIVAL, IF ALARON FALLS and
  SAPPHIRE GEM rows, 2026-10-31; Reimagined may change more; the plan below as written): `BringOutYourDead` keeps the dead member's record
  and revives them after the battle at 1 HP (or on returning to a town; Jeremy's call), and the Sapphire Gem
  revives in the menu. Script: `encounter`, `lose` one member (god off, a `stat` of 1), `win-battle`, `expect` the
  member back.
- [x] **K10. B17 / E04 wand and scroll charges.** The stack and the equipped wand share one `ItemInstance`'s
  charges (`MoveEquipToInventory`, `EquipGearWithCharges`, `InitArmor`'s swapped arguments): charges per instance,
  no refill on equip. Script: a wand given (a tool `give <item>` is needed: K10a), equipped, used, a battle, `expect`
  the charges.
  Done 2026-10-26 (moved ahead of K7-K9: bugs first). The data rules a bit-width wrap out (wands hold 10, the Wall
  of Bones wand 5, scrolls 1). The causes: `SaveParty::LoadGear` took `EquipGear`'s result (0) as the slot, so
  every piece's saved charges went to gear slot 0 (a wand there got the next piece's: 0 for gear without a spell,
  the "dummy wand"; a wand further on came back full after every load: E04); `EquipGearWithCharges` found the new
  piece by ID (two of the same wand: the second's charges on the first). Both use the slot `EquipGear` fills. Found
  on the way: `ItemInstance::RemoveStatSpell` never freed the charges' spell (`FreeChargeSpell`, the ROM's own, was
  never called): a leak every time an item with a spell is freed, on a 4 MB N64 a candidate for B05's crashes;
  and `Entity::UnequipAll` took off every second piece only (no recruit starts with two, so it never showed). Checks
  342-345. Left for K10a: inventory stacks share one charge count (Jeremy: a used wand gets its own slot).
- [x] **K10a. A used wand or scroll keeps its own inventory slot** (one stack per ID shares one charge count; a used
  wand returned to a stack sets the whole stack's charges). About 40 call sites look items up by ID: plan first.
  Done 2026-10-26: `PartyInventory::AddItemKeeping` (an item put back joins a stack only with the same charges and
  stat change, else a new general slot: the five unequip paths), `TakeItemAt` (equipping takes the selected slot:
  the five equip paths), and `AddItem` puts a new item on a stack still as new (a fresh wand never merges into a
  used one). Items without charges or a stat change stack as before; the save already keeps every slot. Other
  lookups by ID (selling, quests, potions) still take the first slot of an ID. Check 346.
- [x] **K10b. Item tools and `bug-b17.txt`** (done in P4, 2026-10-31; planned 2026-10-26, Jeremy: "planned" is enough for now): script
  commands `give <item> [count]` (through `AddItem`), `equip <member> <item>` / `unequip <member> <item>` (through
  the game's equip functions), `charges <member> <item> <n>` and `expect charges ...`; an F2 "Give item" box with
  the ROM's item names. `bug-b17.txt`: two Wall of Bones wands given, one equipped and set to 2, a library save and
  load, `expect charges` 2 (vanilla: 5), unequipped, two inventory slots. B19 and B20 need `give` too.
- [x] **K11a. B23 saving in glitchy spots** (2026-10-26): reproduced with the new test tools `place <x> <y> <z>`
  and `where`: past the edge of a cell with no cell beyond it, `ConfirmPlayerWithinZone` sent the player into the
  missing cell and the game CRASHed ("LoadGameBorgScenes: Center scene not in Borg"); a save made there crashed on
  every load. Now the player is held one unit inside his cell (`port/map_guard.h`: `Port_MapCellExists`), and
  `QuestData::Teleport` moves a saved position past a near edge one unit inside, and a saved cell that isn't in
  its region (or a position that isn't a number) to the region's first cell's middle. Under the map the game
  recovers by itself. Left for B13: the world's edge has no ground, and the game's fall rescue there loops (lifts
  the player to his cell's start spot at y 10, he falls, again). `bug-b23.txt`.
- [x] **K11b. B13 falling through the ground** (2026-10-26): the game rescues Alaron when he falls faster than 0.3
  by putting him on the older of his last two safe spots (`Actor.cpp`; spots taken while touching ground, every
  unit moved; at spawn both are the spawn point, which can be in the air). It rescued again while he fell from the
  spot, and at the world's edge that never ended; a spot in another cell only changed the cell numbers. Now one
  rescue per fall (cleared on touching ground), a spot with nothing below -> the map's nearest reference point with
  ground, a spot in another cell -> the load-game teleport; and a save made off the ground (falling, or past the
  edge) keeps the last safe spot (`QuestData::CopyEngineZone`, on the save's copy only: a battle's return spot stays
  the game's). Test tool `expect-standing`. `bug-b13.txt`; `bug-b23.txt` now also expects him standing.
- [x] **K11c. B24 crash when swapping party members in Terminor** (2026-10-27): not reproduced. In Terminor, four
  in the party, Godric and Niesen swapped ten times (`dismiss` through `Party::removeAliveMemberByID`, as dialogue,
  and `recruit`) with saves and loads: no crash, the game heap the same after every cycle (a first measurement
  without waits showed 4.3 KB a cycle: the free queue, emptied every frame, hadn't run). Moot on PC like B03 (the
  N64's memory; K10's item leak would grow with every swap of members carrying gear with spells). Fixed on the
  way: `SaveEntity::BenchParty` freed an empty place's stored sheet's contents but not the sheet; the bench copies
  read the source item's stat change / charges unchecked. Tools: `dismiss`, the heap in `where`, `warp <region>
  -1 -1` (the region's first usable cell), and `warp` into another region now goes as a load does (it loaded the
  new region with the old cell: "Center scene not in Borg"). Check 347 (every recruit made and freed gives back
  every byte). `bug-b24.txt`.
- [x] **K11d. B04 freeze on the first entry to the bog** (2026-10-27): not reproduced, moot on PC like B03/B24. A
  flag finder in the data check (`AMANN_FIND_FLAGS=414,5128` lists every map object and dialogue line that sets or
  checks those flags, with the region, cell and position) traced the first entry: a trigger at the bog's edge
  (Overworld (12,16) at (81, 53), and (12,17)) sets flag 414 (the journal's notice, which waits for a button), then
  a conversation depending on the party (flags 5128-5132, dialogue files 1139-1145, cells (14-16, 16-18)). The
  Rheda/Godric (1139), Becan/Abrecan (1140) and Keelin (1145) conversations run to the end; Brenna's (1142, its
  flag needs more than Brenna) not reached (bog monsters attack first). `bug-b04.txt` (the Rheda/Godric route).
- [x] **K11e/K11f. B10 and B25, Sholeh** (2026-10-27): both reproduced on Linux and fixed. B25: her desert talking spot
  (Overworld (19,26), dialogue 1197) is shown by computed flag 5432 (flag 490, the Chaos Major group beaten, without
  622 or 492, the Ugarit gate); joining (523) isn't in it, so she stood there until Ugarit, and her "You have
  returned" talk added her a second time (`Party::AddMember` never checked): two Sholehs. Fixed: `AddMember` refuses a
  character already in the party; a talking NPC (a monster party with a dialogue) isn't shown while its character is
  in the party (`some_monster_check`; the check lists the 36 such NPCs of 14 recruits). B10: at the Ugarit inn
  (dialogue 1220) a first talk with a full party gives her tales, which set 522; every later talk then takes the
  branch whose "Will you join me?" ends without adding her (line 12), so she could never join. Fixed by a dialogue
  data fix applied when the file loads (`src/port/dialogue_patch.cpp`: line 12 adds her and goes on to line 37, as
  the other branch does). Research tools: `AMANN_FIND_VALUES`, `AMANN_DUMP_DIALOGUE`, `AMANN_EXPLAIN_FLAGS` (how a
  computed flag is made), each map NPC's show flags in the party list; script tools `expect party <n>`, `expect npc
  <hex> on|off`, waits on `line <n>` (the conversation's line), `where` lists the cell's talking NPCs, the NPCs
  standing, the whole-map position and the conversation's line; `warp` refuses during a conversation (it crashed:
  the talk's actor freed). Found on the way (Windows only): a dialogue answer's line was read from the answer widget
  after it was deleted (`DialougeClass::ChooseAnswer`, as in the ROM); on Windows the line came out wrong and its
  "text" overran the text box into Sholeh's animation: a crash. Fixed (a likely part of B05). Checks 348-350.
  `bug-b10.txt`, `bug-b25.txt`.
- [x] **K11g. Faster test scripts** (2026-10-27, Jeremy's ask): `skip-splash` (a script line, read at load) skips the
  splash screens in a scripted run, as `--skip-splash` now does with `--script` too; the recorded scripts don't ask,
  so their timing and sound SHA-1s are unchanged. `start-game` replaces the 19-line new-game preamble every bug script
  copied: the same presses (New Game, the default name, the cinematic skipped, the first conversation pressed
  through) at turbo 8 with the skip tool, ending at turbo 1 walking at the start (the same spot and state). Every
  bug script uses both: each starts walking in a few seconds instead of about a minute.
- [x] **K11h. B21 Tamberlain missing in Terminor** (2026-10-27): reproduced and fixed. The innkeeper of the Staggering
  Ogre is three map objects shown by computed flags: the first meeting (5397: none of 372 the Ardra talk, 400 the
  trolls' rumour, 399 the troll bridge fought, 402, 3149), afterwards (5398: 372 and not 481, into the desert) and the
  reunion (5399: 548 and 551). Fighting the trolls before the Ardra talk hid the first and never showed the second.
  Fixed by a flag-rule fix applied when the table loads (`src/port/flag_patch.cpp`): 5397 reads 5398's inputs, "neither
  372 nor 481" (the input lists are shared: 5606 reads one of 5397's, so 5397 is pointed at 5398's list rather than
  its own changed). Computed flags are worked out after every load, so old saves are fixed too. Research tools:
  `AMANN_LIST_MAP=<map file>` (every object of a map: kind, position, bits, flags, a trigger's own flags, a party's
  avatar and dialogue); the flag finder also matches a trigger's own flags. Check 351. `bug-b21.txt`.
- [x] **K11i. B28 Cheat Death "sometimes doesn't save"** (2026-10-27): not a bug, works as designed (Jeremy: close
  it). A killing blow leaves the character alive with twice the casting power in hit points, once; the effect lasts
  level x 30 seconds, a combat round takes 10 s off (3 rounds a level), and out of combat it counts down with the
  game's clock (cast before a fight, it is usually gone by the first blow). Check 352 runs it on Alaron.
- [x] **K11j. B22 a gold check stops the game** (2026-10-27): reproduced and fixed. Command 31 (a dialogue's gold check)
  read the gold cut to 16 bits: with 65535 in the low half (0xFFFF, as the GameShark's max gold 0xFFFFFFFF) the value
  is the script's "no value" mark, the check had one line that fit and kept the value for the next step, which then
  found nothing: the game's CRASH "Invalid node to evaluate" (debug text; a freeze in the retail game). And 65536 gold
  read as none. Fixed: the value is capped at 65000 (a range's "no upper limit"). New script tools: `talk <hex entity>`
  (start a talking NPC's conversation as A beside it does, from anywhere: Tamberlain stands behind a counter),
  `gold <n>`, `expect gold <n>`. `bug-b22.txt`.
- [x] **K11k. B26 chests found already open; B09 looked at** (2026-10-27). B26 reproduced and fixed: three pairs of
  different chests share their opened flag (Overworld (2,14) / (5,9): 1854; Overworld (8,10) / MiscInteriors (1,9):
  1654, and the blown-up flag 1655; two Goblin Camp rooms: 1928), so opening one showed the other opened without its
  loot. A map-object fix applied when a map loads (`src/port/map_patch.cpp`, `loadBorg9`) gives the second chest of
  each pair flags 4990-4987, which no dialogue, map object (any 16-bit field), computed flag or code uses (the data
  check lists the free flags and checks these). Left: two versions of one Goblin Camp room, and one chest placed twice
  in Overworld (15,16) / (15,17). Checks 353-354; a chest listing (shared and fixed opened flags). Script tools:
  `use <object>` (use a map object of the cell as A beside it does); `AMANN_LIST_MAP` shows containers' flags, loot and
  traps. `bug-b26.txt`. B09 (Sholeh talks as if met in the desert when she wasn't): her inn talk has no lines for that
  case, so it needs new text: left open, `needs text`.
- [x] **K11l. B27 Becan leaves his shop for good** (2026-10-27): reproduced and fixed. His shop (Erromon (5,3),
  dialogue 964) shows him by 5551, "neither 71 nor 194"; 71 is set by his inn talk (MiscInteriors (9,7), dialogue 927:
  "you can stop by the shop whenever you like") and otherwise only makes his potion a one-time gift. A flag-rule fix
  points 5551 at the second slot of its own list (194 alone): he is back in his shop after the inn talk. Check 355.
  `bug-b27.txt`.
- [x] **K11m. B11 the gate scene after the gate; B08 and B15 looked at** (2026-10-27). B11 fixed: Pandara's beach
  scene before the Jundar Gate (dialogue 1188, flag 5158: 458, 4239, not 479) never tested 480 (the riddle solved, the
  gate passed), so a party that skirted the beach met her later as if still on the way. A flag implication
  (`src/port/flag_patch.cpp`: 480 sets 479, in `setEventFlag` and when a save loads) marks her scene done once the gate
  is passed. Check 356, `bug-b11.txt`. B08 (Farris): his farewell (dialogue 1174) is one dialogue object on the forest
  road, Overworld (9,8), staged on that spot's reference points: another route out never plays it, and passing it much
  later does: `map data` (more trigger spots need a map editor). B15 (Shamsuk's Tower destroyed): the party's own plan
  (dialogue 1114, "destroy the tower. Then we kill him"): `not a bug`. Research tools: `AMANN_FIND_TEXT=<word>`
  (dialogue lines with it), the dumped dialogues' placements on the maps, and the flag finder lists a scene's end flag.
- [x] **K11n. B20 the Lighthouse Scroll's rank, B29 Mirror, B32 the shields; B19 looked at** (2026-10-27). B20 fixed:
  four scrolls have no spell (Know Aspect, Detect Traps, Detect Chaos, the Lighthouse Scroll) and the item detail read
  the wizard rank of "spell -1"; it shows none for them now. B29 fixed: Mirror's soak (level x 3 of spell power) was
  never taken off when the spell ended, so Mirror lasted until it had soaked that much; it ends with the spell now.
  B32 (new, found here) fixed: the Spirit and Starlight Shields gave back only half their protection when they ended
  (a lasting +level per cast, stacking). B19: the banner is a story event (a flag); nothing gives the "Banner of
  Gwernia" item, which has no effect: `not a bug (cut content)`, a possible enhanced row. Checks 357-358.
- [x] **K11o. B14 the floating palm; B12, B31 looked at** (2026-10-27). B14 fixed: a floating-model listing in the
  data check (`AMANN_FLOATERS=1`: scene objects above the ground triangle under them) finds a tree at Overworld
  (17,18), map 4418 object 11, model 2888 (263 uses, the only one off the ground), 2.59 above the sand; the map fix
  sets it on the ground (y -27.49). `bug-b14.txt` (screenshots). B12 (walls you walk through) and B31 (the hole in the
  sky, a texture wall): map geometry, `map data`. B05 closed as moot on PC (likely fixed; Jeremy).
  libultraship fix 5: modify-vertex colours (`G_MWO_POINT_RGBA`, the beach's particles) asserted in the Windows Debug
  build at that spot; Fast3D now writes the vertex colour.
- [x] **K11. The rest of the tracker** by severity (B23, B24, B04, B05 need reproductions; the map-data rows wait
  for a map editor), each with the same shape.
- [x] **K12. Wrap-up** (2026-10-27). `docs/BUGS.md` final (a "K result" section; the sheet's Status columns in
  step), this section closed.

### K result: what later stages inherit

- **Every `fixes` row answered:** 17 bugs and 3 exploits fixed, 4 moot on PC, 3 not a bug, 3 map data (B08, B12,
  B31: a map editor), 1 needs text (B09). Tallies in `docs/BUGS.md` "K result". Left: the `enhanced` rows (B07,
  B16, B18, B30, E01, E03, E05, E06, Q01-Q19), stage L.
- **Data fix tables**, each checked against the ROM's bytes before it applies and covered by the data check:
  `src/port/dialogue_patch.cpp` (borg13 lines), `src/port/flag_patch.cpp` (computed-flag rules, implications),
  `src/port/map_patch.cpp` (object flags, heights). Free event flags start at 4990 and go down (4990-4987 used).
- **Research tools:** `AMANN_FIND_FLAGS`, `AMANN_FIND_VALUES`, `AMANN_FIND_TEXT`, `AMANN_DUMP_DIALOGUE`,
  `AMANN_EXPLAIN_FLAGS`, `AMANN_LIST_MAP`, `AMANN_FLOATERS=1`; the script commands `skip-splash`, `start-game`, `talk`,
  `use`, `gold`, `expect party|npc|gold`, `line`, `where`.
- **Windows-only failures** (the Linux check never draws a frame): Fast3D asserts (libultraship fixes in
  `cmake/patch-libultraship.cmake`) and reads of freed memory, which a Debug build on Windows meets and Linux may not.
- 358 checks on Linux.

## Stage L: the enhancements (toggles)

**Goal (Jeremy):** the tracker's `enhanced` rows (B07, B16, B18, B30, E01, E03, E05, E06, Q01-Q19) as changes a
player turns on, vanilla the default. Bugs first, then exploits, then quality of life (Jeremy's order).

**Decisions (agreed with Jeremy in L0, 2026-10-27)**
- One table for them all, `src/port/enhance.cpp` / `include/port/enhance.h`: each row the tracker's ID, its flag name,
  a script name (the flag name in lower case, without its prefix: `FIX_POTION_PRICES` -> `potion-prices`), a CVar
  `gAmannEnh<Name>`, the options line's label, and its **settings**: two for a toggle, more for a scale (Jeremy: "like
  difficulties"). **Setting 0 is ORIGINAL on every row** ("as the game shipped"), the default. Each setting has a help
  line; where the original is a bug the help says so (E01's: "A BUG: BREWED POTIONS PAY UP TO 8X").
- The game's code asks `Port_EnhanceLevel(PORT_ENH_X)` (0 ORIGINAL) or `Port_Enhanced(PORT_ENH_X)` (not ORIGINAL), so
  a change sits behind one `if`.
- An **ENHANCEMENTS** group on the options page (title and pause menu), built from the table (line kind
  `OptionsLine_Enhance`, the row in `action`): adding a row adds its line. Right or A steps to the next setting, Left to
  the one before, both wrap; saved at once (CVar `Save()`). A row can be `titleOnly` (changed only from the title
  screen; from the pause menu its help says so): none is yet.
- Scripts: `enhance <name> <setting>` (by name, number, `off`; `on` only for a two-setting row) and
  `expect enhance <name> <setting>`. **A script starts with every row ORIGINAL and never saves** (not even the options
  page's steps), so the player's settings can't change a script's result or the recorded sound.
- The settings are **not kept in the save**: a save made with a row on loads with it off. A row that must change the
  save (Q19) gets its own save-layout version (K1).
- The existing settings (Sprint, Wide, the 2D filter) stay where they are: presentation and controls, not tracker rows.
- A preset later (all on) is one more line; not before the rows exist.
- Each row: research what the game does, a few-line plan for Jeremy's OK, the change behind its row, a check or
  script, the docs, the sheet's Status (`toggle <CVar>`, the row green).

**Answered without a row:** Q03 (run speed) by stage I0's sprint (2x, the button; `gAmannSprint`); Q07 (the pak in
controller 1 only) moot on PC: the pak is a file. Its 28 blocks mean one pak file holds four saves: **Q20** (more save
slots) is a new row if wanted. B19 (the banner) stays "not a bug"; an enhancement could give the item a use later.

**Order (agreed)**
1. **L0** the framework, with E01 (potion prices) to prove it.
2. **Bugs:** B07 revival (Life Gems cut late; `Party::BringOutYourDead`), B16 the Necromancy staff (research first:
   is it an item, does a dialogue offer it?), B18 key NPCs gone at night, B30 Escape's soft-lock (needs a way to learn
   and cast the spell in a script).
3. **Exploits:** E03 Wall of Bones and stat drains, E05 respawning enemies and gold, E06 chest rerolls on reload.
4. **Quality of life**, by severity: Q01 fast combat and Q02 accuracy (High); Q04 camera control, Q08 draw distance,
   Q09 shop stock, Q18 point-of-no-return warnings (Medium); then Q05, Q06, Q10-Q17 (Low; Q12's flag name proposed
   `QOL_MUSIC`), Q20 if wanted, and Q19 (a bigger party, `QOL_PARTY_SIZE` proposed) last: the party arrays, the menus,
   combat, the save. B19 last of all, if ever.

### Tasks

- [x] **L0. The enhancements' framework**, and E01 (potion prices). `include/port/enhance.h`, `src/port/enhance.cpp`
  (the table, settings, saver, script mode); the ENHANCEMENTS group (`OptionsConfig.cpp`, `OptionsConfigControl.cpp`,
  `optionsMenu.h`); the CVars read at start (`port/main.cpp`, not in a script); the F2 window's "Enhancements" section
  (a setting per row, this run only); `enhance` / `expect enhance` (`src/port/script.cpp`).
  **E01:** a potion's sell price (`WidgetInvShop::GetGoldPrice`) comes from a base capped by its recipe's
  ingredients' list price (spice 50, herb 10, gemstone 25, the gear table; recipes `potionRecipies`): ORIGINAL the
  game's (Restore, ingredients 150, sells for 1250), GENEROUS at most twice the ingredients (300), FAIR at most their
  price (150), STRICT at most what they sell for (75). Potions without a recipe (Aspect, Jumping: cut) keep their
  price; the cap only lowers. Bought potions sell under the same cap (a brewed potion and a bought one are the same
  item). The item's own price (shown in its details) is unchanged. Checks 359-360 (the table; every potion in the four
  settings, listed in the report). `tools/port/scripts/enhance-options.txt` (the group from the pause menu, each
  setting by Right, Left and A, four screenshots); `menus.txt` pages the new group (its sound changes: one more chirp).
- [x] **L1. B07, revival after the battle** (Jeremy, 2026-10-28: 1 HP after the battle, no gem, no healer). Research:
  `Party::BringOutYourDead` (after every battle) erases a member at 0 HP (saved record, gear to the inventory, death
  flag `FLAG_Party<Name>Death`); no revival text in the ROM (the Sapphire Gem's description: a rare and valuable
  gemstone); scripted deaths (Niesen 448, Dougal 582) are set by dialogue, untouched. The **REVIVAL** row
  (`gAmannEnhRevival`): ORIGINAL (the help: cut from the game), AFTER BATTLE (each fallen member gets up with 1 HP
  through `Entity::addHP`, before the deaths are counted, so nothing is erased or flagged). Script names allow `-` for
  a space (`after-battle`; checked per setting). New tools: `hp <member> <n>` (through the game's damage or healing),
  `expect hp <member> <n>`. `bug-b07.txt`: Brenna falls with ORIGINAL (party 1, flag 613 on), Godric with AFTER BATTLE
  (party 2, 1 HP, flag 616 off). Two new rows from the talk: **Q21** Alaron's fall needn't end the battle (next,
  research first) and **Q22** the Sapphire Gem revives a fallen member in battle (after Q21).
- [x] **L2. Q21, Alaron's fall needn't end the battle.** Research: `CombatTurn::NextTurn` ends the battle when Alaron
  is at 0 HP (`Combat_AlaronDown`: the game over, state 13, or the goblin ambush's knock-out, state 28, which drains
  his Strength); `PartyDead` the same when all fall; `BringOutYourDead` would erase a fallen Alaron and move the next
  member into slot 0; in a fight with the Shadow the battle ends when it reaches Alaron (the merge needs his figure).
  The **IF ALARON FALLS** row (`gAmannEnhAlaronFall`): ORIGINAL (the game over), FIGHT ON (the rest fight on while one
  stands, not in the goblin ambush or with the Shadow; after the battle he gets up with 1 HP whatever REVIVAL says).
  New tool: `fall <member>` (the game's finishing blow, `CombatEntity::Death`, `Combat_ActorDeath`, then one Z to end
  the turn being taken: `hp 0` alone left the turn waiting). `bug-q21.txt` (ORIGINAL: the game over's death scene),
  `bug-q21-fight-on.txt` (Brenna wins, Alaron back with 1 HP, party 2; both fall: the game over). `bug-b07.txt` now
  uses `fall` (the death flag set in the battle, cleared by the revival). Not scripted: the goblin ambush and the
  Shadow fights (left as shipped by the code; no script reaches them yet).
- [x] **L3. Q22, the Sapphire Gem as a life crystal** (Jeremy chose A, a life crystal, over a gem used on a fallen
  member: no wasted turns; "one gem each, used up when it saves": each member once per battle). The **SAPPHIRE GEM**
  row (`gAmannEnhSapphireGem`): ORIGINAL (a rare gem, nothing more), LIFE CRYSTAL. At a fatal blow in a battle
  (`Entity::DamageToLevel`, after Cheat Death: every blow, splash and drain in combat; not the Stamina costs of skills
  and spells, which Cheat Death doesn't cover either) a member not yet saved in this battle, with a gem (010E) in the
  pack: the gem is taken, they stay up with 1 HP, the combat box says "The Sapphire Gem shatters: X stands!". The marks
  are cleared in `clear_combat_func`. Alaron too (no game over). Tools `give <hex item> [<n>]`, `expect item <hex>
  <n>`. Check 361: Item_Sapphire is the ROM's "Sapphire Gem". `bug-q22.txt`. Rejected for now: B, the gem used on a
  fallen member (rebuild the fighter on the field), and a gear slot to wear it.
- [x] **B16 researched: not a bug (cut content), left as shipped.** The Staff of Necromancy is Ehud's Staff (`0739`),
  never given (Farris's dialogue 1176, Shamsuk's 0% drop, props only). Jeremy's branch for it went to a new list,
  **Reimagined** (the tracker's new tab, mirrored in `docs/REIMAGINE.md`): R01. **B08** (Farris's farewell) closed the
  same way: left as shipped (no story changes in the original), his arc in R01. **B09** (Sholeh's inn talk) too: R02.
  B12 and B31 stay open: map geometry, waiting for a map tool (a viewer to see and patch collision triangles).
- [x] **B18 researched: not a bug.** Terminor's shops keep a day/night schedule (flag 5284); the Helm of Defense is
  always sold at STTE06. Left as shipped; friendlier shop hours are Reimagined R03.
- [x] **B30 researched: not reachable (cut content).** Only Ardra knows Escape and trains no one; its scroll is given
  nowhere. Left as shipped; the likely soft-lock (`Escaped()` removes the target mid-animation) and making it a working
  spell are Reimagined R04. Stage L's bugs are done: E03, E05, E06 next.
- [x] **E03 researched: not a bug (strong by design).** A drain or hold spell only stops a target moving (0 INT, WIL,
  DEX or STR; Weakness keeps END at 1); resist rolls; the Marquis has none against Wall of Bones, on purpose. Left as
  shipped.
- [x] **L4. B33 (new, found in E03): the Stamina spell lowers Stamina.** `ApplySpellEffect` took 2 per rank (the decomp
  marked it a bug) and its end took 2 per rank again; with the ROM's line repeated casts drain to 0 and the byte wraps.
  Fixed outright (a `fixes` bug): +2 per rank, taken back when it ends. Check 362 (ranks 1-10; it fails with the ROM's
  line: rank 1 30 > 28 > 26).
- [x] **L5. E05, treasures that refill.** Flagless objects are remembered only by the voxel chart (10 door trips, kept in
  the save): the game's regrowing plants (85) and returning monster packs (234) use it by design (kept). Four
  treasures have no flag, unlike every other (1000- and 1500-gold containers, 555- and 444-gold piles): they get flags
  of their own in `map_patch.cpp` (4986, 4985, 4984, 4982; the piles' bits as the others'). Tools: `doors <n>` (the
  chart counted down as n door trips), `use` refuses an inactive object (it ran the take function on a hidden pile).
  `bug-e05.txt` (the ROM: back after 10 trips, 888; fixed: stays gone). The data check's "map fixes" check covers the four.
- [x] **E06 researched: not a bug (random by design).** Chest loot is rolled when opened, with the running generator.
  Left as shipped; loot fixed per chest is Reimagined R05. **Stage L's bugs and exploits are done**; the Q rows next
  (Q01, Q02 High first).
- **Q01, Q02 moved to Reimagined (R06, R07)** (Jeremy, 2026-10-28: the original keeps its native gameplay, minus the
  broken things). The other Q rows to sort the same way: gameplay changes to Reimagined, presentation and convenience
  (what the player sees and is told, how the game is run on PC) as port settings.
- **The Q rows sorted (Jeremy agreed, 2026-10-28).** To Reimagined: Q05 (R08), Q09 (R09), Q10 (R10), Q15 (R11), Q19
  (R12), and Q17's area-spell half (R13). Staying as port settings: Q04 camera, Q06 HUD stamina and components, Q08
  draw distance, Q11 map markers, Q12 music gaps, Q13 the Merchant discount shown, Q14 Troubadour explained, Q16 why a
  spell was resisted, Q17's movement edge, Q18 point-of-no-return warnings, Q20 save slots. The rule changes already
  built (E01, B07, Q21, Q22) stay as optional settings, ORIGINAL the default.
- [x] **Q04, the camera: done by I2** (the right stick while walking; the held camera pulls in at walls). In
  conversations every shot is the developers' (logged 2026-10-29): turn toward who you talk to. A **Watch list**
  (`docs/WATCHLIST.md`, the tracker's "Watch list" tab) collects places for testers to pin down with F11: unfound
  collision spots (B12, B31), floating-model leads, bad conversation shots.
- [x] **L7. Combat speed (Q23, Q24; Jeremy, 2026-10-29: "a PC port, not an N64").** Timed: loading a battle is 1.6 ms;
  the time goes to the walks, a fixed 2 s pause after a move (state 24), a 1 s wait after hits (state 4) and the fades.
  The game is delta-based (the N64 ran with 2-3), so **ENEMY TURNS** (ORIGINAL, FAST x2, FASTER x3) multiplies the delta
  in a computer-controlled turn and the waits (`Port_EnhanceCombatTimeScale` in `Combat_GameState`), and **BATTLE
  FADES** (ORIGINAL, SHORT) the four fades x3 (`FadeToTrekState`, `initGameTrek`, states 31 and 12). Walks speed up
  ~2x (steering once per drawn frame), the rest 3x: the enemies' opening turns 606 -> 270 frames. The port's log times
  each part ("battle: ... after N ms"). Check 363 (the scale per state and setting), `combat-speed.txt`; `fight`'s
  sound unchanged. **Next (agreed):** CUTSCENE SPEED in conversations (the pans and gestures you can't click through,
  x3), then holding a button 5 s to skip a conversation **to its next question** (the lines' effects still happen).
- [x] **L7b. ENEMY TURNS at x1.5 / x2 (Jeremy, 2026-10-30: x3 "might as well auto decide the battle").** The scale in
  half steps, x1.5's spare half frame carried to the next (`Port_EnhanceCombatDelta`). Check 363 (10 frames of 1 at
  FAST make exactly 15, at most 2 a frame). BATTLE FADES unchanged.
  Help lines (Jeremy): ORIGINAL "AS SHIPPED: THE ORIGINAL PACE", FAST "1.5X: QUICKER, STILL EASY TO FOLLOW", FASTER
  "2X: QUICKEST, EASY TO MISS AN ATTACK". **For the changes write-up (Jeremy, 2026-10-30):** even at ORIGINAL the port
  plays faster than a real N64 (which often slowed down: delta 2-3), so the write-up needs a note about the speeds.
- [x] **L8. CUTSCENE SPEED (Q25).** A conversation's locked moments (the menu hidden: script cameras, gestures' and
  commands' timers, actors moving; 881 of the opening scene's 1962 frames) at ORIGINAL / FAST x1.5 / FASTER x2
  (`Port_EnhanceCutsceneDelta` in `Dialog_GameState`); reading time as shipped; the scene's closing fade as shipped.
  Opening scene, A every half second: 1179 / 867 / 741 frames. Check 364, `cutscene-speed.txt`; `new-game`'s sound
  unchanged. **Next:** holding a button 5 s to skip a conversation to its next question.
  (Found in L9: talks with people on the map run in the walking state, not `Dialog_GameState`: CUTSCENE SPEED covers
  scenes only. Extending it to map talks is a later option.)
- [x] **L9. Hold Start 3 s to skip a conversation to its next question (Q26; Jeremy: Start, held; 3 seconds after trying 5).** Always available, no setting. `src/port/dialog_skip.cpp`: the hold counted in the controller read (after
  the script's and the tools' pads), a bar drawn over scenes (`Dialog_GameState`) and map talks (`tick_trek_features`),
  then turbo x8 (main loop, audio dropped) with A fed one read in eight until a question (2+ answers) or the end. Script
  `conversation-skip.txt` (the opening to the map; a 1.5 s hold does nothing; Tamberlain stops at his question). Sounds
  unchanged (new-game, menus, fight, late-skip, pause).


## Stage N: the port's remaining Q rows (planned 2026-10-30)

**Scope (Jeremy, 2026-10-30):** the Q rows left for the original game, "look good for the base / original game"; Q11
(the opening, getting lost) moved to Reimagined (R15). Each is research first (what the game does, numbers from the
ROM), a plan for Jeremy's OK, then code; a new behaviour is a setting with ORIGINAL the default (or always there when it
changes nothing unless used, like the right stick); information shown is still a setting unless Jeremy says otherwise.
The order: by severity, then the ones the research has already found.

- [x] **N1. Q08 draw distance (Medium).** (2026-10-30) Found: scenery is drawn within its own `header.size` (median
  40 units, 90% at most 50: the pop-in), the far plane 180, the fog 996 - fog x 40 to 1000 in screen depth (from ~105
  on a clear day; weather fog 25-43: design), the 3 x 3 cells (the land ends 101 units out at a cell's edge). Built:
  **DRAW DISTANCE** in the Graphics group (a table row, `draw-distance`): ORIGINAL / FAR (scenery x2, far plane 240,
  one ring of draw-only cells) / FARTHER (x3, 330, two rings): `src/port/draw_distance.cpp`; the display list and the
  transparent-model table bigger on PC. Script `draw-distance.txt`. The stutter is the N64's.
- [x] **N2. Q18 point-of-no-return warnings (Medium).** (2026-10-30) Found: Shamsuk's Tower (the EhudTower region)
  has no teleporter out; the voyages to the Namer's Isle (scene 1057) and Chaos Island (1062) are scenes from Port
  Saiid's dock, the ships back scenes shown by computed flags 5088 / 5031; the "bridge" is no one-way. Built: **ONE-WAY
  WARNING** (ORIGINAL / WARN, `no-return`): the game's choice box asks "...Go on?" (Go on / Stay) at the tower's door,
  the two voyage spots and the later ships (`src/port/no_return.cpp`, hooks in `teleporter_func` and
  `dialouge_vobject_func`). Fixed on the way: `gVoxelUseFuncs` had 11 of the ROM's 13 entries (a disarmed door
  crashed). Script `no-return.txt`.
- [x] **N3. Q13 the Merchant discount shown (Low).** (2026-10-30) Found: the haggle factor is (the shopkeeper's
  Merchant - the party's best) x 5%, floored at -30%, for 15 - skill Stamina; never shown. Built: **PRICE DETAILS**
  (ORIGINAL / SHOWN, `price-details`): a line under the shop's value: "Merchant -20 percent" / "Shop +15 percent" /
  "Too tired to haggle" (the font has no % glyph). Script `price-details.txt`; the `skill` script command. Open: `warp 8 13 5` (Terminor (13, 5)) crashes
  in `BorgAnimDrawSceneRaw`, before N1 too.
- [x] **N4. Q14 Troubadour explained (Low).** (2026-10-30) Grown into an audit of every skill against its description
  (`docs/SKILLS.md`). Built: **SKILL DETAILS** (ORIGINAL / WITH NUMBERS, `skill-details`): the skills popup's text with
  the numbers for all 18 lines (`src/port/skill_details.cpp`); two bugs found as fix rows, ORIGINAL by default:
  **THIEF HIT BONUS** (FROM BEHIND: the +10 per level only with a backstab, as described) and **RANGER HARVEST**
  (SCALED: a plant's amount x (1 + skill / 10); as shipped the skill changed nothing). The Diplomat's floor of 2 stays
  (design, Jeremy). Check 366.
- [x] **N5. Q16 why a spell was resisted (Low).** The resist roll (`CombatEntity.cpp` ~1754) and the combat text box:
  name the reason (magery, spell level, Intelligence). **Found:** two rolls hide behind the two messages. "X fails to
  cast the spell" is the casting roll: chance = INT x 4 + cast level x 6 + level, x the time of day (solar: 0.75 /
  1.25) or the moon (lunar: 0.5-1.5), x the Troubadour's song, at least 5, against d100; **the cast level is the
  spell's level capped by the Wizard skill** (Wizard 0: the level counts for nothing); a roll at or under
  min(Wizard, chance / 5) is rescued (`SkillCheckFloat`); the margin's step on the skill ladder (0, 26, 46, 62, 81,
  96, 111...) is the spell's **power**. "Y resists the spell" is the target's roll: will = WIL x 3 + END + LV (+ 6 per
  level of a Vs spell; x 1.25 / 0.75 by aspect) against d100; the margin's ladder step is the **strength**, and the
  spell is resisted when strength >= power, else weakened by it (silently); a Mirror soaks the difference. The same
  "resists" text also hides a cap: control and petrify spells fail once 3 foes are controlled or stone
  (`IsControlSpellBlocked`); an empty wand says "fails to cast". Resistances multiply the damage without a word.
  **Built: SPELL DETAILS** (ORIGINAL / WITH NUMBERS, `spell-details`, `src/port/spell_details.cpp`): the same
  messages with the numbers ("Alaron fails to cast: rolled 70 vs 48 (INT 1, spell lv 10, night x0.75)", "Bandit Boss
  resists: will 57 vs roll 5, strength 3 holds off power 3", "Goblin resists the spell: 3 foes already controlled or
  stone", "Alaron has no spell charges left") and the "<spell> cast on <target>" line with ", power 6 - 2" and
  ", resists: damage x0.50" / ", immune: no damage" / ", vulnerable: damage x2.00". The log has every roll in every
  setting. Test tools: `roll <n>|off` (every die shows n), `spell <member> <index> <level>`, `expect text <words>
  [timeout <n>]`. Script `spell-details`. Check 367.
- [x] **N6. Q06 stamina and spell components on screen (Low).** The combat HUD (`src/combat/ui/Gui.cpp`) and the
  party's figures (`HealthGold.cpp`): show stamina and a spell's components where they are needed. **Found:** HP =
  Endurance + Stamina + level and damage drains the Stamina first (`Entity::DecreaseHP`): the health bars already hold
  the stamina as their first-lost slice, unmarked; the number is only in the stats list. Spells cost the spell's
  stamina - the cast level (at least 1) and an ingredient; the battle's spell menu lists names only and leaves out a
  spell whose ingredient is missing; a spell the caster can't pay fails after aiming ("Not enough ST"); at 0 stamina
  hits are x0.8 (ranged x0.9), the fighter is hit x1.15 easier, the Troubadour stops. **Built: BATTLE INFO**
  (ORIGINAL / SHOWN, `battle-info`, `src/port/battle_info.cpp`): the stamina slice in yellow on the battle portraits'
  bars (`CombatDrawHealthbar`) and the party menu's bar (`WidgetHealthGold`, a tinted band over the bar's right end);
  the battle's spell menu 220 wide with every spell as "Fireball  14 ST  Spice x3", dimmed when the caster can't pay
  it now (stamina through the equipment's bonuses, or the ingredient; the missing-ingredient spells listed too, the
  cast's own message says what is missing); the pause menu's spell panel's "Requires" line as "Spice x3, 14 ST"
  (or "14 ST" alone). Jeremy: "like dimming unaffordable spells". Script `battle-info`. Check 368.
- [x] **N7. Q29 the seams between cells (Jeremy, 2026-10-30: hairline sky-coloured lines along long ground edges and up
  a cliff).** **Research (a census harness over 13 cell models, 6,081 triangles):** inside a cell the meshes are
  watertight (no T-junctions, no near-miss vertices); every mismatch is at a **cell boundary**: the vertices two
  cells share land 0.03-0.06 units apart (x16 units; after each cell's own part matrices), never exactly together.
  On the N64 the same gaps hid behind 320 x 240 and the TV's blur; at PC resolution each is a crisp line near the
  camera. **N7a GBI_FLOATS:** vertices (`Vtx.ob`) and matrices (`Mtx`) are floats for libultraship's Fast3D and the
  game alike (`add_compile_definitions(GBI_FLOATS)` before `add_subdirectory(libultraship)`; the Borg2 converter
  writes 24-byte vertices and rescales each G_VTX's segment offset; `guMtxF2L`/`L2F` copy floats; check_borg
  compares floats): the 16-bit vertices and 16.16 matrices could not hold a welded position. **N7b the weld**
  (`include/port/seam_weld.h`, `src/port/seam_weld.cpp`): when a cell's model is first drawn (its part matrices
  computed), every vertex within 0.25 of a vertex of an already-drawn neighbour (the 3 x 3, and the DRAW DISTANCE
  far cells) is moved in its own model space onto it (the inverse of the draw's matrix); the first cell drawn is the
  reference; a cell loaded again snaps to what is there. Always on (broken content); `AMANN_NO_WELD=1` for
  comparisons; the log: "seam weld: cell (x, z) model: 62 of 2255 vertices moved ...; farthest 0.125, left 0.00017".
  **A build lesson:** a `FORCE=1` Linux build cut short by the shell's timeout left 99 objects compiled without the
  define (their times looked fresh): mixed struct layouts (playerData 2064 vs 2128 bytes) crashed the rat fight and
  changed new-game's sound; `build.sh` now throws every object away on FORCE. All sound SHA-1s unchanged.
- [x] **N8. Q17's movement edge (Low; 2026-10-30).** **Found:** a fighter may move anywhere within a circle of radius
  `moveRange` around where its turn began: the stick walks the actor freely and `edit_playerdat_combat_pos`
  (`Actor.cpp`) holds it inside the circle (`WalkActor`'s tether). `moveRange` (`CombatEntity::SetMovementRange`)
  comes from dexterity through `DEX_steps` `[0,0,0,3,7,12,16,21,26,28,30,33,36,38]`: DEX 1-3 → 3, 4-7 → 4, 8-12 → 5,
  ... 37+ → 13; Haste adds its level, Stellar Gravity takes it; next to an enemy at the turn's start, playing music
  or near the Shadow → 1 (the Shadow case re-made mid-move, `movement_checking_shadow`); Pochanargat 0. The game
  draws the circle as pennants (`CombatMarkers::Create`; a 0.41 x 1.08 red / white / cyan model) at `moveRange` +
  the body's radius: **6 for a range up to 3, 16 up to 7, 20 beyond** (`SetCount`): a hexagon of dots 3.4 apart for
  a new fighter, nothing between them. **Done: MOVEMENT EDGE** (Enhancements), `PORT_ENH_MOVE_EDGE` (`move-edge`):
  ORIGINAL; **DENSE** (a pennant every 0.75 units of the ring, `PORT_MARKER_MAX` 128); **RING** (the game's pennants
  and a 0.12-wide white translucent line on the ground at the true edge, radius `moveRange`, sampled every half
  unit through `SetMarker`, drawn as plane-object triangles: `include/port/move_edge.h`, `src/port/move_edge.cpp`).
  Every fighter's turn (Jeremy: "both"). Script `move-edge.txt` (four screenshots). `fight` unchanged.
- [x] **N9. Q12 music gaps, sparse effects (Low; 2026-10-30): research only, closed as design.** The ROM's music is
  region songs (`LoadMap`/`SetBGM`, re-run at every cell change, a cell crossing being a teleport) for some regions
  and the Overworld's south-east corner, plus 13 music objects (circles of 70-145 units on the towns' gates and the
  bog's tower door, loudness falling linearly); 136 of the Overworld's 172 cells and eight regions have none; nothing
  missing, hidden or failing to load (a census over every map). Jeremy: "it is a remastered. It isn't a QoL": moved
  to Reimagined **R16**. Findings in `docs/BUGS.md` Q12.
- [x] **N10. Q20 more save slots, and each game its own settings (Low; 2026-10-31).** **N10a:** the save menus
  already read the pak directory's 16 notes (`SaveFileMax`); only the pak's 123 pages held them to four. The pak file
  has **four banks** now (`src/port/contpak.cpp`; libultra's own way to a bigger pak: entries `bank << 8 | page`, a
  page table per bank, 128 KB): 492 pages, **16 saves**. A 32 KB pak (or an emulator's four-pak file) is grown on
  opening, the old file kept as `.bak`; the game's byte counters clamp at 255 (the pak manager prints the real count
  through `Port_ContPakFreePages`). **N10b (Jeremy's design):** each game keeps its own ENHANCEMENTS settings, so two
  play styles never overwrite each other. The title's Options page keeps the global groups only; after the hero's
  name a **FOR THIS GAME** page (`OptionsPage_NewGame`, `IntroM_NewGameSettings`) shows the rows a new game starts
  with (kept in the config: the CVars, `Port_EnhanceTemplateLevel`) and BEGIN; the pause menu's group, now
  **ENHANCEMENTS: THIS GAME**, changes the running game's only, written into every save (layout version 2,
  `Port_EnhanceSaveBits`: a count and 3 bits a row) and read back on a load; a save from before N10 takes the
  new-game choices (Jeremy: "safe to override all files with the title basic settings"). Scripts `save-slots.txt`
  (six saves, the sixth loaded) and `game-settings.txt` (GENEROUS chosen on the page, FAIR in the pause menu, two
  saves, each load its own); every title-crossing script presses Start on the new page (`start-game` too), so the six
  recorded sounds have new SHA-1s (compile-log). **N10c:** the Save page says the room ("Create New Save: N of 16
  free"). **N10d:** the panels' "More Files" arrow beside the picture, in the menus' purple (`OPTIONS_ACCENT_DARK`).

## Stage O: the autosave (Jeremy's ask, 2026-10-31)

"An auto save system ... in case crashes happen. I want auto saves to have their own containers and never overwrite the
normal save files that way they are just optional safety nets." **Decided (Jeremy, 2026-10-31):**
- **Triggers:** after every battle (back on the map), on every door / region load, and a 10-minute timer as a floor;
  only while walking on a map (the game can't save in a battle, a conversation or a menu).
- **A ring of 5** autosaves, the oldest overwritten ("plenty since they can manually save as well").
- **Always on, no toggle** ("there is no downside ... If you don't want to use it just don't").
- **Its own tab:** an "Autosaves" entry beside Load Game (the title's start menu and the pause menu's list), opening
  the Load page over the autosave container; the normal Load and Save pages never see it.
- **Its own container:** `saves/autosave-pak.mpk` (the same four-bank pak format; a `.bak` on every write as the
  normal pak has); the normal pak is never written by it. A `--script` run uses a throwaway autosave pak as it does
  for saves.
- [x] **O1.** Research: `QuestData::SaveToFile` and what the pause menu's save does around it (`WidgetContPakDataSave`,
  the "Saving" box, the screenshot it takes), the pak menus' reading of port 0 (`Controller::GetPakSaveState`,
  `ReadPakSave`), `Port_ContPakOpen`'s single `gPak`; the battle's end (`Port_EnhanceBattleEnded`), the door
  (`TeleportPlayer`), the walking frame for the timer. Then a plan for Jeremy's OK.
- [x] **O2.** Build (2026-10-31, `735bbad`; Jeremy: "it looked good"): the second pak file (`contpak.cpp`: `PORT_PAK_NORMAL` / `PORT_PAK_AUTO`, the
  game's `osPfs*` calls on the selected one, `Port_ContPakSelect`), the autosave itself (`src/port/autosave.cpp`: a
  silent save from the controller tick once the player is walking again after a battle's results or a door, or ten
  minutes after the last one; files "AUTOSAVE" "1".."5", the ring's next slot in the pak's label bytes; an
  "AUTOSAVING" note bottom-right for two seconds, a text placeholder for Jeremy's icon), the Autosaves entry (the
  title's start menu, the pause menu's list after Save Game) and page (the Load page over the autosave pak, newest
  first, a text title), `tools/port/scripts/autosave.txt`. A load, a warp or a fall's rescue is not a door.
- [x] **O3a** (2026-10-31; tracker row Q30, green): the Windows screenshots showed the note's box touching the
  compass's E and the note frozen into the pause's picture (the pause copies the last frame drawn). The note is
  smaller (0.65) and sits below the compass's letters; Start hides it on the controller read
  (`Port_AutosaveTick(buttons)`), and it isn't drawn on a frame where the map was just left (a shop or a trainer
  from a conversation photographs the frame too).
- [x] **O3b** (2026-10-31, Jeremy: the compass and the time dial "seem more inward ... on the outside edge but not
  too far"; the note "top right instead, nothing is there"): in wide the map's sundial and compass sit at the
  window's edges keeping the game's own margin (`Port_PictureEdgeSide`, `picture.cpp`: the side scope's shift less
  its tuck; `draw_hud_elements`, `GameTrek.cpp`); the note top-right in the same scope. 4:3 unchanged.
- [x] **O3c** (2026-10-31): the indoor minimap at the window's right edge when wide, as the compass (both its sizes
  are anchored on the right; `draw_hud_elements`).
- [x] **O4** (2026-10-31, Jeremy: map talks "the same as cutscenes"): CUTSCENE SPEED also scales a talk on the map's
  locked moments (`Port_MapTalkDelta`, `GameTrek.cpp`: the walking frame's delta, never past 6; a log line per talk).
  **Found:** the talks sampled (Tamberlain, Becan) have no locked moments at all (210 and 201 frames, 0 locked: every
  wait is reading time on A), and a conversation started by stepping on a spot (1139) switches to the dialogue state,
  which L8 already covers. The hold-Start skip already covered map talks (L9). Also: the autosave never fires during a
  talk on the map (it runs in the walking state; the game never saves mid-talk).
- [ ] **O3.** Jeremy's icon for the indicator (replaces the text in `Port_AutosaveDraw`).

## Stage P: the leftovers (2026-10-31)

Jeremy's list after stage O: the small leftovers (`warp 8 13 5`, the include paths, the title's shadow box, K10b, the J4
hang watchdog), then the changes write-up for players.
- [x] **P1. The `warp 8 13 5` crash: B24's likely cause.** Terminor's cell (13, 5) is the always-open shop STTE06's
  room; its model asks materials 5243 and 5244 (two display lists each) for lists 2-4, and `BorgAnimDrawSceneRaw`
  (as the ROM) reads the list before checking it: garbage on PC, address 0x305C on the N64 (the crash screen B24
  describes). The check now comes first; the missing list is skipped and logged once (`Port_AnimMissingList`,
  `Anim.cpp`). Script `terminor-shop.txt`. Not a decomp bug (the function matches the ROM): the ROM's data and code.
- [x] **P2. The include paths' case:** `src/port/tools.cpp` included `world/Sky.h` and `world/World.h` (the files are
  `sky.h`, `world.h`; the mounted folder ignores case, a Linux disk doesn't). A sweep of every `#include` in `src/`,
  `include/`, `port/` and the Linux harness, each path part against the real names: none left.
- [x] **P3. The title's shadow box:** closed, nothing to change. The note (I4) said the box is sized for the tallest
  group; since then the help line sits at a fixed foot (y 222) under every group, so the box (to 236) has to reach it
  whatever the group.
- [x] **P4. K10b, the item tools and `bug-b17.txt`:** script commands `equip <member> <hex item>` (the pack's first,
  through the party menu's own `Party::GetEquipError`), `unequip <member> <hex item>` (into the pack as the menu does,
  `Party::Remove*From`), `charges <member> <hex item> <n>`, `expect charges <member> <hex item> <n>` (-1: not worn);
  `expect item` now counts every slot of the pack (a used wand keeps a slot of its own since K10a: it counted the
  first only). `bug-b17.txt`: a fresh Wall of Bones wand equipped has its 5 charges (as shipped 0), a used one keeps 2
  through a library save and load and back into the pack, the fresh one equipped next. (Alaron's INT raised first:
  the wand wants more than he starts with, the game's own refusal, error 2.) The F2 "Give item" box of the plan isn't
  made (the script's `give` covers the tests).
- [x] **P5. J4, the freeze watchdog** (Jeremy: "I want logs every time it crashes for people so I know what
  happened"): `include/port/watchdog.h`, `src/port/watchdog.cpp`. A thread of its own watches a heartbeat the main
  loop beats after each retrace (`port/main.cpp`, the Linux harness); no beat for 10 s (not under a debugger) writes a
  freeze report beside the crashes (`crashes/<date-time>/`, kind "freeze": the game's state, the phase, the main
  thread's stack, the log), says where (a box on Windows; not in a script), and keeps waiting: "recovered after N s"
  if the game comes back, and a later freeze is reported again. The stack: Windows pauses the main thread only to
  copy its registers and walks them with DbgHelp after resuming it (no deadlock on a held heap lock); Linux has the
  main thread record its own backtrace on a signal (SIGUSR2). Script commands `watchdog <s>`, `freeze <s>` (a test
  tool: the main thread busy), `expect freezes <n>`; `freeze.txt`. Known false case: dragging the window on Windows
  holds the main loop (SDL's move loop): a drag held over 10 s would write a report.

**Also open:** the Watch list (W01-W07: B12, B31 and floating models wait for a tester's F11 report; M2 paused until
then); CUTSCENE SPEED doesn't cover talks on the map (they run in the walking state: a later option); small leftovers
(I4h header pictures, J4 a hang watchdog, the title's shadow box, the include case mismatches for Linux).

## Stage S: the testers' build (Jeremy, 2026-10-31: "I do want a .exe for [Ken] to test with")

Ken and Jeremy test for a week or two; the zip has no ROM, they supply their own.

**Debug aids in every build (Jeremy, 2026-12-01: kept for now; decide before a public release):**
- The camera's record (U89): `Camera.cpp` keeps the view's numbers for the last 600 frames (`sCamRecs`, a few KB,
  filled each frame) and `report.cpp` writes them into each F11 report as `camera.txt` (`Port_CameraRecentText`).
  To take it out: drop the `camera.txt` block in `report.cpp` and the record block in `Port_CameraViewPos`.
- `AMANN_CAMERA_LOG=1` (U86): a `camera:` line a frame in the port log; off unless the environment sets it.

- [x] **S1. A release build:** `build/release`, Ninja, RelWithDebInfo (optimised, the `.pdb` kept so crash and
  freeze stacks name the code). vcpkg maps RelWithDebInfo to its release libraries; no `assert` in our code.
- [x] **S2. The build's name made each build** (`cmake/BuildStamp.cmake`, target `amann_build_stamp`): the commit,
  `-dirty` with uncommitted changes. It was read once at configure time, so a build after a new commit kept the old
  name in its reports.
- [x] **S3. No console window** (Jeremy: crashes close it, he never reads it): `WIN32_EXECUTABLE`, `/ENTRY:
  mainCRTStartup`; started from a terminal the exe writes there (`AttachToTerminal`; output sent to a file or a pipe
  stays there). Scripts from cmd: `start /wait`.
- [x] **S4. Start-up errors in a box** (`StartupError`): the ROM missing or not the US Rev 1, its data unreadable,
  libultraship or the boot failing; not in a script or `--play-here` run.
- [x] **S5. The zip:** `tools/port/package.ps1` -> `build/package/ShipOfAmann-<date>-<build name>.zip` (exe, pdb,
  f3d.o2r, CHANGES.md, `tools/port/README-TESTERS.txt`, LICENSE, THIRD_PARTY.md); stops on any other file; warns
  when the exe's build name isn't HEAD.
- [x] **S6. Jeremy's smoke test (Windows; passed 2026-10-31, zip `ShipOfAmann-2026-10-31-67ea401.zip`: the box for
  a missing ROM, the terminal's output, a freeze report naming every frame with file and line, build `67ea401`):** the release build, the zip unzipped into an empty folder with the ROM
  copied in: boots; without the ROM, the box; `start /wait ship-of-amann.exe --script <repo>\tools\port\scripts\
  freeze.txt` writes a freeze report whose stack names functions and whose build is the commit.

- [x] **S7. B34, closing a trainer's page crashed** (Jeremy, in the testers' build: after talking with Oriana, the
  training page closed and the game was gone, no report). `~WidgetMenuSpells` gave the trainer's skills and spells,
  ALLOC'd on the game heap by `init_skill_trainer`, to the system's `delete` (the ROM's operator delete was the game
  heap's; the port's is the standard one): Windows ends a process at once on that, past every handler. Now FREE.
  Reproduced on Linux from his autosave (the pak note -> a library save) and from a new game with flags 48 and 49
  (Oriana in her hut): `trainer-close.txt`, which fails on the old code. The other 85 `delete`s in src/ checked by
  name against ALLOC'd pointers: none other found (a name check only).
- [x] **S8. B35, the right stick in battle** (Jeremy, 2026-11-01, testing: "in battle both come together"). Layout 3
  mapped the right stick to the C buttons everywhere, and the camera read the same stick: walking it didn't matter
  (the map reads no C button), in battle a push turned the camera and pressed C (down: the spells and skills menu,
  up: the items menu; C-left/right pick a throw's target, `Controls.cpp`, `CVertMenus.cpp`). Jeremy's design: in
  battle the stick is the camera, **pressed in (R3) it is the C buttons**. Layout 4 (`port/main.cpp`): no stick-to-C
  mapping; a new port button `PORT_BTN_RSTICK` (0x0080, the stick's click; ControlDeck's extra bitmasks). `pad.cpp`
  `Port_PadRead` makes the stick's C presses itself (on at 0.3, held to 0.2): menus, title, shops, conversations
  always; walking free never; in battle (`GameStateA_Combat`) only with R3 held, the camera still then; not while the
  Controls page listens. A layout 3 config is changed in place (each C button's mappings from SDL axes 2 / 3
  dropped, R3 given its default: the player's rebinds kept); older configs reset as before. Script button `RStick`,
  `camera <x> <y> held`; `battle-stick.txt`. The keyboard (I/J/K/L) and Y / X unchanged. CHANGES.md's controls.
- [x] **S9. Quit Game** (Jeremy, 2026-11-01; no Back to Title): `include/port/quit.h`, `src/port/quit.cpp`. The last
  entry of the title's start menu (`IntroMenu::StartGameMenu`, 5 of 7) and of the pause menu's list (`OptionN_Quit`
  9997; on the map eight entries now, the list's capacity 7 -> 8; in battle Options, [Flee], Quit Game). Both ask in
  the shops' choice box (white on tan, `WidgetChoiceDia`, B = Stay): "Quit the game?" / in a game "Quit the game?
  Anything since your last save is lost." Quit sets a flag the main loop (`port/main.cpp`) takes after the frame:
  the same shutdown as closing the window. In a script it is counted, not acted on (`expect quit <n>`). **Title
  lesson:** a widget the title's A / Start handler returns goes to its input loop, which hands it to
  `freeWidgetFunc` when set, and a choice box sets it: returning the title screen freed it (a crash); the handlers
  return NULL when the box was just opened (`Port_QuitJustAsked`). The pause menu already returned NULL. Script
  `quit-game.txt` (five screenshots: judge the map's eight entries). Box on the title too (no stray close); no key.
  **S9b** (Jeremy's screenshots): the title's shadow box one entry taller; the quit box's fill darkened (`Darken`, a
  near-opaque rectangle under its text: the game's stretched-pixel fill draws as a light veil on PC). The map's
  eight entries fit (the screenshot).
- [x] **S10. Continue** on the title (Jeremy, 2026-11-02: as planned, first in the list). **Found:** a save keeps only
  its play time (no date); the autosaves' ring orders the five autosaves only. **The stamp:** every save writes the
  milliseconds since 1970 into `unk0x20[1..8]` with the layout byte (`Port_SaveStampWrite` in
  `QuestData::SaveToFile`; `port/save_layout.h`; u8 bytes, so the pak's byte swap leaves them; under the checksum;
  the layout version unchanged: an older port ignores them). **Continue** (`include/port/continue.h`,
  `src/port/continue.cpp`): the start menu's first entry when either pak holds a save (`Port_ContinueAvailable`,
  read as the menu is made); the newest by stamp, unstamped saves older than any stamped, among them the newest
  autosave (ring order), then the most play time; a bad checksum passed over; loaded at once as the Load page does
  (`QuestData::LoadFromMemPak`, `IntroMenu_SavedGameLoaded`). The start menu's shadow grows 22 per entry past four.
  `save_roundtrip.cpp`: the second save takes the first's stamp before comparing. Script `continue.txt` (the pick
  after a menu save, an autosave, another save: `expect continue <pak*100+note+1>`); Continue's load itself checked on
  Linux with a throwaway build keeping the script paks between runs (the newest loaded, on the map).
  **Open (test tools):** the Windows script screenshots don't show the quit box in the pause menu and in battle,
  though it shows in play (S9b; the title's shows in both).
- [x] **S11. The controls pop-up** (Jeremy, 2026-11-02: View / Tab; the same button or B closes; input blocked, the
  game runs on: "battle is turn based"; R3 not listed: "a little more confusing"). `include/port/controls_help.h`,
  `src/port/controls_help.cpp`. The N64's button word has no free bit, so `port/main.cpp` reads View
  (`SDL_GAMEPAD_BUTTON_BACK` on port 1's pads) and Tab (`window->GetLastScancode()`, not while libultraship's GUI
  has the keyboard) and the device used last (a key held; a pad button or a stick past half) each frame:
  `Port_ControlsInput`. Not while the Controls page listens (View is its cancel). Pages (`kPages`): TITLE, MAP,
  BATTLE, MENU, SHOP, TRAINER, CONVERSATION, CINEMATIC, picked each frame from the app and game states (a talk on
  the map: CONVERSATION). A line is a "what" and N64 bits (the player's bindings, `Port_PadBindingText` split at
  " / " for the device) or fixed names (sticks, mouse, D-pad); a line with nothing bound on that device is left out
  (the pad has no C-left / C-right: "Throw at another" shows with the keys only). Drawn from `N64Print::Draw` (every
  state's last call; empty in the shipped game): a `WidgetDebugBG` (10, 8, 6, alpha 225) with `WidgetText`s,
  measured and centred, the title and the foot ("VIEW OR B: CLOSE" / "TAB OR B: CLOSE") in `OPTIONS_ACCENT`, the
  keys gold. Open: `Controller::ReadInput` hands the game nothing (`Port_ControlsPad`; the mouse look too), and the
  buttons held when it closes stay from the game until let go (the title's "press start" took the closing B
  otherwise). Data check 373: every text has the font's cells. Script `controls [pad|keyboard]`, `expect controls
  <page>`; `controls.txt` (four screenshots).
- [x] **S12. Ranged targets on the pad** (Jeremy, 2026-11-02: the pad had no C-left / C-right; "the left and right
  input of the left stick should replace the left and right of the pad", no free aim). Aiming a throw or a shot
  (combat state 18: bows, throwing weapons, flasks; `combat_control_case_0x12`, `Controls.cpp`) the stick's and the
  D-pad's left / right step through the targets as C-left / C-right do, as attack and spell targeting (states 9,
  10) always did; the free-aim marker (the stick moving it, the fighter within 1 unit chosen: it could only pick a
  fighter) is gone. Log "battle: throw target -> fighter N". The controls panel's battle page: "Pick a target:
  Stick or D-pad, left, right" (keys: "A or D, arrows") for every kind of target. Script `throw-target.txt` (a Great
  Bow, STR raised for it, three rats).

## Stage U: the sweep's fixes (2026-11-02)

A bug sweep (research only; the findings, S-01 to S-20, are in the claude.ai project's `claude/SWEEP_FINDINGS.md`)
found bugs none of the tracker's rows had. Jeremy chose five to fix first (2026-11-02). All original bugs, fixed
outright (Jeremy: "def fix", S-02 "not is better").

- [x] **U1. Lugash's scene placed recruits who weren't in the party (S-15).** Dialogue 1233 (the Barrow) asks in turn
  whether Brenna, Dougal, Sholeh, Baird and Donovan are with the party, each "yes" placing that member in the scene.
  In the ROM both branches of each check jumped to the next member's placing line, one line past the next check:
  Dougal, Sholeh, Baird and Donovan stood in the scene whatever the party (seen in a run: four actors created with
  Alaron alone). `src/port/dialogue_patch.cpp`: ten jump lines one line back (a patch now names the ROM's next line,
  `oldChild`). Check: the ROM's lines, the patched walk, a second patch changing nothing.
- [x] **U2. Enemies whose path was blocked stepped into the blocked square (S-02).** `Ai.cpp` `WalkStraightLine`
  gave back the cell that failed instead of the last good one (its own description says the last good one);
  `FollowPath` moved the fighter onto it: 4 of 36 enemy moves in the 10-rat fight ended on top of another fighter.
  Now the last good cell: 0 of 52 moves over five fight scripts. `fight`'s sound changes (the enemies walk
  differently): `59ef4ee3bc7351ab727c429017094539faa6815e` (HEAD's `Ai.cpp` gives the old `5c77549f...`).
- [x] **U3. A spell or potion ending on a fallen character didn't come off (S-09).** A fall ends every spell and
  potion with the character at 0 HP, and `Entity::RemoveStatBuff` skipped the dead: a member brought back by REVIVAL
  or FIGHT ON (or Alaron after the goblin ambush, in the ROM) kept the buff or drain until the next load. Now it
  comes off (Jeremy: "death should reset the buffs"). Check: Strength 5 and Clumsiness 5, a fall, getting up: STR
  and DEX back where they started.
- [x] **U4. The Shadow merge never raised Alaron's Shield skill (S-07).** `ShadowMerge.cpp`: the shield's test was
  inverted (`!`; the skills and weapons above add when the Shadow has them), and the Shadow has Shield 8. Now
  Alaron gets the Shadow's level less his own, at least 2, as for the skills.
- [x] **U5. Weakness gave back more Endurance than it took (S-08).** The drain stops Endurance at 1
  (`LimitStatAdd`), and its end gave back the full level x 2: END 6, Weakness 5 -> 1 -> 11 until the next load (the
  Bandit Bosses, Spirit Wolves, Wraiths and Lugash cast it). The effect now keeps the change it really made (the
  ROM's two unused fields of `Temp_enchant`, `unkc` / `unk10`, cleared by `TempEnchant::Init`) and its end gives
  that back: 6 -> 1 -> 6. Still a temporary ailment, as the game made it (Jeremy: it mustn't leave players down).
  Check: rank 5 on END 6 (floored), rank 2 (not).

The second round (Jeremy, 2026-11-02, on the rest of the findings: S-10 Wind left as shipped, "sounds like the spell
should be called fog"; the cut content S-16 to S-20 noted in `docs/REIMAGINE.md` as R17-R22, with Wind as R22):

- [x] **U6. Data fixes (S-01, S-03, S-12).** `src/port/data_patch.cpp` (new; `Port_PatchData` at the end of
  `Port_FillData`, each fix checking the ROM's value first): the map items' regions (`key_item_flags_2`: Cradawgh's
  Body revealed the Eastern Beach on the pause map, Map 13 nothing; now Map 13 does, the body nothing) and the Charisma
  Potion's recipe (2 Gemstones; its description says 1: Jeremy "make it cost 1"). `EnvPropBools` gets its 26th entry
  (`{0,0}`, as the ROM's bytes after the table): `InitEnvProps` sets up 26 collision properties and read past the
  25-entry table (no effect in the builds so far: the stray bytes happened to be 0; AddressSanitizer reported it on
  every map load, and no more).
- [x] **U7. Haste and Stellar Gravity as their descriptions say (S-11).** `CombatEntity::SetMovementRange`: Haste
  +2 per rank (the ROM 1); Stellar Gravity can take the range to 0, "then he cannot move" (the ROM stopped at 1;
  Jeremy: "make immobile"). Range 0 was already Pochanargat's. Script `spell-movement.txt` (Haste 5 on Alaron: range 5
  -> 13, the game's cap; the ROM 10. Stellar Gravity 10 on a rat: its range 0, the ROM 1; measured with a throwaway log).
- [x] **U8. Texts (S-11, S-13).** The shield spells give 2 Protection per rank and their descriptions said 1: the
  texts now say 2 (Jeremy: "correct the text for the protection and leave it at that"). The Tap Stamina scroll's text
  said "Tap Strength"; Oriana's Scroll had a placeholder ("It's got a Strength spell on it.": now "A scroll from Oriana.
  Allows a character of the Elemental school to learn the Strength spell."). Scroll 1105 was named "Teleportation" but
  teaches Wraith Touch, and wand 0D15 the other way round: their names swapped (nothing in the game gives either).
  `Port_PatchRomStrings` at the end of `RomString::Load` (by table, index and the ROM's exact text; a fix that fits is
  written in place, a longer one swaps the string's pointer, never string 0's); `Port_PatchItemName` at the end of
  `ItemDB::LoadItem`. The data check's walk of the raw tables turns the fixes off (`Port_RomStringFixes`).
- [x] **U9. Hardening from the performance review (2026-11-02, `claude/PERF_FINDINGS.md` P-06/P-07).** No change to
  play. The review found no bottleneck in the game's code (about 0.1 ms of CPU a retrace at `-O2`); the compiler's
  warnings (the build hides them with `-w`) found four things to make safe:
  - `src/data/ChestDB.cpp` `get_chest_loot`: the loop over the 6 item drops read `itemLo[i]` / `itemHi[i]`, which have
    2 entries (the ROM's code: the values past them unused). That read is undefined behaviour, which lets an optimiser
    cut the loop to 2 drops; now drops 3-6 pass 0 (the same rolls and dice).
  - `src/ui/menus/TrapMenu.cpp`: the damage text's join buffer 512 bytes (as `text`) and `snprintf`.
  - `src/dialogue/DialogNode.cpp` Load Monster: `break` after the "too many monsters" crash (no read of entry 12).
  - `%ld` / `%lu` given 32-bit values (20 places: gold, prices, experience, item details, the crash and build texts) now
    `%d` / `%u`: the same text on Windows (`long` is 32 bits there), right on a 64-bit Linux build.
- [x] **U10. Sweep 2's fixes (2026-11-02, `claude/SWEEP2_FINDINGS.md`).** Jeremy: "1 and 2 should be fixed", 3 renamed,
  6 "increase the chaos price higher than [the Spirit Shield's]".
  - S2-01: Sense Aura (`Entity.cpp` `print_element_resist`) says "Vulnerable to" for any value above 1 (the ROM only from
    2: Trolls' 1.5x fire and the Skeletons' 1.5x smashing read "Resistant").
  - S2-02: the item panel (`ItemDetail.cpp` `PrintResistance`) shows a value above 1 as "Vulnerable:" and "+50" (the ROM:
    "Resists:" and "-50": the Ice Stiletto, the Heart of Elisheva, the Amulet of Pork).
  - S2-03: the armor panel's footers renamed "Armor Protection" and "Shield Defense" (were "Total ...": they count only
    the armor and shield; combat adds gear, Warrior, potions and spells).
  - S2-07: the Chaos Shield costs 2,500 (was 1,000, under the weaker Spirit Shield's 1,750): `Port_PatchArmor`
    (`src/port/data_patch.cpp`, called at the end of `ArmorDB::Load`).
  - Check 379 (the price and Sense Aura's words); script `item-details.txt` (the panels, Sense Aura on a Troll).
  - Noted, not changed: S2-04 armor's unused Strength value (Reimagined R23), the EXP outliers (to discuss with Ken),
    the Heater Shield / Buckler clone (R24), the debug weapons and the ST Gem (R19's note).
  - Windows (`397a1fe`): 379 checks; the panels seen (the Ice Stiletto "Vulnerable: Fire +50", the plate's "Armor
    Protection" / "Shield Defense"); the script's Sense Aura shot came before the battle's first turn (no wait after
    `game 2`): fixed in U11.
- [x] **U11. The Throwing Iron's range (S2-07, Jeremy: "set it to 10").** It had 100 (unlimited in any battle, as a
  bow) for 100 gold and damage 4; the other plain throws (Throwing Knife, Hatchet, Poison Dart) have 10:
  `Port_PatchWeapon` (`src/port/data_patch.cpp`, called at the end of `WeaponDB::Load`, after the range is scaled).
  Check 379 now also holds the range. `item-details.txt`: a wait after `game 2` (Sense Aura cast on the Troll: the
  log shows it), a seventh panel (the Chaos Shield).
- [x] **U12. The Sense Aura screenshot.** Windows' shot showed "Troll begins action": `press-until combat 24 A` kept
  pressing A after the box opened, and any press closes it and ends the turn (`CloseSenseAura`). A script condition
  **`aura`** (`Port_ToolsSenseAuraOpen`: 1 while `gCombatP->SenseAuraWidget` is open, 0 not, -1 no battle) for
  `wait-until` / `press-until` / `expect`; `item-details.txt` presses until `aura 1`, takes the shot, `expect aura 1`,
  then closes it (`aura 0`).
- [x] **U13. Sweep 3's fixes** (research: `claude/SWEEP3_FINDINGS.md`; Jeremy's choices 2026-11-02). Two the port broke:
  - **C-01** chest locks: `container_Dat::LockLV` was `u8[2]`, left unswapped by `convert_b9.cpp` and read as one `u16`
    (lock 8 read 0x0800, cut to 0 by `Party::Lockpicking(u8)`: any Thief opened every locked chest). Now a `u16`
    (`b9voxel.h`; `Lockpick.cpp`, `ObjectJumpTables.cpp` `loot_func`, the `use` tool, `check_borg`). **The editor
    compiles `convert_b9.cpp` with this header: a use of `LockLV[0]` there needs the same change.**
  - **B-02** effects loaded out of order: `LoadSpellEffect` / `LoadPotionEffect` passed several `LoadBits` as one call's
    arguments (C++ leaves their order open; g++ read them backwards: Boots of Speed came back as Debilitation). Read
    into locals in order.
  The ROM's own, fixed outright: **A-01** the gear list's gaps (loops to `usedItems` skipped the last piece after an
  unequip: `itemtype_gear`, the ring count, `CalcGearResist`, `MagicResistChecks`, `EquipStamina`, `CampHeal`, the item
  lookup, `Party.cpp` ~1669, the `use` tool, the shop's list: now to `maxItems`); **B-03** `SaveTimer` writes "for ever"
  as 0xFFF, and `Port_LoadSheetEffects` (`LoadCharSheetEffects`' effects part, apart for the data check) keeps a slot the
  loaded gear already filled; **B-04** Endurance gear: the maximum takes and gives back the whole amount, only the
  current value is held at 1 (`ApplyEquipment` / `RemoveEquipment`); **B-05** `CharStats::Save` writes a current
  Endurance below 0 as 0; **B-06** experience held at 0xFFFFFF (`AddExp`, `ModExpTotal`); **C-02** GoblinCamp map
  13653 object 15's blown-up flag 1985 -> 4981 (`map_patch.cpp`); **A-05** fire flasks through `CalcAttackResist`;
  **A-06** a hold ends only when no other hold is left (`ReverseSpellEffect`); **C-03** shop prices held at 65,535
  (`InitShop`, `GetGoldPrice`); **A-07** "<target> is unharmed." for a 0-damage hit (only an immunity gives 0); trap
  messages show the Endurance taken; Trahern's Sword (073A) can't be sold or dropped at a treasure (`Barter.cpp`). Text:
  **A-04** the Acid Flask's description (potion text 3: it lowers Protection; Jeremy: "much more useful"). Left (Jeremy):
  B-01 (spare weapons on a re-hire), A-02 (fled enemies pay out), A-03 (the reinforcements' flee test); C-04 the cut
  journal entries -> Reimagined R25. Checks 380-384 (`CheckSweep3Fixes`: Endurance gear, the boots and a potion through
  a save, a wounded save, the EXP ceiling, the Acid text; `CheckMapPatches`: the Goblin Camp pair and the lock level);
  scripts `gear-slots.txt` (A-01), `chest-lock.txt` (C-01).
- **Parked until jitter is noticed (Jeremy, 2026-11-02):** P-02 (a frame-time and hitch log for Windows) and P-03 (the
  lens flare's depth read one frame later, so the CPU doesn't wait for the GPU). See `claude/PERF_FINDINGS.md`.

- [x] **U14. Sweep 4's port bugs** (research: `claude/SWEEP4_FINDINGS.md`, 2026-11-03; Jeremy: "fix all of those port
  bugs", the guide "per step"):
  - **B4-01 to B4-05** the quest guide's finished steps came back: the game clears some done flags again later
    (dialogue 1072 and the Port Saiid docks clear 3210, Roog's Cave's entrance clears 587, a member leaving clears their
    joined flag). Each also counts as done once a later flag is set: M06 122, M24 308, M30 438 / 448, M43 588, O17 582
    (none cleared by any dialogue). `CheckGuideClears` walks the chain, clears those flags (and dismisses the castle's
    companions) and expects the next step to stay (it fails on the old table: M06, M24, M30, M43, O17 each caught).
  - **A4-02** the guide's way used every teleporter: now only the doors the game shows and opens now (`DoorOpen`: flag C
    with bit 0x80, flag A with bit 0x100, not the no-Expansion-Pak ones, a found secret, a lock of 10 opened by its
    flag); when none leads there, a visible lock of 10 counts (the story's way runs through some: Oriana's hut, the
    tower's inner door, Ugarit by night) and the mark points at it; a hidden door never; in the target's own region
    with no way, the mark points at the target. `CheckGuideWay` walks the story's flags: 39 of 44 legs reached, the
    other 5 wait on a door a dialogue opens in play (217, 4300, 5543: listed), none without a way.
  - **A4-01** the throw-aim marker was magenta (`0x00ff00ff` read as bytes on PC): green in memory order.
  - **C4-03** two stacks of one item (K10a): using or equipping took the first stack, and a used wand put back got no
    row of its own: each row now uses its own slot (`varU8`), and `AddItem` matches the pack's rows to their slots.
  - **B4-08** the log named the optional M16 "O-84".
  Left (notes): A4-03 (latent, unreachable), A4-04 (an autosave's `.bak`), A4-05 (the NEXT line in an autosave's picture).
  The ROM findings (C4-01, C4-02, C4-04, C4-05, B4-06, B4-07) wait for Jeremy.

- [x] **U15. Sweep 4's ROM bugs** (Jeremy 2026-11-03: "fix" for 1, 2 and 4):
  - **C4-01** the desert party at Overworld (15,25) (map 4345 object 27: 4 Skeleton Archers, 1-2 Wights, size 6-6)
    rolled 5 half the time and became one lone Skeleton (`Emergency_skeleton_func`); winning set its flag 3725 for good.
    `map_patch` size 5-6 (new fields `kMinSize` / `kMaxSize` for monster parties).
  - **C4-02** parties whose minimums pass their size: Overworld (8,12) map 4034 object 4 (the Bandit Boss never came):
    9-9; (5,8) map 3911 objects 3 and 5 (one Human Bandit never came): 3-3. Left as shipped: (6,14) object 3 and (10,16)
    object 5 (one enemy listed twice), (15,23) object 3 (13 for a battle's 12 places). `CheckPartySizes`: 658 parties,
    none below its size, the three left.
  - **C4-04** `Party::HerbHeal` and `HealingFunc2` took the herb before the Stamina (and the Shadow) check: now after.
  Asked back (Jeremy's questions, 2026-11-03): C4-05 (a gift into a full pack: "drop on the floor?"), B4-06 (Oriana's
  Letter: "is it needed for anything?"), B4-07 (the 1-gold payments).

- [x] **U16. Sweep 4's B4-07: the two 1-gold payments** (Jeremy 2026-11-03: "fix it and write that line"):
  `B13Com_TakeGold` does nothing when the party has less, and neither talk checks first, so with no gold the spice
  (913) and the sailor's legend (1054) came free. `dialogue_patch.cpp` can now add lines (a copy of the file's line
  table and text, kept by the port; the cached file's block untouched) and make a plain line a gold check:
  - 913: Yuli's line 77 ("...a single gold piece will do.") is the check (its text as shipped, so the paying path is
    the ROM's: the fight script's sound unchanged); no gold: new line 98 "Not a single coin? Then the Pogerol stays
    with us, pup." and on to the farewell (85).
  - 1054: "All right." goes to new line 64 (the sailor: "Let's see that coin first, lad.", the check; one extra line on
    the paying path: a check needs text and the line after the answer has none); no gold: new line 65 "No coin, no
    tale. Move along, boy!" (the end).
  `CheckDialogueGoldChecks`; a script on the forest road: with 0 gold the refusal and the farewell, gold 0, no spice;
  with 1 gold the spice, gold 0.
  C4-05 (a gift into a full pack): asked back (Jeremy: "would the easiest solution just be to not have a cap?").
- [x] **The cell tour and the door tour (2026-11-03; plans and results in the project's `claude/CELL_TOUR_PLAN.md`,
  `claude/DOOR_TOUR_PLAN.md`).** Tools: the script-only `battles on|off` (`6508eb5`), the research lists
  `AMANN_CELL_SPOTS` and `AMANN_DOORS` (`port/check_borg.cpp`), and three warp/load tool fixes (`1bdac7f`: a warp with
  a height keeps the camera behind the player; `e1d46c1`: the warp and `load` clear the voxel camera). The cell tour:
  515 cells, no crash, no visual defect. The door tour (894 doors, Linux): 857 OK, 7 hidden at a new game; D-01 below;
  D-02 (Jundar's patio door "patioL2" names an arrival point that doesn't exist: a crash, but no door leads into the
  patio); D-03 (4 doors bounce straight back) and D-04 (15 doors unexplained) to research.
- [x] **U17. D-01: the Chaos Isle tower's ladder stopped the game** (Jeremy 2026-11-03: "Sounds great"). The ladder
  "fromL2" (ChaosIsle (1, 3) up to (1, 5)) names one reference point (32769) for its arrival and its camera, so the
  camera starts straight above Alaron. Indoors (`Camera::Mode1`, camera mode 1) the camera is kept at least 2 from its
  aim on the ground by pushing it out along the line from the aim, which has no length there: it only climbed toward
  its height, through the aim, and the ROM's guard stopped the game ("SceneSetCameraLookAt: Focus, and Camera at same
  Spot!", `handleZoneEngineFrame`). At 60 frames a second it climbs ~0.06 a frame and lands within the guard's 0.05;
  the N64's bigger steps may have jumped past (unproven). Fix (`src/engine/camera/Camera.cpp`): when camera and aim
  share x and z, both pushes go out behind the player (`-dir`); every other case as the ROM. Script `chaos-tower.txt`
  (the tower's three doors as a player takes them; the unfixed build crashes on it). The door tour: only this door's
  result changes; the cell tour and the recorded sounds unchanged.
- [x] **U18. Four door arrivals hid Alaron from the camera** (the door tour's Windows screenshots; Jeremy 2026-11-04:
  "do all 5", then "ok" to the data fix). A door's arrival point gives where Alaron stands and, by its direction, which
  way he faces; outdoors (camera mode 0) the camera always settles behind him from that, so a door's camera point only
  sets the first frame; indoors a room may have its own camera. The two farmhouse exits (Overworld (9, 12)
  "i12farmexit", "i12farmexit2") and Ugarit (13, 1) "weap_train_exit" were turned away from their door, unlike every
  other building exit, so the camera sat in the house or a pillar: turned round to face it. Jundar (1, 1) "ApprenQtrL1"
  (its camera point 32768 is missing from the map): the room's own camera (at Tal_mage_1) saw the arrival through a
  pillar: moved 1 along the wall. Ugarit (7, 1) "hallwayB" (moved 2 into the room in `1a0795e`): its cyan view is the
  floating room's design (the cell holds "zerog" and "zerogroom"), Alaron was in view: put back as the ROM has it.
  `src/port/map_patch.cpp` (`kPointPatches`, each
  only when the ROM's value matches), `CheckArrivalPatches` (392 checks), script `door-arrivals.txt` (the five doors,
  a screenshot each; Windows 2026-11-04: Alaron in view at all five). Research: why not a general rule: the game's own line-of-sight test calls a third of all
  arrivals blocked, most of which look fine.
- [x] **U19. The script tools and the map's popups** (the story tour; Jeremy 2026-11-04: "Go ahead with the fix").
  The story-4 save made as one long script "froze" twice: from M21 on Alaron ignored the stick and `walk-to`, and later
  the island's walk-in scenes didn't start. Not a game or port bug: the game's "A new journal entry has been added."
  popup (`NewJournalEntryPopup`, `src/game/GameTrek.cpp`) was open. A journal entry is a computed flag, worked out when
  flags are next read (often on arriving in a cell), so the popup can open well after the talk that earned it. While a
  popup is open `isPaused()` holds the map: the pad doesn't reach the player, walk-in objects wait. A player presses A;
  the script never pressed A or B on the map (`talk` and `warp` go around it), and nothing said why. Now
  (`src/port/tools.cpp`, `src/port/script.cpp`, `include/port/tools.h`): the state **`popup`**
  (`Port_ToolsTrekPopup`: what holds the map, the parts of `isPaused()`: 0 nothing, also off the map (a battle, a
  scene); 1 a text popup (`playerCharStruct.text_window`: the journal entry, a lock's or a secret door's message);
  2 another popup widget; 3 a conversation's menu; 4 a debug menu; -1 no game) for `expect` / `wait-until` /
  `press-until` (`press-until popup 0 B every 20 timeout 300` closes one); `where` names it; `talk` and `use` refuse
  under it (a player can't talk with a popup open); `walk-to` fails at once naming it; `stick` logs that it reaches
  nothing. Script `trek-popup.txt` (new: the lock-8 chest's "beyond your skill" message as the popup). The story
  scripts close a popup before each `talk`, `use`, `walk-to` and `stick` and after each talk; the long story-4 script
  then passes its battles, scenes and talks.
- [x] **U20. `warp` and `place` refuse under a popup** (the story tour's phase C; Jeremy 2026-11-04: "go ahead with
  the U20"). A Linux run of the Windows screenshot scripts crashed (story-4: signal 11 in `WidgetHandler::Tick`): the
  tour's warps made Niesen join at the Terminor inn, the inn's talk left the journal popup open, and the next `warp`
  (which didn't check) carried it into EhudTower (7, 13), whose arrival started Niesen's death scene under the popup.
  The scene's choice menu, one `WidgetMenu` reused for each choice, was added and freed many times beside the popup;
  `WidgetHandler::FreeWidget` unlinks a widget without clearing its own links and `AddWidget` on an empty list doesn't
  reset them (ROM-matched code, left as it is), so the stale links let a later free write through a freed widget and the
  handler ticked it. A player can't get there (a door refuses under a popup, and a popup stops moving and talking): only
  a script's `warp` or `place` could. Now both fail at once naming the popup (`src/port/script.cpp`), and the tools
  refuse too (`src/port/tools.cpp`, for a popup that opens after the request). Three repo scripts moved under a popup:
  `bug-b21` and `bug-b25` (a journal popup during their warps: closed first now) and `no-return` (it placed Alaron on and
  off the dock's spot while the voyage question was up: it now waits for the question with `press-until popup 2`).
- [x] **U21. The one-way warning asked again after Stay** (found by U20's `no-return` run; Jeremy 2026-11-04: "tjat
  sounds smart"). N2's Stay held while the spot's own check came back within 5 frames, but a pause stops those checks:
  the text box that follows Stay, or the pause menu, and on closing it the question came back though Alaron hadn't
  moved. Now the Stay holds until a map frame sees him outside the spot's circle (or in another cell):
  `Port_NoReturnFrame` (`src/port/no_return.cpp`), called at the start of `ProcessVoxelObjects`
  (`src/world/VoxelFuncs.cpp`, a PORT line; that runs on every map frame, paused or not). Script `no-return.txt`: Stay,
  the box closed with B, no new question; off the spot and back, asked again; Go on sails.
- [x] **U22-U24. The battle tour's fixes** (2026-11-04; `claude/BATTLE_TOUR_PLAN.md`): U22 `70258a7` the battle grid
  covers the battlefield (BT-01) and the freed wanderer list is no longer walked at a battle's end (BT-02); U23 `59f6bdc`
  a held fighter finishes its animation first (BT-03) and the hold visuals end before the list is freed (BT-03b); U24
  `b1e47b5` a big fighter starts on the nearest free square (BT-05). Tracker B73-B77.
- [x] **U25. The spell tour's fixes** (2026-11-05; `claude/SPELL_TOUR_PLAN.md`, findings SP-01 to SP-05; Jeremy: 1
  "yes", 2 "sounds great", 3 yes after "isn't there always a sundial?" (not in a battle), 4 "leave as is for the
  Remastered", 5 "if we want the script to avoid all deaths then def fix it"). **SP-01** Escape hung the battle:
  `Escaped()` frees the target's actor as the spell applies, and `CombatStateFunc_2` / `FinishAttack`
  (`src/combat/GameCombat.cpp`) then waited for that actor for ever; now a fled caster's turn ends as the AI's fleeing
  does (`EndTurnAfterWait`) and a fled target counts as hit; with nobody left who can act the party is beaten (the
  game's rule, scene 1298). **SP-02** Wraith Touch's hit visual (Borg7 0x1EFC) anchors an emitter on locator 4 of
  the target's model, which no fighter model has: `Scene::SceneGetLocatorPos` / `SceneGetLocatorMtx`
  (`src/borg/Scene.cpp`) now return false for an undefined locator (the particle callback stops that emitter) instead
  of stopping the game (the N64's crash screen); logged "scene: locator 4 undefined (the model defines 4): the emitter
  stops". **SP-03** Detect Moon Phase / Detect Sun Phase wrote into the sundial, freed with the map HUD in a battle:
  `Sundial::ToggleMoon/ToggleSun` (`src/ui/Sundial.cpp`) do nothing without one. **SP-05** (tools) `god` skips the
  death too (`CombatEntity::TryCheatDeath`), not only the damage. **SP-04 left as shipped** (only wands and scrolls
  lose a spell charge; helmets, gloves, cloaks, belts and amulets cast for ever): noted under R32 in
  `docs/REIMAGINE.md`. Scripts `spell-escape`, `spell-wraith-touch`, `spell-detect-phase`; the step D screenshot
  scripts `spell-tour-<school>` carry Wraith Touch and the two Detect spells again. CHANGES.md 73 bugs. Tracker
  B78-B80.
- [x] **U36. BATTLE TEXT (Q38)** (2026-11-07; Ken's idea, the research `claude/BATTLE_TEXT_PLAN.md`; Jeremy: today's
  box, every attack, ORIGINAL / DESCRIBED / WITH NUMBERS, Claude drafts the lines, "Sounds good!"). An attack's second
  line (shown when the blow lands) says why it missed or what the hit did. `src/port/battle_text.cpp`: hooks record
  what the game already worked out (`CalculateWeaponAttack`, `WeaponAttack`, `PotionAttack`: the chance, the roll,
  the result, critical, backstab; `STRTheifCheck`: the damage before Protection, the Protection, before and after the
  resistance, the enchantment; `STRTheifCheck`'s sum is the same, the Protection read once) and replace the line in
  `PrintEvade`, `PrintSwingAndMiss`, `PrintFlaskMiss`, `PrintDamage` and U13's "unharmed". Misses: a near miss (by
  10 or less), a wild swing (by more than 50, or the chance at its floor of 5), for a ranged attack night, rain or
  snow (half and up), range (12 cells and up) or a moving target, else the defender's biggest share: the shield
  (Defense x skill), a parry (Warrior, melee) or a dodge (DEX x 2). Hits, in order: immune, critical, backstab, weak
  (x1.33 and up), resisted (x0.67 and down), armor (Protection at least half the blow), the enchantment, else light /
  solid / heavy (under 10, under 30, 30 and up percent of the target's health). Then "N damage."; WITH NUMBERS adds
  "(roll vs chance)". The lines (`include/port/battle_text_lines.inc`, 75 for 21 outcomes, a weapon word per family)
  are picked by a generator of their own, never the same twice running, and only one that fits the box's three lines
  (Font::GetHeight between x 76 and 241) is used; none: the game's own line. The line stays up 40 frames and 5 a word
  (`CombatStateFunc_4`, from `copy_to_textbox_1`; ENEMY TURNS scales it as the rest of state 4). Checks: the lines
  fit with Alaron against the widest name, Chaos Spellweaver (`check_borg.cpp` CheckBattleText; the names gathered in
  `check_data.cpp`); script `battle-text`.
- [x] **U35g. The walled open-air cells (B90)** (2026-11-07; Jeremy: "lets fix this since it is small", "Yeah go
  ahead"). The camera tour's Ehud's Tower (3,9) (the top of the climb): the turned view black. Measured: the cell has
  the outdoor sky (terrain 4), so U35d's near plane and U35f's view (both "not the outdoor sky") skipped it; the camera
  4 units out behind the tower's walls. Off the Overworld 17 cells have an outdoor terrain (read from the ROM's map
  lists): Gwernia Castle (1,1), (9,7), (15,3); MiscInteriors (5,1), (9,5); Terminor (7,1), (7,3), (7,5); Jundar
  (11,7); Ehud's Tower (3,9); Ugarit (13,1), (13,2), (13,5), (13,6), (13,9), (14,9), (13,10) (the battle maps aside).
  Both now go by the map: the Overworld keeps the shipped camera and near plane 1.0; every other map gets the view
  and 0.2. Measured per frame: no reversals at four of those cells; on the Overworld the view equals the camera.
- [x] **U35f. The indoor view without jitter** (2026-11-07; B89; Jeremy: "In all smaller room it has jittered pretty
  much every build", then "Go ahead"). Measured per frame on Linux (a throwaway log of the view during the tour's
  camera turn at five small-room spots): with U35b-U35e moving the camera itself, the game's follow pushed it back out
  every frame and the fix pulled it in again: 5-64 reversals of the view's direction in 40-150 frames, jumps of up to
  3-5 units a frame. Now the camera is the game's (U35b/U35c/U35e's moves gone) and `Port_CameraViewPos` (`Camera.cpp`,
  from `SceneSetCameraLookAt`) moves only the view point: on the line from the aim to the camera, 0.3 short of the
  nearest wall on it (`Port_CollisionNearest`, `MapCollision.cpp`: `CheckCollision` returns the first wall found, not
  the nearest, another cause of jumps), and of the nearest on lines turned 12.5 and 25 degrees either way (a corner
  felt before the line reaches it), and not out over no floor; the distance eased (a quarter of the gap a frame in,
  6 percent out), never past the wall on its own line; the lift over the head (to 1.3 at 0.6) by that eased distance,
  eased too, under any ceiling. Measured after: no reversals; the largest step 0.83 a frame, while easing in.
- [x] **U35e. The indoor camera never left outside a wall** (2026-11-07; B89; Jeremy: "Yeah go ahead and implement
  it"). The fourth tour (U35d): the turned shots as black as before, the same pictures (Port Saiid (5,9), (7,1), (7,5);
  Terminor (1,5)): the near plane wasn't it. Measured (a throwaway log in `SceneSetCameraLookAt`, the tour's warps on
  Linux): at those shots the camera 2-3 beyond the wall behind the player: he stood 0.6-0.7 from it (a door's arrival
  spot), 0.6 inside the wall came within 0.6 of him, and `Port_CameraKeepInside` then left the camera where the game had
  put it. Now: 0.3 inside when 0.6 doesn't fit (the near plane 0.2 since U35d), and failing that, the camera's last spot
  inside the room (tested again from the aim): the stick's turn stops at that wall until the player steps away.
  Measured after: all five turned shots inside, 0.4-0.7 from the player, the view lifted 1.1-1.2.
- [x] **U35d. The indoor near plane** (2026-11-07; B89; Jeremy: "Go ahead"). The third tour (U35c): the shoulder-filled
  close shots gone (the lifted view shows the room over Alaron's head), but black edges no fewer (measured on the v2
  and v3 contact sheets: 34 shots better, 41 worse): the wider lifted view caught side walls 0.6-1.0 from the
  camera, inside the map's near plane of 1.0, cut open onto the void (Port Saiid (1,3), (1,5), (5,9); Terminor (1,5),
  (11,9)). `RenderZones` (`ZoneEngine.cpp`): on the map (game state 1) under any sky but the outdoor one, near 0.2
  (dialogue already 0.1); outdoors 1.0 as shipped, the far plane unchanged.
- [x] **U35c. The indoor camera: farther from the walls, over the head when close** (2026-11-06; B89; Jeremy: "yeah as
  long as the second one doesn't snap too hard and look broken"). The second tour (U35b): the camera inside every room,
  but ~16 turned shots kept a thin black edge (the wall 0.3 away, nearer than the near clip) and many close shots were
  filled by Alaron's shoulders (a wall at his back). `Port_CameraKeepInside` puts the camera 0.6 inside the wall; and
  `Port_CameraViewLift` (`Camera.cpp`, used only by `SceneSetCameraLookAt` in `ZoneEngine.cpp`: the camera's own
  position, follow and wall logic untouched) raises the view as the camera nears the player on the ground: nothing at
  1.8, 1.3 at 0.6, eased (8 percent of the gap a frame, about a fifth of a second), never up through a ceiling.
- [x] **U35b. The indoor camera kept inside the room** (2026-11-06; B89; Jeremy: "sounds good" to measuring and fixing
  it). The camera tour after U35 (320 Windows shots) showed the turned camera outside small rooms (Port Saiid's,
  Terminor's, the Goblin Camp's): the void beyond a wall, the room seen through a wall, or black. Measured on Linux
  (a throwaway log in `HeldCamera`): indoors the camera is mode 0 too (only a sky type 4 sets mode 1), held at
  `cam->distance` (about 5) though the rooms are 3-4 wide, and its wall test found the wall every time but moved the
  camera only 1/8 of the way a frame, while the turn went on. `Port_CameraKeepInside` (`Camera.cpp`, `HeldCamera`'s
  wall step and the ends of `Mode0` and `Mode1`): indoors (not the outdoor sky) on the map (game state 1, not a
  battle), the aim-to-camera line tested against every triangle (also flag 0x200, which the camera's own test skips)
  and the camera put 0.3 inside the first wall it crosses, up to 4 times; never within 0.6 of the aim (a first try put
  it on the aim beside a wall and "Focus, and Camera at same Spot!" stopped 19 repo scripts on Linux).
- [x] **U35. Indoors the camera stays the player's** (2026-11-06; Jeremy, playtesting: "the game tries to move the camera
  around when you're inside houses ... with the dual stick it just fights your controls", "I don't think it needs a
  setting ... It isn't something anyone wants"). The map's camera objects: 244, 211 of them indoors (121 flags 0xA001:
  a cut to a fixed spot, then tracking the player; 36 0xA010 and 18 0xA004 pans and swings to a spot; 28 0x0300 the
  distance and tilt forced), the Overworld 33. Section-listed ones run from `ProcessVoxelObjects`, floor-triggered ones
  through `check_trigger` (60 frames a touch). `Port_PadRoomCamerasOff` (`src/port/pad.cpp`) skips both while walking
  (game state 1, not a conversation, no script camera), except the first second after an arrival
  (`Port_PadRoomCameraArrival`: `InitGameTrek`, `TeleportPlayer`): a map can start with the camera on the player
  (Oriana's hut after the goblin ambush), and without the room's camera the next talk stopped the game ("Focus, and
  Camera at same Spot!": `dialogue-shots-overworld` on Linux, a first try). Script `room-camera` (Talewok's inn); a
  Windows tour of the 160 interior cells with room cameras reachable by a door (`build/dev44/camtour/`, not in the
  repo: a shot on arrival and one with the camera stick turned).
- [x] **U34. HUNT** (2026-11-06; Q37, was Reimagined R31; Jeremy: "it should stay: CAMP, and the other button is HUNT",
  no setting ("if you don't want to use the HUNT button ... you just won't click it"), nothing past level 20 ("I don't
  know what the balancing of them is like"), no rest after fleeing; "you are looking for a fight and not at a
  disadvantage"). Research first: the camp ambush table (ROM 0x1FEE0C0, 27 terrains x 10 tiers) read whole: tiers 5-9,
  never read by the game, are a second set at the same levels as 0-4 (tier 5 the Bat and Rat filler as tier 0; levels
  1-22 in both; the story's own battles go to 25-30), not harder groups; the party's levels at the story saves (8-12 by
  Roog's Cave) and the level table (20 at 1,435,000 experience, cap 40). HUNT (`src/port/hunt.cpp`,
  `include/port/hunt.h`): a label in the game's font under CAMP on the calendar page, JOURNAL a line lower (Up /
  Down: CAMP, HUNT, JOURNAL; first beside CAMP, where the scroll's rolled edge covered it: moved at Jeremy's word); `campMenuController` asks `Port_HuntChoose` (the camp rule, flag 5004); `checking_camping_safety` starts
  the battle (`load_camp_ambush`'s steps, the tier or its twin at random, `collisionByte` 1, `canFlee`); the victory
  (`CombatStateFunc_12`) marks it won, the battle's end clears it; back on the map `GameTrek` sets the camp state again
  and the rest runs as a camp without an ambush (`CampHeal(true)`, `dialoug_ref_obj_func`). Script `hunt`.
- [x] **U33. CART TRAVEL** (2026-11-06; Q36, was Reimagined R30; Jeremy: a driver NPC and a cart outside every town,
  fares by distance "reduced by Mercintle as well", about an hour for 4 cells, "reached" = the story's arrival flags;
  the cart he found by Gwernia's statue, the plain townsman of Gwernia's shop (0204, the Male Commoner; a first try took 0231, the Mirari Male)). An enhancement row (`PORT_ENH_CART_TRAVEL`,
  `cart-travel`, ORIGINAL / ON). The cell converter leaves room for 4 more objects after every map's own (the first
  spare marked); with the row on, a town cell's map gets the cart (a scene object, model 3246 with 3248 far, copied from
  Overworld (13, 7) object 56; drawn by `Port_CartRender`, since scenery is drawn from the sections' lists), the carter's spot (a
  wander node) and the carter (a talking NPC, avatar 0204, dialogue number `kPortCartMarker`) when it loads
  (`Port_PatchMap`). Talking to him (`monsterpary_func`) opens the one-way warning's choice box: the other towns
  reached with fares and hours, grey ones he says the price of; a trip pays, moves the clock (as camp: the world's
  time only), and warps the party by the other carter. Spots chosen from the cells' map data (Gwernia (13, 7) by the
  inn's square, Erromon (3, 9) inside the south gate, Talewok (9, 13) below the north gate, Port Saiid (3, 15), the
  Terminor and Ugarit gates); Jeremy approves them on the Windows screenshots. `src/port/cart_travel.cpp`,
  `include/port/cart_travel.h`; script `cart-travel`.
- [x] **U32. GEAR COMPARE** (2026-11-06; Q35, was Reimagined R29; Jeremy: "Q35 its pretty small, good QoL", "Plan is good,
  shops only get color if you can compare one chars gear with what you are buying": they can, a member is always
  chosen). An enhancement row (`PORT_ENH_GEAR_COMPARE`, `gear-compare`, ORIGINAL / SHOWN). The item panel (C-down) adds,
  for the member picked (`gPartyPicker`), his numbers now (with the item) in the shipped armour lines' style, green
  better, red worse: a weapon's damage, base hit and weapon skill; armour's Dexterity and Stealth; gear's damage and
  protection; every stat and skill the item or the piece it replaces changes; "Can equip" or why not (the game's own
  checks: the aspect, `canEquipWeapon`, `NoSheildSkill`, `GearMinStatCheck`, two rings); who else can; "Worn by" for
  a worn row (the list's portrait: `gPortGearOwner`, set in `WidgetInvShop::CDownFunc`). Built upwards from the
  panel's foot, leaving out what doesn't fit (the "also" line first, the equip line last). `src/port/gear_compare.cpp`,
  `include/port/gear_compare.h`; script `gear-compare` (the log lists each panel's lines).
- [x] **U31. A companion's potions end as he leaves** (2026-11-06; E13; Jeremy: "(a) End his potions when he leaves ... do
  this"). Found in the save tour (B6: a member's bench copy holds his potion bonus without the potion) and confirmed by
  script: Godric dismissed under a Dexterity Potion rejoined with DEX 25 and no potion, still 25 three hours and a
  battle later; only a load cleared it. `Party::RemoveAliveMember` ends his potions (`Entity::ClearAllPotionEffects`,
  as if run out) before `SaveEntity::BenchParty` copies him. Script `dismiss-potion` (fails on the build before).
- [x] **U30. No button on a stick** (2026-11-06; B88, the B35 follow-up from the handoff's leftovers; Jeremy: "this seems
  like a small but important fix", "Lets fix it now"). The Controls page bound whatever was pressed next, a stick's
  direction too: a C button bound to the right stick brought back B35's double in battle (the camera and the spells
  menu), a button on the left stick pressed it while walking. `port/pad_bind.cpp` `Port_PadBindListen`: a stick's
  direction (SDL axes 0-3; libultraship's mapping id "-SDLA<axis>-") is dropped and the page keeps listening (logged);
  the triggers stay bindable. `port/main.cpp` `MigratePadLayout`: layout 5 removes such mappings from a layout 3 or 4
  config, keeping the player's other rebinds; a button left without a pad mapping gets its default. Windows-only code
  (`build.sh --syntax`); checked by hand on Windows.
- [x] **U29. The save tour's three findings fixed** (2026-11-06; `claude/SAVE_TOUR_PLAN.md`, SV-01 to SV-03; Jeremy: "All
  3 should be fixed", SV-03 "a"). B85 (SV-02): potions drunk on the map kept by a save (`Port_SaveSheetEffects`: the
  effects from the member, not the bench copy; the gear's endless ones left to the gear). B86 (SV-01): the wind byte
  saved and B87 (SV-03): the party's spell orders saved, in save layout version 3 (`src/port/save_extra.cpp`,
  `include/port/save_extra.h`; `PORT_SAVE_LAYOUT_U29`; the wind applied again in `QuestData::SetWeather`; an older save
  takes the wind from its weather). Data check 395 (the potion through a bench copy). Script `save-fixes`. The whole
  save tour again with nothing ignored: 30 Linux scripts and the three Windows ones pass.
- [x] **U28. The save round-trip tour's tools** (2026-11-06; `claude/SAVE_TOUR_PLAN.md`, sweep 8; Jeremy: `pak keep` "yes
  as long as there are no down sides", the `save-as` refusal "yes it sounds needed"). Port code only, debug-only:
  `state-dump`, `state-compare` (`src/port/state_dump.cpp`: everything a save keeps, read from the live game; a
  difference a save shouldn't make fails the script), `pak keep [new]` (the script paks kept between runs:
  `Port_ContPakUseKept`; a script without the line is unchanged), `autosave due` (`Port_AutosaveDue`), `drink`
  (`Entity::UsePotion`, the pause menu's call); `save-as` refuses mid-conversation (as the game and the autosave);
  `save-as` and `save-test` take the weather's copy fresh (`TakeSnapshot`, as the Save page): without it they saved a
  stale one and loaded it back. Scripts `save-tour-tools`, `save-tour-keep-1` / `-2`. Linux: the six story saves and
  nine odd moments by four routes each (library, pak menus, autosave, a fresh process): 30 scripts, 3 findings of the
  ROM's own save (SV-01 the wind, SV-02 potions drunk on the map, SV-03 the spell list's order) for Jeremy. Data check
  394. Windows (2026-11-06, committed `6a6a012`): 394 checks; `build/dev44/savetour/run-all.bat`'s three scripts passed
  (the pak pages, the autosave, a fresh process's Continue: the same allowed differences as Linux), 11 shots reviewed.
- [x] **U27. The shop and trainer tour** (2026-11-06; `claude/SHOP_TOUR_PLAN.md`; Jeremy: "6 is good. I want to be
  thorough. Both windows and lin", tools "go"). 464 scripted visits (every shop and trainer line of the 70 placements)
  plus the edge cases at Becan's: stock, prices, sales, refusals and lessons all as the code and data say; **no port
  bug**, port code only (the tools `shop-log`, `trainer-log`, `buy`, `sell`, `train`, `dialogue at ... line`). Settled:
  the Jundar hermit trains with STUG02's record (a dialogue-entity ID read into the entity table: shipped, REIMAGINE);
  Ugarit's night market (1204) and Terminor's STTE10 spots show only at night (the dialogue tour's "unstartable" 1204).
  Data check 394. The Windows pass (screenshots of every shop and trainer) pending.
- [x] **U26. The dialogue tour's fixes** (2026-11-05; `claude/DIALOGUE_TOUR_PLAN.md`, findings DL-01 to DL-04; Jeremy:
  "yes fix this", "go ahead and drop the object", "do the fix you named", "makes sense to drop an unused camera").
  The tour: 3,324 scripted runs over the 422 placed dialogues, every answer at least once, 90% of their lines run; the
  spreadsheet `out/Aidyn dialogue.xlsx` (all 26,744 lines, the unused marked); tools `answers`, `answer <k>`,
  `expect line`, `dialogue <n> at <object>`, computed flags settable, every conversation line logged. **DL-01** a talk
  whose first step ends it (a flag check straight to End: Erromon's shopkeeper before flag 131) freed its mode inside
  `dialoug_func`, then `monsterpary_func` (`src/world/ObjectJumpTables.cpp`) wrote the wanderer into it: guarded.
  **DL-02** Erromon (1,9) map 4731 object 2, a dialogue object for the placeholder dialogue 994 ("this dialog isn't
  BORGED yet") whose scene has no camera to make (the game's own "numFoci < 2" stop): loaded with size 0
  (`src/port/map_patch.cpp`; check "placeholder scene"). **DL-03** `DialogCallbackC` (`src/dialogue/DialogueActors.cpp`)
  looked up a reference point for every command with a value, in the map a background scene (a library book) had
  freed: a crash on "Return this Book"; the lookup is only for the two walk commands. **DL-04** Baird's rhyme (1194):
  two answers of its first node reach a node whose three options carry two camera commands each, after a line of two:
  eight script cameras in a frame, the game's own "No Free Cameras!" stop; `AllocScriptCamera`
  (`src/engine/camera/CameraVoxel.cpp`) retires the camera nearest its end when all seven are in use (logged).
  CHANGES.md 77 bugs. Tracker B81-B84. Data check 394. The Windows pass (2026-11-06): a screenshot of each placed
  dialogue's first box (419 dialogues, `dialogue-shots-*.txt`, tools `box` and `answer last`): no port fault in the
  frames; 19 shipped cameras inside geometry and a second "isn't BORGED yet" placeholder (1327) noted for R21 and
  the watch list (W09); two unexplained libultraship `Context::Tick` access violations during the passes (W08).
- [x] **U37. The L and R button icons (2026-11-07; Jeremy's leftovers list: "Sounds good").** The main font's L and
  R cells (characters 0x88, 0x89; cells 101, 102) hold clean 11-pixel icons, but `Font::SetupBorg8` measures a cell
  on its top row only and theirs is background (they start a row lower): 0 wide, never drawn, on the N64 too.
  `src/ui/Font.cpp` (`PortWidenBlankCells`): a cell whose top row measures blank is measured again on its widest row
  with the original's key; a cell blank on every row keeps the original's result; every other width unchanged
  (the check compares with the original's: only cells 101 and 102 change, 0 -> 11). `gPortFontTopRowOnly` (the
  check's switch). **Found:** none of the game's own texts uses the L or R icon (the string tables, the journal, the
  892 dialogue files scanned; only three common strings use C-down / C-up), nor does the port's: the fix is for
  texts to come (the port's, a mod's). `port/check_borg.cpp` CheckFontFaces: 3 new checks, 409.
- Also checked from the leftovers list (2026-11-07), nothing to change: CUTSCENE SPEED already covers talks on the
  map (O4); the 18 cells without ground can't be walked into (the cell tour); L0's sale price shows only in the
  shop's value line (`GetGoldPrice`), and the party's appraisal (C-up) rates only the shop's goods (buying).
- [x] **U40. A fire flask on a target immune to fire says so (2026-11-24; the test audit's finding; Jeremy: "change
  the language that they are immune no dmg").** Since U13 (B55) Fire and Inferno Flasks meet resistances, and on the
  fire-immune Fire Elemental the splash is 0; `PrintDamage` prints its 1-HP line for anything below 2, so the battle
  text said "<target> loses 1 hit point" though nothing was taken. `src/combat/CombatEntity.cpp` (`PortPrintImmune`,
  in `FlaskAttack`): a splash of 0 (only an immunity gives it: `CalcAttackResist` keeps at least 1 otherwise) prints
  "<target> is immune: no damage." (with BATTLE TEXT's hook). Data check: B55's section reads the line
  (`port/check_data.cpp` `CheckAuditFixes`, "U40", 443). `CHANGES.md`'s B55 row. **A weapon blow on an immune target
  says the same since** (Jeremy, 2026-11-24: one wording; it was "<target> is unharmed.", B59's
  `PortPrintUnharmed`): one function, `PortPrintImmune`, for both; `bug-b59` expects the new words; `CHANGES.md`'s
  B59 row.
- [x] **U41. The Shadow merge's +5 protection kept by a load** (2026-11-24; the story run's finding; tracker B93,
  Jeremy: "yes please"). `ShadowMergeBoost` (`src/combat/ShadowMerge.cpp`) adds 5 to Alaron's `EXP->protection`; the
  save doesn't keep that value (`SaveParty::LoadCharSheet` builds it from the entity row, then the gear), so after the
  first load the merge's 5 was gone for the rest of the game. `src/save/QuestData.cpp` `QuestData::Load`: after
  Alaron's sheet, +5 while flag 566 (ShadowMerge) is set (the flags are loaded before the party). Test: the story run's
  M42 compare (its `compare-ignore member0.exp` removed): passes; with the fix taken back it fails ("member0.exp: ...
  protection 5 -> ... protection 0"). `CHANGES.md` (83 bugs), `docs/BUGS.md` B93.
- [x] **U42. The art audit's picks 1 and 4: the battle box in a wide window, the help lines** (2026-11-24; tracker B91,
  Q49, B92; `claude/SOA_ART_PICKS_1_4.md`, Jeremy: "I like these", every pick as recommended). **B91:**
  `CombatTextboxWidget_Tick` (`src/combat/ui/CombatTextbox.cpp`) draws the box inside its own side scope
  (`Port_PictureSideScope` with the box's `portSide`, -1), so in wide its portrait, frame and text move to the window's
  left edge by the side shift (63.3 game pixels at 16:9), as H5 meant: a widget's side was applied only when its parent
  or the handler drew it, and this box is drawn directly. The band and its gradient stay stretched (bands aren't
  shifted, `src/borg/Image.cpp`). **Q49:** `CombatTextbox_TextRight(shift)`: the text's right edge grows by twice the
  shift (the radar moves right by as much as the text moves left: the 4:3 gap kept), up to 315 at 16:9; 241 in 4:3, as
  shipped. BATTLE TEXT's choice of a line that fits stays measured on the 4:3 column (`battle_text.cpp` `Fits`).
  `CheckBattleText` checks the edge (241, 315, 251 for a 5-pixel shift) and measures the lines at 16:9: of the 1,236
  filled lines that take three rows in 4:3, 1,221 take two. **B92:** REVIVAL's ORIGINAL help line "AS SHIPPED: THE
  FALLEN ARE GONE" (218 pixels; "CUT FROM THE GAME: THE FALLEN ARE GONE" was 274 on the page's 272, the only one over).
  The data check measures every help line the options pages can show in pixels with the game's font (`CheckHelpLines`,
  `port/check_borg.cpp`; `Options_HelpLines` in `OptionsConfig.cpp`; the line's left and right `OPTIONS_HELP_X` /
  `OPTIONS_HELP_X1` in `optionsMenu.h`), in place of the 38-character rule; it fails with the old line. 450 checks.
  Seen on Linux by a throwaway probe: inside the box's draw the side is -1 and the shift 63.3, the text from 76 to 315.
  The test for B91 and Q49: `battle-text`'s three shots and `throw-target`'s, approved on Windows after the fix (M25).
  Seen on Windows: the box at the left edge in all four, every battle-text line in two rows; `battle-text`'s first
  shot, named a miss, showed the Skeleton's hit (its dice at 70, the Skeleton's chance 77): it rolls 100 now ("Alaron
  slips clear of the blade. (100 vs 77)").
  `CHANGES.md` (Picture and sound), `docs/BUGS.md` B91, B92, Q49. Committed `eba3a7f`; Windows: 450 checks, the four
  shots approved.
- [x] **U43. BATTLE TEXT's damage and numbers kept on one row** (2026-11-24; tracker B94; found in U42's shots,
  Jeremy: "Sure we can fix it"). The box wraps at a space only (`Font::PrintMain`, and `GetHeightScaled` measuring the
  same way), so a line's "(100 vs 77)" broke wherever the row ended ("(100 vs" / "77)"), and "18 damage." too ("18" /
  "damage."). The game's font table (`struct_unk_.textIndexies`, ROM data) draws character 0x8A with the space's own
  cell (0x10, blank, 3 pixels): a space the wrap doesn't break at. `src/port/battle_text.cpp`
  `Port_BattleTextAddDamage` / `Port_BattleTextAddNumbers` join each group with it, so a group that doesn't fit moves
  to the next row whole; the log and the scripts' `expect text` read it as a space (`Port_BattleTextReadable`, used by
  `Port_ToolsCombatText`), and the reading time counts the same words. `src/ui/Font.cpp` is unchanged. The data
  check (`CheckBattleText`, `WrapRows` mirrors `PrintMain`): every line with Alaron and the widest name, in 4:3 and at
  16:9 (3,116), none splits the damage or the numbers (1,146 did with plain spaces; the check fails with them, shown
  with a throwaway build); 0x8A the space's cell and width. 451 checks. The lines and their timing are unchanged
  (`battle-text`'s log: the same lines at the same retraces); `battle-text`'s shots change (the groups move down a
  row): approve them again. `CHANGES.md` (BATTLE TEXT's row), `docs/BUGS.md` B94.
- [x] **U44. The UI pass, first round: the selected line, the question boxes, the quit box, a right click's details**
  (2026-11-24; tracker Q47, Q44, Q43, Q41; Jeremy: "lets start with these", his choices on each). **Q47:** the options
  pages' highlight pulsed to see-through (`alpha1` 0), so the chosen line read faintest: it pulses to the page title's
  gold (the title's pages) or `OPTIONS_ACCENT_DARK` (the pause menu's parchment), fully drawn (`OptionsConfig.cpp`);
  every parchment list pulsing from `COLOR_BROWN2` to the pale `COLOR_PURPLE1` (20 calls: the save files, shops,
  trainers, crafting, healer, the options list) and the calendar now pulse to `COLOR_PORT_SELECT` (110, 60, 170;
  `typedefs.h`). **Q44:** `WidgetChoiceDia::Render` draws the quit box's near-opaque dark fill under every question
  box's own (a box with a text: the shops', trainers', trap, Controller Pak, cart travel and after-battle loot boxes),
  the battle's spell, item and skill lists as shipped; `quit.cpp`'s `Darken` gone. **Q43:** the quit boxes' question and
  choices each centred as a block, 6 pixels of room, 4 above the choices; the in-game question in two lines ("Quit the
  game?" / "Anything since your last save is lost."), the box as wide as its widest line (150 at least). **Q41:** the
  item details opened by the right mouse button (held, or pressed in the last 10 frames) stay until a second right
  click or B (`ItemDetail.cpp` `Control`, `Port_PadMouseRightPresses` in `pad.cpp`); C-down and K hold them as shipped.
  No settings. Linux: 451 checks, the 100 scripts, the five sounds unchanged. Q48 (the pointer with a pad) waits for its
  plan: Jeremy wants a shown pointer to click the entry it points at, not move the camera.
- [x] **U45. The mouse in menus** (2026-11-25; tracker Q48; Jeremy: hover highlights, a click chooses, a click on
  empty space does nothing ("it is what really makes it a pc port"), the wheel scrolls, the pointer only where a menu
  is, conversations' answers with a cue, a setting for a pad-only game). `src/port/mouse_menu.cpp`
  (`include/port/mouse_menu.h`): every list drawn in a frame registers its entries' rectangles in the game's screen
  pixels with the side scope's shift (`WidgetScrollMenu::Render`, `WidgetCombatScrollMenu::Render`, the options page's
  lines and page arrows in `WidgetOptionsConfig::Render`); a scroll menu whose highlight doesn't pulse (a shop's other
  side) isn't a target; `WidgetChoiceDia::Render` and the options page are modal (only the last modal widget's targets
  count). At `Graphics::EndList` (the widgets still alive) the topmost target under the pointer gets the hover (only
  when the pointer moved) or the click (the entry highlighted, then one press of A, or Right on an options toggle or
  slider, C-left / C-right on the page arrows), queued for the controller read (`Port_PadMouseButtons`: one read
  pressed, the next released); the wheel queues D-pad up / down. The pointer shows while targets exist and the player
  isn't walking free: so in conversations only for the answers (a chirp, `BORG12_CursorChirp`), in battle only with
  its menus. Otherwise a click is A as before. `port/main.cpp`: the window's pixel to the screen
  (`Port_MouseWindowToGame`), the wheel, the cursor shown / hidden by us (libultraship's idle timer held off).
  MOUSE IN MENUS (Controls, after SPRINT; CVar `gAmannMouseMenus`, on): off, never shown and every click as before.
  Scripts: `mouse <x> <y> [click | wheel up | wheel down]`, `mouse off`, the condition `pointer`; a script's run starts
  without the mouse until its first `mouse` line (the other scripts and the sounds unchanged). New script
  `mouse-menus` (the title's start menu, the options page, the quit box, the pause menu); `menus` takes one more DDown
  on the Controls page. `AMANN_MOUSE_LOG=1` logs the targets. Linux: 452 checks (the mapping and the pick), the 101
  scripts, the five sounds unchanged. Second round (not built): the party pages' gear doll and grid, the world map,
  battle targeting, a shop's other list (a click there could switch to it), dragging a slider; Jeremy's cursor art.
- [x] **U45b. The mouse's clicks on Windows** (2026-11-25; Jeremy: "The mouse moves in the menu correctly but does not
  interact with the button on click"). `Port_PadSetMouse` stored the left button's new state before comparing it with
  the old, so no press was ever counted (scripts call `Port_MouseLeftPress` directly: `mouse-menus` passed). Fixed in
  `src/port/pad.cpp`; a data check hands the button over as the program does and counts the clicks (it fails without
  the fix: 0 of 2). 453 checks.
- [x] **U45c. The page arrows light up under the pointer** (2026-11-25; Jeremy: "Maybe we should make them highlight as
  well?"). `WidgetOptionsConfig::PortMouseArrowHover`: the arrow under the pointer in the chosen line's highlight colour
  (Q47's: the title's gold, the parchment's darker purple), the other in the accent; set each frame from the pick
  (`Port_MouseFrameDone`, whether or not the pointer moved), reset when a page's arrows are made again and while a name is
  typed or a binding listens. `mouse-menus` takes a shot with the pointer on the arrow (`mouse-menus-02a-arrow`).
- [x] **U46a. Dragging a volume slider** (2026-11-25; the mouse's second round, Jeremy: "this and then we will move it
  over to EC afterwards"). Each volume line's bar is a target (`PORT_MOUSE_OPTION_SLIDER`, registered in
  `WidgetOptionsConfig::Render`, the bar's width and height): a press on it sets the volume at the pointer, and while the
  left button stays down the volume follows the pointer across (on or off the bar), in hundredths as the pad's steps
  (`Port_MouseSliderValue`, `WidgetOptionsConfig::PortMouseSlider`); let go, nothing more changes. A click on the line's
  name still steps it up. The left button's held state reaches `mouse_menu.cpp` from `Port_PadSetMouse` and from
  scripts (`mouse <x> <y> hold` / `release`); the script condition `master` (MASTER in hundredths). The volumes' saver
  does nothing in a script run (a script's drags never reach the player's config). `mouse-menus` drags MASTER (25, 50,
  let go, back to full; a shot while held). 454 checks.
- [x] **U46b. The party pages' lists, a shop's other side, a trainer** (2026-11-25; Jeremy: trainers "like the shop").
  Found on the way: U45 never reached the party menu's lists (the inventory, spells, skills and stats, a shop's two
  lists, a trainer's): they are `WidgetFastScrollMenu`s, not the `WidgetScrollMenu`s U45 hooked, so in a shop the
  pointer was up and a click did nothing; and the pause menu's other pages, drawn beside the shown one off the window,
  counted as targets. Now `WidgetFastScrollMenu::Render` registers its visible entries (`Port_MouseTargetFastList`,
  `PORT_MOUSE_FAST_LIST`), targets off the window are dropped (`Port_PictureWideExtra`), and pointing at an entry does
  what Up / Down do besides (`AfterHighlight`: the shop's value line, a lesson's costs and the member's matching entry,
  the experience lines after a battle; before, U45's hover only moved the highlight, and those stayed on the old
  line). The list beside the one the buttons move (`PORT_MOUSE_FAST_OTHER`): in a shop a click on the other side goes
  there, on the line clicked (its line highlighted, then Left / Right); at a trainer a click on the member's own entry
  picks the lesson for it when the trainer teaches it (else nothing). Script conditions `menu-pick` and `menu-fresh`
  (`Port_ToolsMenuPick` / `Port_ToolsMenuFresh`: the value and cost lines worked out again and compared); new script
  `mouse-shops` (Becan's shop and trainer; fails without `AfterHighlight`: three stale lines).
- [x] **U46c. The party page** (2026-11-25; Jeremy on the doll: a click takes the item off, "agreed").
  `Port_MouseTargetDollMenu` (from `WidgetDollMenu::Render`; kind `PORT_MOUSE_PARTY`): a small portrait, clicked, shows
  that member (the shorter way round: C-left shows the next member, C-right the one before; one press each time the
  portraits have stopped sliding, `WidgetDollMenu::IsAnimated`); a doll slot (the original never selects them) points
  at its item in the item list (`DollSlotEntry`: the member's carried entry with that ID, the n-th of a ring or a scroll
  worn twice; only while the item list is the one shown) and a click is A on it (taken off; a right click its
  details, Q41's); the shown list's title, clicked, slides to the next list (as Left; not in a shop); the page arrows
  at the bottom (`WidgetDollMenu::portPageArrows`, both or in a battle the left only) turn the page (L / R) and light up
  in the title's gold under the pointer (their own colour given back after, only while the picture is still a target).
  Script conditions `menu-list`, `member`, `weapon` (and `menu-pick` on the party page); new script `mouse-party`.
  `AMANN_MOUSE_LOG=2` also logs the targets every two seconds (menus that slide into place).
- [x] **U46d. The calendar page and the page arrows** (2026-11-25). CAMP, HUNT and JOURNAL are targets
  (`PORT_MOUSE_CALENDAR`, registered in `WidgetCalendar::Render`): pointing chooses (`Port_CalendarMouseSelect`, as Up /
  Down), a click is A. Before, the page had no targets, so the pointer hid there and a click was A on CAMP. The world
  map has no buttons in the original: nothing added on it. The pause pages' arrows (`PORT_MOUSE_PAGE_ARROW`, lit
  under the pointer like the party page's): the options list's arrow to the right (`WidgetOptionsSubstruct::portArrow`;
  the pause menu only, not the title) and the calendar's arrow to the left (in its background picture, beside JOURNAL:
  the target over it, and `WCSub::portArrow`, the game's `BORG8_SliderArrowL`, drawn over it in gold only while the
  pointer is on it, `Port_MouseIsLit`; the first build drew a second arrow at the party page's place, seen on Windows). Script condition `calendar`; `mouse-party` goes round the three pages by their arrows.
- [x] **U46e. Choosing a battle target with the mouse** (2026-11-25). `src/port/mouse_battle.cpp`: while an attack's,
  a one-target spell's or a throw's / shot's target is chosen (combat states 9, 10, 18; a spell for more than one
  keeps the game's choice), every fighter who may be chosen is a target (`PORT_MOUSE_BATTLE_FIGHTER`): the box from
  its feet to its head (the entity's height; at least 12 x 16 pixels), placed with the zone engine's camera
  (`handleZoneEngineFrame` hands over the view point and the aim, `Port_MouseBattleCamera`; the camera's field of view
  and 4:3 aspect). Pointing chooses (`Targets_SetCursor`, the attacker turns to it, a throw's marker moves), a click is
  A. An area spell (state 11): the whole screen is the target (`PORT_MOUSE_BATTLE_GROUND`), the marker goes to the
  ground under the pointer (`Port_MouseGroundAt`, at the caster's feet' height), held inside the grid and the spell's
  range as the stick holds it. While the mouse aims the battle camera holds still (`Port_MouseBattleCameraHeld` in
  `CombatCamera.cpp`: it follows the marker and the attacker's facing, so the fighters slid away under the pointer);
  the pad stepping the aim lets it follow again (`Port_MouseBattleAimByPad` in `Controls.cpp`). Measured: the
  projection equals the game's own view and projection matrices (the camera scene's `matrixD` x `matrixE`) to 0.1
  pixel (`AMANN_MOUSE_LOG`). Script condition `target`; new script `mouse-battle` (the bow's aim at three rats); a data
  check (the aim at the screen's middle, a ground point there and back). Not run: an attack's, a spell's and an area
  spell's choice by the mouse (no script reaches them yet: on Windows by hand). 455 checks.
- [x] **U46f. Jeremy's pointer pictures** (2026-11-25; Jeremy: 16 x 16, "top left like a normal one", maybe a second
  picture for the click). `port/cursor_art.h` / `src/port/cursor_art.cpp` (plain: the hard-edged enlargement, the size,
  where to look) and `port/main.cpp` (`PointerShow`: the PNGs read with libultraship's stb_image, made SDL colour
  cursors, made again when the window's height changes): `cursor.png` (and `cursor-press.png` while the left button is
  down) is a menu's pointer at the game's pixel size (the window's height / 240, rounded), clicking with its top-left
  pixel; without it the system's arrow, as before; the F2 panel keeps the arrow. Looked for in `cursor/` beside the
  exe, then `assets/cursor/` under the start folder (the repo: `assets/cursor/README.md`); `tools/port/package.ps1`
  copies them into the testers' zip when they are there. The exe links libultraship's `stb` (`CMakeLists.txt`).
  Not in screenshots (the system draws a cursor over the window). A data check (the enlargement, the sizes). 456 checks.
- [x] **U46g. A script never touches the player's settings** (2026-11-25; found by Jeremy's check everything: `menus`
  FAILED at its 2D filter, starting at SMOOTH, not the default). A script read the 2D filter, MOUSE IN MENUS and SPRINT
  from the player's config and saved them when it changed them (`mouse-menus` clicks the 2D filter: since U45 every run
  left it changed in the config, and the next script started from it). Now a script (`Port_EnhanceIsScripted`) starts
  them at their defaults and none of their savers write (nor the enhancements': `port/main.cpp`), as the volumes
  already did (U46a). Lead-ins (Play here, a report's save, a story point) keep the player's settings.
- [x] **U46h. The pointer pictures in the DirectX 11 window** (2026-11-25; Jeremy: "its still the same cursor"). U46f
  made SDL cursors, but with the DirectX 11 backend libultraship opens its own Win32 window (class `N64GAME`), which
  SDL's cursors never reach: the system's arrow stayed. `port/main.cpp` (`PointerFindWindow`, `PointerWinCursor`,
  `PointerWinSet`): when that window exists the pictures are made Win32 cursors (a 32-bit DIB with alpha, the click
  at the top-left pixel) and set as the window class's cursor, so Windows keeps them as the mouse moves; OpenGL keeps
  SDL's. Windows (both games): the hand shown, the log's "as Windows cursors". A stale test arrow in
  `build/dev44/cursor/` (looked at before `assets/cursor/`) had also hidden Jeremy's pictures: replaced.
- [x] **U46i. The rest of U46e's choices by the mouse, run** (2026-11-25): new script `mouse-battle-2`: three fights
  against three Giant Rats, Alaron ending his turns until rats are beside him: the Short Sword's choice (state 9),
  Lightning at rank 2 (state 10, one target: rank 1 reaches one rat only, rank 3 hits more and chooses by itself) and
  Fireball (state 11): pointing chooses, the sky changes nothing, a click strikes / casts. Measured with a throwaway
  log: the area marker lands at the ground under the pointer (a rat's feet within 0.4 units) and is held at the
  spell's range (15.0) when the pointer is far off. No code change: all three worked as built.
- [x] **U47. The art audit's picks 2 and 3** (2026-11-25; `claude/SOA_ART_PICKS_2_3_5.md`; Jeremy chose the smallest
  change for pick 2 and the scroll lists' colours for pick 3, "I am repainting everything eventually"). Q52: the
  damage and healing numbers drawn without the depth test (`StatIndicator.cpp`: `PlaneObj_SetupGfx(g, 8)`, was 9),
  so a model no longer cuts part of one off; their size, colours and timing unchanged (no setting: a fix of what the
  player could read, as Q47). Q58: on the pause menu the options pages' lines are BROWN2 (68,42,34; RED1 measured
  2.3:1 over the parchment's blotches, BROWN2 4.7:1), pulsing to the purple as every scroll list since Q47; the group
  arrows `OPTIONS_ACCENT_DARK`, lit under the pointer in the title's gold (as the calendar's arrow); from the title,
  on the dark panel, unchanged (`OptionsArrowColor` in `OptionsConfig.cpp`). The game's own sound page is the same
  widget: brown too. Linux: 456 checks; `menus`, `mouse-menus`, `game-settings`, `enhance-options`, `battle-text`
  pass. The shots that show the scroll's options pages or a number change: approved again on Windows.
- [x] **U48. AIM INFO** (2026-11-25; tracker Q56, the art audit's pick 5, `claude/SOA_ART_PICKS_2_3_5.md`; Jeremy: a
  setting of its own, the area spell's list "would have very handy"). New row on the BATTLE page after BATTLE TEXT,
  `PORT_ENH_AIM_INFO` (ORIGINAL / NAME / FULL; appended before the Graphics rows, so older saves load it as the
  new-game choice). `src/port/aim_info.cpp`, called each combat frame from `Combat_Render`: while the player chooses
  (states 9, 10 with one target, 18) the box says "Aiming at <name>: <unhurt / hurt / badly hurt / near death>"
  (over half, over a quarter); FULL adds "N of M HP" and for a weapon or a flask "Chance N", the attack's own
  calculation (`AttackCalc1`, `CalculateAttackAccuracy`, `PotionAccuracy`; ATKT_4 picks as `SelectAttack` does), which
  only reads the fighters and the terrain. An area spell (state 11): "<spell> would hit: <names>", the player's side
  marked "(your side)", names left out ("and N more") until it fits the box. A spell for several targets chooses by
  itself: nothing shown. The text goes to the box widget only (`CombatTextboxWidget_SetText`); when the choice ends,
  if the box still shows it, the turn's own line comes back (`passto_combat_widget_print_func`). Pad and mouse move
  the same cursor. Data check (458): the health words' bands; FULL's longest line fits three rows with every entity
  name (33 of 33 px). New script `aim-info` (ORIGINAL's "begins action", NAME, FULL, B back to "begins action", the
  spell's HP, Fireball's list). `mouse-battle`, `mouse-battle-2`, `battle-stick`, `throw-target`, `battle-text`,
  `enhance-options`, `game-settings` pass (Linux). The BATTLE page's shot changes (a seventh line).
- [x] **U49. The menus' pictures without the HUD; the battlefield beside the after-battle pages** (2026-11-25; tracker
  Q62, Q64; `claude/SOA_WIDE_Q62_Q64.md`, Jeremy: A and A, the strips above and below the page black; Q63 closed as
  done by U44). The picture behind a menu is read from two frames back (`port/gfx_readback.h`). Q62: on the map the
  B_5-B_8 branch (`GameTrek.cpp`) first draws two frames of the world alone (`handleZoneEngineFrame` and the lens
  flare: no HUD, widgets, NEXT line or popup), then frees the zone engine and takes the picture as before; in battle
  the two frames states 14 and 27 already waited (they drew nothing) draw the battlefield alone
  (`Port_CombatRenderWorld`, `GameCombat.cpp`; at least two of them, by a count of their own). A menu opens two
  frames later. On Windows a frame can go undrawn (Jeremy's first try showed the HUD still; the second, logged, was
  clean): each world-only frame is marked, its task notes it for its buffer, the program records it when drawn
  (`Port_GfxWorldFrame`, `Port_GfxTaskBuilt` in `Graphics::CreateTask`, `Port_GfxBufferDrawn`; `gfx_readback.h`),
  and the world frames go on (up to six) until both buffers' last drawn frames are of the world alone. Without the
  program (Linux) two, so the sounds are the same. `AMANN_SNAPSHOT_LOG=1` logs the frames, their buffers and the
  one read. Q64: the victory's picture was taken after the fade to black. State 12 now holds the fade for two
  frames of the battlefield alone, takes the picture of the first and lets the fade go on (`gPortSnapshotVictory`,
  `game/game.h`); the later call keeps it. `draw_screenshot_background` draws it, then black over the middle
  (the N64's screen: two rectangles, as one from x 0 would span the wide window), so it shows at the window's sides
  only. Memory short: no picture, black as before (logged). Log lines "snapshot: the world alone ..." and "snapshot:
  the battlefield at the victory". Sounds: `pause`, `video-modes` and `fight` change (measured against the release
  run's: `fight` is the old sound two frames later from the victory on; `pause` and `video-modes` differ only in the
  second or two after a menu opens, its sound two frames later over the world's, then equal); `new-game` and
  `late-skip` unchanged; the list updated. Linux: 458 checks; `pause`, `menus`, `fight`, `game-settings`, the five
  sound scripts pass. The shots of a menu over the world or the after-battle pages change: approved on Windows.
- [x] **U50. BUTTON ICONS** (2026-11-25; tracker Q61, the art audit; Jeremy: the switching now, stand-ins until his
  icons with the UI repaint, a toggle "even if it won't be pretty"). Controls page, after MOUSE IN MENUS:
  BUTTON ICONS: ORIGINAL / YOURS (CVar `gAmannButtonIcons`, 0; a script starts at ORIGINAL and never saves it).
  YOURS: each N64 icon in the game's text (font characters 0x7F-0x89) is drawn as the player's button for it on the
  device used last (`Port_ControlsDevice`, the controls pop-up's): the pad's name or the first key bound
  (`Port_PadBindingText`; long key names shortened: SPC, SHF, ENT...; stick pushes RS / LS; at most three letters
  but MENU), in the font's letters, scaled to fit inside the icon's own cell and centred, so a line wraps exactly as
  before; A, B, X, Y in Xbox's colours, the rest in the icon's colour; the D-pad's icon kept; a clipped icon drawn
  as the game's. `src/port/button_icons.cpp` (`Port_ButtonIconDraw`, called from the font's three draws in
  `src/ui/font.cpp`; `Port_FontCellOf`); the names looked up once and again after a binding changes (`pad.cpp`).
  When Jeremy's icons exist, `Port_ButtonIconDraw` draws them in place of the letters. The party pages' DETAILS
  button isn't a font icon but painted into their background (`BORG8_PauseBGStats`, at (282-290, 211-219): the same
  picture behind the shops, the lessons, the results and the loot); with YOURS a dark key cap is drawn over it with
  the player's button (`Port_ButtonIconBadge`, from `PauseWidget::Render` right after that background; Jeremy's
  first try showed the C-down still). While trying it, once no input reached the game after switching between the
  pad and the mouse (the cursor gone; the game drawing on; not seen again in two tries): `AMANN_MOUSE_LOG` now also
  logs, when they change, whether Ship Of Amann's window is in front (Windows), libultraship's keyboard, pad and
  mouse blocks and the ImGui windows holding the input (`port/main.cpp`), to catch it next time. Data check (459): the labels
  from binding texts, the colours, A-Z in the font. `menus` steps over the new line to reach the A binding. Not
  seen yet: Windows (Linux has no bindings: the stand-ins only draw on Windows).
- [x] **U51. TURN ORDER** (2026-11-25; tracker Q57; Jeremy: "add this as a toggle in case players don't like it").
  Eternal Chaos's T4d strip without its own rules (its Dexterity order, its states, its conditions bar): BATTLE
  page, after AIM INFO, `PORT_ENH_TURN_ORDER` (ORIGINAL / SHOWN; appended before the Graphics rows: older saves load
  it as the new-game choice). `src/port/turn_order.cpp`, from `Combat_Render` after the battle's HUD: the coming
  turns of `gCombatP->turn` (from `current` to `count`), the fallen left out, as name tags (0.55 scale) along the
  top at the window's left edge when wide; the party blue, enemies orange, the one acting now on a warm tag. The
  order is the game's (drawn by `CombatTurn::Init`). Log "turn order: ..." when the tags change. The help line
  shortened to fit (the data check caught "THE ROUND'S COMING TURNS ALONG THE TOP" at 274 of 272 px). New script
  `turn-order` (two screenshots). Linux: 459 checks; `turn-order`, `enhance-options`, `game-settings`,
  `combat-speed` pass.
- [x] **U52. The enhancement pages' ALL switch** (2026-11-26; tracker Q65; for the playtest's ORIGINAL and all-on
  passes; Jeremy's picks: three ways round, a button on the pages, POTION PRICES at FAIR in ALL ON: "Strict people can
  choose for a hard mode"). C-UP on BATTLE, RULES or HELPERS (pause menu: this game's; new-game page: the new-game
  choices, saved) sets every game rule at once: your mix -> all ORIGINAL -> all ON (each row's last setting, POTION
  PRICES FAIR) -> your mix back (kept by the first press; `port/enhance.h` `Port_EnhanceAllNext`). The Graphics row
  stays; from the pause menu a title-only row stays (none today). The line "<C-up icon>: ALL ORIGINAL / ALL ON / YOUR
  CHOICES" (what the next press does) sits above the rule at the right (the light purple on the title's dark panel,
  the dark one on the pause menu's parchment, as the arrows: Jeremy, easier to read until his repaint; U52c: Windows showed that
  the font draws 0x83 as C-up and 0x84 as C-down, against `ui/font.h`'s list: the list, the hints, BUTTON ICONS' table
  and the DETAILS key cap follow the font now); a click on it is C-UP and it lights under the
  pointer (`PORT_MOUSE_OPTION_ALL`). C-UP reaches the page from the pause menu (`WidgetOptions_CUp`) and the title
  (`IntroMenu_CUpFunc`: elsewhere on the title C-up is still Up, K4b). One log line a press ("enhancements: ALL (this
  game): all ON: ..."). The data check measures the three hints with the help lines. New script `enhance-all` (four
  screenshots); `game-settings` goes round once on the new-game page. Linux: 459 checks; `enhance-all`,
  `game-settings`, `enhance-options`, `menus`, `mouse-menus` pass; the five sound SHA-1s unchanged. The enhancement
  pages' screenshots change (the new line).
- [x] **U53. The name entry with the mouse** (2026-11-26; tracker B95, the playtest's first find: Jeremy, "I lost the
  cursor when the name selection comes up when you start a new game"). The pointer shows only where a menu gives it
  targets, and the name entry (`InputMenu`) gave none. Each key is now a target (`PORT_MOUSE_NAME_KEY`, modal while
  the box is up): pointing selects it as the D-pad would (the cursor square and the letter being typed follow it,
  `InputMenu::PortMouseKey`), a click is A (types it; backspace, cancel and OK as their keys). The same box serves the
  pause menu's Rename. New script `mouse-name` (New Game: `pointer 1` on the box, B pointed at and clicked, OK
  clicked, the FOR THIS GAME pages follow). Linux: 459 checks; `mouse-name`, `mouse-menus`, `game-settings`,
  `new-game` pass (its sound unchanged).
- [x] **U54. The options pages' foot in the lines' colour** (2026-11-26; Jeremy: "the purple kind of breaks the vibe and
  isn't as readable as white"). The help line, the ALL line (unlit) and the rule above them take the page's line
  colour (`sub->red0..blue0`): white on the title's dark panel (the new-game pages, the title's Options), the scroll
  lists' brown on the pause menu's parchment (white would vanish there). Were `OPTIONS_ACCENT` (and U52b's dark purple
  for the ALL line). The page arrows keep the accent until the repaint. Linux: 459 checks; `enhance-all`, `menus`,
  `mouse-menus` pass.
- [x] **U55. The F2 panel hidden at start** (2026-11-26; Jeremy: "I would like the F2 menu not to open by default
  anymore ... and have to close it every time"). `Port_MakeDebugWindow` makes it hidden and clears its CVar
  `gWindows.AmannDebug` first: closing it with its X had left the CVar at 1 (ImGui changes the window's flag, not the
  CVar), so it opened again at every start. F2 shows and hides it as before. `--syntax` checks `port/debug_window.cpp`.
- [x] **U56. The quest guide's journal lines in the journal's ink, marked** (2026-11-26; Jeremy: a gold mark for the
  main quest and a blue one for side quests, the word too, "because some players are colour blind ... and it will cue
  normal players better as well"). `src/ui/menus/Journal.cpp`: each line reads "<diamond> Main: <hint>" or "<diamond>
  Side: <hint>" (the font's `_` is a diamond), the whole line in the journal's ink (98, 70, 60), then its first
  characters drawn again on top in gold (176, 124, 16) or blue (40, 70, 160) (`JournalGuideLine`, a `WidgetClipText`
  whose `Render` adds the coloured prefix). Were "Next:" / "Also:" with the whole line gold or blue. The compass and the
  maps keep their marks. Linux: 459 checks; `quest-guide` passes (its screenshot quest-guide-03 changes).
  **U56b** (Jeremy: "neater"): the label on a line of its own, the hint on the line under it ("<diamond> Main:\n<hint>").
- [x] **U57. The page arrows and "More Files" in the text colour** (2026-11-26; Jeremy: "The more files and other menu
  arrows can probably be white as well", after U54). The options pages' group arrows take the lines' colour
  (`OptionsArrowColor`: white on the title's dark panel, brown on the parchment; lit gold as before). The save pages'
  "More Files" and its arrow take the panel's text colour (`PlaceMoreFiles`: `childCol` / `col94`, the colour of the
  save's name: as the ROM had the arrow) instead of the dark purple. Linux: 459 checks; `menus`, `mouse-menus`,
  `save-slots`, `autosave` pass.
- [x] **U58. The save's picture, sharp** (2026-11-26; tracker Q66; Jeremy: "I am wondering if the screen shot from saves /
  loads can be not compressed as well"; his pick: the whole screen, to tell saves apart, over the N64's zoom on the
  middle). The game keeps a 64x32 RGBA16 picture of the middle quarter of the screen in each save (4,096 bytes,
  stretched over the Load page's 104x78 box). It stays as it is (old saves, other builds, Eternal Chaos); beside it
  `src/port/save_picture.cpp` writes the whole 4:3 screen at 416x312 (the box x 4), read from the same frame
  (`QuestData::TakeSnapshot` -> `Port_SavePictureCapture`, `Port_GfxLastFrame`; written by `InitSaveFile` when the
  save is made: the pause menu's saves and the autosave), as `saves/pictures/<FNV-1a of the small picture's
  bytes>.png`. The Load and Save pages (`ControllerPakSliders::SetEntry`) show it as an HD picture (borg8.h: 104x78
  at 4 times, RGBA16, still a photo: smooth) when one exists for the save's bytes, else the small picture; its
  pixels are the port's memory (253 KB a panel), the texture cache told when they're freed. Without frames (Linux)
  nothing is written. Data check (460): a made-up capture written and read back exactly, none for other bytes,
  nothing without a capture. `save-slots`, `autosave`, `menus`, `game-settings`, `pause` pass (its sound unchanged).
  Not kept tidy: a deleted save's picture stays in the folder (a few hundred KB each).
- [x] **U59. F11 asks what happened** (2026-11-26; tracker Q67; Jeremy: "Should we make it so people can write about the
  bug with a pop up after the F11 function does what it does already?", and "bring the mouse up automatically until
  the report is finished and then turn it off afterward"). After F11's report is written, a box in the middle of the
  screen (`port/debug_window.cpp` `DrawNoteBox`): the type (Bug, Feel, UI, Art, Text, Idea), how bad (1 polish,
  2 a player would complain, 3 blocks play; 2 picked), a line of words (focused). Enter or "Add note" appends
  `== the player's note ==` / `note: [bug 2] the words` to the report's `report.txt` and writes `note.txt`
  (`Port_ReportNoteBoxDone`, `src/port/report.cpp`); Escape or "Skip" closes it. While it is open the pointer shows
  and isn't captured, the mouse doesn't turn the camera (`port/main.cpp`), and the game's pad, keys and mouse buttons
  read nothing (`Controller::ReadInput`); the game itself runs on, since the report's screenshot and save are taken
  at its next frames. Not opened in a script, nor when the F2 panel's note box had a note. Linux: 460 checks (the box
  is Windows-only drawing); not seen on Windows.
- [x] **U60. The pause menu's other pages took the mouse on the party page** (2026-11-27; tracker B96; Jeremy's F11
  reports 2026-11-27-201906 and -202112: the double arrow worked only as a right arrow, a hidden left arrow lit above
  it, and clicking in the inventory list "switches the section" while its highlight stayed put). The pause menu draws
  all three pages and moves the hidden ones aside, but not all their widgets move: the calendar's mouse arrow (U46d) is
  not linked, and the options page's list is unlinked while a setting page is open. Their targets stood on the party
  page, drawn after it, so they won: the options arrow (R) over the double arrow's right, the calendar arrow (L) above
  it, the options list (Load, Save, ...) over the inventory list. Now only the page shown, at rest, adds targets
  (`PauseWidget::Render` around each other page: `Port_MouseTargetsOff`). Linux: 460 checks; `mouse-menus`,
  `mouse-party`, `menus`, `pause` pass. Not seen on Windows.
- [x] **U61. The pause menu's options in the party page's colour, the help line white** (2026-11-27; tracker Q68; Jeremy's
  F11 report 2026-11-27-202006: "the font in the options is a very dark brown ... it should be the same color on the
  character menu screen and the bottom should be white since it is mostly off of the page"). The pause menu's options
  lines go back to COLOR_RED1 (130, 80, 80), the colour of the party page's lists and the game's own for them, over
  Q58's darker brown; the slider and the arrows follow (they use the lines' colour); the highlight still pulses to the
  darker purple. The help line under the rule is white (225) in the pause menu, where it sits under the parchment's
  torn edge. Linux: 460 checks; `menus`, `pause` pass. The approved pause-options screenshots change.
- [x] **U62. A way back from the name entry; the F11 box bigger; the pointer half the size; the input blocks logged**
  (2026-11-27; tracker B97, Q69; Jeremy: "you cannot go back once you enter the rename page ... add a 'Back <-'";
  the F11 box "was very small"; "shrink the cursor's two images in half"). The name entry (New Game, Rename) shows
  "<B> BACK" under the keys in their colour (`InputMenu::portBack`); B or a click on it leaves the box as the cancel key
  does (`PORT_MOUSE_BACK`: a click is B, lit gold under the pointer). The F11 box is half the window wide and its text
  scaled to the window (twice ImGui's at 1440 high), with bigger buttons. The pointer pictures are drawn at half the
  game pixel (`Port_CursorFactor`: 3 at 1440 high, was 6). Jeremy's report 2026-11-27-205851: two minutes on the
  title's name entry with no click and no key reaching the game (the log has no button for that time; the pointer
  still moved the key cursor), freed by the F11 box taking ImGui's focus. Not reproduced on Linux (B and the pause
  menu's Rename close it there: `options: the name entry opened / closed` in the log now); as on 2026-11-25 (U50),
  so the input-block line (`input blocks: window in front, keys, pad, mouse, active, focused`) is now always logged
  when it changes (at most 300 lines; the hovered window with `AMANN_MOUSE_LOG`). Data check (460: the pointer's
  sizes). `mouse-name` also clicks BACK first; `mouse-menus` passes.
- [x] **U63. BACK as every options page's last row; the name entry's BACK white; the last purples white** (2026-11-27;
  tracker Q70; Jeremy: "That green C is pretty ugly ... just a white 'Back' that turns yellow on hover"; BACK "as a
  last row on every options page"; "the purple color for the auto save and the alike ... just use white"). The name
  entry's BACK is the word alone, white, yellow (255, 220, 60) under the pointer (the green disc was BUTTON ICONS'
  stand-in for B). Every options page (Audio, Graphics, Controls, BATTLE, RULES, HELPERS, Game; the new-game pages
  after BEGIN) ends with a BACK row (`OPTIONS_BACK_LINE`, `Options_BackAction`): A on it, or a click, presses B at the
  next read (`Port_MousePressButton`), so each page goes back as its B does. White now: the controls pop-up's title
  and foot, the "Autosaving" note, the conversation skip bar (on grey), the F11 notice's frame (on dark grey). The
  input-block line no longer counts the game's own window being active at a click. Linux: 460 checks; `menus`,
  `game-settings`, `enhance-all`, `mouse-name`, `mouse-menus`, `new-game` pass; a throwaway: Audio's BACK row back to
  the list. The approved screenshots of the options pages, the controls pop-up and the skip bar change.
- [x] **U64. One BACK button for every menu, bottom-left** (2026-11-27; tracker Q71; Jeremy: "a physical button in the
  same location where it works everywhere is best even if it needs more testing", bottom-left, white "to make it
  stand out from the other lines"; U62's and U63's BACKs moved there). `Port_MouseBackDraw` (`src/port/mouse_menu.cpp`,
  from `Graphics::EndList`, over everything): BACK in white on a dark plate, yellow under the pointer, at the left edge
  keeping the game's margin (the left margin when wide, as the autosave note on the right). Shown on every frame the
  menu pointer is up, but where B does nothing: the title's press-Start and first menus, a conversation's answers.
  Its target is taken with any modal box's (`modalGroup` -1) and doesn't put the pointer up by itself; a click is B,
  so each screen goes back as its B does. The mouse's side button (back) and Escape press B while BACK shows
  (`port/debug_window.cpp`, through ImGui; `Port_MousePressButton`). U63's BACK rows and U62's BACK under the name
  entry's keys are gone. Shows only with MOUSE IN MENUS on. New script `mouse-back` (none on the title's menu; the
  pause settings back to the list; the list's BACK closes the pause menu); `mouse-name` clicks it on the name entry.
  Linux: 460 checks; `menus`, `game-settings`, `enhance-all`, `mouse-menus`, `mouse-party`, `mouse-shops`,
  `mouse-battle`, `mouse-battle-2`, `new-game` pass. The mouse scripts' approved screenshots change (BACK in them).
- [x] **U65. The 2026-11-27 triage's fixes** (tracker B98-B101, Q72, Q73; Jeremy's F11 reports 2026-11-27-21xx/22xx).
  B98: BACK came out a white box (drawn at the frame's very end, `Graphics::EndList`, where the 2D state draws the
  rectangle's texture, not its colour): now drawn after the menus by the game's own widget handler
  (`WidgetHandler::Render`, once a frame; not a page's handler for its message boxes). B99: a lit arrow or list title
  stayed gold after a click (the page or list moved it away, and its colour was given back only while it was a
  target): given back at the click. B100: the save pages' MORE FILES wasn't clickable: it and its arrows are now
  mouse targets (`PORT_MOUSE_BUTTON`: a click presses Left or Right as the arrows show; both: the arrow's left half
  Left), on a file's panel and the empty file's (`WidgetBlankFile::Render`). B101: the pause menu's settings opened
  25 pixels right (the game's own offset, `InitConfigMenu`) and the rows jumped back at the first move: not moved.
  Q72: BEGIN with a skull either side (the font's '<'). Q73: the pages' titles BATTLE, RULES, HELPERS (": THIS
  GAME" pushed the left arrow under the roll). Linux: 460 checks; `menus`, `mouse-back`, `mouse-name`,
  `game-settings`, `enhance-all`, `mouse-menus`, `mouse-party`, `new-game`, `save-slots`, `autosave` pass; a
  throwaway: a save made, then MORE FILES clicked on the Save page slides to the empty file. Screenshots of the
  options pages, the new-game pages and the pause settings change.
- [x] **U66. An F11 report records the frame's HD draws** (2026-11-27; for Jeremy's "they are being rendered
  completely differently": the painted letters show square stubs in conversations, not on the paper pages).
  `Port_Image2DTraceNextFrame` (`src/port/image2d_sharp.cpp`): every HD picture drawn in the next whole frame, one
  line each (the picture, the part of it, where and how big on screen, the side shift, the rectangle's left in 10.2,
  the colour), into the report's `text-draws.txt`. Two reports, a conversation's and a paper page's, show how the
  same letter is drawn on each. Linux: 460 checks; `report-save` passes (the file written, no HD draws there).
- [x] **U67. Text at the window's side on whole pixels** (2026-11-27; tracker B102; Jeremy: in conversations and
  cutscene captions his painted letters had square stubs, "they are being rendered completely differently"). U66's
  traces (reports 2026-11-27-232205/232232 right, 232305/232334 wrong): on the paper pages every letter starts on a
  whole game pixel; in the conversation box and the captions the side shift (H5: the box's text moved to the window's
  left edge) is the window's extra plus the tuck, 74.397 or 63.333, so every letter started part-way into a pixel
  (x 3.603, 12.603 ...). A picture's rectangle ends rounded up to a whole pixel (as the N64 draw does, which the data
  check holds), so each letter was drawn up to 3/4 of a pixel wider than its texture and the clamp smeared its last
  column: a square stub where a stroke reaches the letter's edge. `Port_PictureSideShift` is now rounded to whole
  game pixels (`src/port/picture.cpp`): the moved text lands on whole pixels, as everywhere else. Linux: 460 checks
  (Linux draws 4:3: no shift there). Not seen on Windows.
- [x] **U68. The narrow font made from a redrawn main one** (2026-11-28; tracker Q74; Jeremy: "do we need the slim
  version like they needed on N64 ... we could just do a x2 - x3 scale instead of x4 and it should fit"). The game
  draws the party page's lists, the portraits' names and numbers, an item's details, crafting, the save panels and
  the level-up lines in its narrow sheet (`BORG8_SlimFont`; both sheets' cells are 12 x 9, the narrow letters
  narrower: 314 / 384 over A-Z and a-z). When a mod has redrawn the main sheet and not the narrow one,
  `Port_FontSlimFromMain` (`src/port/font_slim.cpp`, from `App.cpp` after the faces load) makes the narrow face from
  the main one: each letter shrunk evenly by that amount (x 0.818, width and height), standing on its cell's floor,
  at the main sheet's HD factor, its width marked as an HD sheet marks it (measured by `SetupBorg8` as any HD
  sheet's). Without such a mod nothing changes. Data check (461): a made-up HD sheet shrunk by half. A throwaway
  with Jeremy's Lettering mod's sheet: the shrunk letters look right. Not seen in the game on Windows.
- [x] **U69. The port's dark boxes as the game's ragged shadow** (2026-11-28; tracker Q75; Jeremy: "you generate a
  clean square box sometimes when we could always use this png instead so it looks more interesting", with
  `00229_ContPakBGShad`). `Port_ShadowPlate` (`src/port/shadow_plate.cpp`): picture #229 (the Controller Pak
  window's soft shadow, 234 x 214, dark grey) stretched over a box, its half see-through edge on the box's edge
  (measured: 17 px across, 12 down), at an alpha; a painted #229 is drawn the same way. Used by the menus' BACK,
  "Autosaving", the conversation skip bar, the quest guide's hint on the map (one plate under all its lines) and
  the controls pop-up (`PlatePanel`). Left as they were: the battle's turn-order tags (10 px tags, the acting one
  warm), the guide's map marks, the step recorder's note (a tool), the F11 box and notice (ImGui). Linux: 461
  checks; `controls`, `conversation-skip`, `mouse-back`, `quest-guide`, `autosave` pass. Their approved screenshots
  change. Not seen on Windows.
  **U69b** (Jeremy's report 2026-11-28-110242: "the png should be closer to black", "the BACK isn't centered", "that
  texture we added for back could be good for what K is on"): the plate drawn black (the picture's grey times
  black; #229's own use in the Controller Pak window untouched: no copy of the picture needed), its edges measured
  side by side (17 / 20 across, 11 / 15 down) so the solid middle is centred on the box; BACK's word 4 down (was 2);
  the DETAILS key cap (BUTTON ICONS: YOURS) drawn on the plate. 461 checks; `mouse-back` passes.
- [x] **U70. DETAILS: the painted C button gone, the player's button bare in brown** (2026-11-28; tracker Q76;
  Jeremy's report 2026-11-28-111410: "We should remove the C button icons because they serve no purpose. The k isn't
  centered either. We can make the K with no bg if the c is gone and use brown color"). With BUTTON ICONS: YOURS, on
  the party pages' background (`BORG8_PauseBGStats`: the party page, shops, lessons, results, loot) the C-down button
  painted beside DETAILS (282-290, 211-219) is covered with the picture's own parchment from 13 px to its right
  (`PauseWidget::Render`), and `Port_ButtonIconBadge` draws the player's button bare, in DETAILS' brown (127, 71, 61,
  measured), centred on the button's place (was a dark key cap). ORIGINAL keeps the N64's painted button. 461
  checks; `mouse-party` passes (Linux starts at ORIGINAL). Not seen on Windows.
  **U70b** (Jeremy: "we just need to remove the C UI Icon not add another parchment over the c button it is a separate
  game element"): the parchment patch taken out (the C button to be removed as its own element: which one, to be
  found with Jeremy); the player's button stays bare and brown. The quest guide's hint lines 3 down in their plate
  (was 1; Jeremy's report 2026-11-28-111956: "center the quest lines in the black png box"). 461 checks;
  `quest-guide` passes.
- [x] **U71. GEAR COMPARE: no "No one else can" with no one else** (2026-11-28; tracker Q77; Jeremy's report
  2026-11-28-113745: "Does the 'No one else can' line really have to be there?"). The item details' last line (who
  else in the party can equip it) is left out while the party is one member (`gear_compare.cpp`); with others it
  stays ("Also: ..." or "No one else can"). 461 checks; `gear-compare`, `gear-slots` pass.
- [x] **U72. Stamina in pale blue, on the party page as the rope itself** (2026-11-28; tracker Q78; Jeremy's report
  2026-11-28-113631, his pick: "rendered the Stamina as a pale blue ... one universal color", "the rope texture as
  brown vs pale blue ... depending on how much stamina vs hp"). BATTLE INFO's stamina colour is pale blue (150, 200,
  245; was yellow, lost in the rope's own yellow): the battle portraits' slices take it. On the party page the flat
  band over the rope's end is gone: the rope's stamina part (its right end, damage takes stamina first) is drawn again
  from a grey copy of the rope (`Port_BattleInfoStaminaRope`: IA16, the brightest at white, a painted rope's too; a
  picture decoded by `Port_Image2DDecode`) tinted pale blue, so the braid stays and the split follows stamina and HP
  (`WidgetHealthGold::Render`). Off with BATTLE INFO off. Data check (461: the colour now blue); `battle-info`
  passes. Not seen on Windows.
- [x] **U73. The stamina rope with its page; the battle's pause menu without the right arrow; question boxes on the
  plate** (2026-11-28; tracker B103, B104, Q79; Jeremy's reports 2026-11-28-115804, -120059, -120156: the blue
  stamina showed on the camp page, before everything else on the black screen after a battle, and alone when a menu
  closed; -115944: "I cannot move to the right" in the battle's pause menu; -120244: the quit question "with the
  better black png bg"). The stamina rope is a child widget after the bar again (`portStamina`: the grey rope's
  picture, `WidgetBorg8`), its bounds the stamina part, its alpha the bar's each Tick: it is clipped with its page and
  fades with the bar (U72 drew it by hand in Render, past the page's clip and at full alpha); its picture isn't freed
  with it (battle_info keeps every grey rope made: a page fading out may still draw the one before). In a battle the
  pause menu is the options page only (BigAssMenu builds no party page or calendar; R does nothing): its right arrow
  is left out (`InitOptionsMenu`'s list). Question boxes with a question (`WidgetChoiceDia::Render`, Q44's dark fill)
  sit on the black ragged plate (U69): the quit question, the shops', the loot's. Linux: 461 checks; `battle-info`,
  `mouse-shops`, `quit-game`, `fight` pass. (The scripts' sound SHA-1s on Linux differ from the standing Windows
  ones before these changes too: U58b gives the same on Linux.) Not seen on Windows.
  (B104, Jeremy: in the N64 game the battle's pause menu is how you equip items, and it takes the turn. That is the
  other way in: Start on the member's own turn, at the action menu (`LZBStart_to_cancel_Turn`: combat state 14,
  isCombatPause false), opens the party page with its arrow to the options page and back; untouched, and a script
  checked it: the party page, L to the options, R back to the party page. Jeremy's report came from Start during the
  rat's turn: `PauseCombat` (state 27, isCombatPause true), the options page alone, where the arrow led nowhere.)
- [x] **U74. The quest guide's marks on the world map: half size, a shape each** (2026-11-28; tracker Q80; Jeremy's
  report 2026-11-28-115832: "should the quest stars be smaller than the player star on the map?", then "half the
  size and two different shapes ... I will create 2 more basic icons for them later"). `WidgetMenuWorldMap::ShowMap`
  (V3's + MAPS marks): a main step the party's marker star at half its size in gold, an optional one a 3 x 3 blue
  square, centred where the full-size marks were. **Stand-ins: Jeremy will draw two small icons for them** (then
  each mark draws its icon). 461 checks; `quest-guide` passes. Not seen on Windows.
- [x] **U75. The quest line's letter stubs; the K with its page; a left click is A walking; a longer F11 note**
  (2026-11-28; tracker B105-B107; Jeremy's reports 2026-11-28-123347, -123836, -123928). **B105:** the HUD's quest
  line is drawn at 0.65, so a glyph's rectangle ends part-way into a pixel; the far edge is rounded up (as the vanilla
  draw does) and the clamped texture smeared its last column across the extra: an "e" with a square tail, an "h" like
  a "b" (the report's text-draws.txt: whole x positions, scale 0.65; not U67's side shift). `DrawBlocks`
  (`image2d_sharp.cpp`, the HD and sharp draws) now steps a part that fits one block so its texels fill the rounded
  rectangle (a picture starting part-way into a pixel is a fraction of a texel wider, not smeared); the rectangle's
  edges are unchanged, so the vanilla-edge checks hold (`check_gfx.cpp`'s three steps now expect the fill).
  **B106:** BUTTON ICONS' K beside DETAILS (U70) is drawn by `PauseWidget::Render` after the page's picture, without
  the page's live span: it showed on the black screen before the after-battle page and alone as the menu closed.
  `Port_ButtonIconBadge` takes a clip span (the page's `scrollLocation`, as the page's widgets get) and cuts each
  letter to it. **B107:** a left click while walking free was left out of A since I5 (layout 3); `CHANGES.md` already
  said a click is A when walking. Now it opens a chest, talks, opens a door, as X. **The F11 note** held 240
  characters (report 123554's was cut): 1,024. Linux: 461 checks; `quest-guide`, `guide-o19`, `chest-lock`,
  `mouse-back`, `mouse-menus`, `mouse-party`, `mouse-battle` pass. Not covered by a script: the walking click (a
  script's `mouse` clicks go to the menus' queue). Not seen on Windows.
- [x] **U76. TURN ORDER as portraits along the top** (2026-11-28; tracker Q81; Jeremy's report 2026-11-28-123554:
  "make turns scroll with the icons of the heros and enemies across the top ... The text is just ugly", then: the new
  row replaces the side portraits, a toggle for one or the other; scroll right to left, the one going leftmost; at
  least 5, repeating even with 2 fighters, so a double turn shows; nothing about targets (later); blue plates for the
  heroes, red for enemies; allies' HP / stamina another way, later). TURN ORDER is now ORIGINAL / PORTRAITS (was
  SHOWN: the name tags, gone; a saved 1 is PORTRAITS). `src/port/turn_order.cpp`: `Port_TurnOrderList` (the round's
  turns from the one acting now, the fallen left out, then the round's order again until 5; the data check tests it)
  and the draw: each fighter's portrait (the side portrait's loaded picture, by combat entity) 20 px, the leftmost 26,
  on the black ragged plate in a colour (`Port_ShadowPlateTinted`: a white IA16 copy of #229, its alpha kept, so the
  colour shows; party 70,120,235, enemies 205,45,40), from the window's left edge to its right; when the turn moves on
  the row slides one place left in 10 frames, the one who acted sliding out and fading. The repeated part is this
  round's order: the game shuffles the next round at its start (`CombatTurn::Init`), so past the round's end it shows
  who has how many turns, not their exact order. `combatgui_render` (`Gui.cpp`): with it on, the side portraits,
  crossbones, blips and health bars are hidden for the frame (their `visible` put back after: the game's animation and
  state untouched). Help line: "THE NEXT TURNS AS PORTRAITS UP TOP" (the page's 272 px). Linux: 462 checks;
  `turn-order` (its log rows: "Alaron, Giant Rat, Giant Rat, Giant Rat, Alaron" ...), `enhance-all`, `fight`,
  `aim-info`, `battle-info` pass. Not seen: the row itself (the Linux check draws nothing) and Windows.
- [x] **U76b. The portrait row centred, spaced, filling the top** (2026-11-28; tracker Q81; Jeremy's report
  2026-11-28-134116, "spaced more ... the border/bg about half of what sticks out", and: "centered and (5) in the min.
  It should take up the entire top with about half a portrait space in larger battles"). Half a portrait (10 px)
  between portraits and at the window's ends; the row centred; as many as the round's turns or the fighters standing
  (a slow fighter acts every other round), at least 5, at most what fits (14 in Jeremy's 2560 x 1369 window, 10 in
  4:3); the plate the portrait's own size (only its soft edge shows: about half the rim before); while sliding the last
  one fades in at the row's end. The log's row lines add the round's turns, the fighters standing and what fits.
  Linux: 462 checks; `turn-order` passes; a throwaway with 8 rats (5 in the fight, a round of 5). Not seen on Windows.
- [x] **U76c. The row's bars, no plate; the world map's quest marks in colours that show** (2026-11-28; tracker Q81,
  Q80; Jeremy's reports 2026-11-28-135106: "The stamina/health should still be displayed to the right of both the
  enemies and heroes. We don't need that off L shaped frame either", -134835: "With the UI quest marker being smaller
  we will probably need to change the coloring"). The plate is gone (its soft edge showed on two sides only; Jeremy's
  portraits carry the side's colour); `Port_ShadowPlateTinted` taken out again. Each portrait gets the side portraits'
  bar at its right (`CombatDrawHealthbar`'s: 3 px, black, the health in `getHPColor` from the bottom, with BATTLE INFO
  the stamina slice at its top; faded with a sliding portrait). The world map's marks: a main step red (225,35,25), an
  optional one deep blue (30,80,230), each over a black copy a pixel wider all round (stand-ins still: Jeremy's
  icons). Linux: 462 checks; `turn-order`, `quest-guide`, `battle-info` pass. Not seen on Windows.
- [x] **U76d. The row's rims back, a pixel wide; the bars' stamina darker; the main quest mark amber** (2026-11-28;
  tracker Q81, Q80; Jeremy's report 2026-11-28-135928: "The Potraits should have a border around it with the colored
  png like before just not solid like the one picture. I think stamina needs to be slightly dark blue or else it looks
  like the bar is empty", and: the quest mark not red, "a darker yellow, maybe lean a tad to the orange side"). The
  tinted plate is back (`Port_ShadowPlateTinted`, as U76) a pixel past the portrait on every side (U76: 2; U76b's 0
  left its soft edge on two sides only, the L); the bar moved past it (+3). The row's stamina (60,110,205): the party
  page's pale blue looked like an empty bar this thin (the rope and the side bars keep it). The world map's main step
  amber (215,150,30) on its black outline. Linux: 462 checks; `turn-order`, `quest-guide`, `battle-info` pass. Not
  seen on Windows.
- [x] **U76e. TURN ORDER shows the next round as it will be; the row closes when the battle ends** (2026-11-28;
  tracker Q81; Jeremy: "Alaron went twice in a row and it didn't show that he was going to. That is really the
  advantage of having this system", and "At the end of the battle it fills 5 full of Alaron ... better if it just
  closed"). The cause: past the round's end the row repeated this round's order, but `CombatTurn::Init` shuffles each
  round at its start, so the last turn of one round and the first of the next could both be Alaron's without the row
  saying so. Now, with TURN ORDER on, `Init` also draws the next round when it draws a round (`PortRoundMembers`: the
  same rules with the oddness flipped, `DEXCheck` reading it; `PortDrawRound`: the same random picks, list by list) and
  keeps it (`Port_TurnOrderSetNext`); the row shows it after this round's turns (`Port_TurnOrderList`'s `next`). When
  that round starts `PortUseKeptRound` takes it if every fighter's turns are still what the round gives them (the
  fallen taken out), else the round is drawn as the game does (logged: "the round as shown" / "drawn again"). The
  random draws move a round earlier, the same count; with TURN ORDER off nothing changes. A battle's start forgets a
  kept round (`Encounter.cpp`). The row is not drawn once no party member or no enemy stands. Linux: 462 checks (the
  row's list check has the next round); `turn-order`, `fight`, `enhance-all`, `aim-info`, `battle-info` pass; a
  throwaway of four rounds: each new round began as the row had shown it ("the round as shown" 4 times), no row
  after the win. Not seen on Windows.
- [x] **U76f. The side portraits hidden in the battle's pause too** (2026-11-28; tracker Q81; Jeremy's report
  2026-11-28-171749: "Did we want the portraits to come back up on the sides when paused?", then "I agree": hide them).
  The pause menu draws the battle's widgets through the widget handler, not `combatgui_render`, so U76's hiding missed
  it. `WidgetBorg8Combat::Render` (used only for the side portraits, their crossbones and blips) now draws nothing with
  TURN ORDER on; `combatgui_render` only leaves out the health bars (U76's per-frame `visible` swap taken out). Linux:
  462 checks; `turn-order`, `fight`, `battle-info` pass. Not seen on Windows.
- [x] **U77. The stone portals: "Portal found", and a question to travel** (2026-11-28; tracker Q82; Jeremy's report
  2026-11-28-123457, "We should add a popup when the portal is 'found'", then "You need to find all of the portals that
  connect to one another or else you can't use them ... let them know that they found it", "the pop up would just be
  letting you know you found it until you can access it then a popup to travel should come up", no setting). **How the
  portals work** (the ROM's map objects, listed with a new research table: check_borg's `AMANN_CELL_OBJECTS=<file>`,
  every object of every cell with its place, flags and what its kind holds): each gate (the swirl, Borg 5 #3156, 12
  placed) has a set-flag trigger (tangible: walking in sets it) and a door to its twin (not tangible: used with A) that
  works only while the twin's flag is set. Gwernia Castle (4, 17,3) sets 2135, its door needs 2136; Erromon (7, 3,12)
  sets 2136 (and 1145), its door needs 2135; the keep's two arches (6, 1,5) set 2132, their doors need 4300 (Shamsuk's
  Tower) and 3644 (the Jundar halls, 11, 13,1, which sets 3644 and needs 2132); Shamsuk's inner arch (12, 7,17) needs
  5542 (2132 and not 458) and its way to the forest is open; Chaos Island's cave (15, 3,1) sets 3267, which the island's
  door (0, 6,23) needs; the forest clearing (0, 9,8) sets 2134 (and 53), its door to the tower's foot (0, 16,17) needs
  the story's 458. `src/port/portal.cpp`: the gates' table (place, found flag, door name); `trigger_vobject_func` tells
  it when a set-flag trigger sets a flag that was clear: at a gate, the walking popup "Portal found. Find its twin, and
  you can travel between them." (or "...Its twin is found too: step into it to travel between them." when its door
  works now); `ProcessVoxelObjects` each frame: standing inside an open gate's door asks "Travel through the portal?"
  (the one-way question's box: Travel runs the door as A does, Stay holds until the player steps out; arriving in a
  cell inside an open door holds the same way, so the twin doesn't ask on arrival). A at the door travels at once, as
  shipped. New script `portals` (in everything.txt): the castle's gate (its note), Erromon's ("its twin is found
  too"), into Erromon's open door: Stay keeps the party there (with no question that A would have travelled), then A
  travels to the castle. Linux: 462 checks; `portals`, `chest-lock`, `trek-popup`, `quest-guide`, `tools-world`,
  `door-arrivals`, `guide-o19` pass. Not seen on Windows.
  **Also (B108, Jeremy's report 2026-11-28-172906: "The black screen pops up a little early before the screen comes up
  and it really sticks around too long after battle victory screen closes"):** Q64's black middle behind the after-
  battle pages was drawn whenever the victory's picture was; now only between the rolls, from `scrollLocation[0]` to
  `[1]` (the span the page slides open in and closes from), and not before the page exists. A throwaway log on the
  `turn-order` fight: 160-160 growing to 0-320 as the page opened, shrinking to nothing as it closed.
- [x] **U78. The victory's darkening over the whole window; pad labels on connecting; a click to aim, a click to
  attack** (2026-11-28; tracker B108, B109, Q83; Jeremy: "the black bg should cover the entire screen ... Having only the
  middle is jarring ... not sure if 40 - 70% alpha would look better"; "The details only changes to X when you are
  pressing the gamepad buttons when it should change when the controller connects"; in battle "hover over and left
  click an enemy ... feel redundant rather than selecting with a click and attacking with the next like usual").
  `draw_screenshot_background`: the victory's picture darkened over the whole window (one rectangle from 0 to the
  screen's width spans it), 90% black (`kPortVictoryDim` 230; first 60%, then Jeremy: "make it like 90% alpha because
  it is hiding the transition between the battle level and the world") with the page fully open, in step with how far it is open
  (`scrollLocation`). `port/main.cpp`: the controls' input read counts the pads on port 0 each frame: one connecting
  (or there at the first frame) sets the labels to the pad's, the last one going to the keyboard's (logged; a key or a
  button pressed still decides after). `Port_MouseBattleApply`: pointing at a fighter no longer aims; a click aims at it,
  a click on the one aimed at is A (the area spell's ground marker still follows the pointer). The three mouse battle
  scripts click to choose. Linux: 462 checks; `mouse-battle`, `mouse-battle-2`, `aim-info` pass (the pad count: not
  testable here). Not seen on Windows.

- [x] **U79. The camera smoothed near objects; the hut's quest line** (2026-11-30; tracker B110, B111; Jeremy's reports
  2026-11-30-171025 "The trees or something really jerk the camera around in this area", -172039 "we need to fix the
  camera pulling from objects, I am going to stop playing because it is pretty much impossible in the castle",
  -170144 "It gives the objective to leave the hut before speaking to Oriana"). **Measured first (throwaway logs on
  Linux):** in Gwernia Castle's (7, 5) U35f's view point came in from 4.9 to 1.5 in six frames while the camera's own
  line was clear: one of the lines turned 12.5 or 25 degrees off it (U35f's early warning for corners) met a pillar
  or a table; on the Overworld at (11, 8) the game's own follow camera stopped at a trunk and jumped back out, 5.2 to
  7.1 in one frame. `Port_CameraViewPos` (`Camera.cpp`): the turned lines are gone; two lines 0.2 to either side of the
  camera's own keep its edges off the walls (a hit there lets the view 0.5 past it); the arm eases in at 0.15 and out
  at 0.06 of the gap a frame, and moves at most 0.15 a frame in (1.2 when a wall crosses the camera's own line) and 0.08
  out; on the Overworld the arm follows the game's distance the same way (no walls of its own there, no lift); a jump of
  the aim over 3 (a door, a warp) or a scene's camera starts it again. After: the castle walk's largest step 0.15 a
  frame with its own line clear (0.26 with a wall across it), the Overworld walk's 0.02. **The hut:** M03's line
  "Speak to Oriana, then leave the hut" (her talk, dialogue 917, sets flag 51 as the door's trigger does, so one step
  says both); the tracker's Quest Guide tab updated. Linux: 462 checks; `camera`, `room-camera`, `door-arrivals`,
  `chaos-tower`, `bug-b84`, `quest-guide` pass. Not seen on Windows.

- [x] **U79b. The camera round pillars; U80, a conversation's far plane with DRAW DISTANCE** (2026-11-30; tracker B110,
  B112; Jeremy's reports 2026-11-30-175806, "The camera is much better in smaller rooms ... But going around pillars
  like these it still snaps the camera harshly", and -171147, "The entire landscape past the UI menu unrendered ...
  because of the chest being opened"). **Pillars:** U79 let the arm come in at 1.2 a frame once a wall crossed the
  camera's own line, which a pillar does as the camera swings past it: now 0.4. And something across the line that ends
  within 1.6 of it on both sides (of six lines beside it, 0.6, 1.1 and 1.6 across each way, the farthest on each side
  runs past it by 1) is a post: the view stays out behind it for the moment it hides the player (a wall's end or a
  door's jamb has wall on one side and still counts). Throwaway walks: Gwernia Castle (9, 7) round the report's pillar,
  the largest step 0.12 a frame; (7, 5) 0.38 with a wall across the line. **The far plane:** the report's log shows no
  chest: dialogue 920 (Gwernia's castle grounds, (12, 8)) gave the items, and the loot page's picture was a conversation
  frame. The game draws conversations to 125 (the walk to 180); with DRAW DISTANCE FARTHER (Jeremy's setting) the land
  and far cells past 125 were cut away, so the picture (and every conversation) lost the distance. `RenderZones`: a
  conversation's far plane is 125 x the setting's far / 180 (125, 167, 229). Linux: 462 checks; `camera`, `room-camera`,
  `door-arrivals`, `chaos-tower`, `bug-b84`, `cutscene-speed` pass. Not seen on Windows.

- [x] **U79c. The camera not so close, not straight down** (2026-11-30; tracker B110; Jeremy's report 2026-11-30-182103:
  "The camera still zooms in on him too much. Sometimes almost straight down. It is definitely better going around
  pillars though"). `Port_CameraViewPos`: a wall on the lines beside the camera's own lets the view 1.0 past it (was
  0.5, which drew it in along walls); the lift over the head starts at 1.2 and reaches 0.5 at 0.6 (was 1.8 and 1.3,
  U35c), and never makes the view look down more steeply than 55 degrees. Linux: 462 checks; `camera`, `room-camera`,
  `door-arrivals`, `chaos-tower`, `bug-b84` pass. Not seen on Windows.
- [x] **U81. A free camera: the N64's one-stick helpers taken out** (2026-11-30; tracker B110; Jeremy's report
  2026-11-30-182215, "The camera still snaps around in rooms like this, usually in the way you don't want it to. Maybe
  it is legacy camera movement, left hidding in the code?", then "Free camera, always"). Found: mode 0 (most of the game,
  rooms too) puts the camera behind Alaron's facing whenever the camera stick isn't held (`ActorMove.cpp` set yaw 0 and
  the default tilt each frame then; `Actor.cpp` handed mode 0 his facing, `GetTurnedFollowPos`), and resets its angles
  as he walks off and on a bump with a wall; mode 1 (the dark interiors) jumps to a new place behind him every 300 frames
  when its line is blocked. `Port_CameraFree` (walking the map, no scene's camera): `Actor.cpp` hands mode 0 the camera's
  own side instead of the facing, `ActorMove.cpp` keeps the tilt when the stick is let go, mode 0 skips its three
  `ResetAngles`, mode 1 skips the jump; scenes, conversations' cameras and battles are as shipped. Measured (a
  throwaway walk round Gwernia Castle's (1, 3) without touching the camera): the camera turned 131 degrees in all as
  shipped, 84 now (what's left is it trailing behind as he walks across its view), at most 0.8 a frame. Linux: 462
  checks; `camera`, `room-camera`, `door-arrivals`, `chaos-tower`, `bug-b84`, `cutscene-speed`, `quest-guide`, `fight`,
  `tools-world` pass. Not seen on Windows.

- [x] **U82. The free camera slides round what's in its way; the AUTOSAVING note centred** (2026-11-30; tracker B110,
  B113; Jeremy's reports 2026-11-30-210059, "the camera is still pulling around as you move around with objects around
  ... It is pretty agressive still", -210451, "AutoSaving label needs to be centered"). **Measured** (throwaway, Gwernia
  Castle (15, 9), the report's room, walking with the stick, the view logged): no swing left (at most 0.8 degrees a
  frame, no mode 1, no wall stops), but the free camera (U81) came to rest behind a statue (object 14, Borg 5 #3094) as
  Alaron walked on and the view dived from 4 to 0.45 and back out in two seconds. `Port_CameraViewPos`: still blocked
  after the post test, it looks 25 and 50 degrees round him either way, and the side that runs farther clear (by 1 or
  more) turns the camera that way at up to 1.5 degrees a frame (eased; `Port_CameraAvoidTurn`), which `Actor.cpp` adds
  to the side the free camera follows from (not while the stick turns it). The same walk: the dive stops at 0.86 and
  ends sooner (3 degrees a frame tried: no better there, the second dip was something beside Alaron himself).
  `Port_AutosaveDraw`: the letters 3 below the plate's top (were 1). Linux: 462 checks; `autosave`, `camera`,
  `room-camera`, `door-arrivals`, `chaos-tower`, `bug-b84`, `cutscene-speed`, `quest-guide`, `fight` pass. Not seen on
  Windows.

- [x] **U83. The camera's last pull found (a floor test looking too shallow); a note when a pad connects** (2026-12-01;
  tracker B110, Q84; Jeremy's report 2026-12-01-154507, "The camera is much, much better. But if you run straight from
  here there is definitely a function call that pulls the camera before anything should move it. The smaller room was
  perfect before as well", and "The game lags quite a bit when you connect the gamepad controller ... Maybe we should
  create a text for now that says it is connecting"). **Found (throwaway log, Gwernia Castle (15, 7), the report's
  room, running straight):** nothing was between the camera and Alaron (a line back from the camera met nothing), yet
  the view was held at 3.1 of 5.2 and U82's turn was on: U35f's "not out over no floor" test looked 3 down from each
  point of the line, and the line rises to a camera riding 2 or more over his head, so its far part found no floor in an
  ordinary room; U82 then turned the camera towards the side lines, which have no floor test. `Port_CameraViewPos`: the
  floor test looks down to 3 below the aim (or the point, if lower); the turn only when a line back from the camera
  meets something too and the camera is over the room's floor. After: the same run, the view at full distance (4.9 of
  5.2) and no turn; the statue in (15, 9) still turns it. **The pad:** Jeremy's log shows one hitch of about half a
  second when the pad connected (retraces 13800-14400 took 10.6 s; every other 600 took 10.0), no lasting slowdown: SDL
  opening the device on the main thread (libultraship's handler already opens only the new one), not something the
  port can draw over while it happens. `Port_ControlsPadChanged` / `Port_ControlsPadNoticeText` (`controls_help.cpp`):
  `port/main.cpp`'s pad count (U78) calls it when a pad connects or goes; `port/debug_window.cpp` draws "CONTROLLER
  CONNECTED" / "CONTROLLER DISCONNECTED" at the bottom centre for 3 seconds over every screen (ImGui's foreground, as
  F11's notice: never in a menu's picture). Linux: 462 checks; `camera`, `room-camera`, `door-arrivals`, `chaos-tower`,
  `bug-b84`, `cutscene-speed` pass. Not seen on Windows (the note needs a pad).

- [x] **U84. The camera through low things; a sprint note; the pointer back when the pad goes** (2026-12-01; tracker
  B110, Q85, B114; Jeremy: "I want the camera to go through the non-wall objects ... better than the bouncing it still
  does near the crates and the table with flasks", "a small pop up for when sprint is turned on or off with the L stick
  pressed in. Last 2 - 3 secs", "when you turn on the controller it will hide the mouse but it won't bring back the
  cursor when you turn the controller off"). `Port_CollisionNearestTall` (`MapCollision.cpp`): as `Port_CollisionNearest`,
  but an upright shape (|normal y| under 0.6) whose top is below a height doesn't count; `Port_CameraViewPos` uses it,
  with 0.3 over the aim (Alaron's head), for the view's lines, the post test, the turn and its line back (floors,
  ceilings and the floor tests as before): a crate, a table, a barrel no longer stop the view; a statue or a pillar
  taller than him still does (the castle's (15, 9) walk: the dive behind its tall statue is as before; (15, 7) straight
  run at full distance). `Port_SprintDraw` (`sprint.cpp`, drawn after the autosave's note in `GameTrek.cpp`): the key's
  toggle (not a script's or the panel's) shows "SPRINT ON" / "SPRINT OFF" for 2.5 seconds at the top right at y 24,
  between the autosave's note (10) and the recording's (38), on the ragged plate, fading over the last half second;
  only on the map. `port/main.cpp`: the mouse moving sets the device to the keyboard's; the pointer wants the keyboard
  and mouse as the device; its state is set again every 15 frames and on a device change (what hid it when the pad
  connected wasn't found: libultraship's ImGui has NoMouseCursorChange). Linux: 462 checks; `camera`, `room-camera`,
  `door-arrivals`, `chaos-tower`, `bug-b84`, `cutscene-speed`, `sprint`, `mouse-menus`, `mouse-back` pass. Not seen on
  Windows (the pointer and the sprint note need it).
- [x] **U85. The sprint note's space; the pointer with MOUSE IN MENUS off** (2026-12-01; tracker Q85, B114; Jeremy's
  reports 2026-12-01-165135, "SprintON / SprintOff should have a space", and -165302, still no pointer after the pad
  went). `Port_SprintDraw`: the game's font draws a space as next to nothing at 0.65, so "SPRINT" and "ON" / "OFF" are
  drawn apart with a 4-pixel gap, as the quest line does (`guide.cpp`). The pointer: his report's settings have
  `gAmannMouseMenus` 0 (MOUSE IN MENUS off), which turned the menus' mouse off altogether, so U84's rule never showed
  it. Jeremy: MOUSE IN MENUS is "simply a setting to show the mouse WHEN the gamepad is on. It shouldn't do anything if
  there is no gamepad". So the menus always take the mouse (`mouse_menu.cpp`: the setting no longer gates the targets);
  the pointer shows with the keyboard and mouse in use, and with the pad in use only when the setting is on
  (`port/main.cpp`); its help line "SHOW THE MOUSE IN MENUS WITH A PAD ON". Also, the pad-connect hitch
  measured with a temporary timing build (uncommitted): libultraship's connect is 1.0 ms (`SDL_OpenGamepad` 0.1 ms) and
  its disconnect 1.4 ms; the main loop's events and Tick under 1 ms; the slow frames (264-287 ms, the frame before the
  pad is seen) are spent elsewhere in the frame. Linux: 462 checks; `mouse-menus`, `mouse-back`, `menus` pass. Not seen on Windows.
- [x] **U86. The camera: no snap, no hang-back, no bob near walls** (2026-12-01; tracker B110; Jeremy's report
  2026-12-01-171153, running past the slanted wall in Gwernia Castle's (15, 7): "it will jerk the camera from the right
  wall", then, asked which of a sideways snap, a hold-then-rush or a pull-in: "it does all 1 2 3"). Not reproduced on
  Linux with a straight stick (five headings from his spot: smooth), so three general changes in `Port_CameraViewPos`
  (`Camera.cpp`): (1) the view's direction from Alaron turns at most 4 degrees a frame, or a fifth of a bigger jump, so a
  jump of the game's camera glides (the camera stick's 3 a frame is unchanged; a start, a door or a warp doesn't
  glide); (2) going out, the view's distance grows by at most a third of Alaron's running away from the camera (0.04 a
  frame standing): measured at his spot, the view moved 0.01-0.02 a frame for the first half second while he ran 0.054,
  then caught up; now 0.032-0.041 from the start; (3) a view held in only by its edge lines (the camera's own line
  clear) comes in only after 4 frames of it and at 0.04 a frame; a wall across the camera's own line still brings it in
  at once. `AMANN_CAMERA_LOG=1` logs a line a frame (`camera: aim ... full ... centre ... clear ... arm ... edge ... away
  ... turn ... view ...`). Linux: 462 checks; `camera`, `room-camera`, `door-arrivals`, `chaos-tower`, `bug-b84`,
  `cutscene-speed` pass; the castle's (15, 7) and (15, 9) walks as before (the dive behind (15, 9)'s tall statue too).
  Not seen on Windows.
- [x] **U87. OLD CONTROLLERS: SDL's DirectInput off by default** (2026-12-01; tracker Q84; Jeremy: "The game lags quite a bit
  when you connect the gamepad controller"; his pick of three: "Def #2"). Measured on his PC with temporary timing in
  `port/main.cpp`, libultraship's device handler and its WASAPI player, then a stack catcher in the watchdog (a frame
  over 100 ms: the main thread's stack): libultraship's connect 1 ms, the sound never slow; the stall (246-287 ms, then
  90-170 ms stalls over the next seconds) is SDL's `SDL_UpdateJoysticks` from `SDL_PumpEventMaintenance` at each device
  change: `SDL_DINPUT_JoystickDetect` (DirectInput asking each HID device its product string, `HidD_GetProductString`)
  about 190 ms and again about 100 ms, `HIDAPI_UpdateDeviceList` (`HidD_GetAttributes`) about 105 ms. SDL must pump on
  the main thread (the window's), so the scan can't move. `include/port/old_pads.h`, `src/port/old_pads.cpp`: the
  Controls page's last line OLD CONTROLLERS (off; help "FOR OLD USB PADS. TAKES A RESTART"; CVar `gAmannOldControllers`);
  `port/main.cpp` sets `SDL_HINT_JOYSTICK_DIRECTINPUT` from it before the game's `osContInit` starts SDL's controllers
  (a script: off). Xbox, PlayStation and Switch pads come through XInput, WGI, raw input and HIDAPI. The temporary
  timing and the catcher taken out. The catcher also found the first opening of a menu making the UPSCALED pictures
  (`upscale.cpp`'s `Enlarge`, 100-170 ms): not changed. Linux: 462 checks; `menus` passes. Not seen on Windows.
- [x] **U88. A menu's upscaled pictures made in the background** (2026-12-01; tracker Q86; Jeremy: "We might as well look
  into that other one"). Measured on Linux (a throwaway harness): enlarging a 256 x 256 picture 4 times takes 232 ms
  built like a Debug build, 45 ms optimised; Jeremy's `build/dev44` is Debug. `image2d_sharp.cpp`: the draw's copy
  (`UpscaledForDraw`): there already; else, with async on, the picture read on the main thread (`PrepareUpscaled`,
  the game's memory), enlarged by one detached helper thread (`RunUpscaled`, its job's own vectors only), made a copy
  on the main thread when the draw next asks and it's done (`AddUpscaled`); meanwhile nullptr: Image.cpp draws it
  smooth. A job whose source is freed or rewritten (`Port_Image2DTexMemChanged`), made under another filter, or not
  asked for in 120 retraces is thrown away; `Port_Image2DDropCopies` drops them all. `Port_Image2DGetUpscaled` (the
  checks, exports) still makes it at once. `Port_Image2DSetAsyncUpscale` (`image2d.h`): on in the game
  (`port/main.cpp`), off for a script and the Linux check (their pictures as before). `upscale.cpp`: the loops on plain
  pointers instead of `std::vector::operator[]` (checked on every use in Debug): 40 random pictures, both modes, cells,
  the same bytes as before (FNV hash); a debug-style build 236 to 155 ms. Linux: 462 checks; `menus` and `mouse-menus`
  pass; `menus` run with async on (a throwaway switch in the harness): passes, 99 copies made by the helper. Not seen on
  Windows.
- [x] **U89. Every report holds the camera's last 10 seconds** (2026-12-01; tracker B115; Jeremy's report
  2026-12-01-182410: "Camera spins quickly to the sides when movign straight accross the room", Gwernia Castle's
  (11, 7)). Not reproduced on Linux from the report's save: twelve headings forward and back and eleven walks across
  the room with `AMANN_CAMERA_LOG`: at most 0.9 degrees a frame (the log's 2-decimal places had shown a false 2-degree
  jitter with the view at 0.3: the log now has 3 for the places), no avoiding turn. So `Camera.cpp` keeps the view's
  numbers for the last 600 calls (aim, the game's camera, full, centre, clear, arm, edge frames, away, turn, between,
  the view) and `report.cpp` writes them into each F11 report as `camera.txt` (`Port_CameraRecentText`). Linux: 462
  checks; a scripted `report` writes it. Not seen on Windows.
- [x] **U90. The held camera turns from where it is** (2026-12-01; tracker B115; Jeremy's report 2026-12-01-183632: "It
  is in the middle of the room that triggers the bazzar pull. I'm wondering if it was a helper to move the camera on N64
  single stick"). Its `camera.txt` (U89): the game's own camera (`cam->pos`) went round Alaron at radius 4, 37 degrees a
  frame at the peak, 180 in 12 frames, while he walked steadily (frames 1800-1810 and 2083-2090); no avoiding turn, the
  view's glide (U86) only slowed it. Reasoned cause: walking with the mouse holds the camera all the time (`pad.cpp`:
  `sMouseLook`, "the mouse held still holds the camera where it is"), and `Camera::HeldCamera` turns the camera from the
  point it stood at when the hold began (`posTarget`, set at holdCamera 1) by the yaw since: that point stays where it
  was in the room, so the camera looks at Alaron from it, and walking past it swings the camera round him (not the
  N64's helper: its pad had no mouse; with the stick the same happens while the camera stick is pushed). Free
  (`Port_CameraFree`), `HeldCamera` now turns the camera's present direction by the yaw added this frame (`sHeldYaw`;
  set again when the hold ends, as the yaw goes back to 0), keeping its own side as the free follow (U81) does. Not
  reproduced on Linux (a script can't hold the mouse; the camera stick held while walking kept its rate, 0.9 degrees a
  frame, and its side). `camera.txt` and `AMANN_CAMERA_LOG` also give held, yaw and the mode (the log the game's camera
  and its target too). Linux: 462 checks; `camera`, `room-camera`, `door-arrivals`, `chaos-tower` pass. Not seen on
  Windows.
- [x] **U91. The tree walls stop the view on the Overworld** (2026-12-02; tracker B116; Jeremy's report
  2026-12-02-142343: "the 'tree walls' around Alaron here should not be excluded because in the opening shot it looks
  right through them"). Its camera.txt: outdoors, the game's camera 5 from Alaron, nothing pulling the view in (the
  wall checks were indoors only since U35f; the Overworld's view only glided after the game's distance); the report's
  save on Linux: the line from Alaron to the camera meets the tree walls at 0.75-0.9 of the way. `Port_CameraViewPos`:
  the wall block now runs everywhere; on the Overworld the view stops 1.2 short of a wall (its near plane is 1.0,
  `RenderZones`: closer, the wall itself is clipped and seen through), nothing hit = the whole way, no floor test (open
  ground), no turning round things (U82), the edge-only and fast-in rules (U86) everywhere. Tree trunks stay posts
  (U79b) and low things (U84) don't count. The save turned through 360: the view 2.8 facing the walls, 5 elsewhere.
- [x] **U92. Menus keep the land around Alaron loaded** (2026-12-02; tracker B117; Jeremy's report 2026-12-02-142843:
  "When the map is open it unrenders the world in front of Alaron still"; 2026-11-30's "the landscape past the UI
  menu unrendered" was this too after U80). `GameTrek.cpp`, the menu's snapshot frames: the game calls
  `FreeZoneEngineMemory` (the 8 cells around Alaron's, the scenery objects, the far cells, the actors) for the menu's
  memory and reloads them a cell at a time after; his log: menus opened 30-130 retraces after the last closed, so the
  snapshot had only his own cell. Now `if (!gExpPakFlag)`, as the game does before a battle (`GameCombat.cpp`); the
  PC always has the Expansion Pak's memory. Linux: the `pause` recording differs only while the menu is open (its
  last 2 seconds, the same loudness); note: the committed build already gave e1ab939b... for `pause` on Linux, not the
  standing 9bb96c89... Linux (both): 462 checks; `camera`, `room-camera`, `door-arrivals`, `chaos-tower`, `bug-b84`,
  `trainer-close`, `menus`, `mouse-menus`, `pause` pass. Not seen on Windows.
- [x] **U93. The skip's hold is 3 seconds on Windows too** (2026-12-02; tracker Q87; Jeremy: "change the hold to skip
  cutscene to 3 seconds instead of 5"). The hold was already 180 (3 seconds), counted in controller reads: on Linux the
  game reads the pad every retrace (measured: 358 ticks, 180 retraces), but on Windows about once in 1.8 retraces in a
  conversation (his log of 2026-12-02-142843: Start from retrace 1483, the skip logged after the 600-frame line near
  1800: about 5.3 seconds). `Port_DialogSkipPad` now counts the retraces since Start went down
  (`Port_GameScheduler()->retraceCount`); the bar's half-second wait and its fill follow. Linux: 462 checks;
  `conversation-skip` passes (1.5 s does nothing, 3 s skips). Not seen on Windows.
- [x] **U94. The held camera keeps its turn across a cell edge** (2026-12-02; tracker B118; Jeremy's report
  2026-12-02-163630: "When running down the castle ramp it will spin you back towards the castle. There are definitely
  still existing camera helps in places"). Its camera.txt: at frames 11270 and 11662 Alaron crossed into the next cell
  (his position jumped 100: the cell's own numbers) and the yaw went from -137 and -140 to 0, the camera turning
  137 and 140 degrees in that frame. Not a helper: the game sets the yaw back to 0 then (`GiveCameraToPlayer`,
  `ResetAngles`), and U90's held camera turned by the yaw's change, so the reset read as a turn the whole way back (the
  ROM's held camera returned to where the hold began, also a swing). `HeldCamera`: a yaw set back to 0, or a change
  over 45 degrees in a frame (the stick and the mouse give at most 21), turns nothing. The report's save on Linux,
  walking north over the edge with the camera stick held: 48 degrees in a frame before, 1.4 at most after. Linux: 462
  checks; `camera`, `room-camera`, `door-arrivals`, `chaos-tower` pass. Not seen on Windows.
- [x] **U95. The pause menu opens in a battle** (2026-12-02; tracker B119; Jeremy: "a crash when in a battle and
  trying to open up the menu during Abrecan's turn", two crash reports, 2026-12-02-164644 and -164651, the same
  stack). `InitPauseMenu` -> the calendar -> `WidgetMenuWorldMap::Init` -> `Port_GuideMapPlace` (QUEST GUIDE + MAPS)
  -> `SearchOpen` -> `Search`, `from[start] = -1` past the end: in a battle the game's place (`mapDatA`,
  `mapShort1/2`) is the arena's, region 16, and the guide's grid has regions 0-15. `Search` now finds no way when the
  start or the goal is off the grid (and skips a door leading off it), so the mark falls back to an Overworld door into
  the step's region, as inside a town. New script `bug-b119-battle-pause` (on the check everything list): the guide's
  maps on, a rat fight, the pause menu opened on Alaron's turn and closed, the fight goes on; a temporary log showed
  region 16 there. Linux: 462 checks; `bug-b119-battle-pause`, `quest-guide`, `guide-o19`, `battle-info`, `pause`
  pass. Not seen on Windows.
- [x] **U96. RUN SPEED: Alaron runs faster, and the camera keeps up** (2026-12-02; tracker Q88; Jeremy: "Alaron's run
  speed could be x1.5 speed of his normal speed, all of the time. And bump it up to 2.5 when sprint is on. The only
  change I think we need is to make the camera follow him a little closer as he builds up speed"; "even inside
  buildings it feels like he doesn't move"; FASTER the default, "they can toggle it onto orig if they don't like it").
  Options, Controls, first line: RUN SPEED FASTER / ORIGINAL (CVar gAmannRunSpeed, 1 FASTER; a script starts at
  ORIGINAL and never saves it, U46g; script word `run-speed original|faster`; the report's settings line names it).
  `Port_SprintStep(delta, gait)` is now called every frame for Alaron on the map: a walk 1 to 2 with the sprint as
  before; a run 1 to 2 (ORIGINAL) or 1.5 to 2.5 (FASTER), the run's base gliding to 1.5 at the sprint's rate as he
  starts running. The camera: `AdjustAim` moves a part of the gap each frame (gap / speed), so the gap it trails by
  grows with the pace; `Mode0` (its aim, the held camera's aim and its position) and `Mode1` divide their speeds and
  multiply their largest steps by `Port_SprintCameraPace()` (the step's factor, eased at the same rate so a stop
  doesn't jerk it; 1 in a battle). The camera log gains `gap` (the aim behind its target) and `pace`. Linux, a field
  on the Overworld: the run 0.05 a frame ORIGINAL, 0.074 FASTER, 0.12 sprinting (0.10 ORIGINAL's sprint); the gap
  about 0.5 at every pace (ORIGINAL's sprint was 1.0 before); the camera's distance 5.2-5.3 throughout. The options
  page's listening help no longer names a line by number (`kControlsLines[0]`; the text is the same for every line).
  `menus.txt` steps over the new line. New script `run-speed` (on the check everything list). Linux: 462 checks;
  `run-speed`, `sprint`, `menus`, `camera`, `room-camera`, `door-arrivals`, `chaos-tower` pass. Not seen on Windows,
  nor felt with the mouse's held camera.
- [x] **U97. Party members in a shop; RUN SPEED's help line** (2026-12-02; tracker B120, Q88). Jeremy's report
  2026-12-02-173102: "Can't switch through party members when at shop so I can look at each party member. Right stick
  should shift through them". The ROM's `CLeftFunc` / `CRightFunc` did nothing while bartering; now they switch the
  member there too (the right stick in menus is C-left / C-right; a click on a portrait presses them, U46c), and
  `CHorizontal` in a shop changes only the portraits and the member's numbers (the sell list shows everyone's gear
  already; the shop holds the party list's `invMenu`, so the lists aren't rebuilt under it). GEAR COMPARE's details
  compare with the member shown. `expect member` reads a shop's member too. New script `bug-b120-shop-members` (on
  the check everything list). Report 2026-12-02-172302: "The display for Run Speed faster is written confusingly.
  Should just be like 'Faster than Original'": RUN SPEED's help is now FASTER THAN ORIGINAL. Linux: 462 checks;
  `bug-b120-shop-members`, `mouse-shops`, `shop-tour-tools`, `terminor-shop`, `mouse-party` pass. Not seen on
  Windows; a portrait click in a shop not run.
- [x] **U98. INVENTORY SECTIONS** (2026-12-02; tracker Q89; Jeremy's report 2026-12-02-173317: "we need to reorganize the
  game and not have key items in the inventory ... more sections like Key Items, and even Items, Equipment. Maybe even
  spliting up weapons and armor?"; his choices: pages in the slide, not a button ("easier to understand"); the five
  sections; a shop leaves out the key items, but "not hide the key items that can be sold for money" (a map); a toggle,
  the new way the default). Options, Controls, last line: INVENTORY SECTIONS / ORIGINAL (CVar gAmannInvSections, 1
  SECTIONS; a script starts at ORIGINAL, U46g; script word `inventory original|sections`; the report's settings line).
  `port/inv_sections.h`: an item's section by its type (DB_MISC split: the crafting materials to ITEMS, the letters,
  maps and story things to KEY ITEMS with the keys). `DollMenuLists`: `menus[8]` (the ROM's 4), four more
  `WidgetInvShop` pages after ALL (`portSection`), `portInvPages`; `LRToggle` makes a page again as it slides in
  (`PortRebuild`, the highlight kept on its item) and makes it `invMenu` (the equipment, a potion, crafting and the
  mouse work on the page shown; another page's rows are only right once made again, which sliding to it does).
  `WidgetInvShop::PortShows` filters `InitMenu`, `NewItem` and `AddItem`; `CompareItems` orders by
  `Port_InvSectionRank` when on (every list, the shops' too); a shop's sell list leaves out a key item whose sale price
  is under 2 (`WidgetBarter::AFunc`'s refusal), made again in `WidgetBarter`'s constructor once its prices are set. A
  section page's title is its name in the game's font at 1.5x in red, a stand-in (Assets Needed). Each page made again
  logs its rows (`inventory page WEAPONS: 3 rows: ...`). New script `inventory-sections` (on the check everything
  list): every page, a sword taken off on WEAPONS, Becan's sell list without Bowden's Key but with Map 2. Also seen:
  the pages in a battle's pause menu. Linux: 462 checks; `inventory-sections`, `mouse-party`, `menus`, `mouse-shops`,
  `shop-tour-tools`, `battle-info`, `bug-b120-shop-members` pass. Not seen on Windows (the titles' look).
- [x] **U99. Equipping in a shop** (2026-12-02; tracker Q90; Jeremy: "Can you equip the weapon when you buy it? I felt
  like there isn't an option to ask 'Equip now'"; both of the ways offered, "we put the controls in so you can switch
  to the character you want to compare to and then choose to equip it"). The game had no way: in a shop A on the
  party's side sells. `port/shop_equip.h`: after a purchase (`WidgetBarter::AFunc`, a shop, not a treasure) of gear
  the member shown can wear (`Port_GearWhyNot`, GEAR COMPARE's checks: a weapon, armour, a shield, a ring or other
  gear), a question box (Quit Game's style, Q43): "Equip the <item> / on <member>?" Equip / Keep it (B keeps). Z in a
  shop (`bigAssMenu_PortZFunc`; elsewhere Z is L's page turn, as the ROM) on a pack row of the party's side equips it
  on the member shown; a worn row or the shop's side: nothing; a row they can't wear: a box, "<member>: <why>" (a
  potion: "That can't be worn."). Both through `Port_ShopEquip`: the game's `Party::GetEquipError` (it equips), then
  the party's list as the party page's A updates it (one off the pack's row, the old item into the pack, the new one
  on the member, sorted), the member's numbers and the value line. A hint, "EQUIP" and the Z icon (BUTTON ICONS
  applies), at (190, 209) under the party's list in the brown of the painted DETAILS, while a highlighted pack row
  could be put on; the controls pop-up's SHOP page gains "Equip on the member shown" (Z) and "Another member" (U97).
  `expect shop-equips <n>` counts them; the log's "shop equip:" lines. New script `shop-equip` (on the check everything
  list): Becan's shop, the Gladius bought and equipped on Alaron (his Short Sword into the pack), a Fire Flask bought
  without a question, then Godric: Z on a worn row (nothing), on the flask (the box), on the Short Sword (on him, his
  Dagger into the pack). Linux: 462 checks; `shop-equip`, `shop-tour-tools`, `mouse-shops`, `inventory-sections`,
  `menus`, `price-details`, `bug-b120-shop-members`, `mouse-party` pass. Not seen on Windows (the box's and the hint's
  look and place).
- [x] **U98b. The inventory's pages to the right of ALL** (2026-12-03; tracker Q89; Jeremy: "it should go Inventory ->
  Weapons -> Armor -> Items -> Key items. But instead it is that order from the left of Inventory and that is
  awkward"). Left slides on to the next list (the ROM: the spells after the inventory), so U98's pages straight after
  ALL were reached with Left. The four pages now go last and backwards (KEY ITEMS, ITEMS, ARMOR, WEAPONS): Right from
  ALL goes back round to WEAPONS, ARMOR, ITEMS, KEY ITEMS, then the stats, skills and spells; Left from ALL to the
  spells, as the ROM. `DollMenuLists::portInvMask` (a bit per list) marks the inventory's pages. Party page lists:
  ALL 0, spells 1, skills 2, stats 3, KEY ITEMS 4, ITEMS 5, ARMOR 6, WEAPONS 7 (`expect menu-list`).
  `inventory-sections` follows the new order. Linux: 462 checks; `inventory-sections`, `mouse-party`, `shop-equip`,
  `menus` pass; the pages in a battle's pause menu by Right. Not seen on Windows. **U98c** (Jeremy's report
  2026-12-03-191640: "Weapons and the other added letter headers need to go down just a tad so the top of the letters
  are just below the top line"): a section page's title at y 84 (was 81, the INVENTORY picture's place, which stays);
  in his screenshot the letters' tops sat on the rule at 86 (the line under them at 97).
- [x] **U98d. The inventory's sections as tabs, changed with C-up** (2026-12-03; tracker Q89; Jeremy: "with the weapons
  and etc adds there is a lot of things to scroll through with the same nest"; Claude's two levels, his OK: "if you use
  a button like you say and add that as well it really goes together much better"). Replaces U98's and U98b's pages in
  the Left / Right slide (`DollMenuLists` and `DollMenu.h` back as before U98: `menus[4]`, no page field): Left / Right
  go between INVENTORY, SPELLS, SKILLS and STATS as the ROM; the inventory shows one section at a time, changed in place
  (`WidgetInvShop::PortSetSection`: `portSection`, the rows made again, the highlight kept on its item when listed).
  A row of tabs, ALL WEAPONS ARMOR ITEMS KEY, over the INVENTORY title (y 78, just above the title's upper line, under
  Gold; the shown one in the title's red, the others in the page's brown, faded; the narrow font at 0.75: 127 wide,
  centred on the title, smaller if a row would pass 128; they slide with the list). C-up on the inventory
  (`WidgetDollMenu::CUpFunc`; it did nothing there) goes to the next, with the lists' slide sound; a click on a tab
  goes to it (mouse_menu.cpp, targets 400-404). The pause menu's and a battle's party page; not a shop's (its sell list
  stays ALL). The controls pop-up's MENU page: "Inventory section" (C-up). `expect inv-section <n>` (0 ALL .. 4 KEY;
  -1 without tabs). U98c's lower section titles went with the pages (the INVENTORY picture stays). `inventory-sections`
  goes through the sections with C-up, then Left / Right. Linux: 462 checks; `inventory-sections`, `mouse-party`,
  `menus`, `shop-equip`, `gear-compare` pass; C-up in a battle's pause menu. Not seen on Windows (the tabs' look and
  place). **U98e** (Jeremy's report 2026-12-03-193919: "a little overlap with the Inventory over it ... make the header
  ... a little smaller to fit inside the lines ... add a (Y) hint ... to the left of All"): with the tabs, the INVENTORY
  picture (87 x 17) drawn at 0.72 at y 85, its letters about 88 to 97, between the title's lines (they were 85 to 97,
  over the upper line, as the game draws it); the C-up button's icon (font character 0x83: the player's own button
  with BUTTON ICONS: YOURS) before ALL, the row then 133 wide at 0.69. His "up and down arrows do not show on the other
  inventory sections": the game's scroll arrows show only while there is more above or below to scroll to (a short
  section has none), as in every list: left as they are. **U98f** (report 2026-12-03-195456: "the 'Y' could be a
  little bigger maybe just the Cap version with (Y)"): the hint is "(" the C-up button ")" at 0.95 (the tabs' scale is
  their own), 2 higher; the gap between tabs 5; the row 136 wide at 0.74. **U98g** (report 2026-12-03-195908: "the Y
  should be Brown like the K/ X at the bottom ... add ()s around the K as well"): `Port_ButtonIconTintScope`
  (button_icons.h) gives the labels drawn in an icon's place one colour while it lives; the inventory list draws in it
  with the page's brown (127, 71, 61), so (Y) is brown, not the face button's yellow; the painted DETAILS's badge reads
  "(K)" (`Port_ButtonIconBadge`'s `brackets`, its box 6 wider to the right: 281-298). With BUTTON ICONS: ORIGINAL both
  stay the N64's icons.
- [x] **U100. Sections in a shop's list** (2026-12-03; tracker Q91; Jeremy's report 2026-12-03-200633: "the Buy having
  sub catogeties like the inventory would be shopping a million times easier"; his choices: Y as the inventory's, the
  game's Appraise moved to Z on the shop's side). With INVENTORY SECTIONS a shop's own list (not a treasure's: no
  shopkeeper) gets the tabs, ALL WEAPONS ARMOR ITEMS (shops sell no key items) with the (Y) before them, at y 190 in
  the empty space at the bottom of its panel under the value lines (the Buy title fills the panel's top), centred on
  the list (posX + 68): 119 wide at 0.75. `WidgetInvShop::PortMakeTabs(count, cx, y)` makes either row (the
  inventory's: 5, 70, 78); `portTabsCount`, `portTabsCX`, `portTabsY`. Y (`WidgetBarter::CUpFunc`) on the shop's side
  goes to the next (`PortSectionShown`: the value line again, the lists' slide sound); a click on a tab (mouse_menu.cpp,
  410-413). Z on the shop's side appraises (`Port_ShopEquipZ` -> `WidgetBarter::PortAppraise`, the ROM's C-up); the
  hint under the lists reads "APPRAISE" and Z there (U99's EQUIP on the party's side). With ORIGINAL, C-up appraises as
  the game. The controls pop-up's SHOP page: "Shop section" (C-up), "Appraise, shop's side" (Z), "Equip, your side"
  (Z). `expect shop-section <n>`. New script `shop-sections` (on the check everything list): Becan's shop, each section
  (WEAPONS 16 lines, ARMOR none, ITEMS his 3 potions), Z's appraisal box, a weapon bought from WEAPONS. Linux: 462
  checks; `shop-sections`, `shop-equip`, `shop-tour-tools`, `mouse-shops`, `inventory-sections`, `price-details`,
  `bug-b120-shop-members` pass. Not seen on Windows (the row's place).
- [x] **U101. A shop's party list by who has it** (2026-12-03; tracker Q92; Jeremy's report 2026-12-03-203338: "add it
  to the characters side as well. Maybe by Character, and then a list at the end for 'All' everything not worn by anyone
  and then you can toggle through the sections by (Y)"). With INVENTORY SECTIONS, a shop's party list (not a
  treasure's) gets tabs over its title, as the inventory's: a tab per member (their names in capitals), then PACK (named
  so rather than ALL: what nobody wears, the only rows that can be sold); `WidgetInvShop::PortOwnerTabs` (from
  `WidgetBarter`'s constructor; `portByOwner`: `portSection` is a member, or past them the pack), the SELL picture at
  0.72 between its lines. `PortShows(item, owner)` now takes the row's owner (the members' worn rows, 0xFF the pack's)
  at every row it makes (`InitMenu`, `NewItem`, `AddItem`). It opens on the member shown at the top; Y (C-up) on the
  party's side goes to the next (`WidgetBarter::CUpFunc`), a click on a tab to it (mouse_menu.cpp, 420-425). Selling,
  buying (a bought item joins PACK) and U99's Z (from PACK onto the member shown) unchanged. `expect sell-section <n>`.
  `PortMakeTabs` takes the labels (`portTabs[6]`: four members and PACK). New script `shop-member-tabs` (on the check
  everything list): Becan's shop with Godric: ALARON (his three worn), GODRIC (two), PACK, Z there puts the Club on
  Alaron. Linux: 462 checks; `shop-member-tabs`, `shop-sections`, `shop-equip`, `shop-tour-tools`, `mouse-shops`,
  `inventory-sections`, `bug-b120-shop-members`, `price-details` pass. Not seen on Windows (the row and the SELL
  title). **U101b** (Jeremy's report 2026-12-03-204759: "shift the (Y) to the right and give it a little space ... use
  the (4) longest names together to make sure it fits"): the (Y) sat under the shop panel's shadow (the row was centred
  and started at the list's edge, x 159); the party list's row now starts 12 in (`portTabsLeft`) and is at most 142
  wide as the font measures it (`portTabsMaxW`; it draws about 0.88 of that: his screenshot's row measured 139, drew
  122), so it ends by x 300. The scale now steps down by 0.02 until the row fits (`GetWidthScaled` rounds each letter
  down, so a row's width jumps between close scales: the old one-step guess could land far off). Measured with four
  members: his party (Alaron, Abrecan, Rheda, Brenna) 0.65; the longest names (Abrecan, Donovan, Farris) 0.57; the
  inventory's row 0.73, the shop's 0.75.
- [x] **U102. Skills in sections: ALL, COMBAT, OTHER** (2026-12-03; tracker Q93; Jeremy's report 2026-12-03-200823:
  "With organizing skills maybe we could do a combat skill, verse non combat skill sections?"; Wizard in OTHER, his
  OK). The tabs moved from `WidgetInvShop` to its base `WidgetTrainShop` (`TrainShop.cpp`: `PortMakeTabs`,
  `PortTabsLook`, `PortTabsPlace`, `PortSetSection`, which calls the list's virtual `PortSectionChanged` for its rows;
  `WidgetTrainShop::Tick` places them); the inventory's and the shops' work as before. With INVENTORY SECTIONS the
  member's skill list (`WidgetSkillTrain(false)`: the party page, a trainer's, after a battle) gets ALL COMBAT OTHER
  over its SKILLS title (the picture at 0.72 between its lines, as INVENTORY); `PortSkillShown`: COMBAT is the weapons,
  the shield and Warrior, OTHER the rest. One section for the menu (`sPortSkillSection`, ALL as each opens): at a
  trainer his skills' list follows the member's (made again, the lesson and its costs again as a member change does).
  Y (`WidgetDollMenu::CUpFunc`: now any shown list with tabs) or a click (mouse_menu.cpp: the shown list's tabs).
  The controls pop-up: MENU "Inventory or skills section", TRAINER "Skills section" (C-up). `expect skill-section`;
  the log's "skills section N: n rows". New script `skill-sections` (on the check everything list): the party page's
  skills (COMBAT 5 rows, OTHER 3, ALL 8), then Becan's trainer (COMBAT: his 6 lessons to 4: Warrior, Hafted, Missile,
  Shield). Linux: 462 checks; `skill-sections`, `inventory-sections`, `shop-sections`, `shop-member-tabs`,
  `mouse-party`, `shop-tour-tools`, `mouse-shops`, `menus` pass. Not seen on Windows.

- [x] **U103. BATTLE INFO: every Stamina cost, and no paying for what can't be paid** (2026-12-08; Jeremy: "1 - 4",
  after learning that skills spend Stamina, which is part of the hit points). With SHOWN: the battle's C-down menu
  lists Lay On Hands and Heal With Herbs whenever the member has Healer, each skill with its cost ("Lay On Hands  3
  ST", "Heal With Herbs  4 ST  Herb x5", "Perform  3 ST, then 1 a round"), and an entry the member can't pay now
  (Stamina, a herb, a spell's ingredient) is dimmed and refused when the menu closes: the battle box says "Alaron is
  too tired: that needs 3 Stamina." / "The party has no Spice." and the member still chooses (as shipped a spell was
  aimed and then failed; Lay On Hands hid below 11 - Healer Stamina though it costs 3; a song started at 1-2 Stamina
  took the rest from Endurance). The Healer menu's three tasks say their costs; a heal or restore that fails for want
  of Stamina says so; a lock's message adds "(it cost 1 Stamina)" / "(it needs 1 Stamina)"; the trap menu's line
  names who would try and the cost ("Disarm  Brenna 3 ST"; "too tired" / "no Mechanic": the trap goes off, as
  shipped); the shop's value line (PRICE DETAILS) adds what the haggle cost ("Merchant -20 percent, cost 12 ST"); the
  Stamina stat's DETAILS says it is part of the hit points and what spends it. ORIGINAL: nothing changes. Code:
  `src/port/battle_info.cpp` (the costs, the lines), `CombatSkills.cpp`, `CVertMenus.cpp`, `HealerMenu.cpp`,
  `TrapMenu.cpp`, `Party.cpp`, `ItemDetail.cpp`, `enhance.cpp`. New script `stamina-costs` (on the check everything
  list). The audit behind it: `docs/SKILLS.md`, "Stamina: who pays what (U103)".
- [x] **U104. STAMINA COSTS, and every skill that costs Stamina says so** (2026-12-08; tracker Q94, to add; the
  Facebook group's feedback, Jeremy's decision: descriptions always, an inline "-N Stamina" as a toggle, never a
  yes/no prompt, no rule changed). New row STAMINA COSTS (ORIGINAL / SHOWN, the HELPERS page, after PRICE DETAILS):
  U103's outside-battle costs move to it from BATTLE INFO (the Healer menu, the trap menu, the lock, the shop), worded
  "-N Stamina" / "needs N Stamina": a lock "(-1 Stamina)", a disarm's success "(-3 Stamina)", a heal or restore
  "(-4 Stamina)", the shop's value line "Haggled: -11 Stamina" (with PRICE DETAILS: "Merchant -20 percent, -11
  Stamina"; tired: "Too tired: needs 11 Stamina"; no longer needs PRICE DETAILS), armour crafting's list "  4 ST" and
  its result "(-4 Stamina)". BATTLE INFO keeps the bars and the battle menu, and a heal or song in battle adds "(-3
  Stamina)"; its refusal reads "Alaron is too tired (needs 3 Stamina).". Always: the seven skills that cost Stamina get
  a sentence after the game's own description (`Port_SkillStaminaNote`, `Port_SkillDescription`; each under 280
  with the original, the data check measures them), WITH NUMBERS' Mechanic, Merchant, Troubadour, Ranger and Wizard
  texts give each cost, and the Stamina stat's description says it is part of the hit points and what spends it.
  `gPortStaminaPaid` (set where Party.cpp pays) carries the amount to the message. The camp ambush's cost is paid as
  the battle is set up, with no message to carry it: not shown. Ship Of Amann only (Eternal Chaos parked).
- [x] **U105. The Stamina findings fixed, and the rope's notch** (2026-12-08; Jeremy's choices on `docs/SKILLS.md`'s
  findings). Fixed outright: a song needs its 3 Stamina to start (`CombatEntity`'s Play Music; as shipped any
  Stamina did, the rest came off Endurance); Lay on Hands is offered in battle at 3 Stamina (`Entity::HealHandsCheck`;
  was 11 - Healer); a trap nobody can pay for is refused ("X is too tired to disarm the trap.", "(needs N Stamina)"
  with STAMINA COSTS) and stays; the best Thief or Mechanic tries, and when they're too tired a box ("X is too tired
  to pick the lock. Who should try?") lists the others who can (Thief above the lock, the Stamina), with their skill
  (and cost with STAMINA COSTS) and Cancel (`Lockpick.cpp` `Port_LockPickOthers`, `Party::Port_LockpickingWith`;
  `TrapMenu.cpp` `Port_DisarmTired`, `Port_DisarmWith`; `Port_StaminaOthers`); haggling passes to the next best
  living Merchant who can pay, with their skill (`Party::Barter`). A trap with no Mechanic still goes off (as
  shipped). The trap menu's line follows ("Disarm  Alaron is tired"). The party page's rope: no blue over the
  parchment (Jeremy: ugly) but a notch, the rope's braid dark (0x46 0x28 0x14), where the Stamina part (right, lost
  first) meets the rest: `WidgetHealthGold::Tick` clips the grey rope to 2 units there; none at 0 Stamina. The battle
  bars keep the game's green-to-red and the blue slice. Texts: the Thief's says no secret door uses the skill; the
  Ranger's sentence and numbers name any ambush (a camp's, or caught on the map; HUNT isn't one). New script
  `stamina-pick` (the trap's box); `stamina-costs` now: the trap refused, the lock's box.
- [x] **U106. HUNT: the Ranger's roll for an unseen start** (2026-12-08; Jeremy: "not guaranteed but using the roll
  ... a nice bonus for farming enemies"; the Stamina as an ambush's, "they could camp in between the hunts"; the
  battle box says so). `Port_HuntStart` (`hunt.cpp` `HuntRangerRoll`): the best living Ranger who can pay 5 - Ranger
  Stamina (at least 1) rolls Intelligence x 3 + Ranger x 10 against 1d100 (`Party::AmbushDamage`'s member and
  check); on success they pay and the battle is set up as a monster party caught from behind on the map
  (`collisionByte` 0: the enemies start facing away, `Combat_GetSpawnPoint`'s facings 5-7); else face to face (1, as
  before). The first turn's line (`combat_start_turn_`, `Port_HuntOpeningText`): "Alaron leads the party in unseen.
  Giant Rat begins action" ("(-2 Stamina)" with STAMINA COSTS). No Ranger who can pay: no roll, no die used (the
  `hunt` script's battles as before). New script `hunt-ranger`.
- [x] **U107. Sweep 5's port bugs: two stacks in a shop, the save pictures, the carter with the row off, F11 in the
  note box** (2026-12-09; `claude/SWEEP5_FINDINGS.md`; Jeremy: S5-B1 "def a bug", S5-E2 option 2 ("only the used save
  icons should remain"), S5-A2 "we should hide the cart and carter", S5-E1 "We want the debugging working well for
  players to easily send me reports"; S5-A1, a cart trip and the effect timers, waits on his answer). Tracker
  B126-B129.
  - **B126 (S5-B1)** two stacks of one item (a fresh and a used wand: K10a's own slots) in a shop: selling or dropping
    either row took the first stack (`DollBarterConfirm` by the ID: `GetItemIndex`, `TakeItem`, `SetHighlight`), and
    U99's Z / "equip it now?" equipped the first (`shop_equip.cpp` by the ID). Now the picked row's slot (`varU8`, as
    U14 did for using and equipping): the box takes from it (`IncItemQuantity`) and takes that row off the party
    page's list; Z equips the row's slot; after a purchase the question is about the one bought
    (`PartyInventory::SlotAsNew`: the stack `AddItem` puts it on, one as new). Scripts `bug-b126-two-stacks-sell`
    (the used wand's row sold, the fresh one stays: before, the fresh one went whichever row was picked),
    `bug-b126-two-stacks-equip` (Z on the used wand's row puts that one on).
  - **B127 (S5-E2)** the save pictures piled up: every save writes `saves/pictures/<hash>.png` (381 KB, stored
    uncompressed), the autosave after each door and battle too, and none was removed. Now a save's picture goes when
    the save is written over (the autosave ring's oldest, the Save page saving over a slot) or deleted (the Save page,
    the Controller Pak manager), unless another save on either pak shows the same small picture or the save replacing
    it is that picture (`Port_SavePictureForgetFile`); the Save page closed without saving takes its own picture with
    it (made as it opens) unless a save shows it. Pictures already piled up stay (their saves are gone: nothing names
    them). Checks: the rule (`CheckSavePictureForget`), and real saves on both paks (Controller Pak section: kept while
    the other pak's save shows it, removed once none does, kept for a new save of the same picture, the closed Save
    page).
  - **B128 (S5-A2)** CART TRAVEL switched off in a town loaded with it on: the cart stopped being drawn, but its carter
    stayed and sold trips until the party left. Now `Port_CartFrame` sends him away at once (his wanderer and actor
    freed, his object made inactive), `some_monster_check` keeps him hidden (`Port_CartHidden`), and `Port_CartTalk`
    says nothing with the row off. Script `bug-b128-cart-off` (no box, no fare; `use` finds his object inactive).
  - **B129 (S5-E1)** F11 while the "What happened?" box was open made a second report, and the note being typed went
    to it: `Port_ReportRequest` ignores F11 while the box is open (logged). Check: the box open, F11 ignored; closed,
    a report asked.
  Linux: 466 checks; the three new scripts, `bug-b17`, `bug-b61`, `bug-b120-shop-members`, `shop-equip`,
  `shop-sections`, `shop-member-tabs`, `mouse-shops`, `terminor-shop`, `inventory-sections`, `shop-tour-tools`,
  `cart-travel`, `autosave`, `save-slots`, `save-fixes`, `report-save`, `stamina-costs`, `price-details`,
  `chest-lock`, `new-game`, `fight` pass. Not seen on Windows (the pictures need its frames).
- [x] **U108. A cart ride wears potions and spells down; a one-time warning** (2026-12-09; tracker B130; sweep 5
  S5-A1; Jeremy: "fix so it drains. I think a popup (1) time is enough of a warning to explain to people it drains it.
  It also gives more weight to when you use a potion and could potentially stop an exploit"). CART TRAVEL's trip moved
  only the clock (`World::IncGameTime`), so a potion drunk before a 3-hour ride had ~2.8 hours left on arrival (its
  comment called that camp's way: camp runs them through `CampHeal`). `Port_CartFrame` now gives every member's
  potions and spells the same ticks (`Entity::IncEffects`, as `TickGameTime`); damage over time ticks once at most
  and never kills (`IncEnchantments`), as at camp. Once a game (event flag 4980, `kPortCartWarnedFlag`: free in the
  game's data, the free-flag check now holds it too), the first time a carter is asked while a potion or spell runs on
  the party (a spell that never ends doesn't count), a popup: "A ride takes hours: potions and spells wear off on the
  way, as they would on foot." His box opens once it is closed. New script line `expect active-effects <member> <n>`; new
  script `bug-b130-cart-effects` (the warning, the box after it, the potion gone after the ride, no warning at the
  next carter). Linux: 466 checks; `bug-b130-cart-effects`, `cart-travel`, `bug-b128-cart-off`, `dismiss-potion`
  pass. Not seen on Windows.
- [x] **U109. Gwernia's cart on the bluff by the tree** (2026-12-09; Q36; Jeremy's report 2026-12-09-204008, "[idea 2] I
  would like the cart to be around where Alaron is by the tree. Just be sure that the cart and carter dont end up in
  the water"). He stood at Overworld (13, 8) (58.2, 19.8), y -25.8: the bluff south of the village, the sea below its
  east cliff. A throwaway floor probe of the cell (map file 4247, 843 triangles) over 33 x 33 units: a flat top at his
  height from x 57 to 65 and z 18 to 31, the tree's trunk at x 57-60.5, z 23.5-27, the cliff from x 66, a gentle slope
  down to the west. Now: the cart at (61.5, 21.0) (the top's open middle, about 3 from the trunk, the cliff and the
  north edge), the carter at (62.0, 24.5) east of the trunk, a trip to Gwernia arriving where he stood (`kTowns`, map
  file 4247 for 4244, cell (13, 8) for (13, 7)). The fares from Gwernia follow the cell (Talewok 6 cells to 5: the data
  check's 42 gold to 35). `CheckCartObjects` loads 4247 (102 objects as shipped, the cart's three after them);
  `cart-travel` warps to the bluff and uses object 104, and rides Ugarit to Gwernia (new shot `cart-travel-05c`: the
  arrival); `bug-b128-cart-off`, `bug-b130-cart-effects` likewise. Linux: 466 checks; the three pass. Not seen on
  Windows (`cart-travel-01`, `-05c` and `-09` show the bluff: to approve).
- [x] **U110. Gwernia's cart there from the start** (2026-12-09; Q36; Jeremy's report 2026-12-09-205347, "Carts are on but
  there is no cart where we were suppose to place it"; "He has been to there though"). A town's cart and carter show,
  and the town is a destination, once its flag is set (`kTowns`); Gwernia's was 63, set only by the castle's return
  scene (dialogue 923: the quest guide's M04, "Return to Gwernia Castle"); his save had 51 (M04's need) and not 63,
  so neither the village nor the bluff had a cart though Alaron had been about Gwernia. Gwernia is home: its flag is
  now 1, which always reads set (`IsObjectShown` and `VoxelObjectIsVisible` flip by it, `getEventFlag(1)` is true):
  the cart and carter from a new game's start (the carter knows of no other town until one is reached), and Gwernia
  on every other carter's list. `CheckCartObjects` expects flag C 1; `cart-travel`, `bug-b128-cart-off` and
  `bug-b130-cart-effects` no longer set 63 (the cart shows without it). Linux: 466 checks; the three pass, and a new
  game with no flags set finds the carter on the bluff and his box. Not seen on Windows.
## Stage V: the quest guide (Q34, 2026-11-02)
- [x] **U111. The two decompressors replaced by MIT-licensed ones** (2026-12-09; Jeremy: to release builds and keep the
  code private). `src/lib/LZ01.cpp` (LZO1X) and `src/lib/LZB.cpp` (NRV2B) recreated miniLZO and UCL, which are GPL, so
  any build's source had to be offered with it. They are now lzokay's and RetDec's (both MIT; `THIRD_PARTY.md` carries
  the notices), and every read and write is bounds-checked. The unused packer, self test and second unpackers are gone,
  with their data-block filler (28 fillers, was 29; `include/port/data/lib_LZ01.inc` is no longer used). **The
  repository's LICENSE is still GPL-3.0:** changing it waits for the other authors' OK (TallGaming, blackgamma7).
  Linux, old against new: all 14,047 packed Borg files (66,073,032 bytes) and every text stream the data check and the
  story run load, byte for byte; 466 checks, the story run's 66 steps. Not seen on Windows.
- [x] **U112. The `menus` script passes again** (2026-12-09). U108's script line `expect effects <member> <n>` took the
  name of the sound effects' volume (`expect effects 100`), so `menus` failed as it was read. It is now
  `expect active-effects`. Test tools only. Linux: `menus` and `bug-b130-cart-effects` pass.
- [x] **U113. A trainer says why a lesson can't be bought** (2026-12-12; tracker Q95; Jeremy's report 2026-12-03-200823:
  "we should label if you can learn a skill or not. At the moment it just zeros out the xp cost ... 'Cannot train you
  further' if their skill lvl training cap is below the character's current level"; the third of the four planned on
  2026-12-03, numbered U103 then: those numbers went to the Stamina work). `WidgetTrainShop::PortWhyNot(id, teacherLV)`
  (virtual, NULL by default): `WidgetSkillTrain`'s gives Confirm's refusals in Confirm's order, "Can't learn this" (the
  member's level -1), "Can't train you further" (at or past the teacher's level), "Already mastered" (10);
  `WidgetSpellTrain`'s: "Needs the Wizard skill", "Can't train you further", "Already mastered", "Needs Wizard N", "Not
  of your school". `WidgetMenuSpells::GetPrices` writes the reason on the XP cost line (its text 32 long, was 20) and
  clears the gold line; the game gave the same refusal only on A, and the lines read "XP Cost: 0".
  `PortFadeLessons` (each GetPrices) fades the trainer's other rows the member can't buy (alpha 110; the highlight keeps
  its own colours). No setting: it only says what A would. `trainer-log` gives each line's reason ("can't: ...") and
  the cost line. New script `trainer-reasons` (on the check everything list): Becan's trainer, Alaron with Stealth at
  3 (Becan's most): Stealth, Missile and Shield "Can't train you further"; Godric: Hafted, Missile and Shield "Can't
  learn this". The spells' reasons not run (Becan teaches none). Linux: 466 checks; `trainer-reasons`,
  `skill-sections`, `shop-tour-tools`, `mouse-shops`, `mouse-party`, `inventory-sections`, `trainer-close` pass. Not
  seen on Windows.
- [ ] **The licence notices in the zip** (noted 2026-12-09; with the licence change, before any public zip): the exe
  has libultraship, ImGui, SDL3, GLEW, spdlog, fmt, nlohmann-json, tinyxml2, libzip, zlib, bzip2, monocypher, prism,
  threadpool, StormLib (if linked) and stb in it, and most ask for their notice to go with it. Collect each one's
  (`build/vcpkg/installed/x64-windows-static/share/*/copyright`, `build/release/_deps/*/LICEN*`, libultraship's own)
  into one `THIRD_PARTY_LICENSES.txt`, and add it to `tools/port/package.ps1`'s list.

**Goal (Jeremy):** help players who get lost ("this change will help new gamers play it much more easily"). A neutral
guide: no story text of its own (an Oriana voice and "from the grave" stay ideas for Reimagined), off by default, per
game. Research: `claude/GUIDE_PLAN.md` (64 steps from the story's flags; the display options). The settings build on
each other: ORIGINAL, NEXT STEP, + COMPASS, + MAPS; the line on the ground waits (a path round cliffs and water): Reimagined R27 (2026-11-03).
Jeremy (2026-11-02): the line shows both when the step changes and on a button; for the Shadow one place is chosen
(done by its flag wherever he's met); general hints where the opening has no flags; Pandara optional (the desert gate's
riddle needs no amulet: dialogue 1187 only offers "consult a friend" with it, flag 234).

- [x] **V1. The step table and NEXT STEP.** `include/port/guide.h`, `src/port/guide.cpp`: 64 steps (45 main, 19
  optional), each current while its needs are set and none of its clear flags; scene-like optional steps hidden once the
  story passes them (`until`); "Recruit Sholeh" waits for flag 458 (the draft had no need: shown from the start). **No spoilers** (Jeremy, 2026-11-03): a hint says only what the game has told the player when it appears; 18 were reworded (names not given yet: Edur, Kitarak, Pandara, Captain Amann, Loden, Pochanargat, the Oisin portal, the recruits as "Someone in Erromon may join you"; "See the strange spirit" at the start -> "Look around the forest road"). The HUD line draws word by word with a 4 px gap (the font's narrow space vanished at 0.65: "Talk toEdur"). Row
  `PORT_ENH_QUEST_GUIDE` (`quest-guide`, ORIGINAL / NEXT STEP; a FORCE build). The journal (`Journal::InitMenu`): "Next:"
  lines (gold) and "Also:" lines (blue) after the newest entry. On the map (`Port_GuideDraw` after the autosave note,
  `Port_GuideTick` in `Controller.cpp`): "NEXT: ..." at the bottom centre for four seconds when the main steps change and
  on D-pad Up (unused on the map), hidden off the walking state and by Start (the pause copies the frame). The controls
  pop-up's MAP page: "Next step, quest guide" with the guide on. Script: condition `guide` (the first main step's
  number), command `guide` (logs the steps); `quest-guide.txt`. Check 385 (`CheckGuide`: each main step current with its
  flags set and the ones before done; hints fit).
- [x] **V2. + COMPASS** (the row's third setting): a gold mark on the compass ring for each current main step
  (`Port_GuideCompassDraw` after `Compass::Draw`, outdoors: the compass is drawn only there), at the bearing to the
  target or to the first door on the way. The way: a table of the 16 regions' 515 cells and their 894 doors (each
  teleporter map object: its cell and place, the cell it leads to), built once on first need (52 ms on Linux: each map
  file loaded and freed), searched breadth first from the player's cell over neighbouring cells (one apart) and doors.
  The bearing: the target's cell and place against `GetActorPosOnWholeMap` (from the centre cell, `mapShort1/2`,
  `mapCellSize`); on the ring as the letters are: north -z at (-ax, az), east +x at (-az, -ax), where the picture the code calls W is drawn (the decomp's names for the east and west pictures are swapped; the screen is right: the first Windows run put the mark mirrored, a chest at -x stands to the player's right; note in `Compass.cpp`). Locked doors and story
  gates aren't known to the way (it may point at a door not open yet). The Shadow (M41, M42): the desert gate's spot
  (Overworld (16, 24), map 4387 object 10, one of his eight). M02's hint "Follow the road east" was wrong (the ambush
  is the cell west): "Follow the forest road". Checks: `CheckGuideWay` (the way reaches all 45 main targets from the
  new game's cell; M04 walked to). Script `quest-guide.txt` steps 5-6 (the log: "points at a door on the way").
- [x] **V2b.** Indoors, where the compass isn't drawn (Gwernia Castle, Ehud, Erromon, the mage school, Roog's Cave,
  the Barrow: `MiniMap.cpp`), a gold dot on the corner map with + COMPASS or more (`Port_GuideMinimapDraw` after
  `MiniMap::Render` in `GameTrek.cpp`): on the section (a cell's picture) of the step's target or of the way's first
  door (always in the player's own region), placed in the picture by the place in the cell (`mapCellSize`), only on
  the floor shown (`flagIndex == floor`, `ShowingSpecialSection`) and inside the map's box. The script's `guide`
  logs it ("corner map (floor F, shown S): Mnn dot drawn (section N, at x, y)"). Script `quest-guide.txt` step 7.
- [x] **V3. + MAPS** (the fourth setting): marks on the calendar page's world map (`WidgetMenuWorldMap::Init`, the
  party marker's picture `BORG8_WorldMapMarker`, gold for main steps, blue for optional, steady while the party's
  blinks; children of the map). A step on the Overworld at its own place; elsewhere at the Overworld door its way
  leaves by (`Port_GuideMapPlace`: the same search), or any Overworld door into its region. Check 387 (every step with
  a place gets one on the world map from Overworld (9, 8)). Script `quest-guide.txt` step 6 (screenshot 07).
- [x] **V4. Two gaps the story run found** (2026-11-24, TA8's finding; Jeremy: fix them where the change is certain).
  **M10** "Return to King Txomin" needed 140 and 156 (the goblin camp's exit trigger): between Kitarak's death (154,
  M09's done flag) and leaving the camp no main step showed. It needs 154 now; the journal's entry 13 has sent the
  player to fight the goblins for Txomin (his talk 984 itself still wants 156: rule 5059, 140 and 156 set, 166 clear).
  **M28** "Return to Ardra in Talewok" needed 321, 327 and 335 (her scene's own rule 5026, with 327 set on leaving Port
  Saiid and 335 on reaching Talewok): after the voyage back only M30 showed (Niesen at the inn, which needs only 320),
  so the guide sent the player to Terminor first. It needs 323 (M27's done flag, the voyage back) now; the journal's
  entry 39 says to take Cradawgh's body to Ardra. `src/port/guide.cpp` (the rows' comments say why); the data check's
  guide sections pass as before (445). Left for Jeremy (`docs/STORY_RUN.md`, "Found by the run"): M31 (needs 403, the
  trigger on the way to the tower; after Niesen the story wants Tamberlain's scene 1138 in Terminor, 413, first) and
  M34 (needs 477, set by the desert gate as its riddle starts): each needs a step or a hint of its own.
- [x] **V5. Steps for the other two gaps** (2026-11-24; Jeremy: "Add the steps in the sequence and I'll write them",
  "I rather have too many than annoying gaps"). A main step can be a sub-step (`PortGuideStep::sub`, 'a', 'b': after
  main step `id` in the table, named M30a; `Port_GuideLabel`): **M30a** (needs 412, done 413: Tamberlain's scene
  1138, Terminor (7, 1)), **M30b** (needs 413, done 403: the trigger at Overworld (9, 19)), **M33a** (needs 458, done
  477: the desert gate's trigger, Overworld (16, 24)). Draft hints "Speak with Tamberlain again", "Leave Terminor on
  the road south", "Seek the way into the desert": Jeremy's to write. The story check takes the next main step in the
  table that isn't done (`src/port/story.cpp`; was id + 1); the guide's change signature goes by table index; the
  data check's guide section counts 48 main steps in order. `tools/port/story/main.txt`: M30 split into M30, M30a,
  M30b; M33-shamsuk is M33 (47 steps, each new guide step checked). Found by a throwaway build that logs every moment
  the player walks with no main step current: over the whole story path only these two gaps, none after. 445 checks;
  the 100 scripts and the story run pass, the five sounds unchanged.

## Stage M: mods

**Goal (Jeremy, 2026-10-28):** the game's data changed by **mods**, made with the N64 Editor (Jeremy's world editor,
built from his Vulkan engine: `../Game Engine v2`; its plan is `claude/EDITOR_PLAN.md` in the claude.ai project). The
editor compiles some of this repo's files (the ROM loader, decompressors and Borg converters) and only reads them; the
port loads what it writes. Jeremy chose the format: **`.o2r` archives, as Ship of Harkinian's mods** (one file per mod).

**Decisions**
- A mod is a libultraship archive (`.o2r`, a zip) in the **`mods` folder next to the exe** (with the saves, screens and
  logs; `build/dev44/mods` for the dev build, git-ignored with `build/`). The port makes the folder at start.
- Inside: `manifest.json` (libultraship's: name, author, version, description), `amann/mod.json` (the editor's: format,
  the ROM's SHA-1, the files), and **`borg/<index>.b<type>`: a Borg file in the game's N64 layout, unpacked** (what
  `decompressBorg` gives). The port converts it as it converts the ROM's: the game can't tell the difference.
- The mods folder comes after the exe's folder in libultraship's archive paths, so a mod's file replaces the ROM's
  (libultraship: a later archive's file wins). Two mods changing one file: the folder's listing order decides (for now).
- **Off in `--check-data` and `--script`**: their results must not depend on what's installed (as the enhancements).
- Archives need no signature (libultraship validates only with scripting, which is off).

### Tasks

- [x] **M1. Loading mods** (2026-10-28; planned as `claude/E4_PORT_CHANGE.md`). `include/port/mods.h`,
  `src/port/mods.cpp` (`Port_SetModFileSource`, `Port_ModBorgFile`: a file's path `borg/<n>.b<t>`, each replaced file
  logged once, `mods: Borg file ...`); `src/port/borg_convert.cpp` (`Unpack` takes a mod's version when there is one
  and gives its size to the converter in place of the listing's); `port/main.cpp` (`StartLibultraship(exeDir,
  withMods)`: the mods folder made and added to the archive paths, the source set, the mods found logged
  `mods: <path> ("<name>" <version> by <author>)`; `withMods` is false for scripts). Linux: 362 checks, `new-game.txt`
  sound unchanged; a throwaway run with a fake mod (the start cell's collision raised by 3) put Alaron 3 units higher
  (-16.6 -> -13.6) and logged the replaced file.
- [x] **M3. Play here** (2026-10-29; asked for by the editor's "Play here", planned with Jeremy): `ship-of-amann.exe
  --play-here <region> <cellX> <cellY> [<x> <z> [<y>]]` starts a new game as the scripts' `start-game` does, warps
  there and hands the controls to the player (a script **lead-in**: `Port_ScriptLoadLeadIn`, `Port_PlayHereLines` in
  `src/port/script.cpp`; the player's enhancements and config are kept, unlike a script's). Mods on; the saves go to the
  scripts' throwaway pak (`saves/script-pak-1.mpk`, emptied at each start: a warp skips the story's flags). The warp
  (T4) takes an optional height (`warp <map> <cellX> <cellY> <x> <z> <height>`, `Port_ToolsRequestWarp(..., y)`): with one, it
  goes the loaded game's way (the whole position; the in-trek teleport keeps the player's height, so a spot whose ground
  is far above it was missed: he fell and the rescue took him back, Overworld (2, 9)). Without one, warps are as before.
  The Linux check has `check --play-here <frames> <exeDir> <args>`.
- [ ] **M2. The first real mod:** B12 / B31 fixed in the editor, tried in the game. **Paused (2026-10-29):** neither
  place was found (B12's desert spots, B31's Chaos Island wall and bog sky hole); both wait for a tester's
  screenshot. The editor gained the tools on the way: collision drawn see-through (C), the game's sky, game view (G:
  the 3 x 3 cells, the hidden neighbours, the game's light, fog and far plane), walk mode (V) and a compass.
- [x] **M4. The loaded mods listed** (2026-11-07; Jeremy: organization is vital; **mods are always on**, no setting to
  turn one off: the list is for finding problems). `include/port/mods.h`, `src/port/mods.cpp` (`Port_SetMods`,
  `Port_Mods`, `Port_ModConflicts`, `Port_ModMatchesRom`, `Port_ModFileKinds`, `Port_ModSummary`: plain data; each mod
  counts its files loaded so far); `port/main.cpp` (`LogMods`: each archive's files read as Borg files, the one that
  wins each file, `amann/mod.json`'s ROM SHA-1 and editor; the summary in the log); `port/debug_window.cpp` (F2 >
  **Mods (N)**: name, version, author, path, description, red "Made for another ROM", files by kind, loaded so far, the
  files; then the conflicts: a file in two or more mods and which one wins); `src/port/report.cpp` (the state report
  carries the summary). `port/check_data.cpp`: "M4 mods list" (5 checks: kinds, conflicts, ROM match, summary).
  Linux: 406 checks; the six recorded sounds unchanged.
- [x] **M5. The mods' load order** (2026-11-07; Jeremy: alphabetical, `load-order.txt` and the F2 buttons). Mods load
  first to last and a later mod wins a file both replace. `src/port/mods.cpp` `Port_ModLoadOrder`: the folder's `.o2r`
  files (any case; folders and other files skipped), first those named in `mods/load-order.txt` (one name a line,
  case ignored, `#` comments; a name with no file logged and skipped), then the rest by file name, case ignored.
  `port/main.cpp` hands libultraship each file in that order (no longer the folder: its listing has no set order, and
  an empty folder was opened as a folder archive and listed as a nameless mod, an M4 slip; M4 also picked archives
  by "mods" anywhere in their path); `LogMods` builds the list from that order (a file libultraship couldn't open:
  "could not be opened"). F2 > Mods: the position, Up / Down (`Port_ModMove` writes `load-order.txt` with every mod;
  applies at the next start, the next order shown), the log lines numbered. Still no way to turn one off (Jeremy, M4).
  `port/check_data.cpp` `CheckModOrder` (3 checks, a temp folder of empty files): 412.
- **Saves when mods change map objects: nothing for the port (2026-11-07).** A save keeps the 5,120 event flags (an
  object's state rides on its own flag), the position (a mod's changed ground: the fall rescue) and the voxel chart,
  whose entries live 3 to 10 frames. The risk is a new or copied object keeping a flag already in use (a copied chest
  opens with the original): the editor's next round (warn on a shared flag, offer a free one; Jeremy: "sure").
- [x] **I5. Controls, layout 3 (Q27; Jeremy, 2026-10-30: the menus mixed the move keys and the C keys; Q/E; the mouse
  camera).** Arrows and the pad's D-pad are the N64 D-pad (menus move with them); C buttons on I/J/K/L, the right stick
  (pushed; the camera while walking) and Y / X (C-up / C-down); L / R on Q / E; the right mouse button C-down, held
  while walking a mouse camera (captured while held). `port/main.cpp` (`MakePadDefaults`, `kLayout` 3, the loop's
  mouse), `src/port/pad.cpp` (`Port_PadSetMouse`, `Port_PadMouseButtons`), `src/engine/Controller.cpp`. Check 365.
  After Jeremy tried it: the mouse turns the camera by itself while walking free (captured), the left button is A in
  menus, conversations and combat; 11 rows on the options page; the Controls page's help lines. **Audio (Q28):**
  MASTER, MUSIC, SFX (was "SOUND"), AMBIENCE (`src/port/volume.cpp`, `audio_out.cpp`, `Sfx.cpp`); the double SFX
  volume on one-shot effects fixed. `menus.txt` walks the new order; its recording changed (`7948a5c8...`).

## Brought over from Eternal Chaos (2026-11-23)

Eternal Chaos (the reimagined game, its own private repo since `f5b449c`) kept this plan and went on with its own
tasks. Jeremy, 2026-11-23: the useful features that aren't gameplay, the tools above all, should be in both games;
its gameplay and story stay its own. These are its tasks brought here, by hand (no merge), under **their Eternal Chaos
names**, so a task called M23 is the same thing in both repos (the N64 Editor's notes use those names). Its other M
tasks (M6-M15, M19, M21, M22, M24: the editor's mod tools) and its T phases stay there. The list was agreed from
`claude/SOA_BACKPORT_FINDINGS.md` (claude.ai project).

### Tasks

- [x] **T0c. Each game loads only its own mods, and mods are matched on Windows** (Eternal Chaos `42c0094`,
  `0aefd92`, `2fc28a1`). A mod names its game in `amann/mod.json` `"made_for"` (`ship-of-amann` / `eternal-chaos`; the
  editor's `"game"` key is the ROM's title); one that doesn't say is Ship Of Amann's (every mod so far). A mod made for
  another game is taken back out of libultraship before the game reads a file (`LogMods`), listed as "MADE FOR <game>,
  NOT LOADED" (the log, the reports, F2 > Mods in red) and in no conflict. `kPortModGame` is `"ship-of-amann"` here
  (`src/port/mods.cpp`; Eternal Chaos has the same code with its id). **The Windows fix:** `LogMods` found a mod's
  archive by `std::filesystem::path` equality, which failed on Windows for paths that look the same (Eternal Chaos's
  test mods all read "COULD NOT BE OPENED", 2026-11-08); `FindModArchive` (`port/main.cpp`) tries the same path, then
  the path with case and slashes folded, then the file name, and logs libultraship's list if none matches. Here it also
  marks the kept mods' files after a removal (Eternal Chaos still compares paths there). `CheckModList`: 413 checks.
  Committed in `b142fe4`, together with the art audit's tracker rows (its title names only those). Windows
  (2026-11-23): 413; the Eternal Chaos test mod listed as not loaded, Ship Of Amann's loaded.
- [x] **M23. F11's report keeps the moment: the set flags, a save, a note** (Eternal Chaos `670c152`). A report
  folder (`reports/<date-time>/`) also holds `flags.txt` (every set event flag, with its name; computed ones marked),
  the note typed in the F2 panel's new box (its Report button; F11 takes it too), and `save.sav`: the moment saved,
  when the game can save (walking on a map, no conversation; else `report.txt` says none). The save is also in the
  save library as `report-<date-time>` (F2 loads it). `--load-save <name | path.sav>` starts a new game and loads it
  (a report sent from another PC: its path). Scripts: `report [note]`, `load last-report`, `load <path.sav>`.
  `src/port/report.cpp` (Q46b's on-screen note kept), `src/port/tools.cpp` (`Port_ToolsCanSave`,
  `Port_ToolsRequestSaveCopy`, `Port_ToolsSetFlagsText`), `port/main.cpp`, `port/debug_window.cpp`. Not brought: its
  full-screen key on F3 (Q46a already put full screen on Alt+Enter here). **Fixed on the way:** `load` takes the rest
  of its line, so a `save.sav` path with spaces (every path on Jeremy's PC) loads; Eternal Chaos's `--load-save <path>`
  read only up to the first space. **Found on Windows (Jeremy):** `--load-save` ran on the player's own paks, whose
  title has CONTINUE: `start-game`'s presses took it (the newest autosave loaded, the lead-in's waits failed);
  it runs on the scripts' throwaway paks now, as `--play-here` (Eternal Chaos has the same slip). A save that isn't
  there is said in a box before the game starts. Script `report-save` (the report's save loaded back: the gold and
  flag of that moment): 413 checks.
- [x] **M16. The story run and story points** (Eternal Chaos `8f2ffa0`; `docs/STORY_RUN.md`). The story as steps
  (`tools/port/story/main.txt`: `setup`, then `step <id>` blocks of script lines; an id is a quest guide step).
  `--story-run [from <step>] [to <step>]` (a script's `story-run`) plays them from a new game and checks each (its
  `expect` lines; nothing left open, the player standing; the guide's step done and the next main step current; a save
  and load giving the same state), then saves its story point (`saves/library/story-<step>.sav`); the report:
  `logs/story-run.txt`. `--story-point <step> [profile <name>]` (a script's `story-point`) starts a game there, with a
  profile's lines on top (`tools/port/story/profiles.txt`). `src/port/story.cpp`, `src/port/script.cpp` (the
  `story-*` lines), `port/main.cpp`, `Port_ProblemBox` (`src/port/watchdog.cpp`: a story point that can't be loaded
  says so). The path so far: M01-M03 (Edur's talk; the road, the ambush and the dream; Oriana's hut), the steps
  Eternal Chaos wrote for the game's opening (they pass here unchanged).
- [x] **M17. Fast story runs** (`ee8480d`): each step at turbo 16 with the skip tool, its checks at turbo 16; `slow`
  at the game's speed, to watch. Linux: M01-M03 pass in 221 s of game time (294 s slow), about 4 s on the clock.
  **Found on Windows (Jeremy):** M02 failed: the program's turbo loop stepped the script with the frame's first
  state, so the 5 retraces on the map between the battle and Oriana's talk were never seen at turbo 16. The loop now
  gives the script each retrace's state (`port/main.cpp`), as the Linux check always did (Eternal Chaos has it too).
- [x] **M18. Check everything** (`0ba29c8`; `docs/CHECK_EVERYTHING.md`). `--check-everything`, `check-everything.bat`
  (the repo's root) or the N64 Editor's File > Check everything: the data check, the list's scripts, the story run and
  the recorded sounds' SHA-1s, one after another, each a run of the exe; one report (`logs/check-everything.txt`).
  `src/port/check_all.cpp`, `port/main.cpp` (`RunSelf`, `ExePath`: SDL's processes), `tools/port/linux_check/main.cpp`
  (`check --check-everything <exeDir>`), `.gitattributes` (`*.bat` CRLF). Ship Of Amann's list
  (`tools/port/check/everything.txt`): every repo script that passes on Linux (93; not the `dialogue-shots-*`), about
  two hours on Windows; five sounds (`menus`' differs between Windows and Linux: not listed). Q46b's crash box isn't
  shown in a `--script` run (the run would wait for it): the report, the log and the exit code say it.
- [x] **M20. Story steps recorded by playing** (`58463ff`; `docs/STORY_RUN.md`). F4 (or `--story-point <step>
  --record-steps`, the editor's Record, a script's `record-steps start|stop`) writes what is then played as a step's
  lines (`logs/recorded-step.txt`): the walk as `walk-to` points, talks, answers, doors, fights, region changes, the
  story flags set. `src/port/record_steps.cpp`; hooks in `src/engine/Controller.cpp` (each read), `GameTrek.cpp` (the
  note on the map), `ObjectJumpTables.cpp` (`run_voxelFuncs0`: uses and talks), `src/port/tools.cpp` (warps,
  `Port_ToolsDialogueHighlight`). Script `record-steps`. (Taken from before its M24: no text-table marks.)
- [x] **M25. Screenshots compared with approved copies** (`dc632a7`; `docs/SCREENSHOTS.md`). A script's named shot
  against `screens/approved/<name>.png`: same / CHANGED / size / new in `screens/compare.txt`, a difference picture in
  `screens/changed/`; flagged, not a failure. `--approve-screens <name>... | all` (the editor's File > Screenshots).
  Nothing else in `screens/` is touched. `src/port/screenshot.cpp`; the data check's section (4 checks, made-up
  pictures): 417.
- [x] **`--try <file>`** (`c08b142`): a set-up script (its `quit` lines left out), then the player plays on, on the
  scripts' throwaway pak. `tools/port/try/example.txt` (Eternal Chaos's `merge.txt` tries its own gameplay: not
  brought).
- The N64 Editor has windows for these (File > Story points, Check everything, Screenshots); its Ship Of Amann build
  greys them out for now (they were Eternal Chaos's alone).

## The test audit (2026-11-23)

What the tests cover, what they miss and a ranked list: `claude/SOA_TEST_AUDIT.md` (claude.ai project). Jeremy,
2026-11-23: items 1-3 together, then item 8 (the story path to M43). The tasks take the audit's item numbers.

- [x] **TA1. Tests for the nine fixed rows that had none** (finding 2). B38: a `static_assert` on `EnvPropBools`' 26
  entries (`src/world/globals/ZoneEngine.cpp`: the ROM's 25 stop the build). Data checks (`CheckAuditFixes`, each on
  made-up characters and fights, as `CheckSpellEnds`): B39 the Shadow merge raises Alaron's Shield skill
  (`ShadowMergeBoost`: 3 -> 8, the Shadow's), B55 Fire and Inferno Flasks on the Fire Elemental (`FlaskAttack`; its
  resistances from its entity row, as `CombatEntity::Init`: fire x0, nothing taken), B56 two holds (Wall of Bones and
  Web of Starlight: held after the first ends, free after the second), B69 Heal With Herbs (`HerbHeal`: with no
  Stamina the herb stays; rested, one is used; `HealingFunc2` has the same fix but always updates the pause menu's
  pack, which the data check can't give it). Scripts: `bug-b59` (Alaron's sword on a Fire Elemental, immune to physical
  blows: "Fire Elemental is unharmed.", since U40 "is immune: no damage."), `bug-b61` (Becan's shop refuses Trahern's Sword: "I do not want that item.";
  the sword and the gold stay), `bug-b62` (Goblin Camp (5, 3)'s trapped chest, Endurance 1, no Mechanic: "Alaron took
  0 damage!"). A tool for it: `expect popup-text <words> [timeout <n>]`, the walking message popup's text
  (`Port_ToolsPopupText`: `gGlobals.playerCharStruct.text_window`), as `expect text` reads the battle box. B65 (the
  throw marker's colour): `throw-target`'s shot, approved once on Windows (M25). Each new test fails without its fix
  (Linux: a build with the fixes taken back in copies of the files: the four checks and the three scripts FAILED; the
  `static_assert` stopped the build). `docs/BUGS.md`: the nine rows' script column.
- [x] **TA2. The dialogue tour's screenshot runs apart** (finding 4): the 35 `dialogue-shots-*` moved to
  `tools/port/tours/dialogue-shots/` (a README there). **Every script in `tools/port/scripts` is on check everything's
  list and passes**: the data check's section "M18 check everything's lists" fails a script that isn't on the list or
  a line naming no script, and a quick list whose scripts aren't all on the full list or whose `sound` lines differ (2
  checks: 423; not checked when the tools folder isn't found).
- [x] **TA3. A quick list for check everything** (finding 9): `tools/port/check/quick.txt` (the data check, the six
  scripts that record their sound, the 23 bug scripts and the five sounds: about 40 minutes on Windows);
  `--check-everything quick`, `check-everything.bat quick`, the Linux check's `check --check-everything <dir> quick`;
  any `tools/port/check/<name>.txt` the same way (`Port_CheckEverything`'s `list`). The report is the same file; its
  head says "(the quick list)" after the time (the editor's report reader takes the head's words after the comma, so
  it shows it too).
- TA1-TA3 were committed in `15a570d`, under the quest guide O19's title (the same working tree). **Windows (Jeremy,
  2026-11-23): the quick list passed but for the five sounds**, each with another SHA-1: the first Windows run of the
  list. Cause: a script's `screenshot` waits a retrace for its frame (2026-11-02), and in the Linux check, which draws
  nothing, it went on at once (kept so then for the recorded sounds' sake), so each shot put Windows a retrace behind
  Linux (new-game 5 shots, 5 retraces; `fight`'s battle then went another way). `src/port/script.cpp`: the next line
  waits the same retrace where nothing is drawn. With it the Linux check's five sounds equal Windows' byte for byte;
  the lists take those values (one set for both). `menus` still differs (its Controls page waits for a press).
  **B65:** `throw-target`'s shot approved on Windows (2026-11-23: the marker a dark green see-through cylinder, as the
  N64's; magenta would tint it pink). Check everything's report lists a script's screenshots CHANGED from their
  approved copies under its row and counts them in the summary (the row stays ok: flagged, not a failure), so a
  changed shot is seen (`src/port/check_all.cpp` `KeepLog`); `throw-target` is on the quick list too.

- [x] **TA8. The story path to M43** (finding 5; 2026-11-24, Jeremy: warps, "test the story not the fights"). The
  story tour's six scripts made into 42 steps of `tools/port/story/main.txt` (45 with M01-M03), from a new game to
  M43; the run passes them all on Linux (2,136 s of game time, about 63 s on the clock; `slow` 2,225 s, the same story
  flags). The setup adds `battles off`. What the steps needed beyond the tour's lines (in the steps' comments): M05
  waits for its talk (the warp's fall rescue comes first); M11 ends on firm ground; M18 walks off its trigger's spot
  (a load put the player 0.4 away); M21-keeper turns wandering battles off again after its three parties; M23's talk
  runs straight into M24's voyage (one step, M24); M41's talk into M42's battle (one step, M42); M09, M27 and M30 go on
  to the place that sets the flag their next guide step needs; Shamsuk is `M33-shamsuk` (M34 needs the desert gate's
  477). Tools: a step's `compare-ignore <prefix>...` (`src/port/story.cpp`); the state compare (`src/port/state_dump.cpp`)
  allows the weather when the part of the day changed (the game rolls it again then: `World::SeveralTimeFuncs`; a
  computed flag counts when its rule reads only the calendar's and the weather's flags, `FollowsClock`), an empty
  bench slot filled by a party member's mirror (a companion who joined since the last load), and 0.1 of drift in x and
  z (a load's settle on a slope: 0.05 in the sewer). **Found:** the Shadow merge's +5 protection isn't saved (the
  original's; M42 ignores `member0.exp` until decided); the quest guide has no main step after the goblin chief, after
  Niesen's inn talk and after Shamsuk, and shows M30 before M28 after the voyage back (`docs/STORY_RUN.md`).
- [x] **TA5. The tracker mirror's Test column** (finding 3; 2026-11-24): `docs/BUGS.md`'s "Script" column is "Test":
  the script or data check for every closed row, a dash and the reason where there is nothing to test (moved, not a
  bug, left as shipped, moot on PC, open, future, idea). Four fixed rows have no test found: B57 (prices held at
  65,535), B74 (the freed wanderer list), B83 (a library book's callback), B84 (the eighth script camera).
- [x] **TA9. The sweep's tools over the scripts** (2026-11-24, no repo change): an AddressSanitizer build (the 97
  scripts, the 45-step story run, the data check): only S-06's harmless sized delete (`GuiAnimationManager`, as
  before); poisoned frees (a freed game-heap block filled with 0xA5): the 97 scripts and the story run pass, with the
  same six sounds and the same story flags; a `-O2 -Wall -Wextra` build: nothing to fix (the decompiled code's
  patterns: `g = RSPFUNC6(g)`'s double assignment, unreachable 64-bit casts marked A3, lzo's self-check, a switch with
  no default whose callers pass 0 or 1).
- [x] **TA10. Tests for the last four fixed rows** (2026-11-24, TA5's list; Jeremy: "more work is a good thing").
  **B57** `bug-b57`: a new game's Alaron (barter 0.40 at both keepers: the price x1.4) buys STTE04's Bow of Accuracy
  (Terminor (3, 3), marked 100,000) and Tamberlain's Boots of Speed (Terminor (7, 1), 125,000) with 100,000 gold each
  and keeps 34,465 (65,535 paid). **B74** a data check (`CheckAuditFixes`, "B74"): a wanderer list of four made and
  freed (`FreeWanderHead`), the same room taken again and filled as an active wanderer of cell 7 with no actor, then
  cell 7's wanderers freed as a battle's end does (`FreeWandererFromZone`): the new owner's data left alone, no list
  kept. **B83** `bug-b83`: Ugarit (9, 9)'s book (dialogue 1208, object 2), "Return this Book" (its contents' last
  answer), back on the map with its flag 503 set; under **`heap-poison on|off`**, a new script line
  (`include/port/game_heap.h` `Port_SetHeapPoison`, `src/engine/Heap.cpp` `N64HeapFree`; `AMANN_HEAP_POISON=1` from
  the start): every block the game frees is filled with 0xA5, so code that reads freed memory crashes every run, not
  only when the heap happens to reuse the block (TA9's poisoned frees as a switch; its own data check in "A4 M5 heap
  guard"). **B84** `bug-b84`: Baird's scene (Overworld (18, 26), dialogue 1194 at its object 2) twice, the second and
  the third first answers, each pressed through to the map. **Each fails without its fix** (Linux, builds with the
  fix taken back in copies of the files): `bug-b57` paid 48,249 and 17,713 (26,213 for both with only `GetGoldPrice`'s
  hold taken back); B74 "THE OLD POINTER KEPT, count 4; the room was taken again, FREED AS A WANDERER"; `bug-b83` a
  segfault in `get_map_referencepoint` from `DialogCallbackC` (without `heap-poison` the old code got through: the
  freed map was still intact); `bug-b84` "AllocScriptCamera: No Free Cameras!". `docs/BUGS.md`: the four rows' Test
  column (no fixed row is left without a test); the three scripts on both lists. 445 checks (two new). Found on the
  way: "Return this Book" sets 503 (the dialogue tour's DL-03 and `DialogueActors.cpp`'s comment said unsets).
- [x] **TA8b. The optional steps on the story path** (2026-11-24, item 8's "then the optional steps"; Jeremy: the
  four tasks back to back). M16 and every O step but O07 (on the main path: `yeraza-dinner`) as **side steps**:
  `step <id> side` (`src/port/story.cpp`) plays from the point of the main step before it (the side steps between
  passed over), gets every check a step gets and a point of its own, and the run then loads that main step's point
  again: nothing a side step does reaches the main path, and its lines don't count in the main steps' path hashes. 19
  side steps after the main step that first allows each (`docs/STORY_RUN.md`, "The path so far"); 66 steps pass on
  Linux (2,673 s of game time, about 80 s; `slow` 2,704 s). What they needed, in their comments: talks that start by
  themselves at the warp (no `dialogue` line), the warp's height in interiors and the bog, `roll 1` and a Troubadour
  for Tamberlain's two skill checks (O11, O12), `answer last` for Shamsuk's journal (its seasons are a Loremaster
  roll), the skip tool on before a fight. **Found:** `M21-keeper` met its three parties by walking into them, which
  after a side step's load missed (they had wandered elsewhere): `fight <object>` for each now, and no more `battles
  on`. M30a's compare failed where the clock passed into the night between its dump and its load: computed flags
  that read the part of the day and a story flag (5006, 5022, 5255, 5378) weren't allowed; `src/port/state_dump.cpp`
  `ClockOrSame` allows a computed flag whose inputs are calendar flags or the same in both, one calendar flag at
  least having moved. V5's step labels went by `main`, so M16 (optional with a main id) read "O-84" and `story-run
  from M16` found no step: `Port_GuideLabel` by the id; the data check's guide section checks every label names its
  step (it fails with the old code).
- [x] **TA7. Check everything for the release build** (2026-11-24, finding 8): `check-everything.bat [<folder>]
  [quick|<list>]`: a folder under `build\` (`release`) runs that build's exe, its report and logs in that folder; a
  folder other than dev44 has its screenshots compared with dev44's approved copies (new and newer ones copied).
  `tools/port/package.ps1` warns when the build hasn't passed the full list since its exe was built. README ("A build
  for testers") and `docs/CHECK_EVERYTHING.md`. `build\release`'s exe (2026-11-07) predates check everything: build
  it again first.
- [x] **TA6. One frame loop and one way in for the program and the Linux check** (2026-11-24, finding 1).
  `src/port/run_frame.cpp` (`include/port/run_frame.h`): `Port_RunFrame`, one frame as both run it: its retraces
  (`Port_FrameRetraces`: the turbo, or the conversation skip's 8), the script or lead-in stepped before each one with
  the state the retrace before left, the draw skipped but for the last (the program's hooks: the draw, a script's
  `render` height; the Linux check's: its log of the states), then the watchdog's beat. The Linux check now steps in the
  program's frames (it stepped one retrace at a time). `src/port/launch.cpp` (`include/port/launch.h`): what the
  switches start, from `port/main.cpp`: each lead-in's lines and name (`--story-point` with `--record-steps`, `--try`,
  `--play-here`, `--load-save`), the throwaway paks, the start-up box, `--load-save`'s file, `--story-run`'s script;
  the Linux check takes the same switches (`check --story-point|--try|--load-save|--play-here <frames> <dir> ...`).
  The data check's new section "the way in" (3 checks: 448) tests each switch. **Each catches its bug of 2026-11-23**
  (Linux, throwaway builds): with `--load-save` left out of the throwaway paks, the paks' check fails; with the turbo
  loop's frame-first state, the Linux check's fast story run fails at M02, as Windows did. The 100 scripts and the
  five sounds unchanged, the story run's 66 steps the same (2,673 s). `port/main.cpp`: syntax-checked on Linux only.

## HD pictures (2026-11-23)

Jeremy is redrawing the UI and the fonts himself at 4 times the size, in the same look (the plan:
`claude/UI_HD_PLAN.md` in the claude.ai project). The port's part: a mod's picture can be k times the original's size
and is drawn into the original's place. The format and the rules: `docs/formats/borg8-image.md`, "HD pictures".

### Tasks
- [x] **HD1. The factor, the draw, the font measure** (built 2026-11-23, Linux: 430 checks, was 421). The header's
  unused word at 0x06 is the factor (`Borg8_PortScale`, `include/borg/borg8.h`); `convert_b8.cpp` sizes the pixels by
  it; `N64BorgImageDraw` (`src/borg/Image.cpp`) gives an HD picture to `Port_Image2DDrawHD`
  (`src/port/image2d_sharp.cpp`: the sharp draw's blocks, now `DrawBlocks`, shared); smooth by default
  (`Port_Image2DHDFilterFor`; `AMANN_HD_FILTER=crisp`); `Font::SetupBorg8` measures an HD sheet by its non-zero
  pixels (`PortMeasureHDSheet`). Data check section "HD pictures" (`port/check_gfx.cpp`, 9 checks).
  **Checked on Linux with throwaways:** every picture of the ROM but the sky's gradients and the one 4-bit one (551)
  as an HD file at factor 4, loaded as a mod's: all 97 scripts pass, the walker finds nothing, the six recorded
  sounds equal a build of HEAD's; again with the pictures enlarged by a filter (RGBA32 and IA8), ten scripts.
  **For Windows:** `build/dev44/mods-test/hd-test.o2r` (git-ignored; that second set): copied into `mods`, the game
  should look the same but smoother (letters, portraits, pages), nothing moved or missing.
- [x] **HD3. 2D FILTER: UPSCALED, the new default** (Jeremy, 2026-11-23, after seeing HD1's test mod: "it does look
  a lot better ... a little blurry but that is better than really broken pixel"; built the same day, Linux: 440
  checks). Every picture of the original's is enlarged 4 times by a filter when it is first drawn and then drawn as an
  HD picture is, so the whole 2D looks redrawn before any art exists, and a mod's HD picture replaces one at a time.
  - **The filter** (`include/port/upscale.h`, `src/port/upscale.cpp`, plain C++): bicubic, then ("clean", the
    default) the alpha's hard edges steepened (lettering, outlines, cut-outs; a slow ramp such as a shadow is left)
    and, for full-colour pictures, an unsharp mask. A see-through pixel takes its visible neighbours' colour first
    (no dark fringe). Picked by eye from three on the title's pictures (soft, clean, a pixel-art scaler: the last
    broke the anti-aliased lettering): `build/dev44/claude-view/ui-hd/`. `AMANN_UPSCALER=soft` shows plain bicubic.
  - **The copies** (`src/port/image2d_sharp.cpp`): kept like the sharp mode's (by source; dropped when the source is
    freed or rewritten, or unused for 1800 retraces), IA16 for the white pictures the game tints, RGBA32 for the
    rest; drawn by `DrawBlocks`. A font sheet is enlarged a cell at a time (`Port_Image2DSetGrid`, told by
    `Font::LoadFace`). Smooth as before: the sky (untagged), photos (the pause snapshot, the save slot's picture),
    a picture over 1024 wide. A full page takes 0.07 s to enlarge (0.2 s in a debug build), once.
  - **The setting:** `PORT_2D_UPSCALED` (3), the default (`kPortImage2DDefault`; a config that already has
    `gAmann2DFilter` keeps its own value: Jeremy's had 2, crisp). The options line goes UPSCALED, CRISP, SMOOTH with
    Right and back with Left (`Port_Image2DOptionDir`); its help "UPSCALED 4X, CRISP PIXELS, N64 BLUR". The F2 panel
    lists it. Script `menus` follows the three choices; `filter-2d upscaled`.
  - **Checks:** the data check's section "2D filter: upscaled" (10). All 97 scripts pass with it as the default,
    the walker finds nothing, the recorded sounds equal a build of HEAD's.
- [ ] **HD2.** The same in Eternal Chaos (HD1 and HD3).
- [ ] The editor's export and import of pictures (its own repo).
