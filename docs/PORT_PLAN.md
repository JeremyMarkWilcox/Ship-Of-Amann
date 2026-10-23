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

- [ ] **T1. Retire the N64 build**
- [ ] **T2. Compile out the matching tricks**
- [ ] **T3. Add libultraship and open a window**
- [ ] **T4. Switch to libultraship's libultra headers; first game files compile**
- [ ] **T5. Compile all of `src/`**
- [ ] **T6. Define the missing data**
- [ ] **T7. Map or stub the Nintendo library calls; link**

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

## After A2

A3 (data) starts with reading the player's ROM, checking its SHA-1, and converting one simple asset type
(Borg 8 images) from its file layout (big-endian, 32-bit offsets) into the runtime struct. Its task list
gets written when A2 is done.
