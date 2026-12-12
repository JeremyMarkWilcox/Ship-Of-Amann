# Compile log (stage A2)

What kinds of errors came up, how they were fixed, and what was left for later. One section per task.

## T2: compile out the matching tricks

**Macros** (uses left in place, the macros now expand to nothing):
- `include/typedefs.h`: `STACK_PAD(var)` (538 uses, each now an empty statement), `IN_REG(reg)`
  (33 uses left, e.g. `u32 x IN_REG("$3")` is now `u32 x`), `COMPILER_BARRIER()` (35 uses).
  No code refers to a `<name>_pad` array, so nothing depended on the padding existing.
- `include/include_rom.h`: `INCLUDE_ROM(sym, rom, size)` and `PARKED_ATTEMPT`. No function is parked:
  no `INCLUDE_ROM(`, `PARKED_ATTEMPT` or `// PARKED:` in `src/` (only the description in `src/README.md`).

**Removed:** 38 empty-asm hint lines (`__asm__("" ...)` / `__asm__ volatile("" ...)`), 28 `asm("$n")`
register bindings and 61 `register` keywords (every `register` in code was on a pinned local: 28 with
`asm("$n")`, 33 with `IN_REG("$n")`; the other uses of the word are in comments). Plus 2 empty asms inside
expressions or macros, handled by hand (below).

| File | hint lines | `asm("$n")` | `register` | other |
|---|---:|---:|---:|---|
| src/borg/Anim.cpp | 15 | 4 | 8 | asm removed from a statement expression |
| src/combat/Encounter.cpp | 1 | 0 | 2 | |
| src/combat/GameCombat.cpp | 0 | 0 | 2 | |
| src/combat/ai/Ai.cpp | 0 | 1 | 1 | |
| src/combat/ui/Gui.cpp | 0 | 1 | 1 | |
| src/combat/visuals/StatIndicator.cpp | 0 | 0 | 4 | |
| src/engine/Gfx.cpp | 0 | 3 | 3 | |
| src/engine/Heap.cpp | 0 | 0 | 3 | |
| src/game/GameStateFunnel.cpp | 0 | 0 | 4 | |
| src/game/GameTrek.cpp | 1 | 1 | 1 | |
| src/gameclasses/Entity.cpp | 0 | 0 | 1 | |
| src/gameclasses/ItemInstance.cpp | 0 | 3 | 3 | |
| src/gameclasses/Party.cpp | 0 | 0 | 3 | |
| src/lib/LZB.cpp | 0 | 1 | 1 | `M_OFF_HINT_ASM()` macro now empty |
| src/save/contpak/ContPakWidget.cpp | 0 | 0 | 1 | |
| src/ui/Font.cpp | 1 | 1 | 1 | |
| src/ui/menus/crafting/ArmorCraft.cpp | 0 | 0 | 1 | |
| src/ui/menus/crafting/PotionCraft.cpp | 0 | 0 | 6 | |
| src/ui/menus/party/BigAssMenu.cpp | 2 | 0 | 0 | |
| src/ui/menus/party/ItemDetail.cpp | 1 | 0 | 0 | |
| src/ui/menus/shops/InvShop.cpp | 2 | 0 | 1 | |
| src/ui/widgets/WidgetDebugBG.cpp | 3 | 1 | 1 | one of the 3 lines was inside a statement expression |
| src/world/Actor.cpp | 1 | 0 | 0 | |
| src/world/Clouds.cpp | 0 | 6 | 6 | |
| src/world/MiniMap.cpp | 8 | 3 | 3 | 5 of the lines were inside the `MOVE_TOWARD`/`MOVE_TOWARD2` macros |
| src/world/Sky.cpp | 0 | 0 | 1 | |
| src/world/ZoneEngine.cpp | 3 | 3 | 3 | |
| **Total** | **38** | **28** | **61** | |

**Expressions whose shape changed** (each has a `// PORT:` comment):
- `src/borg/Anim.cpp`: `({ tested = count; __asm__("" : "+r"(tested)); tested == 0; })` is now
  `({ tested = count; tested == 0; })`. Kept as a statement expression: `tested` is read later (`n = tested;`)
  on the path where `masked` is false, and the `||` still sets it only on that path.
- `src/ui/widgets/WidgetDebugBG.cpp`: the `DrawRectangle` argument `({ int b = bottom; __asm__(...); b; })`
  is now `({ int b = bottom; b; })`.
- `src/lib/LZB.cpp`: `#define M_OFF_HINT_ASM() __asm__("" : "+r"(m_off))` is now an empty macro, like the
  `M_OFF_HINT()` of the other two decompressors.
- `src/world/MiniMap.cpp`: `MOVE_TOWARD` ended with `__asm__ volatile ("");` after its block; with that
  line gone, the line before it lost its `\` continuation. Uses (`MOVE_TOWARD(...);`) are unchanged.

**Unusual / left for later.** Five asm statements are not compiler hints, so T2 left them as they are:
- Asm labels that give a declaration another symbol name (GCC 2.95 mangled names or splat labels, which
  won't exist on PC):
  - `src/combat/CombatEntity.cpp:33`: `u8 gSkillCheck_combat(s16) __asm__("gSkillCheck__Fs")`, the combat
    code's view of `gSkillCheck` with a `u8` return type (Party's declaration is wider).
  - `src/combat/ui/CombatScrollMenu.cpp:129`: `void BlendColorsW(u32, u32, Color32*, float)
    __asm__("BlendColors__FG7Color32T0P7Color32f")`, which calls `BlendColors(Color32, Color32, ...)`
    with each colour passed as a `u32` word. On x64 that only works by ABI coincidence.
  - `src/ui/menus/shops/Barter.cpp:51`: `extern const char sBarterGoldFormat[] __asm__("D_800D0800")`,
    the ROM's own `"%ld"` string (splat's label). Needs a real definition on PC.
- Data emitted into `.rodata` to keep later constants at their ROM addresses (no code refers to it):
  - `src/dialogue/Cinematic.cpp:285`: 8 zero bytes.
  - `src/engine/Gfx.cpp:35`: the strings "Normal Resolution", "High Resolution", "32 Bit Color"
    (the strings of `res_mode_string`, which is in `src/engine/globals/graphics.cpp`, a folder that isn't
    built yet). T6, which defines the missing data, will need the real definition.

## T3: libultraship and an empty window

**libultraship:** submodule at `libultraship/`, pinned to tag **`2.0.0.0`** (commit `c6ecfdb4`, 2026-08-15),
the latest tag. `port/main.cpp` opens a window titled "Ship Of Amann (DirectX 11)", runs empty frames and
exits with code 0 when the window is closed (checked with a WM_CLOSE: it exits in about 0.1 s and saves its config).

**Surprises:**
- **2.0.0.0 starts libultraship's "epoch 2" API, and no port uses it yet.** Ship of Harkinian, 2Ship,
  SpaghettiKart, Starship and Ghostship all build against the untagged `port-maintenance` branch (epoch 1),
  whose startup (`Ship::Context::CreateUninitializedInstance`, `GetRawInstance()`, ...) no longer exists.
  The CMake side follows the ports; `main.cpp` follows 2.0.0.0's own headers and `docs/migration/EPOCH-2.md`.
- **`Context::CreateDefaultInstance` can't start a `Fast3dWindow`.** The window needs `Config` and
  `ConsoleVariable` at Init, but the caller has to make the window before `CreateDefaultInstance` makes the
  `Config`. So `main.cpp` adds the same components in the same order by hand and passes each its dependencies.
- **The Context is never marked initialized** by `CreateInstance` or `CreateDefaultInstance`, and the GUI
  refuses to start without it ("Component 'Gui' requires dependency 'Context' to be initialized before use").
  `main.cpp` calls `context->Init()` (a no-op that sets the flag).
- **If startup throws, the exception never reaches `main`**: tearing down the half-built Context ends the
  process first (seen as exit code 1 in one run, an access violation in another), and nothing is logged.
  Worth remembering when a later task breaks startup: catch and print around the failing `Init()` to see it.
- **No asset archive is needed to start.** With no `.o2r`/`.otr` next to the executable, libultraship opens
  the executable's folder itself as a folder archive. (It indexes every file in that folder at startup.)
- **The window title gets the renderer's name appended** ("Ship Of Amann (DirectX 11)"): libultraship's
  DXGI backend builds it as `"<name> (<API>)"`. Changing that needs a libultraship change.
- **Debug builds on Windows open a separate console window**: libultraship's Logger frees the program's
  console and allocates a new one, so stdout/stderr go there, not to a pipe or CLion's run window. The log
  file is `logs/Ship Of Amann.log` next to the executable.
- **vcpkg location.** libultraship's auto-vcpkg uses `$VCPKG_ROOT` if set and runs `git pull` there. The
  Visual Studio developer environment (also CLion's Visual Studio toolchain) sets `VCPKG_ROOT` to Visual
  Studio's bundled, read-only vcpkg. `CMakeLists.txt` therefore defaults `VCPKG_ROOT` to `build/vcpkg`
  (git-ignored, shared by all build folders); `-DVCPKG_ROOT=...` overrides it.
- **Ninja needs `CMAKE_VS_PLATFORM_NAME`.** libultraship chooses the static vcpkg triplet
  (`x64-windows-static`) only when it is `x64`, and only the Visual Studio generator sets it. The ports
  set it to `x64` themselves; so does `CMakeLists.txt`.
- **`NOMINMAX`**: libultraship's headers include `<windows.h>`, whose `min`/`max` macros break `std::max`.
- **`F3DEX_GBI_2`** must be defined for code that builds display lists (`G_ENDDL` etc. differ per microcode);
  it matches libultraship's default `GBI_UCODE` and the game's F3DEX2.
- **Python 3** must be installed (CMake looks for it); the `cryptography`/`Pillow` packages in
  libultraship's `requirements.txt` are only needed with `ENABLE_SCRIPTING`, which is off.

**Warnings worth knowing about:**
- `port/main.cpp`: none.
- libultraship's own code: about 220 MSVC warnings, nearly all float/int and size_t narrowing
  (C4244 x134, C4267 x48). A few to keep in mind for later tasks: C4005 `GIMMCMD` redefined between
  `fast/lus_gbi.h` and `libultraship/libultra/gbi.h` (the game will include both), C4312 int-to-pointer in
  `gfx_opengl.cpp` (OpenGL backend only), C4834 ignored `[[nodiscard]]` in `ResourceManager.cpp`.
- vcpkg: SDL3's port warns that `SDL_UNIX_CONSOLE_BUILD` is unused (harmless).
- **Mixed MSVC versions don't link.** With two v143 toolsets installed (14.38 and 14.44 here), the Visual
  Studio generator's `-T v143` picked 14.38 while vcpkg built its libraries with 14.44, and spdlog failed
  to link (`__std_find_first_of_trivial_pos_1` unresolved). Use the newest toolset for both
  (`-T v143,version=14.44`); CLion/Ninja uses whatever `vcvars64` selects (the newest by default).

## T4: libultraship's libultra headers; the first game files compile

**Headers.** `include/typedefs.h` now includes `libultraship/libultra.h` (libultraship's umbrella for its
libultra headers: `types.h`, `os.h`, `message.h`, `thread.h`, `time.h`, `vi.h`, `sptask.h`, `gbi.h`, `gu.h`,
`abi.h`, `pfs.h`, ...; not the C++ engine headers in `libultraship/libultraship.h`). It errors out if
`F3DEX_GBI_2` isn't defined; the `aidyn` target defines it (PUBLIC, so `ship-of-amann` gets it too), with
`GAME_VERSION=VER_01_02_16` (US Rev 1, as the N64 build passed it) and `NOMINMAX`. Nintendo's `ultra64.h` used
to bring in the scheduler and audio library too, so `typedefs.h` includes the port stand-ins below the same
way. No `#include` in `src/` or `include/` refers to `../ultra/` or `<PR/...>` any more.

**Port headers** (`include/port/`, written from how the game uses each name, not from an SDK header):
- `sched.h` (replaced in A4): `OSScTask` with the game's `startTime`/`totalTime`; `OSScClient` and `OSSched`
  (the game never reads their fields, so they are our own small layouts); the messages
  `OS_SC_RETRACE_MSG`/`DONE_MSG`/`PRE_NMI_MSG`, the task flags `OS_SC_NEEDS_RDP`/`NEEDS_RSP`/`LAST_TASK`/
  `SWAPBUFFER`; `osCreateScheduler`, `osScAddClient`, `osScGetCmdQ`.
- `libaudio.h` (replaced in A6): `ALMicroTime`, `ALPan`, `ALLink`, `ALRawLoop`, `ALWaveTable` (raw samples
  only), `ALVoice` (just `pvoice`, which points at the game's own `PVoice_s` in `audio/SFX.h`),
  `ALVoiceConfig`, `ALPlayer`, `ALHeap`, `ALSynth` (`outputRate`), `ALGlobals`, `ALSynConfig`;
  `AL_RAW16_WAVE`, `AL_RAW8_WAVE`, `AL_FX_SMALLROOM`; the 13 `al*` calls the game makes.
  `ALSynConfig::dmaproc` is a `void*` because the game assigns `(void*)_amDmaNew`.
- `ucode.h` (defined as stubs in T7): `rspbootTextStart/End`, `gspF3DEX2_fifoTextStart/DataStart`,
  `aspMainTextStart/DataStart` (as `u8[]`), and the task sizes `SP_UCODE_SIZE`, `SP_UCODE_DATA_SIZE`,
  `SP_DRAM_STACK_SIZE8`, which libultraship doesn't define either.
- `os_internal.h` (stub in T7): `__osGetCurrFaultedThread`, the only `PR/os_internal.h` call (crash screen).

`src/audio/Audio.cpp` and `src/engine/Gfx.cpp` include `port/sched.h` and `port/ucode.h`;
`src/engine/crashInfo.cpp` includes `port/os_internal.h`.

**The `aidyn` library:** `src/lib/` CRC, CRCTable, Quicksort, String, StringDecrypt, LZ01, LZB and
`src/engine/` Random, Math. They compile with MSVC x64 (Ninja) with no errors; `ship-of-amann` links it
and still opens and closes its window. (Nothing calls into it yet, so no `aidyn` code is linked in.)

**Errors fixed, by kind** (113 errors in the first build, all from shared headers but two):
- *`MtxF` clash* (about 100): libultraship's `MtxF` (`fast/types.h`) is a union around `float mf[4][4]`;
  the game's was `typedef float MtxF[4][4]`, which is libultraship's `MtxF_t`. `engine/mathN64.h` drops its
  typedef and it and `Math.cpp` use `MtxF_t`.
- *GNU named variadic macro:* `Gsprintf(fmt, args...)` in `globals.h` is now `Gsprintf(...)` with
  `__VA_ARGS__` (same expansion).
- *`__typeof__`:* `ALLOCS`/`ALLOCL` in `engine/heapN64.h` use `std::remove_reference_t<decltype(x)>`.
- *String literal to `char*`:* `HeapAlloc`/`HeapFree` take `const char*` for the file name
  (`engine/heapN64.h`).
- *Macro clash:* `globals.h` `#undef`s libultraship's `RAND(x)` (from `gu.h`) before defining the game's
  `RAND`. (It was only a warning, and the game's already won; now it's explicit.)
- *`uintptr_t`:* `typedefs.h`'s fallback `typedef unsigned long uintptr_t` (32-bit on Windows) is gone;
  `<stdint.h>` provides it.
- *Pointers in 32-bit integers* (no compiler errors, found by searching the nine files):
  `memmove` (`String.cpp`) chose its copy direction from `(s32)` casts of the two pointers, now
  `uintptr_t`; `__lzo_ptr_linear`/`__lzo_align_gap` and the self test's alignment check (`LZ01.cpp`)
  use `uintptr_t` (only the low bits matter there, so the results are the same).

**For T5:**
- `MtxF` is still used in 8 files: `borg/borg2.h`, `borg/borg5.h`, `borg/n64Borg.h`, `borg/SceneData.h`,
  `src/borg/Anim.cpp`, `src/borg/Scene.cpp`, `src/combat/GameCombat.cpp`, `src/world/Actor.cpp`
  (rename to `MtxF_t`).
- `src/engine/Heap.cpp` must define `HeapAlloc`/`HeapFree` with `const char*`, or they become other
  overloads. The names are also Win32 API functions: a file that includes `<windows.h>` will clash.
- More GNU constructs: `CSprintf(x, args...)` in `combat/CombatStruct.h`; `__typeof__` in `borg/n64Borg.h`
  (`SetPointer`, which also adds a pointer from ROM data: A3) and `src/save/QuestData.cpp`.
- libultraship doesn't declare `osTvType`, `osViModeTable`, `osContSetCh` or `osSpTaskYield`, which other
  files use.
- `lib/stringN64.h` declares the game's own `strcpy`, `strcmp`, `memset`, `memmove`, ... with signatures
  different from the C library's (C++ overloads, fine so far), and also `sprintf(char*, char*, ...)` and
  `strlen(char*)`, which nothing defines: calls that pick those will fail to link.
- Warnings in shared headers: duplicate `#define`s in `borg/Borgindecies.h` (4, e.g. `BORG11_PrecussionHitF`)
  and `typedef struct X {...};` without a name in `ui/widgets/WidgetClipText.h` and `WorldMap.h` (C4091).

## T5: compile all of `src/`

### Batch 0: all files added, first error count

`aidyn` now builds every `.cpp` under `src/` except `src/**/globals/` (`file(GLOB_RECURSE ... CONFIGURE_DEPENDS)`
with `/globals/` filtered out): **232 files** (68 under `globals/` left for T6). No code changed.

First build with `ninja -k 0`: **117 files compile, 115 fail, 759 errors** (in 96 files; the rest of the
failing files fail on errors reported in shared headers). These are first-pass numbers: MSVC stops a file
after 100 errors (`Anim.cpp`, `Scene.cpp` hit that) and a file's first error often hides later ones, so
new errors will appear as each kind is fixed.

| Errors | Files | Kind |
|---:|---:|---|
| 190 | 5 | `MtxF` used as `float[4][4]` (the T4 rename, not yet done in these files) |
| 176 | 60 | string literal passed as `char*` (`sprintf`'s own declaration in `lib/stringN64.h`, `RomCopy::Copy`, widget constructors, ...) |
| 79 | 10 | libultra functions/variables libultraship doesn't declare (`osTvType`, `osViModeTable`, `osCreateThread`, `osStartThread`, `osVirtualToPhysical`, `osContStartQuery`, `osPfs*`, ...) |
| 36 | 1 | `OSContStatus` fields differ from libultraship's (`Controller.cpp`: `ok`, `err`, `port`, ...) |
| 34 | 1 | GNU named variadic macro `args...` (`CSprintf`, `combat/CombatStruct.h`) |
| 31 | 5 | integers and pointers passed as `OSMesg` (`osSendMesg(q, 1, ...)`; C++ won't convert them to `void*`) |
| 30 | 1 | `__typeof__` (`QuestData.cpp`'s `SET_PART`) |
| 26 | 10 | C library: `bzero`, `__builtin_memcpy` missing; `memset` ambiguous between the game's and the C library's; `memcpy` cascades |
| 18 | 7 | inline asm left after T2: `asm volatile (...)` hints spelled without underscores, plus the 5 non-hint asm statements T2 reported |
| 16 | 2 | statement expressions `({ ... })` (`CombatTextbox.cpp`, `WidgetDebugBG.cpp`) |
| 14 | 4 | matching stack-slot padding whose size goes negative with 8-byte pointers (`SLOT_PAD(x)`, `char slotPadding[64 - sizeof(...)]`) |
| 14 | 4 | multi-line string literals (a raw newline inside `"..."`, which GCC 2.95 accepted) |
| 14 | 1 | MSVC's traditional preprocessor: a macro argument that expands to several (`SET_COLOR(c, COLOR_X)`, `Party.cpp`) |
| 12 | 6 | game functions called before they are declared |
| 10 | 4 | GBI macros not found (`gSPSegment`, `gSPDisplayList`, `gSPVertex`) |
| 6 | 3 | case ranges `case a ... b:` |
| 4 | 2 | missing return value (`GuiAnimator*::vMethB`) |
| 3 | 1 | `gu` function signatures differ from libultraship's (`guNormalize`) |
| 2 | 1 | GCC bound member-function-pointer cast `((EquipFn)(this->*equip))(...)` (`Party.cpp`) |
| 44 | 11 | other: mostly follow-on syntax errors of the kinds above; also `int16_t[]`/`uint16_t*` sign mismatches (4), an implicit `void*` to `uint8_t*` (1), a `u16*` stored in an `OSMesg` (1) |

### Batch 1: conforming preprocessor

`/Zc:preprocessor` (MSVC's standard-conforming preprocessor) on the `aidyn` target only (PRIVATE;
libultraship and `ship-of-amann` keep the default). No code changed.
- Fixed: the 14 `SET_COLOR(c, COLOR_X)` errors (`Party.cpp`): a macro argument that expands to several
  is now passed on as several, as GCC did. 759 errors -> 748.
- Same kinds, new error codes: `CSprintf`'s `args...` is now C2608; multi-line strings inside a macro call
  (`Light.cpp`, `ZoneEngine.cpp`) are now C2816/C1903.
- New warning C5103 ("pasting ... does not result in a valid token", 55): from `CSprintf`'s `, ##args`
  (batch 2 replaces it) and a stray trailing `##` in `IDEntInd(n)` (`gameclasses/itemIDList.h`:
  `EntInd_##n##]`). The tokens stay apart, as with GCC, so `entityList[EntInd_X]` is unchanged; batch 2
  drops the stray `##`.

### Batch 2: shared headers

748 errors -> 298 (failing files 115 -> 64).
- **`MtxF` -> `MtxF_t`** (as in T4): 70 renames in 8 files (`borg/borg2.h`, `borg5.h`, `n64Borg.h`,
  `SceneData.h`, `Anim.cpp`, `Scene.cpp`, `GameCombat.cpp`, `Actor.cpp`). Same type (`float[4][4]`), so no
  struct's layout changed.
- **`HeapAlloc`/`HeapFree` -> `N64HeapAlloc`/`N64HeapFree`** (Win32 has functions of those names):
  `src/engine/Heap.cpp` (definitions, now `const char* file`) and `engine/heapN64.h` (declarations,
  `HALLOC`/`HFREE`).
- **The game's own string functions -> `N64*`:** `src/lib/String.cpp` defines its own `strcpy`, `strncpy`,
  `strcat`, `strncat`, `strcmp`, `strncmp`, `stricmp`, `strnicmp`, `memset`, `memmove`, `memcmp`. With the
  C library's visible, C++ chose between the two per call by argument type (string literals went to the
  C library's), and 7 `memset` calls were ambiguous. They don't all behave like the C library's:
  `strcmp`/`strncmp`/`stricmp` can return the opposite sign (they test "a is shorter" after stepping past
  the first difference: `strcmp("b", "ac")` is -1) and compare signed `char`; `strncat` pads to `n` with
  zeros. Two `strcmp` calls are sort comparators (spells, `CombatSkills.cpp`; shop items, `InvShop.cpp`).
  So all 11 are renamed `N64strcpy`, `N64strcmp`, `N64memset`, ... with every call (127 calls, plus the
  `CLEAR` and `STRCPYSafe` macros; 149 renames in 57 files), and take `const` where they only read.
  `uppercase`/`lowercase` keep their names (no clash).
- **C library declarations:** `lib/stringN64.h` no longer declares `sprintf(char*, char*, ...)`,
  `strlen(char*)` and `memcpy` itself; it includes `<stdio.h>` and `<string.h>`. libultra's `bzero` is an
  inline `memset(p, 0, n)` there. `__builtin_memcpy` -> `memcpy` (2: `WidgetCinematicText.cpp`, `Wander.cpp`).
- **GNU macros:** `CSprintf(x, ...)` with `__VA_OPT__(,) __VA_ARGS__` (`combat/CombatStruct.h`);
  `__typeof__` -> `std::remove_reference_t<decltype(...)>` in `SetPointer` (`borg/n64Borg.h`) and
  `SET_PART` (`QuestData.cpp`); the stray `##` in `IDEntInd` (`gameclasses/itemIDList.h`).
- **`include/port/os_extra.h`** (included from `typedefs.h`): 26 libultra calls/variables libultraship
  doesn't declare, from how the game uses them: `osTvType`, `osViModeTable`, `osGetMemSize`,
  `osInitialize`, `osUnmapTLBAll`, `osCreateThread`, `osStartThread`, `osSetThreadPri`, `osSpTaskYield`,
  `osVirtualToPhysical` (libultraship defines it, `os_vm.cpp`, but no header declares it), `osContSetCh`,
  `osContStartQuery`, `osContGetQuery`, and 9 `osPfs*` (Controller Pak files). `extern "C"`.

For T7: everything in `port/os_extra.h` except `osVirtualToPhysical` needs a definition.
For A3: `SetPointer` (`borg/n64Borg.h`, unused) adds `(uintptr_t)&x`, the address of the pointer variable,
not `x`; check against the ROM when A3 relocates Borg offsets.

### Batch 3: matching tricks T2 left

298 errors -> 266 (failing files 64 -> 56).
- **Empty asm hints spelled `asm volatile (...)`** (T2's search only matched `asm(` and `__asm__`): 4
  lines deleted (`AiInfo.cpp` x2, `Gfx.cpp`, `Font.cpp`).
- **The five non-hint asm statements T2 reported**, each with a `// PORT:` comment:
  - `CombatEntity.cpp`: the asm label for the combat code's `u8` view of `gSkillCheck` is now
    `static inline u8 gSkillCheck_combat(s16 v) { return (u8)gSkillCheck(v); }` (before the existing
    `#define`). `gSkillCheck` returns 1..22, so the byte holds the whole value, as the ROM's untrimmed use did.
  - `CombatScrollMenu.cpp`: the asm label `BlendColorsW` is now a wrapper that `memcpy`s each `u32` back
    into a `Color32` (the bytes `ColorArg` wrote) and calls `BlendColors`. `ColorArg` and the call are unchanged.
  - `Barter.cpp`: the ROM's `"%ld"` (an asm label) is now `static const char sBarterGoldFormat[] = "%ld";`.
  - `Cinematic.cpp`: the 8 zero bytes put into `.rodata` (only there to keep later constants at their
    ROM addresses) deleted, with their comment.
  - `Gfx.cpp`: the three resolution strings put into `.rodata` deleted, with their comment.
- **Matching stack-slot padding** (reserved the rest of the 64-byte stack slot the game's compiler gave a
  local; the sizes went negative with 8-byte pointers):
  - `SLOT_PAD(var)`, defined separately in 5 files (`CombatRadar.cpp`, `Controller.cpp`,
    `MemoryMaker.cpp`, `RomCopy.cpp`, `Portraits.cpp`), now expands to nothing; its 23 uses stay.
  - 42 hand-written pad arrays (`char slotPadding[64 - sizeof(x)]`, `textColorPad[64 - 8]`, ...) deleted, in
    18 files: `HPColor.cpp`, `crashInfo.cpp`, `Gameover.cpp`, `LZ01.cpp`, `TrapMenu.cpp`, `ArmorCraft.cpp`,
    `PotionCraft.cpp`, `OptionsMenu.cpp`, `ItemDetail.cpp`, `Barter.cpp`, `BarterConfirm.cpp`,
    `InvShopControl.cpp`, `SkillTrain.cpp`, `SpellTrain.cpp`, `StatTrain.cpp`, `Lensflare.cpp`,
    `ZoneEngine1.cpp`, and the `ErrPopup` macro (`ui/widgets/textPopup.h`).
  - Every one was a local in a function body (none in a struct or union, none in stored data), and none is
    read anywhere. `ColorArg`'s `u8 slot[64]` (`CombatScrollMenu.cpp`) stays as decided.

For T6: `Gfx.cpp` no longer writes the resolution strings; the real `res_mode_string` is in
`src/engine/globals/graphics.cpp`.
For later: `%ld`/`%lu` with 32-bit arguments are wrong where `long` is 64-bit (Linux), e.g. Barter's
`sprintf(..., "%ld", PARTY->Gold)`.

### Batch 4: GNU extensions

266 errors -> 194 (failing files 56 -> 47). Each change has a `// PORT:` comment.
- **Statement expressions `({ ... })`** (3; no others in the code):
  - `Anim.cpp`: `masked || ({ tested = count; tested == 0; })` -> `masked || (tested = count) == 0`
    (the `||` still sets `tested` only when `masked` is 0, and `tested` is read only on that path).
  - `WidgetDebugBG.cpp`: `({ int b = bottom; b; })` -> `(int)bottom`.
  - `CombatTextbox.cpp`: the base-class constructor got `&dims` and `&col`, the addresses of locals
    declared inside two statement expressions, which no longer exist when the constructor runs (it worked on
    the N64 because the stack wasn't reused yet). Now file-scope `static` copies with the same values
    (`sCombatTextboxDims`, `sCombatTextboxColor`); `WidgetCinematicText`'s constructor only reads them.
- **Case ranges `case a ... b:`** (5, in 3 switches) -> `if`s with the same bounds, on the same (promoted)
  value: `Encounter.cpp` (3 ranges: the switch was only those, now one `if`), `DialogNode.cpp` (a
  `default:` with an `if`), `ObjectJumpTables.cpp` (an `if` before the switch: that case returned, and case
  labels can't overlap).
- **Multi-line string literals** (7 raw newlines in 6 strings: `Globals.cpp`, `BorgMaps.cpp`,
  `Light.cpp`, `ZoneEngine.cpp` x3): each raw newline is now `\n`; the next line started at column 0, so the
  string's content is the same.
- **Zero-length arrays `[0]`:** none in `src/` or `include/` (the plan's estimate predates the decomp's
  cleanup).
- **Bound member-function pointer cast** (`Party.cpp`, `GetEquipError`): GCC's extension turned
  `(this->*equip)` into a plain function pointer called with `this` first,
  `((EquipFn)(this->*equip))(this, slot, ...)`; now the standard `(this->*equip)(slot, ...)`, the same
  call. The `EquipFn` typedef and its comment are gone. (2 errors; 194 -> 192.)

For T6: `src/world/globals/skyObjects.cpp` declares two arrays with no size (`gLensFlareData[]`,
`gCloudData[]`), which C++ rejects as definitions.
For T6: `itemtype_funcs[]` (`Party.cpp`, "in the data block") is a table of `Party` member-function
pointers, ended by type `0xFF`. It, and every other table of function pointers, must be defined with
the real functions, not zero placeholders: a zeroed table would make every equip fail silently.
Flag each such table found in T6 and ask before writing its values.

### Batch 5: libultraship API differences

192 errors -> 99 (failing files 47 -> 40).
- **GBI macros** (15 errors): libultraship (2.0.0.0, and `port-maintenance` too) has no plain `gSPSegment`,
  `gSPDisplayList` or `gSPVertex`, under any name or flag; it encodes them as `__gSPSegment`,
  `__gSPDisplayList`, `__gSPVertex` and leaves the plain names to the port. (SpaghettiKart and Ghostship
  make `gSPDisplayList`/`gSPVertex` functions in a `GBIMiddleware.cpp` that turn an asset path into a
  pointer, then call the `__` version.) New `include/port/gbi_extra.h` (from `typedefs.h`, after
  `libultra.h`): thin `#define` aliases to the `__` versions, so Fast3D gets libultraship's own encoding.
- **`OSContStatus`/`OSContPad`** (36 errors, all in `Controller.cpp`): the game reads the SDK's field
  `.errno`, but `errno` is a C library macro (`(*_errno())`) on MSVC; libultraship names the field
  `err_no`. 5 reads changed to `.err_no`.
- **`guNormalize`** (3 errors): libultraship's signature is the game's (`float*, float*, float*`); the
  errors came from the `MtxF` type and went away with batch 2. Nothing changed.
- **`OSMesg`** (31 errors): libultraship's `OSMesg` is a union (`data8`, `data16`, `data32`, `void* ptr`),
  not `void*`, so neither `(OSMesg)x` casts nor `NULL` work in C++, and libultraship's `OS_MESG_PTR(x)` is
  a C99 compound literal MSVC rejects in C++ (C4576). Every message now goes through `.ptr`, as on the N64:
  `MesgPtr(p)` / `MesgInt(n)` (in `port/os_extra.h`; integers through `uintptr_t`) for the 37 sends and
  task messages (`osSendMesg`, `osSetEventMesg`, `OSScTask::msg`), and the 5 receives that read the
  message now receive into an `OSMesg` and take `.ptr` (`Audio.cpp` x2, `App.cpp`, `Controller.cpp`,
  `RomCopy.cpp`). `RomCopy.cpp` received into a 4-byte `u32` through `(OSMesg*)&index`: with an 8-byte
  `OSMesg` that wrote 4 bytes past it on the stack; fixed by the same change. `CrashThread.cpp` already
  received into an `OSMesg` and doesn't read it. 45 edits in 7 files, each with a `// PORT:` note.

For A4: the scheduler, controller and crash code must send and read every message through `.ptr`
(`MesgPtr`/`MesgInt`), as the game now does. libultraship's `OSContPad` is larger than the N64's
(gyro and right-stick fields); the game only uses it as a local (`Controller::ReadInput`).
For A5: `gSPSegment`/`gSPDisplayList`/`gSPVertex` are aliases (`port/gbi_extra.h`); they become functions
if display lists or vertices come from archives by path.

### Batch 6: old C++

99 errors -> **0**: every `.cpp` in `src/` outside `globals/` now compiles, and `aidyn` builds.
- **String literals passed as `char*`** (79 errors): `const` added where the function only reads the text
  (each checked: it copies it, measures it, prints it or passes it on, never writes through it), declaration
  and definition: 26 functions. First the ones called with literals: `RomCopy::Copy` (file name),
  `crash_print`, `GameStateCrash`, `TextBox_Centered`, `TrekTextPopup`, `char_func_icon`,
  `Utilities::AddTextWidget`, `Controller::NewPakSave` (file name), `CinematicText::InsertPlayerName`
  (`find`), `WidgetInvShop::AddItem` (script name), and the constructors of `WidgetText`, `WidgetClipText`,
  `WidgetShadowText`, `WidgetChoiceDia` (both), `WidgetBlankFile` (and its member `str`, which it only
  reads); then what those pass the text to: `Utilities::AddTextWidget3`, `AddClipTextWidget`,
  `TextPopup_New`, `Font::GetWidth`/`GetHeight`/`GetWidthScaled`/`GetHeightScaled`,
  `Controller::EncodeString`, `CinematicText::StringEquals`, `combat_text_No_use`; plus 3 locals that point
  at literals (`Entity.cpp`, `CrashThread.cpp`). No `const_cast` was needed.
- **Functions used before they are declared** (12): 8 are declared in headers the file didn't include
  (`Wander.cpp`, `GameStateLib.cpp`: `game/game.h`; `App.cpp`: `game/game.h`, `game/title/titlesplash.h`,
  `save/contpak/ContPakInit.h`); 3 are defined later in the same file with no declaration anywhere, so they
  get one near the top (`DialogueMode.cpp`, `TitleFlycam.cpp`, `CVertMenus.cpp`).
- **Missing return values** (4, `GuiAnimator*::vMethB`): the original returned whatever was in `$v0`; the
  only caller (`GuiAnimation.h`) ignores the result. The U8/U16/S16 versions now `return *value` (what was in
  `$v0`: `vMethC`'s result), `GuiAnimatorL`'s returns 0.
- **Implicit pointer conversions C++ rejects** (4): `int16_t[]` <-> `uint16_t*` (`DollMenuPortraits.cpp`
  x2, `ChestDB.cpp`) and `void*` -> `u8*` (`BorgMain.cpp`): explicit casts to the pointer type the code
  already reads through (what GCC did implicitly), not a change of the variable's type.

For T7: `WidgetMenuWorldMap::WidgetMenuWorldMap()` is defined twice (an inline copy in `Calendar.cpp`, as the
original compiled it, and the real one in `WorldMap.cpp`; same body). The librarian keeps one (LNK4006).

### Batch 7: pointers in 32-bit integers

Still 0 errors. Found by MSVC's C4311/C4312 warnings (pointer to/from a narrower integer, level 1, so every
explicit cast shows up: 66 sites at the start), a search for writes through `*(u32*)&`/`*(int*)&` into
pointer fields, and a one-off build with C4244/C4267 raised to level 1 for 64-bit differences stored in 32
bits. (`aidyn` builds at MSVC's default `/W1`: CMake no longer adds `/W3`.)
- **Runtime pointer arithmetic through `u32`** -> `uintptr_t` (22 sites): `Audio.cpp` (voice address, 8-byte
  alignment), `Sfx.cpp`, `GridMap.cpp`, `App.cpp` (display-list size, now the difference of the full
  pointers), `Controller.cpp` (thread stack top), `Heap.cpp` (alignment checks, tag address), `RomCopy.cpp`
  (alignment), `crashInfo.cpp` (frame-buffer alignment), `Actor.cpp` x2, `ZoneEngine.cpp` (a `%08x` debug
  print, now the pointer's low 32 bits), `CODESIZE` (`globals.h`), `Globals.cpp` (`campAmbushTable`).
- **Runtime fields widened to `uintptr_t`:** `romcopy_struct::devAddr` (set from a pointer; libultraship's
  `osPiStartDma` takes a `uintptr_t`), `CrashSub::var0` (the crash thread's argument).
- **Borg loaders, width only:** `Anim.cpp`'s relocation of Borg 6 track targets (`int data` -> `intptr_t`;
  indices kept in pointer slots read as `(int)(intptr_t)`); `BorgMain.cpp`: indices in pointer slots
  `(s32)(intptr_t)` (4 sites), and three relocations that wrote a pointer field 4 bytes at a time
  (`*(int*)&channel->struct3`, `*(int*)&key->values` x2) or copied one as a 32-bit number
  (`*(u32*)&state->target`), now whole-pointer assignments; `map->unk0x3c` likewise.
- **Display-list helpers that filled `Gfx` words by hand** (none of them carries a pointer, but the encodings
  are now libultraship's): `Image.cpp` no longer redefines `gSPSetOtherMode` (libultraship's F3DEX2 one is the
  same layout); `gSPClearAllGeometryMode` -> `gSPLoadGeometryMode(pkt, 0)`, `gSPTextureOff` ->
  `gSPTexture(pkt, 0, 0, 0, 0, G_OFF)`, `gDPSetCombineWords` -> `gDPSetCombine` (the same words: checked
  against libultraship's F3DEX2 definitions, `BOWTIE_VAL` 0, `G_SETCOMBINE` 0xFC); `PlaneObj.cpp` no longer
  redefines `gSP1Triangle`, `Gfx.cpp` no longer defines its own `gDPScisFillRectangle` (both identical to
  libultraship's). No hand-written `words.w0`/`w1` is left in the game.
- **Left as they are:** 22 64-bit differences stored in `u32` that are lengths (display-list and audio-list
  sizes, LZO output lengths, ROM `end - start` sizes), and size_t lengths (`strlen`, `sizeof`) stored in
  small integers.

For A3 (`// PORT TODO (A3)` in the code; these still warn on purpose): the Borg loaders relocate offsets in
place in the file data, and some of the slots are 32-bit in the file, so a pointer can't fit:
`BorgMain.cpp` `Borg2` geometry (`map->unk0x3c[1]`, `sub[2]`, `entry[1]`: `int` slots; `vertcount`: a `u32`
that becomes the vertices' address) and `GameStates.cpp` (Borg 14: `s32` words 2 and 3, and the `HFREE` of
`header[2]`). The other relocated fields are declared as pointers, so the structs that hold them are already
larger than the file's records on 64-bit. Struct changed: `Borg6Struct1::borgInd` (`borg/borg6.h`)
`u32` -> `uintptr_t` (the file's Borg index, later overwritten with a pointer). `campAmbushTable` and the
other ROM tables are used as ROM addresses (`Globals.cpp`).
For A5: the display-list helpers above are libultraship's macros now (`Image.cpp`, `PlaneObj.cpp`, `Gfx.cpp`).
`MemCheck.cpp` computes the frame buffers' N64 RAM addresses (`// PORT TODO (A5)`).
For T7: `CODESIZE` (`globals.h`) subtracts the N64 linker symbols `clear_end` and `romMain`, which need
definitions (or a replacement) on PC.

### Batch 8: final build and warnings

Clean rebuild of `aidyn` (object files deleted first): **232 of 232 files compile, 0 errors**;
`ship-of-amann` links. No code changed in this batch.

Warnings left in the game's code (unique source lines; MSVC repeats a header's warning for every file that
includes it, which is why the raw counts were in the hundreds):

| Sites | Warning | What it is |
|---:|---|---|
| 8 | C4311/C4312 pointer truncation | the `// PORT TODO (A3)` lines of batch 7, on purpose |
| 8 | C4805 `u8 == true` | compares with 1, as GCC did (`Audio.cpp` x6, `TargetVisuals.cpp`, `MiniMap.cpp`) |
| 5 | C4005 macro redefined | `MIN`/`MAX` (`GameCombat.cpp`, `Ai.cpp`) and `SEGMENT_ADDR` (`Anim.cpp`) over libultraship's identical ones |
| 4 | C4005 macro redefined | `borg/Borgindecies.h` defines four names twice with different values (see below) |
| 3 | C4838 narrowing in braces | `-1` as a `0xFFFF`/`0xFF` list terminator (`Ids.cpp` x2, `SpellDB.cpp`) |
| 3 | C4091 typedef without a name | `typedef struct X {...};` (`WidgetClipText.h`, `WorldMap.h`, `compass.h`) |

`aidyn` compiles at MSVC's default `/W1` (CMake no longer adds `/W3`); a one-off build with the 64-bit
narrowing warnings raised (batch 7) found only lengths stored in 32 bits.

### T5 summary

| Batch | Kind | Errors fixed |
|---|---|---:|
| 1 | conforming preprocessor (`/Zc:preprocessor`, `aidyn` only) | 11 |
| 2 | shared headers: `MtxF_t`, `N64HeapAlloc`, the game's string functions as `N64*`, C library headers, GNU macros, `port/os_extra.h` | 450 |
| 3 | matching tricks T2 left (asm hints, the five asm statements, stack-slot padding) | 32 |
| 4 | GNU extensions (statement expressions, case ranges, multi-line strings, bound member-function pointer) | 74 |
| 5 | libultraship API (`port/gbi_extra.h`, `.err_no`, `OSMesg` through `.ptr`) | 93 |
| 6 | old C++ (`const` strings, declarations, returns, pointer conversions) | 99 |
| 7 | pointers in 32-bit integers (found by search; no compiler errors) | - |

Notes collected from the batches:
- **For A3:** the Borg loaders relocate offsets in place in the file data; five kinds of 32-bit file slots
  get pointers (`// PORT TODO (A3)`, `BorgMain.cpp`, `GameStates.cpp`); the structs with pointer fields are
  larger than the file's records on 64-bit; `Borg6Struct1::borgInd` widened to `uintptr_t`; `SetPointer`
  (`borg/n64Borg.h`, unused) adds `&x`, not `x`; ROM tables used as ROM addresses (`campAmbushTable`).
  `borg/Borgindecies.h` defines `BORG8_MiniMapGwerniaI07A`/`I07B`/`O09` and `BORG11_PrecussionHitF` twice with
  different values (the later wins, as with GCC; none is used yet): two assets share each name.
- **For A4:** the scheduler, controller and crash code must send and read messages through `.ptr`
  (`MesgPtr`/`MesgInt`); libultraship's `OSContPad` is larger than the N64's (only used as a local).
- **For A5:** `gSPSegment`/`gSPDisplayList`/`gSPVertex` are aliases (`port/gbi_extra.h`); the hand-built
  display-list helpers are libultraship's macros now; `MemCheck.cpp` computes N64 frame-buffer addresses.
- **For T6:** `res_mode_string` (`src/engine/globals/graphics.cpp`); two arrays with no size in
  `src/world/globals/skyObjects.cpp`; `itemtype_funcs[]` and every other table of function pointers must be
  defined with the real functions (flag each and ask before writing its values).
- **For T7:** everything in `port/os_extra.h` except `osVirtualToPhysical`, the `port/ucode.h` symbols,
  `__osGetCurrFaultedThread`, `osCreateScheduler`/`osScAddClient`/`osScGetCmdQ`, the `al*` calls; `CODESIZE`'s
  linker symbols `clear_end`/`romMain`; `WidgetMenuWorldMap`'s constructor is defined twice (identical).
- **For later:** `%ld`/`%lu` with 32-bit arguments are wrong where `long` is 64-bit (Linux).

## T6: define the missing data

### Batch 0: link every game object

`ship-of-amann` now links `aidyn` as a whole archive: `$<LINK_LIBRARY:WHOLE_ARCHIVE,aidyn>` (CMake),
which is `/WHOLEARCHIVE:aidyn.lib` with MSVC and `--whole-archive` with GNU ld, so every game object is
linked, not only those `main.cpp` reaches (none). `aidyn` stays a static library, so its include paths,
definitions and libultraship still reach `ship-of-amann`. No code changed.

Link: **600 unresolved symbols: 533 data (T6), 67 functions (T7)**
(classified by MSVC's mangled names, where `@@3`/`@@2` marks a variable; libultra's `extern "C"` names by
their declarations). The `globals/` files (batch 1) define part of the data.

**Data** (533):
- ordinary globals, by the system of the files that use them (468):
  - `audio` (7): `audioKeyEntryB_ARRAY_800ee9d0`, `audiokey_unk1`, `audiokey_unk2`, `audiokey_unk3`, `audiokey_unk4`, `gAudioManager`, `gDCMManager`
  - `borg` (34): `AnimCache`, `BorgListingPointer`, `borgFilesPointer`, `borgFlag`, `borgTotal`, `borg_count`, `borg_mem`, `fade_texture`, `gAniRandSeed`, `gAnimUnusedPointer`, `gAnimationLookatVec`, `gBlackLight`, `gBoneScratchMtx`, `gBorg7Rand`, `gBorg7TickAnimStarted`, `gBorg7TickStarted`, `gBorgBytes`, `gBorgHeaderSizes`, `gBorgpointers`, `gDefaultRenderModeDL`, `gLastTexture`, `gLightCameraPos`, `gLookAtLastSide`, `gRenderState`, `gRenderStateSent`, `gWhiteLight`, `queueHeadFreeFlag`, `queue_b_flag`, `sEndDL`, `sImageHScale`, `sImageVScale`, `sZeroVec`, `some_mtx`, `unused_matrix`
  - `combat` (61): `CombatCurrentEnt_Y`, `CombatMarkerVec2`, `CombatPlayerTurnFlag`, `DEX_steps`, `D_800ef6e0`, `D_800ef6e8`, `FLOAT_800f1de0`, `SHORT_800f1de4`, `STR_Steps`, `SpellVisuals`, `attackVisualVars`, `camera_PlayerData_A`, `camera_PlayerData_B`, `camera_PlayerData_flag`, `combatAI_commands`, `combatCameraFlag2`, `combatStatIndicatorDat`, `combat_gui_flag`, `combat_gui_incrementer`, `combat_gui_substruct`, `gAIScoreList`, `gCameraCombatStartFlag`, `gCombatCVertMenu`, `gCombatEndWaitTimer`, `gCombatGuiUnusedToggle`, `gCombatHideMarkers`, `gCombatItemSelections`, `gCombatMarkers`, `gCombatNeedsFree`, `gCombatNeedsInit`, `gCombatPortraitCount`, `gCombatPortraits`, `gCombatPosNow`, `gCombatPosOld`, `gCombatRadarBlips`, `gCombatSkillSelections`, `gCombatSpellMarker`, `gCombatStateTimer`, `gCombatTargetVisuals`, `gCombatTextboxSpeaker`, `gSceneLoadDelay`, `gSpellCastFade`, `gSpellVisualsActive`, `gWeaponArcHeight`, `gWeaponDir`, `gWeaponFlightPos`, `gWeaponFlightStep`, `gWeaponFlightTime`, `gWeaponPos`, `gWeaponScene`, `gWeaponSpin`, `gWeaponSpinStep`, `gWidgetCombatTextboxP`, `mapmarker_borg9`, `missle_ids`, `petrify_spells`, `sMarkerTempV3A`, `sMarkerTempV3B`, `sMarkerTempV3C`, `sMarkerTempV3D`, `throwing_ids`
  - `data` (8): `ArmorList`, `DialougEntList`, `chestdb`, `dailougEnt_info_array`, `dialouge_entity`, `gEntityExtras`, `items_with_borg5`, `lootList`
  - `debug` (3): `gN64PrintP`, `ofunc_value`, `show_debug_queue`
  - `dialogue` (23): `borg13_flag`, `borg_13_pointer`, `borg_short_list`, `cinematic_init_flag`, `cinematic_runtime`, `cinematic_skip_flag`, `dialoug_SFX`, `dialoug_chained`, `dialoug_next_gamestate`, `dialougemode_pointer`, `gCinematicPointers`, `gCinematicTextP`, `gDebugFlag`, `sCFadeCol`, `sCFadeFloat`, `sCFadeP`, `sCFadePs`, `sCFadeRuntime`, `sCFadeSpeed`, `sCFadeTally`, `sCFades16`, `unusedDialougToggle`, `whoDied_short`
  - `engine` (47): `C_down_hold`, `CauseStrings`, `D_down_hold`, `D_left_hold`, `D_right_hold`, `D_up_hold`, `HresMirror`, `L_hold`, `R_hold`, `Start_hold`, `Up_hold`, `VresMirror`, `Z_hold`, `appManager`, `appStack_mirror`, `borg_files`, `borg_listings`, `button_A_hold`, `button_B_hold`, `button_mirror`, `c_left_hold`, `c_right_hold`, `c_up_hold`, `cameraVec3Ptr`, `cameraVoxelPointer`, `camera_dat`, `crash_framebuffer`, `down_hold`, `gBoot`, `gContManager`, `gCrashFont`, `gCrashManager`, `gGfxManager`, `gMemCheckStruct`, `gMemMonitor`, `gMemoryMaker`, `gPartEmmiCollideA`, `gPartEmmiSpeedProp`, `gParticleEnvProps`, `gParticleVerts`, `gPlaneObjDlist`, `left_hold`, `pfs_charset`, `right_hold`, `romcopyManage`, `sRegionWarningFlag`, `sRegionWarningImage`
  - `game` (74): `N64LogoRot`, `OrphanedFuncArg`, `SkillCheckSteps`, `SplashLicence`, `SplashLogoModel`, `aspect_labels`, `campAmbushTable`, `campfireScenes`, `cheatStrings_pointer`, `cleardb_flag`, `commonstrings`, `copyrightText`, `creditsStarting`, `dark_storm_labels`, `dialoug_voxel_flagAs`, `encounterType_labels`, `eventflagArraySkills`, `eventflagArrayStats`, `fadeOutCount`, `flycam_counter`, `flycam_flag`, `gCinematicStartFrames`, `gCreditsWidget`, `gDelta`, `gFlycamBorg6P`, `gFlycamSceneP`, `gFlycamSequences`, `gLeavingTrek`, `gMemMakerFlag`, `gPauseLeaveNextFrame`, `gPauseLeaveNow`, `gPauseNextMenuState`, `gPauseNextTrekState`, `gSplashH2OTimer`, `gSplashTHQTimer`, `gTrekFadeInPending`, `gTrekFrames`, `gTrekUninitted`, `gZoneMemoryFreed`, `gamestateShortANDfeild`, `gamestateShortBitfeild`, `gametrek_flag1`, `ground_labels`, `h20LogoAlpha`, `humidity_labels`, `initdb_flag`, `intro_music_flag`, `intro_noop_flag`, `magic_school_labels`, `moon_phase_labels`, `n64LogoVec3`, `orphanedByte`, `precip_labels`, `sGlobalsFilename`, `sGlobalsFmt`, `sSplashCopyrightGray`, `sSplashCopyrightState`, `sSplashExpPak`, `sSplashExpPakAlpha`, `sSplashN64Alpha`, `sSplashN64state`, `sSplashTHQAlpha`, `some_gamestart_flag`, `some_screenfade_flag`, `splashscreen_clear_flag`, `splashscreen_exppakdatA`, `splashscreen_fadeTimer`, `splashscreen_load_flag`, `task_failure_labels`, `terrain_labels`, `timeofday_labels`, `titleSceen_load_flag`, `walking_labels`, `weekday_labels`
  - `gameclasses` (10): `D_800F1890`, `D_800F19F0`, `EXP_TNL`, `base_stat_cap`, `key_item_array_2`, `key_item_flags_1`, `key_item_flags_2`, `key_item_ids`, `modded_stat_cap`, `potion_prices`
  - `lib` (6): `__lzo_init_done`, `gCRCTableP`, `gQuicksortSeed`, `gQuicksortTempP`, `lzo_config_x`, `lzo_config_xn`
  - `save` (15): `LoadedGameSaveFlag`, `contCheckSwitch`, `contPakDat`, `contpak_widget`, `controller_romstring`, `gContPakDatTimer`, `gContPakGameState`, `gContPakNoSave`, `gContPakReturnState`, `gQuestdataSnapshot`, `gSaveEntity`, `gWeatherTemp`, `init_controller_data`, `init_controller_flag`, `sContPakBlank`
  - `ui` (39): `ArmorRecipies`, `ItemIconCount`, `ItemIcons`, `Portraits::screen_bottom`, `SchoolIconCount`, `SchoolIcons`, `SkillIconCount`, `SkillIcons`, `aspectIconCount`, `aspectIcons`, `creditsTheEndShown`, `exp_magic_price`, `exp_train_price`, `extraFontColors`, `gBarterFloat`, `gCurrentTrapVoxel`, `gHealerWidget`, `gItemSlotBorg8Indecies`, `gPauseFadeRestart`, `gSundail`, `gTheatreFlags`, `gWidgetHandlerFont`, `gold_magic_price`, `gold_train_price`, `iconDictSpellSymbol`, `iconDictSpellSymbolCount`, `pause_menu_borg8`, `potionRecipies`, `res_mode_string`, `scroll_floats`, `stat_EXP_price`, `supermenuclasses_count`, `supermenuclasses_pointer`, `textbox_alpha`, `textbox_bgAlpha`, `widget_control_buttons`, `widget_control_dat`, `widget_control_timer`, `worldMapPieces`
  - `world` (83): `EnvPropBools`, `FreeZoneEngineTimestamp`, `MapDataList_pointer`, `MinimapSec_dat_ARRAY_800edf0c`, `MinimapSec_dat_ARRAY_800ee508`, `MinimapSec_dat_ARRAY_800ee55c`, `MinimapSec_ehud`, `MinimapSec_erromon`, `ProcessPlayersTally`, `ProcessWeatherFlag`, `RangerIngredientFloat`, `VoxelChartVar`, `bss_tele_obj`, `enemyHostileFlag`, `gCloudBorg8`, `gCloudBorg8Base`, `gCloudCount`, `gCloudData`, `gCompass`, `gFreeActorsCooldown`, `gFreeZoneEngineTimer`, `gLensFlareData`, `gLensflare`, `gLoadedMapIndecies`, `gMinimapUnkVal`, `gMoonBorg8`, `gMoonObjP`, `gPlayerRenderTimer`, `gSkyObjectMoonIndex`, `gSkyobjectsCount`, `gSunObjP`, `gTransparentModels`, `gZoneMemCheckCooldown`, `handeZoneEngineTimestamp`, `initZoneTimestamp`, `lensflare_bss`, `light_count`, `loadgame_tp_obj`, `mapDataList_Barrow`, `mapDataList_Battlefeild`, `mapDataList_ChaosIsle`, `mapDataList_EhudTower`, `mapDataList_Erromon`, `mapDataList_GoblinCamp`, `mapDataList_GwerniaCastle`, `mapDataList_GwerniaInteriors`, `mapDataList_JundarInteriors`, `mapDataList_Lighthouse`, `mapDataList_MiscInteriors`, `mapDataList_Overworld`, `mapDataList_PortSaiid`, `mapDataList_RoogsCave`, `mapDataList_Terminor`, `mapDataList_Ugarit`, `mapDataList_Ugarit2`, `map_shorts`, `minimap_dats_2_Barrows`, `minimap_dats_2_Ehud`, `minimap_dats_2_Roog`, `minimap_sec_Barrows`, `minimap_sec_mageschool`, `minimap_sec_pointers`, `minimaps_Gwernia`, `moon_phase`, `no_ExpPak_memcheck_flag`, `only_TP_active`, `player_coords`, `retailTpFlag`, `sResetColorFlag`, `sSeasonPrecipChance`, `sSkyObjBss`, `sStormTimer`, `sTerrainPrecipChance`, `sTerrainPrecipScale`, `skyobjectStructs`, `skyobjects_borg8`, `some_borg5`, `teleportTimestamp`, `u32_ARRAY_800eec98`, `u32_ARRAY_800eee18`, `u32_ARRAY_800ef010`, `vec3_800f5210`, `voxel_counter`
  - `shared (several systems)` (58): `SpellList`, `Spell_error_labels`, `Stat_labels`, `TerrainPointer`, `UINT_800ed580`, `_balloon_flag`, `_bigw_flag`, `_flea_flag`, `camp_float_array`, `dialoug_active`, `dialoug_ended_to_state7`, `doubleGlobalTickerFlag`, `double_array_0`, `double_array_1`, `element_labels`, `engineZone_flag`, `entityList`, `equip_error_labels`, `fadeFloatMirror`, `font_face`, `font_pointer`, `gArmorDBp`, `gChestDBp`, `gCombatP`, `gDialogEntityDBp`, `gEntityDB`, `gExpPakFlag`, `gGlobals`, `gInTrek`, `gItemDBp`, `gLensFlarePos`, `gOptionsMenuContPak`, `gPartyPicker`, `gPopupWidget`, `gShopDBP`, `gSpellDBp`, `gTrekStateAfterFade`, `gWeaponsDB`, `gZoneAudioReload`, `gZoneEngineFreed`, `gameStates`, `itemID_array`, `newestJournal`, `no_TP_vec3`, `potion_names`, `price_strings`, `queue_struct_pointer`, `res_colormode`, `skill_strings`, `some_combat_flag_`, `struct_unk_`, `version_flag`, `voxelChart`, `voxelChartIndecies`, `voxelChartIndex`, `weaponList`, `weapon_strings`, `weapons_with_borg5`
- tables of function pointers (7; class D candidates): `gVoxelUseFuncs`, `gVoxelProxFuncs`, `gVoxelFuncs2`, `itemtype_funcs`, `gCombatStateFuncs`, `borg_funcs_a`, `borg_funcs_b`
- single function-pointer variables (7): `gChoiceDiaPrevFreeFunc`, `freeWidgetFunc`, `gContPakPrevFreeFunc`, `orphanedfuncPointer`, `d_func_A_pointer`, `d_func_B_pointer`, `d_func_C_pointer`
- N64 linker symbols for ROM positions (43; addresses in the ROM, not variables): `cinematic_titles`, `cinematic_titles_end`, `credits_ROM_START`, `credits_ROM_END`, `itemdetails_ROM_START`, `itemdetails_ROM_END`, `potiondetails_ROM_START`, `potiondetails_ROM_END`, `spelldetails_ROM_START`, `spelldetails_ROM_END`, `statdetails_ROM_START`, `statdetails_ROM_END`, `skilldetails_ROM_START`, `skilldetails_ROM_END`, `journal_ROM_START`, `journal_ROM_END`, `controller_ROM_START`, `controller_ROM_END`, `potionnames_ROM_START`, `potionnames_ROM_END`, `copyright_ROM_START`, `copyright_ROM_END`, `gamestatefunnel_rom`, `gamestatefunnel_rom_end`, `commonstrings_ROM_START`, `commonstrings_ROM_END`, `romMain`, `clear_end`, `cheatstrings_ROM_START`, `cheatstrings_ROM_END`, `cinematicTextTable_ROM_START`, `cinematicTextTable_ROM_END`, `cinematicText_ROM_START`, `weaponDBROM`, `spellDBROM`, `shopDBROM`, `itemDBRom`, `entityDBROM`, `armorDBROM`, `combatstrings_ROM_START`, `combatstrings_ROM_END`, `audiokey_ROM_START`, `audiokey_ROM_END`
- microcode symbols from `port/ucode.h` (6; stubs in T7, as that header says): `rspbootTextStart`, `rspbootTextEnd`, `gspF3DEX2_fifoTextStart`, `gspF3DEX2_fifoDataStart`, `aspMainTextStart`, `aspMainDataStart`
- libultra variables from `port/os_extra.h` (2; T7 with the rest of that header): `osTvType`, `osViModeTable`

**Functions** (67, T7):
- libultra (`os*`, `gu*`, `al*`, the scheduler) (52): `guMtxIdentF`, `guAlign`, `osSpTaskYield`, `osContSetCh`, `osAfterPreNMI`, `__osGetCurrFaultedThread`, `osCreateThread`, `osStartThread`, `guScale`, `guTranslate`, `osGetMemSize`, `osScAddClient`, `osContStartQuery`, `osContGetQuery`, `osPfsInitPak`, `osPfsIsPlug`, `osPfsRepairId`, `osPfsFreeBlocks`, `osPfsFileState`, `osPfsFindFile`, `osPfsAllocateFile`, `osPfsDeleteFile`, `osPfsReadWriteFile`, `osGbpakInit`, `osCreateScheduler`, `osInitialize`, `osUnmapTLBAll`, `osSetThreadPri`, `osScGetCmdQ`, `guNormalize`, `guAlignF`, `guMtxCatF`, `guRotateRPYF`, `guMtxXFMF`, `guMtxIdent`, `guPerspectiveF`, `guLookAtReflect`, `guMtxF2L`, `osAiSetFrequency`, `alInit`, `alClose`, `alHeapInit`, `alHeapAlloc`, `alSynAddPlayer`, `alSynRemovePlayer`, `alSynAllocVoice`, `alSynStopVoice`, `alSynStartVoiceParams`, `alSynSetPitch`, `alSynSetVol`, `alSynSetPan`, `alAudioFrame`
- other (15): `__cosf`, `__sinf`, `some_monsterparty_checker`, `some_ref_obj_lookup_func`, `_sqrtf`, `WidgetTrainShop::InitMenu`, `WidgetTrainShop::unk`, `WidgetTrainShop::Confirm`, `WidgetTrainShop::Purchase`, `WidgetTrainShop::GetGoldPrice`, `WidgetTrainShop::GetExpPrice`, `NOOP_800a2448`, `GuiAnimatorBlip::vMethB`, `GuiAnimatorCB::vMethB`, `decompress_LZB`. `__sinf`/`__cosf`/`_sqrtf` are libultra's math; the rest are game functions with no definition (`WidgetTrainShop`'s virtuals, two `vMethB`s, `NOOP_800a2448`, two `some_*` lookups) and a 5-argument `decompress_LZB` that differs from the 4-argument one `LZB.cpp` defines.

### Batches 1 and 2: the globals/ folders and placeholders (written by Claude, checked with g++ here; build in CLion to confirm)

**globals/ folders.** All 68 `src/**/globals/*.cpp` files are now built (the `/globals/` filter is gone from
CMakeLists.txt). No symbol is defined twice (checked by compiling every file and comparing symbol tables).
Four files needed fixes:
- `borg/globals/n64Borg.cpp`: `gBorgBytes` defined as `u8*`, declared `s8*` in `n64Borg.h` → `s8*`.
- `combat/globals/combat_CombatStruct.cpp`: three stray lines (the tail of a macro body) removed.
- `game/globals/eventFlag.cpp`: missing includes for `STAT_*` and `SKILL_*`.
- `world/globals/skyObjects.cpp`: `gLensFlareData[8]` and `gCloudData[56]`, sized from the N64 layout.
  `gCloudData` must get its real values (A3) before clouds run: `Clouds::Init` searches for `CloudTypeEND`.

**Placeholders (250 data symbols).**
- Declared in a `.cpp`: defined in that file where the `extern` was (it owns the data).
- Declared in a header: defined in `src/port/data_placeholders.cpp`, grouped by header.
- Every definition says why it's there: "zero-filled (bss) on the N64 too" (18), "TODO(A3): initial values
  from ROM 0x..." (220), or no known Rev 1 address (12: 6 judged zero, 6 TODO).
- Unsized arrays got a size from the N64 layout: gap to the next symbol in symbol_addrs.rev1.txt divided by
  the element's 32-bit size (measured with `g++ -m32 -malign-double`). These are upper bounds; A3 confirms.
- Values written now because they're known: `sEndDL = gsSPEndDisplayList()`; `Portraits::screen_bottom`
  (static member); the six single function-pointer variables start NULL (each is set before it's read).
- `romMain`, `clear_end`: N64 linker symbols, defined as dummies; only CODESIZE and Boot's MemoryCheck used them.

**ROM positions (46 symbols).** `*_ROM_START/_END`, `*DBROM`, `borg_files`, `borg_listings`, `chestdb`,
`dialouge_entity`, `campAmbushTable`, `cinematic_titles(_end)`, `gamestatefunnel_rom(_end)`, `shopDBROM`:
each `extern T name[];` became `static T* const name = ROM_PTR(T, name_OFFSET);` in the file that uses it.
The pointer's value is the plain ROM offset (`include/port/rom_offsets.h`); A4's `osPiStartDma` must read
the player's ROM file at that offset. END − START sizes work as before.

**Still undefined (data):**
- Class D, waiting for the ROM: `gCombatStateFuncs` (32 entries, 0x80 bytes; the code has
  `CombatStateFunc_0`..`_31` with 9, 10, 11, 15 and 25 missing, so some slots share a function) and
  `itemtype_funcs[]` (item type → Party equip member function, ends with type 0xFF). Their values must come
  from the ROM's function addresses, not guesses.
- Microcode symbols (`aspMain*`, `gspF3DEX2_fifo*`, `rspboot*`): T7 stubs.

## T7: link

Checked with g++ here (every file compiles; no undefined symbols except libultraship's own functions).

**The two function tables, from the US Rev 1 ROM** (`baserom.us.z64`, SHA-1 f80e135e…c688):
- `gCombatStateFuncs[32]` (GameCombat.cpp): `CombatStateFunc_0`..`_31`; states 9, 10, 11, 15 and 25 all use
  `CombatStateFunc_1`. `CombatStateFunc_30` was missing from CombatStruct.h; declared.
- `itemtype_funcs[]` (Party.cpp): types 5 armor, 6 shield, 7 weapon, 9/10/11/13/14/15/19 gear, 17 scroll,
  12 ring, then 0xFF. The entries point at free functions (`itemtype_armor(Party*, ...)`), not Party members,
  so `itemtype_func::func` is now a plain function pointer called with `this` first (party.h, GetEquipError).
  This replaces batch 4's member-pointer call, which could not have held these functions.

**Declarations and definitions that disagreed** (each now matches its declaration):
- `NOOP_800a2448()`: defined with an unused `void*`; the ROM's code is just `jr ra`.
- `some_monsterparty_checker`, `some_ref_obj_lookup_func`: `BCD`/`type` defined as `volatile int` (a matching
  trick), declared `u8`; now `u8`.
- `decompress_LZB`: the 5th parameter (`wrkmem`, unused) added to the definition.
- `WidgetMenuWorldMap::WidgetMenuWorldMap()`: Calendar.cpp's inline copy removed; WorldMap.cpp's kept.
- `WidgetTrainShop`'s six virtuals: pure (`= 0`); the ROM's vtable points them at `__pure_virtual`.
- `GuiAnimatorBlip::vMethB`, `GuiAnimatorCB::vMethB`: not inline any more (the vtables need a definition),
  and they return the value they store (the N64 returned vMethC's result from $v0).
- `__sinf`, `__cosf`, `_sqrtf`: declared `extern "C"` (glibc's math.h has functions with these names).

**New files:**
- `src/port/ultra_gu.cpp`: our own implementations of the libultra gu maths the game uses (identity,
  translate, scale, RPY rotation, align, perspective, look-at-reflect, matrix multiply and transform,
  normalize, float to 16.16 fixed point). libultraship declares these but doesn't define them. Checked
  against the documented libultra behaviour; written for this project (nothing copied).
- `src/port/ultra_stubs.cpp`: stand-ins for the rest, each printing its name once when first called.
  Grouped by the stage that replaces them: console and threads (A4), scheduler (A4; its bookkeeping is real),
  RSP and microcode symbols (A5/A6), controllers (A4), Controller Pak (A4; until then "no pak", so the game
  offers to continue without saving), audio (A6; the audio heap is real). `osTvType` is NTSC;
  `osGetMemSize` says 8 MB (Expansion Pak).

**Start-up crash, fixed.** The first linked build closed at once, before libultraship's logger started: the game's
`Heap.cpp` replaced the global `operator new`/`delete` with its N64 heap, which on PC captured every allocation in
the program (the C++ runtime's and libultraship's too, some before `main`). The replacement is now `#if 0`;
`new` uses the system allocator, HALLOC/HFREE still use the game heap. TODO(A4): decide whether HALLOC/HFREE move
to the system allocator too, and check nothing frees with one what the other allocated.

**Result:** `ship-of-amann.exe` links with the whole game and opens its window; closing it exits cleanly.
A2 is done.

# Stage A3: data

## D1–D3: the ROM, the game heap, the check mode

- **ROM** (`src/port/rom.cpp`, `include/port/rom.h`): found via `--rom`, else `baserom.us.z64` next to the exe or
  up to three folders above it, else the working folder. .z64/.v64/.n64 accepted (kept as .z64 in memory);
  SHA-1 checked (own SHA-1 code). Missing or wrong ROMs are explained to the player.
- **RomCopy** (`src/engine/RomCopy.cpp`): copies at once from the ROM image; type 0 returns slot 0 and `Cancel`
  finds the copy done. Sources are ROM offsets; cartridge addresses (0xB0000000 + offset) are accepted.
  No worker thread (Init only reserves its stack, as the N64 did).
- **Game heap** (`src/port/game_heap.cpp`): a 256 MB arena set up with the game's own `HeapInit`.
  Fix in `Heap.cpp`: `HEAP_MIN_BLOCK` is 32 on PC (16 on the N64) and every allocation is at least that big;
  a free block's two pointers are 8 bytes each here. With 16 the stress check crashed (checked on purpose).
- **CRASH** (`engine/crash.h`, `src/port/crash.cpp`): stops at once with its position and message (the N64 woke
  a crash thread that doesn't run on PC, so the game would have carried on). Six `#if DEBUGVER` message
  blocks in Particles.cpp and Physics.cpp are now built so those crashes say what happened.
- **Linux:** `stringN64.h` defines `bzero` only on Windows (glibc has it).
- **Check mode** (`ship-of-amann --check-data`, `port/check_data.cpp`): report in `logs/check-data.txt` next to
  the exe. 14 checks: ROM size, SHA-1 and name; RomCopy (header, Borg listing count 14,585, cartridge
  addresses, type 0, out-of-range read); heap (4,000 blocks, alignment, no overlaps, merge safety, everything
  freed); CRASH. All pass on Windows (0.6 s).

## D4: the data block

- `tools/port/gen_data_table.py` (with `tools/port/layouts.py`, libclang) lists every global from the N64 data
  block (0x800CCEB0–0x800E6660, ROM 0xCDAB0–0xE7260). For each one it reads the N64 layout (i386,
  `-malign-double`) and the PC layout (x86-64), and writes fill code to `include/port/data/<file>.inc`
  (28 files, each included by the .cpp that owns the globals). The numbers are read from the ROM at start-up,
  so the repo holds no game data.
- Result: 115 globals filled; 104 are zero in the ROM too and stay zero.
- Pointers: null; function pointers become `&Symbol`; text/void pointers point into the data image; known
  globals become `&global`; anything else becomes a slice buffer converted as its own type (the cinematic tables
  mix u32, u16 and float pairs). Display lists go through `Port_ConvertGfx`, which checks that no command holds a
  RAM address.
- Globals with no address of their own (found from the code): gWhiteLight/gBlackLight 0x800E4778/0x800E4788,
  D_800ef6e0/e8 0x800E0BB0/B8, gFlycamSequences 0x800E0A1C. TitleFlycam.cpp now reads the flycam table through
  its named fields.
- `src/port/data_image.cpp`: `Port_FillData` loads the image and runs the fillers. It is called in normal start-up
  right after the ROM loads, and by `--check-data`.
- Check mode, new "D4 data block" section (8 checks): filler count; EXP_TNL, the overworld map list, the item icons
  and the crash font compared with the ROM; the experience table rising level by level; the opening cinematic's
  four slices and the first fade record followed through their ROM pointers.
- Windows (MSVC 14.44, build/dev44): 22 passed, 0 failed; the window opens and closes normally.

## D5: the databases and the other tables read straight from the ROM

What each of the ~20 `ROMCOPYS` of a record needed on PC (the Borg ones in BorgMain.cpp are D6):

- **The eight databases** (characters and monsters, weapons, armor and shields, spells, gear, loot, shops,
  dialogue characters): nothing. Every `*_ROM` record struct holds only bytes, and the loaders already build
  their 16-bit fields from bytes (the ROM stores prices, gold and IDs low byte first). The check walks each
  table through the ROM by its own headers and record size: each ends where the next table starts (0-8 bytes
  of padding), which proves the record sizes.
- **String tables** (`RomString::Load`: common, copyright, Controller Pak, combat, cheats, credits, potion
  names and the five detail tables): the unpacked size and the string count are big-endian u16; swapped.
- **Cinematic captions** (`CinematicText`): the caption table is all u16 (swapped after the copy); each line's
  start and end times are swapped after unpacking.
- **Event flags** (`load_gamestateFunnel`) and **audio keys** (`load_audiokey`): these structs hold pointers
  (stored as 32-bit offsets), so the PC struct is bigger than the ROM record. The ROM bytes go to a scratch
  buffer and `src/port/rom_records.cpp` builds the PC struct: numbers swapped, the offsets moved to where the
  arrays are on PC (the game's own setGSF_pointers / set_pointer_offset still turn them into pointers).
  Both CRASH if the table doesn't have the expected shape (sizes, offsets inside the table).
- **Camp ambushes** (`load_camp_ambush`): the monster ID is a big-endian u16; swapped. The comment's ROM
  address was wrong (0x1FFE0C0, which is blank); the table is at 0x1FEE0C0, as `campAmbushTable_OFFSET` says.
- **Journal and theatre titles**: read byte by byte; nothing to convert.

**Unsigned char (fix for the whole game).** The N64 build used `-funsigned-char` (legacy/n64/scripts/eg291.sh,
"also in the original makefile"), so the game's code was matched with `char` 0..255. MSVC and GCC make it
signed. Found through the journal: it builds each entry's 2-byte length from two `char`s, and 15 of its 71
entries have a low byte of 0x80 or more; with signed char those lengths become 0xFFxx and the copy runs past
its 8 KB buffer. CMakeLists.txt now builds the game (`aidyn`) and the program with `/J` (MSVC) or
`-funsigned-char`; `rom_records.cpp` has a static_assert, and the check mode checks it too.

**Linux check harness** (Claude's test setup) is now in the repo: `tools/port/linux_check/` (main.cpp,
lus_stubs.cpp, build.sh). The session home is new each session, so the objects in `$HOME/objs` are rebuilt
with `build.sh` (in chunks of ~150 s); `build.sh --link` links and runs the check.

Check mode, two new sections (65 checks):
- "D5 databases": the eight tables' extents in the ROM; each database loaded through the game's own Init
  (counts per group, every name readable, every ID of the right type); known records: Alaron level 1, Wolf
  level 2, Fireball (damage 5, stamina 15), Dagger 50 and Broadsword 1125 gold, Leather Armor 80, Belt of
  Teleport 25500. Every record is listed in the report.
- "D5 text and tables": all 12 string tables (each fills its unpacked size exactly) and freed; the caption
  table (15 scenes, 82 lines) and every line unpacked through Sequence/LoadNextLine; the event flag table
  (5,627 flags, records and input lists equal to the ROM, flag 1 true); the audio key table (in range); the
  camp ambushes (270 entries, all known monsters); the journal (71 entries) and theatre titles (4); unsigned
  char; the databases freed back to where the heap started.
- Linux (g++ 11, -funsigned-char): 87 passed, 0 failed.

## D6: the asset pipeline

- **The listing is big-endian.** Its file count and every entry (type, compression, sizes, offset) are swapped in
  the four places that read them: `SetBorgListing`, `get_borg_listing_type`, `GetBorgItemInfo` and `getBorgItem`
  (`Port_SwapBorgListing`). Without this the game would have seen 0xE9380000 files.
- **The hook** (`include/port/borg_convert.h`, `src/port/borg_convert.cpp`): `Port_LoadBorgFile` replaces the three
  "allocate, then decompressBorg" blocks in `getBorgItem` (data apart from the header, shared and private; data
  after the header, shared and private). It unpacks the file through the game's `decompressBorg` into a scratch
  block, asks the type's converter for the PC size, allocates the header plus that size (zeroed), converts into
  place and frees the scratch block. The converter keeps offsets as offsets at their PC positions, so each type's
  func_a, func_b and free function work unchanged. A file a converter rejects stops with CRASH, naming the file
  and the reason, with nothing left allocated. Types without a converter yet load as before (N64 layout).
- **Converters** are registered per type in `src/port/borg_convert.cpp`, one file each in `src/port/borg/`. The
  first is **lights** (type 4, `convert_b4.cpp`): four big-endian floats, the Light pointer slot (always 0 in the
  ROM; InitBorgScene sets it), 4 left-over bytes; 24 bytes on the N64, a 32-byte Borg4Data on PC.
- **gBorgHeaderSizes[8] was wrong.** It used `BorgHSize` (header minus a pointer) but `Borg8Header` holds its data,
  so on PC every picture would have been unpacked 16 bytes past where the game reads it. Now `BorgHSize2`, as the
  ROM's own table (0x800E490C: 8,16,88,16,8,16,32,80,8,8,8,8,8,16,8) says. The check compares the table with the
  ROM's and with each header's `dat` position.
- **LZB packed sizes are rounded up to 8 bytes** with zeros (all 14,047 LZB files; 0-7 bytes). The unpacker reports
  "input not consumed" for most files; the game never looks at its result, so this is harmless.
- Borg files are only ever plain or LZB (no LZO); types 0, 10 and 14 have no files.
- Check-file helpers (`Line`, `Section`, `Check`, `Guarded`) are now in `port/check_report.h`, so the Borg checks
  live in their own file, `port/check_borg.cpp` (added to the program in CMakeLists.txt).

Check mode, three new sections (16 checks):
- "D6 Borg listing": 14,585 files; every entry read through the game's functions equals the ROM; every entry a
  used type, plain or LZB, inside the file area; out-of-range indices; the files and bytes per type; the header
  sizes (data where `dat` is; none smaller than the ROM's table).
- "D6 Borg files unpacked": all 14,585 files through `decompressBorg` with guard bytes (none overruns); every LZB
  file to exactly its listed size, using all its input but the zero padding; 68 MB in all.
- "D6 asset pipeline": the converted types; per converted type a sweep through `getBorgItem` (shared twice, freed
  twice; then a private copy), each file's data sanity-checked, no leaks (heap, the type's memory and count);
  a rejected file (a light cut to 20 bytes) stops with CRASH naming it and leaks nothing.
- Lights: all 507 files sane, shared, private, no leaks.
- Linux (g++ 11): 103 passed, 0 failed (1.4 s).
- The plan's converters are renumbered: lights moved into D6, so D7-D17 are the other eleven types and D18 the
  full sweep.

## D7: pictures (Borg type 8)

- **Converter** (`src/port/borg/convert_b8.cpp`): the 16-byte N64 header (u16 format, Width, Height, unk06; the
  palette and pixel offsets) becomes the 24-byte PC `Borg8Data`; both offsets move by 8; the palette and pixels
  are copied as they are. It rejects unknown formats, empty pictures, and pixels or a palette that don't fit in
  the file.
- **Why the pixels stay in N64 byte order:** Fast3D reads palettes and pixels big-endian (libultraship
  `src/fast/interpreter.cpp`, the TLUT load). The game's own CPU reads don't depend on byte order either:
  `Font::SetupBorg8` only compares whole pixels with a key pixel, and the sky reads `Color32` (four bytes, R G B A,
  the RGBA32 byte order).
- **The ROM's pictures:** 560 files: 275 IA8, 267 CI8, 16 RGBA32, 1 RGBA16, 1 I4 (no CI4). unk06 is always 0. The
  palette (CI8) is at 16 with the pixels right after it; otherwise the pixels are at 16, and the palette slot
  holds 16 anyway (`borg8_func_a` sets it to NULL). Files are padded to 8 bytes.
- **Found, not changed (original behaviour):** `Font::SetupBorg8` cuts a blank cell past its left edge, so its
  width ends at 0 or wraps to 0xFFFF: 5 cells in the main font (0x1C), 2 in the slim font (0x1D). It's the same on
  the N64 (`font.h` notes the L and R button characters are invisible), so it's a candidate for the bug-fix stage.
  (Two zero-width cells are probably those buttons.)

Check mode, in "D6 asset pipeline" (9 new checks):
- pictures: all 560 load (shared twice and freed; a private copy), each with the file's header, palette and
  pixels byte for byte at the right place, no palette pointer for non-palette formats; no leaks. The report
  lists the loads by format.
- the sweep's sanity checks now get the file unpacked as in the ROM, so lights compare their values too.
- font faces: each face of `font_face` (2, ended by a zero entry) loaded with `loadBorg8` and measured by the
  game's `Font::SetupBorg8`: 138 characters each, widths 1-12 (the report lists them), blank cells as above.
- Linux (g++ 11): 112 passed, 0 failed (1.4 s).

## D8: textures (Borg type 1)

- **Converter** (`src/port/borg/convert_b1.cpp`): the 24-byte N64 header becomes the 40-byte PC `Borg1Data` (three
  8-byte pointers); the offsets move by 16. It rejects unknown formats, sizes that aren't powers of two, pixels
  (all mipmap levels) or a palette that don't fit, and a display list (no texture in the ROM has one: `dList` is
  0 in all 2,183 files).
- **The pixels are stored TMEM-interleaved, and the converter un-swaps them.** The game loads a texture with one
  `gDPLoadBlock` and dxt 0 (`borganim_LoadTextureImage`), so the RDP doesn't swap odd rows while loading: the files
  have them swapped already (each 8 bytes' two 4-byte halves; RGBA32: each 16 bytes' two 8-byte halves).
  `moveBitmap16/32` show it (their "^ 2" on odd rows). Fast3D ignores dxt and reads plain rows
  (`Interpreter::GfxDpLoadBlock`), so odd rows would show scrambled. Measured on the ROM: un-swapping makes odd
  rows match their neighbours better in 1,247 textures and worse in none (833 are flat or noisy), for every format
  and mipmap level. Levels are sized as the game's own `GetBitmapSize` and `half` (rows at least 8 bytes).
  Chosen over teaching Fast3D about TMEM order (a libultraship change). **To confirm on screen in A5.**
- **`moveBitmap16` / `moveBitmap32`** (src/borg/Anim.cpp) now scroll plain rows (the odd-row "^ 2" removed).
- **Bytes keep their N64 order** (Fast3D reads pixels and palettes big-endian). The game's other CPU uses of
  texture pixels copy bytes or whole pixels (procedural copies, the combat damage digits).
- **Fix: a leak in the original.** `InitBorgTexture` copies the bitmap of a procedural RGBA16, IA16 or RGBA32
  texture, but `borg1_free` freed the copy only for the 16-bit ones: each of the 4 moving RGBA32 textures (files
  1941, 6134, 6842, 7761) leaked 4 KB per load. The check's leak test found it (4 x 3 loads x 4,104 bytes).
- The ROM's textures: 1,769 CI8, 137 RGBA16, 135 CI4, 62 IA8, 56 IA16, 12 RGBA32, 6 I4, 5 I8, 1 IA4; most have 5
  extra mipmap levels; 103 are moving (procedural) RGBA16, IA16 or RGBA32.

Check mode, in "D6 asset pipeline" (7 new checks):
- textures: all 2,183 load, share (103 are made private copies by `InitBorgTexture` itself, which the sweep now
  accepts), private copies, no leaks; each with the file's header, the file's palette, and the file's pixels once
  put back in TMEM order.
- the TMEM decision measured on every texture (as above): none rougher in plain row order.
- moving textures: all 103 scrolled one pixel by the game's `moveBitmap16/32` (every row, odd ones too, is the
  source row rotated), then swapped by `SwapMovingTexture`; freed again.
- Linux (g++ 11): 119 passed, 0 failed.

## D9: sound samples (Borg type 11)

- **Converter** (`src/port/borg/convert_b11.cpp`): the 16-byte N64 header (u32 flag, len, samples; the wave offset)
  becomes the 24-byte PC `Borg11Data`; the offset moves by 8. It rejects a flag without 0x10 or with neither or
  both of 8-bit and 16-bit, a length that isn't samples x bytes per sample, and wave data that doesn't fit.
- **The wave data keeps its N64 byte order.** The game never reads it: it gives the pointer to libaudio's
  synthesizer as an `AL_RAW16_WAVE` or `AL_RAW8_WAVE` (src/audio/Audio.cpp), which on the N64 the RSP read
  big-endian. libultraship has no synthesizer (only `abi.h`), so stage A6 writes one: **it must read 16-bit samples
  as big-endian; 8-bit samples are signed.** Kept as is rather than swapped now, so the format isn't fixed before
  the code that reads it exists (and `BORG11_16BE` stays true).
- The ROM's samples: 76 16-bit (flag 0x18), 73 8-bit (flag 0x14); the wave data always at 16, padded to 8 bytes.
  Measured: every 16-bit sample is smooth read big-endian (none little-endian); every 8-bit one is centred on 0.

Check mode, in "D6 asset pipeline" (5 new checks):
- samples: all 149 load, share, private copies, no leaks; each with the file's header and wave data at the right
  place; the byte order of the 16-bit ones measured (76 big-endian, 0 little-endian).
- Linux (g++ 11): 124 passed, 0 failed.

## D10: music (Borg type 12)

- **Converter** (`src/port/borg/convert_b12.cpp`): the file is laid out again, because two parts grow on PC:
  - N64: the 32-byte header, `instrument_count` 16-byte `dcmStruct2` entries (at 0x20), the channel data
    (`dataSize` bytes), then the instrument list (u32 Borg 11 file numbers), aligned to 4. The same in all 476 files.
  - PC: the 48-byte `Borg12Data`, 24-byte `dcmStruct2`s (an 8-byte `instrumentDat` pointer), the channel data
    copied as is, then the instrument list as 8-byte slots. The three offsets point at the PC parts.
  - It rejects 0 or more than 256 instruments, and entries, channel data or a list that don't fit.
- **The instrument list was a u32 array shared by numbers and pointers.** `borg12_func_a` read `instrumentsI[i]`
  (4 bytes apart) and wrote `intrumentsP[i]` (8 bytes apart on PC) into the same memory, so from the second
  instrument on it would have read numbers it had already overwritten. The list is now 8-byte slots holding the
  numbers, and `borg12_func_a` reads each number from its own slot (`src/borg/DCMModule.cpp`, one line).
- **The channel data needs no conversion.** The music player (`src/audio/DCM.cpp`) reads it byte by byte, and its
  16-bit pitch with `GetShortLE`, which builds it from two bytes.
- The ROM's music: 1 to 12 instruments (206 pieces have 1, 196 have 2), every instrument number a Borg 11 sample,
  `unk4` always 0, `instrumentDat` always 0 in the file.

Check mode, in "D6 asset pipeline" (5 new checks):
- music: all 476 load (each loading its instruments through `loadBorg11`), share, private copies, and free with
  their instruments, no leaks; each with the file's header, entries and channel data, and each instrument the
  loaded sample the file names, its entry pointing at that sample's data (1,051 instruments).
- Linux (g++ 11): 129 passed, 0 failed.

## D11: dialogue (Borg type 13)

- **Converter** (`src/port/borg/convert_b13.cpp`): the 24-byte N64 header becomes the 40-byte PC `Borg13Data`;
  everything after it moves by 16. The script lines (`borg13command`, 0x38 bytes) and actors (4 x u16) are the same
  size on both, so their numbers are swapped in place: each command's `val` (u16) and `unk4` (u32); `text_marker`
  (s16), `minValue`, `maxValue` (u16), `unk34` (u32); every actor's four u16. The text is plain ASCII, copied as is.
  It rejects script lines, actors or text that don't fit, and a line whose text is outside the text.
- The ROM's dialogues: the same layout in all 892 (script lines at 24, the actors and the text right after them,
  padded to 8); the unused words (`unk4`, `unk34`) are always 0; every `text_marker` is inside the text.
- The dialogue code (src/dialogue/) reads the lines by field and a line's text as `text + text_marker`
  (`get_borg_13_text`), with no decryption.

Check mode, in "D6 asset pipeline" (5 new checks):
- dialogue: all 892 load, share, private copies, no leaks; each with the file's header, every script line and actor
  (read big-endian from the file), the file's text, children inside the script, the actor table made; every line's
  text, read through the game's `get_borg_13_text`, is readable and ends inside the text (26,837 lines, 1,118
  actors).
- Linux (g++ 11): 134 passed, 0 failed.

## D12: cameras (Borg type 3)

- **Converter** (`src/port/borg/convert_b3.cpp`): the 32-byte N64 `Borg3Data` (six floats, the viewport offset, an
  empty matrix slot) becomes the 40-byte PC one; the viewport (a `Vp`, eight s16) follows it, swapped, because the
  game writes it on the CPU (`Anim.cpp`, `Scene.cpp`) and libultraship reads a `Vp`'s fields natively. The offset
  moves by 8. It rejects a viewport that doesn't fit or isn't 8-byte aligned.
- The ROM's cameras: all 5 are 48 bytes: field of view 45, aspect 4:3, near/far 0.01-0.25 / 25-1000, and the
  standard full-screen viewport (scale 640 x 480, centre 640, 480: a 320x240 screen in 2-bit fixed point).
- `borg3_free` had no declaration in a header; now declared in `include/borg/borg3.h`.

Check mode, in "D6 asset pipeline" (4 new checks):
- cameras: all 5 load (the data after the header), share, private copies, no leaks; each with the file's floats and
  viewport, the viewport pointer at the viewport, the matrix pointer NULL. The report lists each camera.
- Linux (g++ 11): 138 passed, 0 failed.

## D13: animations (Borg type 6)

- **Order changed:** animations before animated objects (now D14), because `borg7_func_b` loads each animated
  object's first animation through `getBorgItem`.
- **Converter** (`src/port/borg/convert_b6.cpp`): an animation is a tree of offsets (tracks -> channels -> key frames
  -> float values), and every struct in it holds a pointer, so all of them grow on PC (Borg6Data 16 -> 24, tracks
  0x18 -> 40, channels 0x10 -> 24, keys 8 -> 16 bytes). The PC data is laid out as the header, the tracks, every
  track's channels, every channel's keys (each array contiguous, as the game walks them with ++), then a copy of the
  file in which each key's values are swapped to floats in place (each word once). The offsets point at the PC parts;
  `borg6_func_a` and `borg6_func_b` are unchanged. A channel's keys are found as `borg6_func_a` finds them: up to the
  key whose frame is the channel's `lastFrame`. It rejects anything that doesn't fit, unaligned values, a channel
  whose keys don't end inside the file, and track types other than 1 and 2.
- **Track targets:** every one of the ROM's 29,473 tracks is type 1 (a part of the scene's model, given by number),
  kept in the pointer slot as `ConnectBorg6ToScene` expects. Type 0 would be an offset into another file's N64 header
  layout and would need remapping; there are none, so the converter rejects it rather than guess.
- The ROM's animations: 84,958 channels, 816,725 key frames, 1,678,457 values; the channels' unknown fields are
  always 0; 102 animations (the unpacked ones) have no tracks, so `borg6_func_b` gets no playback state for them
  (HALLOC(0) is NULL, as on the N64).

Check mode, in "D6 asset pipeline" (5 new checks):
- animations: all 1,988 load, share, private copies, and free (with their playback state), no leaks; the whole tree
  of each, walked through the loaded pointers, equals the file's, down to every value; the playback state made.
- Linux (g++ 11): 143 passed, 0 failed (2.0 s).

## D14: animated objects (Borg type 7)

- **Converter** (`src/port/borg/convert_b7.cpp`): the 12-byte N64 `Borg7Data` becomes 16 bytes (`sub[]` at 16); each
  animation set (`Borg7Struct1`: the animation's file number, a flag, the branch count, the branches' offset) grows
  from 12 to 16 bytes; the branches (4 bytes each, bytes only) are copied as they are, each set's offset moved to its
  branches' PC place. `borg7_func_a` walks the sets as `entry[1]` from the start of the data, which still works on PC
  because a set is as big as the data header (16 bytes): a static_assert keeps it so. It rejects 0 or more than 1024
  sets, a `firstSet` outside them, and branches that aren't after the sets inside the file.
- The ROM's animated objects: the same layout in all 203 (the sets, then their branches in order); every set's
  animation is a Borg 6 file; every `firstSet` and branch target (`toSet`) is in range.
- **The game loads animated objects only as private copies** (`loadBorg7` calls `setBorgFlag` first), and
  `borg7_free` frees the cached animations on every free, which is right for private copies. A shared load (never
  made by the game) would free the first animation twice: the sweep's shared pair crashed. The sweep now has a
  per-type "private only" setting: for type 7 it loads two private copies at once instead.
- **`borg_mem` is a statistic the game never reads.** For animated objects it drifts (the load counts the cached
  animation's memory, the free doesn't), the same as on the N64. The sweep's leak test is now the heap and the
  type's count; a `borg_mem` drift is reported, not failed.

Check mode, in "D6 asset pipeline" (5 new checks):
- animated objects: all 203 load as two private copies at once, then one more, and free (with their cached
  animations), no leaks; each with the file's header, sets and branches, the sets table made, the first set's
  animation loaded (the file it names) and cached, the current set `firstSet` (1,932 sets, 9,227 branches).
- Linux (g++ 11): 148 passed, 0 failed.

## D15: geometry and display lists (Borg type 2)

- **Order changed:** geometry before models (now D16), because `borg5_func_b` loads geometry (and textures, cameras
  and lights: all converted now).
- **Converter** (`src/port/borg/convert_b2.cpp`), laid out again: the 112-byte PC `Borg2Data`; both vertex lists
  (`Vtx`, 16 bytes on both: the six 16-bit fields swapped, the 4 colour/normal bytes kept); the display list table
  (8-byte entries); the display lists (`Gfx` 8 -> 16 bytes: the F3DEX2 encoding is kept, each word widened); the
  materials (u32 flags and 4 floats, swapped). The offsets point at the PC parts; `borg2_func_a`/`func_b` unchanged.
- **Segment addresses get bit 0.** Every vertex load in the ROM's display lists names segment 0xA (`vertlist2`) or
  0xE (`vertlist`), set at draw time (`Anim.cpp`, `gSPSegment`). libultraship's Fast3D treats an address as
  segmented only when bit 0 is set (`Interpreter::SegAddr`; the offset mask drops the bit), so the converter writes
  them as `w1 | 1`. Otherwise Fast3D would read 0x0A0001F0 as a pointer. Display lists built at run time with
  segment addresses will need the same in A5 (noted in the plan).
- **What the ROM's geometry holds:** only G_VTX, G_MODIFYVTX, G_CULLDL, G_TRI1, G_TRI2 and G_ENDDL (no textures,
  calls or matrices); segment 0xA's list is `vertcount` long, segment 0xE's runs from `vertlist` to `vertlist2`
  (shorter in most files); 101 files have no vertices. **`unk0x3c` is 0 in every file**, so the four
  `PORT TODO (A3)` lines in `borg2_func_a` (pointers written into its 32-bit table) never run on the ROM's data;
  the converter rejects a file that sets it, as it does any other command or a vertex load outside the two lists.

Check mode, in "D6 asset pipeline" (5 new checks):
- geometry: all 5,636 load, share, private copies, no leaks; each with the file's header, both vertex lists, every
  display list command (vertex loads marked with bit 0), the table and materials; a 32-command render buffer made per
  list (14,996 display lists, 423,892 commands, 1,020,924 vertices).
- Linux (g++ 11): 153 passed, 0 failed.

## D16: models (Borg type 5)

- **Converter** (`src/port/borg/convert_b5.cpp`), laid out again: the 112-byte PC `Borg5Data`; the transforms
  (64 -> 80 bytes: `links` and `matrices` are pointers); 8-byte slots for every transform's links and for the light,
  geometry and texture file number lists (`InitBorgScene` replaces each number with a pointer in its own slot; on
  the N64 numbers and pointers shared 4-byte slots); the instructions (u16, swapped: the drawing code reads each as a
  whole u16, op in the high byte); the particle emitters (0xC0 bytes on both, each field swapped by its size: eight
  u16, a float, four 16-bit values, 33 words of floats and one u32, then 32 bytes of colours and padding). It rejects
  counts out of range, parts that don't fit, a link to a transform that doesn't exist, and `unused1c`, `unused20` or
  animated textures set.
- The ROM's models: the same order in all 1,402 (transforms, lights, geometry, textures, the animated-texture slot,
  instructions, particles); `unused1c`, `unused20` and `aniTextureCount` 0 in every one; every model has a camera;
  every list entry is a file of the right type; instruction ops 1, 2, 4 and 5 only; 75 models have particle emitters.
- **The last open `PORT TODO (A3)` in `InitBorgScene`** (`geoDat->vertcount = (u32)p`, a vertex copy's address in a
  u32) runs only for geometry with `unk0x3c` set: none in the ROM, and the geometry converter rejects it, so it can't
  be reached.
- **Models are loaded only as private copies** (`BorgAnimLoadScene` calls `setBorgFlag` first), and `borg5_free`
  frees the private camera and lights on every free: the sweep uses its `privateOnly` setting, as for animated
  objects.

Check mode, in "D6 asset pipeline" (7 new checks):
- models: all 1,402 load (two private copies at once, then one more) with everything they name, and free with it,
  no leaks; each with the file's counts, transforms (links pointing at the transforms named), instructions and
  particle emitters; the camera loaded privately with its matrices in the model's buffer, every light privately with
  its `Light` there, every geometry piece and texture the file named (37,087 transforms, 18,097 files loaded with
  them, 218 emitters).
- model scenes: every model loaded through the game's `BorgAnimLoadScene`, each of a scene's 8 locators the first
  geometry piece with that locator number (433 found), freed with `borganim_free`, heap back where it started.
- Linux (g++ 11): 160 passed, 0 failed.

## D17: maps (Borg type 9, collision zones)

- **Converter** (`src/port/borg/convert_b9.cpp`), laid out again: the PC `Borg9Data` (pointers from byte 48); both
  index lists (u16, swapped); the vertices (floats swapped); the triangles (`borg9_phys`, 32 -> 56 bytes: the three
  vertex pointers kept as byte offsets into the vertex list, as `borg9_func_a` expects; `physProp` a number in the
  8-byte slot it shares with `envProperty`, which ZoneEngine fills); the objects (`voxelObject`: the 40-byte header
  becomes 48; the scenery kind holds two pointers and is rebuilt; the other ten known kinds have the same layout on
  both and are swapped member by member in place; savepoint and code objects are kept as bytes); the sections
  (`CollideSection`, 20 -> 32 bytes, their lists kept as byte offsets). It rejects parts out of order or outside the
  file, a triangle vertex outside the list, an unknown kind, dynamic-light or model pointers set, and section lists
  outside the index lists.
- **The swap lists come from the compiler.** Each same-layout kind is listed by member name only; a template works
  out each member's element size from its declared type (float, u16, vec3f -> 4-byte words, Color32 and char -> bytes,
  monster party entries -> u16 + 2 bytes), and `offsetof`/`sizeof` give the rest, so nothing is hand-counted.
- **What the ROM's maps hold:** the same part order in all 584; the vertex list is padded to 8 bytes in 203 of them;
  all 13 object kinds occur (8,447 scenery, 9,329 reference points, 2,062 wander nodes, 1,168 code objects, 3
  savepoints...); every object's dynamic-light slot and every scenery model slot is 0 in the file (set at run time);
  every `physProp` is a small environment-property number. **`someint` and `someInt_2` are not offsets** in any map
  (values such as 0x038E8D58): they are kept as they are. `borg9_func_a` makes pointers of them (and of the sections'
  `unk4`, relative to `someint`) that nothing uses, as on the N64.

Check mode, in "D6 asset pipeline" (5 new checks):
- maps: all 584 load, share, private copies, no leaks; each with the file's header, index lists, vertices, every
  triangle (vertex pointers at the file's offsets) and section (lists inside the index lists, voxel indices in range),
  every object's header; the objects' contents checked by meaning: every sound names a music file, every dialogue a
  dialogue file, every scenery model a model or animated object (11,133 references), reference point and teleporter
  names readable, and named fields of each kind equal the file's at their N64 offsets (168,317 triangles, 26,091
  objects).
- **All 12 used Borg types now have converters.**
- Linux (g++ 11): 165 passed, 0 failed.

## D18: everything (A3 done)

- **One pass over all 14,585 files** in listing order (check mode, "D18 everything"): each loaded the way the game
  loads its type (a private copy for animated objects and models, as `loadBorg7` / `BorgAnimLoadScene` do; shared
  for the rest) and freed with its type's free function. 0.6 s on Linux; the largest single load (a file with
  everything it loads) is about 1.2 MB; the heap and every type's count are back where they started.
- **`getBorgItem` refuses a type without a converter.** `Port_LoadBorgFile` used to load such a file raw (its N64
  layout); now it CRASHes, naming the file. Only types 0, 10 and 14 have no converter, and none of them has files.
  Checked with a type-14 listing: CRASH, and nothing left allocated.
- **The `PORT TODO (A3)` markers are gone.** All were unreachable on the ROM's data, and are now notes saying why:
  the four in `borg2_func_a` and the one in `InitBorgScene` (geometry `unk0x3c`, 0 in every file, rejected by the
  converter), the two in `GameStates.cpp` (Borg type 14: no files).
- `src/port/data_placeholders.cpp`'s header comment no longer contains the D4 marker text.
- `docs/PORT_PLAN.md`: A3 marked done, with "A3 result: what later stages inherit".

Check mode: 168 checks (3 new), all passing on Linux in 3.6 s: the ROM and RomCopy (D1), the heap (D2), CRASH (D3),
the data block (D4), the databases and tables (D5), the Borg listing, every file unpacked, every type's sweep and the
real-use checks (D6-D17), and the one-pass sweep (D18).

# Stage A4: main loop and saves

## M1: the PC scheduler and the threads as step functions

Checked with g++ here (every file compiles; the check passes on Linux: 186 passed, 3.7 s). Build on Windows to confirm.

- **The threads** (`include/port/threads.h`, `src/port/threads.cpp`, replacing the T7 stubs). libultraship's
  message queues never block, so each game thread is split in two: its entry function (the part before the loop)
  and a step (one pass of the loop: handle one message and return true, or return false at once when there is
  none). `osCreateThread` records the thread; `osStartThread` runs its entry at once (every game thread is
  started by one of lower priority, so on the N64 too it ran at once until it first waited), and the entry ends with
  `Port_SetThreadStep`. `Port_RunThreads` runs the steps, highest priority first, starting again from the top after
  each step that did something; a step that never stops working CRASHes instead of hanging. `osSetThreadPri(NULL)`
  means the running thread, as in libultra. Everything runs on the main thread.
- **The scheduler** (`src/port/sched.cpp`, replacing the T7 stand-ins; `OSSched` gained PC-only fields in
  `include/port/sched.h`). `Port_SchedRetrace` is one retrace: every `numFields`-th one it sends
  `OS_SC_RETRACE_MSG` to each client (a full queue misses it, as on the N64), then runs the threads and the tasks
  they put in the command queue until all wait. A task goes to its handler (graphics for A5, audio for A6; none yet,
  so it is answered at once), its time is measured with `osGetTime`, and its `msg` goes to its `msgQ`.
  `Port_SchedPreNMI` sends the reset message (not used yet).
- **The game's four thread loops split** (`// PORT:`), each loop body kept as it was inside its step:
  - `appProc` → `appProc_Step` (App.cpp). Its local `framesInFlight` is now a file static (`sFramesInFlight`).
  - `Controller::proc` → `ControllerProc_Step` (Controller.cpp). The loop's `continue` is `return true`.
  - `audioProc` → `audioProc_Step` (Audio.cpp). The loop sent its task and waited for the done message in the same
    pass; on PC the wait is the next step (`sAudioTaskInFlight`), so the audio thread still handles nothing else
    until its task is done.
  - `Crash::CrashProc` → `CrashProc_Step` (CrashThread.cpp). Nothing sends it a message on PC (no CPU faults reach
    the game, and nothing calls `ManualCrash`).
  - The controller lock (send, then receive on a one-slot queue) and the waits for SI messages work unchanged on
    one thread: the lock's queue is always free when taken, and an SI wait returns at once.
  - RomCopy's thread was already gone (A3 D1). The init thread (`InitProc`, which ends in `while (1) {}`) is M2.
- **Check mode: "A4 M1 scheduler and threads"** (`port/check_sched.cpp`, 18 checks, runs before the ROM is loaded).
  Fake threads shaped like the game's (audio 11 sends a task and waits for it, controller 10, app 8 sends a graphics
  task and counts it back, plus one that never reads its queue) are started from a fake init thread. The checks
  compare each thread's trace with the N64 order: entries run when started, even one inside another; per retrace
  `A:retrace C:retrace P:retrace A:done P:done`; 100 more retraces the same; priority changes; the reset message;
  `numFields` 2; and both CRASHes (`Port_SetThreadStep` outside an entry, a thread that never waits).
- **Linux harness:** `tools/port/linux_check/lus_stubs.cpp` now has stand-ins for libultraship's message queues and
  `osGetTime` (same behaviour; libultraship's own file needs its whole header tree). `build.sh --link` and
  CMakeLists.txt's `add_executable` list `port/check_sched.cpp`.
- **The real game threads first run in M2** (the boot): the check uses fake threads because the real ones need the
  window, the ControlDeck and the fonts.

## M2: boot on PC

Checked with g++ here (every game file compiles; the check passes: 194 passed; and the game boots and runs on
Linux, see below). `port/main.cpp` can only be compiled on Windows (libultraship's headers).

- **The init thread ends** (`Boot.cpp`): `InitProc` sets everything up as before, then returns instead of
  `while (1) {}` (on the N64 it idled forever as the lowest-priority thread). `include/port/boot.h` gives main.cpp
  `bootproc`, `Port_GameScheduler()` (`&gBoot.sched`), `Port_GameBooted()` and `Port_GetGameStatus()` (app state,
  ticker, heap use) for the progress lines.
- **Memory layout** (`MemCheck.cpp`, the `PORT TODO (A5)` gone): the sizes and `gExpPakFlag` are worked out as
  before (8 MB: 32-bit buffers); the depth buffer and the two frame buffers, which were N64 addresses, are one real
  64-byte-aligned block (depth buffer, then the frame buffers one after the other, as `video_settings` clears both
  with one memset); the heap is the game arena (`Port_AllocGameArena`, split out of `Port_InitGameHeap`, which the
  check mode still uses). `InitProc` then runs `HeapInit` on it as on the N64.
- `osGetMemSize` (8 MB), `osInitialize`, `osUnmapTLBAll`: plain functions now, no stub message.
- **The port's log** (`include/port/port_log.h`): stub calls, CRASH and progress lines go to stderr and to
  `logs/ship-of-amann-port.txt` next to the exe (flushed per line, so a crash keeps them). Stub calls and the default
  crash handler used plain stderr before.
- **main.cpp:** the ROM is required now (missing or wrong: logged, exit 1). Then the data block, libultraship,
  `SetTargetFps(60)`, `bootproc()`, and per frame: events, `Tick`, `Port_SchedRetrace`, draw an empty frame. The
  game's display lists are dropped until A5 (no graphics handler), so the window stays empty. Logged: each app
  state change, and every 600 retraces the rate, app state, ticker, tasks and heap.
- **Check mode: "A4 M2 memory layout"** (8 checks): 8 MB and the Expansion Pak flag, the buffer sizes, alignment,
  the order of the buffers, that they are writable (including the last pixel the lens-flare test can read at
  512x240), the heap is the arena, `MemoryCheck` takes nothing from the heap, and a second call reuses the block.
- **Linux boot test:** `tools/port/linux_check/main.cpp --boot <frames>` boots the game as main.cpp does (no window)
  and runs that many retraces; `lus_stubs.cpp` has stand-ins for the libultra calls it reaches (VI, PI, cache,
  `osVirtualToPhysical`, `osContInit` with one controller, `osContGetReadData` with no buttons, `osMotorInit`,
  `osAi*`), with libultraship's results. First run: boot done with 1,121 KB of the heap used; 3,600 retraces in
  0.2 s, one graphics task per retrace, heap steady at 1,131 KB. The app goes 5 (region check) → 4 ("no
  controller"), because `osContGetQuery` is still the stub that reports no controller: M3. Stubs reached:
  `osAiSetFrequency`, `alInit`, `alSynAddPlayer`, `alSynAllocVoice`, `alAudioFrame` (A6), `osContSetCh`,
  `osContStartQuery`, `osContGetQuery` (M3).
- **First Windows run:** boot done, 60 retraces a second, then app state 4 as expected; `--check-data` 194 passed.
  But libultraship logged "osContInit: ControlDeck not found in context" and then "ControlDeck not initialized" on
  every frame. libultraship 2.0's C bridges (controller, CVars, window, audio, crash handler, events...) find the
  components through a `Ship::Bridge` that the program adds to the Context (`LUS::UltraBridge`,
  `libultraship/src/libultraship/bridge/UltraBridge.h`); `CreateDefaultInstance` only fills its caches when one is
  there. Fixed: `StartLibultraship` adds an `UltraBridge` and calls `UpdateCaches` after the components start (the
  Context clears the caches when it closes). Also logged, harmless: no `gamecontrollerdb.txt` next to the exe (SDL's
  extra pad mappings; SDL has its own built in). Looked at in M3.

## M3: controllers

Checked with g++ here (check: 202 passed; the Linux boot test, see below). Build on Windows to confirm.

- **The controller calls** (`src/port/ultra_stubs.cpp`, not stubs any more). libultraship reads the pads
  (`osContInit`, `osContGetReadData`: its ControlDeck). Its model: port 1 always has a controller, with the keyboard,
  the mouse and any gamepad mapped to it (`ControlDeck::Init` sets only bit 0); the game reads one port. So
  `osContGetQuery` answers port 1 as a working standard controller with nothing in its slot (the Controller Pak file
  is M6) and ports 2-4 as not responding; `osContSetCh` sets libultraship's `__osMaxControllers` as libultra does;
  `osContStartQuery` sends no message (libultraship's reads don't either; the game's wait returns at once). It
  doesn't use libultraship's C++ classes, so it also runs on Linux.
- **Rumble:** nothing to do. The game never starts or stops rumble; it only calls `osMotorInit` (libultraship's) to
  tell a Rumble Pak from a missing Controller Pak. **Transfer Pak:** `osGbpakInit` says none (plain function now).
- **`gamecontrollerdb.txt`:** libultraship logs that it's missing. It is only SDL's extra pad mappings (SDL has its
  own built in for common pads). Left for now; Ship of Harkinian ships one.
- **Progress log:** `Port_GameStatus` has port 1's buttons (`button_mirror[0]`); main.cpp logs each change (at most
  200 lines a run), so a run shows input reaching the game.
- **Check mode: "A4 M3 controllers"** (8 checks): `osContSetCh`, `osContGetQuery`, and the game's own
  `Controller::CheckStatus`, `GetQuerey`, `GetStatus` and `GetPFSERR` with the queues `InitBuffer` makes
  (`GetPFSERR` says no Controller Pak until M6); the controller lock is free after each.
- **Crash found by the boot test, fixed (`Font.cpp`):** with a controller found, the app goes 5 → 3, and the first
  message box ("no Controller Pak", which has a newline) crashed in `Font::GetCharWidthScaled`. The font's cell
  table (108 cells, ' ' to 0x8B; the last 13 are the button icons) was looked up unchecked with `c - ' '`: for a
  character below ' ' that wraps, and on the N64 the 32-bit address wrapped with it (it read one of the struct's bytes
  just before the table; a newline's result is ignored everywhere), but on PC it is 4 GB past the table. All the
  lookups (`FONT_INDEX`, and the three that read the table directly) now go through one bounds-checked `FontIndex`:
  outside the table, no cell. The characters the game draws are all inside it.
- **Linux boot test:** a crash now prints a backtrace (`backtrace_symbols_fd`, linked with `-rdynamic`; read it with
  `c++filt`), and `PRESS="frame:buttons,..."` presses port 1's buttons in the stand-in `osContGetReadData`.
  With `PRESS="120:8000"` (A at read 120): 5 → 3 at retrace 1; the "no Controller Pak" box waits; A continues without
  saving, 3 → 0 (intro and title) at retrace 121; at retrace 898 the intro goes 0 → 1 by itself (probably its
  attract scene), which crashes in `Skyobjects::Init` (from `init_DBs`, `some_init_func`, `appState_1`). That is M5's.

## M5: boot to the title (and further)

Done before M4 (agreed with Jeremy). Found and fixed with the Linux boot test (`./check --boot`, a backtrace on
each crash, `PRESS` for buttons); check: 210 passed. Build on Windows to confirm.

**The run now (Linux):** boot → region check (5) → no Controller Pak box (3; A continues without saving) → intro and
title (0, then app state 1 / game state 15, the fly-through and the title menu) → Start, A (New Game), A, Start,
A (the name entry), → the opening cinematic (game state 14) → Start skips it → the first conversation (12; A
through it) → **game state 1, walking on the first map, at retrace 4,659**; 36,000 retraces (10 minutes) with no
CRASH, the heap flat at 3,166 KB on the map (3.7 MB at the most, while loading). The title fly-through alone ran
10 minutes too (heap between 2.8 and 3.4 MB as scenes come and go).

**Fixes, in the order found:**
1. **Four sky tables were zero** (`src/world/globals/skyObjects.cpp`): `skyobjectStructs` (crash: `Skyobjects::Init`
   counted past the end looking for the end marker), `gCloudData` (the A3 notes warned of this one), `gLensFlareData`,
   `moon_phase`. A3 D4's generator fills only globals marked `TODO(A3)`; these A2 T6 definitions had no marker.
   Marked and generated like the rest (`include/port/data/world_globals_skyObjects.inc`; 119 filled now, 115 before;
   no other generated file changed). New tool `tools/port/find_unfilled_globals.py` lists every data-block global
   with non-zero ROM bytes and no fill: these four were the only ones defined without a value (the other 53 are
   defined with their values in the source). `tools/port/layouts.py` keeps its fake 32-bit header under
   `~/.cache/amann-fake32` (a `/tmp/fake32` from an earlier session belonged to another user). pip worked this
   session, so libclang is installable here again.
2. **Voxel scene slots by N64 size** (`ZoneEngine.cpp`, `RenderVoxelScenes`; crash: `Scene::MatrixASetPos`): each
   detail level's model slot was found as `level * 12` bytes from `borgArray` (12: the N64 size of a
   `SceneVoxelModel`, 16 on PC). Indexed now (`&borgArray[level].b7`), in both places.
3. **Animations connected twice** (`Borg6Struct1::fileIndex`, new; `convert_b6.cpp`, `ConnectBorg6ToScene`; crash:
   `getLoadedBorg` after 2.3 minutes of the fly-through). `getBorgItem` shares a type 6 file's data and makes a new
   header (flag 0) for each load, so a second header connects the shared tracks again, when `borgInd` already holds
   the pointer the first one stored. The N64 then looked that pointer up as a file number: an unchecked read of
   unrelated RAM (unused for type 1 tracks; for types 0 and 2 it aimed the animation there: an original bug). Now the
   converter keeps the file number in `fileIndex` and the connect uses it, so every header connects the same way.
4. **Dialogue actors' player slot** (`DialogNode.cpp`, `get_dialouge_actors`; crash: `DialoguePreCallback` in the
   first conversation): each script actor is 4 u16 (a 4-byte N64 pointer slot, the ID, padding); reading a PC
   pointer there took the ID too. The slot is 0 in all 892 dialogue files (new check in D11's sweep), so the actors
   start with no player (the script's CreateActor makes it); a non-zero slot would CRASH, naming it.

**The HALLOC / `new` question (from A2 T7): decided, they stay separate.** An audit of the 80 `delete`s and every
HFREE against how each name is allocated found no object freed by the other allocator (the matches were name
clashes, or the HALLOC'd lists inside widgets, which go to HFREE). The guard was already there: `N64HeapFree`
CRASHes on a pointer outside the game heap. Its four checks now say what was wrong and who freed it ("not a game-heap
pointer", "bad start tag", "bad end tag", "already freed", with the caller), and in this (retail) build `HFREE`
passes the PC source position (`__FILE__`/`__LINE__`; retail passed nothing). Check mode "A4 M5 heap guard": HFREE
of a `new`'d block and a double free both CRASH naming check_data.cpp.

**Also:** `Port_GameStatus` and the progress lines have the game state (`gameStateA`) and the title menu's state;
check mode has "A4 M5 sky tables" (5 checks) and the dialogue slot check; D4's filler count is 29.

## M6: the Controller Pak file

Checked with g++ here (check: 239 passed; the Linux boot test). Build on Windows to confirm.

- **`src/port/contpak.cpp`** (`include/port/contpak.h`) replaces the `osPfs*` stubs. Port 1's Controller Pak is
  `saves/controller-pak-1.mpk` next to the exe (main.cpp opens it before the boot). The file is the pak byte for byte,
  the `.mpk` layout emulators use, and the rules are libultra's, written from the documented format (pages of 256
  bytes, blocks of 32; page 0 the label and four checksummed ID copies; pages 1-2 the page table and its backup, with
  its checksum in entry 0; pages 3-4 16 notes; pages 5-127 data):
  - `osPfsInitPak`: restores a damaged ID from a good copy, or `PFS_ERR_ID_FATAL` (status `PFS_ID_BROKEN`) when all
    four are damaged; restores a damaged page table from the backup, or `PFS_ERR_INCONSISTENT`; a 1 MB pak (four banks)
    is refused. `osPfsRepairId` writes a new ID. `osPfsIsPlug`, `osPfsFreeBlocks`, `osPfsFileState` (an empty note:
    `PFS_ERR_INVALID`, which the game's check reads as a free slot), `osPfsFindFile`, `osPfsAllocateFile`
    (`PFS_ERR_EXIST`, `PFS_DATA_FULL`, `PFS_DIR_FULL`; the first free pages, chained), `osPfsDeleteFile`,
    `osPfsReadWriteFile` (whole 32-byte blocks inside the note, else `PFS_ERR_INVALID`).
  - **The file:** missing → a new, empty, formatted pak, made on disk at the first write (the boot checks only read).
    Every change is written through `<file>.tmp`, which then replaces the pak (a failed write: `PFS_ERR_CONTRFAIL`,
    logged, the old file kept). A 128 KB file (four paks) uses its first pak; writes keep the other three. A file of
    any other size is never written: the game sees no pak, and the log says why. An all-zero file (never formatted)
    is a new pak.
  - `osContGetQuery` reports `CONT_CARD_ON` in port 1's slot when the pak is there.
- **The boot now:** 5 → 3 → 0 at retrace 6 with no box and no button (a pak with room for a save, no Aidyn save yet).
  The title's Load Game opens the game's pak menu on the empty pak (title menu 1 → 3) and runs.
- Names on the pak are in the game's character set; its code 0 is the font's blank (0x8A), so a padded name decodes
  with blanks (the game's own behaviour).
- **Check mode: "A4 M6 Controller Pak"** (29 checks, in `port/check_contpak.cpp`, on pak files in a scratch folder
  under logs/): a new pak (no file until a write; plugged in; 123 free pages); a 7168-byte save through the game's
  `NewPakSave` / `WritePakSave` / `ReadPakSave` / `GetPakSaveState` / `GetPakSave` and the error cases; the file on
  disk (ID copies, table checksum and backup, the note's chain and data); reopened; data full, directory full,
  `ErasePakSave`; a damaged ID (restored from a copy; all four: `ID_FATAL`, then `RepairPak` keeps the save), a
  damaged table (restored; both: `INCONSISTENT`); the 128 KB, odd-size and all-zero files.

## M7: the save's byte order

Checked with g++ here (check: 247 passed; the Linux boot test's save round trip). Build on Windows to confirm.

- **What in a save is byte-order sensitive** (`SaveDatStruct`, 7168 bytes, the N64's layout: static_asserts in
  `src/port/save_order.cpp`): the event flags, the minimap and the party's bit stream are written byte by byte
  (portable as they are); the screenshot is a picture (N64 byte order, like all texture pixels since A3); numbers
  copied in as raw structs: the header (play time, the party's 4 item IDs; the name is bytes), the map position
  (8 floats, 6 shorts), the voxel chart's 19 entries (a u16 and a u32 each, at byte offsets in the save), and the
  checksum.
- **`Port_SaveSwapOrder`** (`include/port/save_order.h`) swaps those between native and N64 order. In memory a save
  is native (the game reads its fields: the load menu shows the header); on the pak it is N64 order, so a save is the
  N64's bytes and can move between the port and emulators. Applied at the two pak boundaries in `ContPakData.cpp`:
  right after `ReadPakSave` (before the checksum test), and on a copy before `WritePakSave` (the menu keeps using its
  buffer).
- **The checksum** (`lib/CRC.cpp`): it read the save as u32 words high byte first, which on the N64 is the bytes in
  memory order; on PC a native word load reverses each word. Now it reads big-endian words and stores its word
  big-endian, so the CRC of the same bytes is the N64's. `QuestData::InitSaveFile` / `VerifyChecksum` take it over the
  save's N64 form (`Port_SaveSetChecksum` / `Port_SaveVerifyChecksum`, on a copy). Only the save code uses the CRC.
- **The screenshot** (`Graphics::getGfxLastFrame`): it converts frame-buffer pixels and writes native 16-bit values;
  the load menu draws them as a texture, which Fast3D and the file want in N64 order. `PORT TODO (A5)` there: A5
  decides where the last frame comes from and writes it in N64 order. (Today the game's frame buffer is empty: the
  screenshot is zeros.)
- **Check mode: "A4 M7 save byte order"** (8 checks, in `port/check_contpak.cpp`): swapping twice is the identity;
  header, map position and voxel chart entries come out big-endian and the bytes are untouched; the checksum verifies
  in memory and in the N64 form and fails on one changed bit; the CRC equals a byte-at-a-time CRC over the same bytes.
- **Round trip in the real game** (`Port_SaveRoundTrip`, `src/port/save_roundtrip.cpp`; the Linux boot test runs it
  with `SAVETEST=1` after its frames; M8's script can use it): on the first map it saves with the game's own code,
  writes the note as the save menu does, reads it back, loads it (no teleport) and saves again. Result: checksum
  good; read back the same; **loaded and saved again: the same bytes**. The note's data on the pak, read as
  big-endian: play time 23218, Alaron's item ID 0x23F, the player at (16, -16.6, 62) on map 9-8.

## M8: scripted runs

Checked with g++ here (check: 247 passed; the script passes on Linux). `port/main.cpp`'s part: Windows.

- **`include/port/script.h`, `src/port/script.cpp`:** a script is a text file of commands, run once per retrace
  before the scheduler: `wait N`, `wait-until app|game|title V [timeout N]`, `press Buttons [for N]` (held N reads,
  default 5, then released 5), `press-until app|game|title V Buttons [every N] [timeout N]`, `stick X Y [for N]`,
  `expect app|game|title V`, `save-test` (`Port_SaveRoundTrip`, M7), `quit`. Buttons by name joined with `+`. A wait
  that times out or a failed expect or save test counts as a failure; the run goes on, and the result is the count.
  A line that isn't a command stops the script from loading (named with its line number).
- **Input:** while a script runs, `Controller::ReadInput` replaces port 1's pad with the script's
  (`Port_ScriptPads`, right after `osContGetReadData`), so a run goes the same way every time (the real controller is
  ignored).
- **`ship-of-amann --script <file>`** (main.cpp): loads the script before the boot, runs it with the window, closes
  the window when it ends, prints and logs "script passed/FAILED", and exits 0 or 1 (1 too if the window is closed
  before the script ends). The Linux test program: `./check --script <file> .` (at most an hour of retraces).
- **`tools/port/scripts/new-game.txt`** (A4's done test): the title, Start, New Game, the name entry (Start to the
  end of the name, A), the opening cinematic (Start skips it), A through the first conversation, ten seconds on the
  map, `expect app 1`, `expect game 1`, `save-test`. On Linux: the title at retrace 785, the name entry at 1165, the
  cinematic at 1436, the conversation at 1566, **the first map (game state 1) at 3585**, the save round trip passed
  (checksum good, "Alaron", read back the same, loaded and saved again the same bytes); ended at retrace 4185 (70
  seconds at 60 a second). A second run (the pak file now there) went the same way to the retrace. Two failing
  scripts (a wait that times out, a wrong expect; a line that isn't a command) fail as they should, with exit code 1.

## M4: the debug window

Done after M8 (agreed: a small read-only panel). Checked with g++ here: the game files compile, check 247 passed,
the script passes; `port/main.cpp` and `port/debug_window.cpp` syntax-checked here for the first time (see below).

- **`port/debug_window.cpp`** (`debug_window.h`; in `add_executable`): a libultraship `Ship::GuiWindow` ("Ship Of
  Amann"), added to the GUI after the window starts. **F2** shows and hides it (`UpdateElement` runs every frame
  even while it's hidden); its visibility is saved in the CVar `gWindows.AmannDebug` (shown the first time). It
  shows: the retrace and the rate; the app state, game state and title menu, with names; ticker, delta, tasks; heap
  used and free; port 1's buttons by name; the Controller Pak (in or not, writes); the script (its line, failures);
  the stubs reached (a fold-out list). main.cpp hands it each frame's numbers (`Port_DebugSetFrame`).
- For it: `Port_GameStatus` has `delta`; `Port_ScriptLine`; `PORT_STUB` notes each stub once (`Port_NoteStub`,
  `Port_StubCount`/`Port_StubName` in `port/port_log.h`) and logs it as before.
- **`tools/port/linux_check/build.sh --syntax`** syntax-checks the Windows-only program files on Linux, with the
  header-only libraries the Windows build already has (`build/vcpkg/installed/x64-windows-static/include`: nlohmann,
  spdlog, SDL3; `build/dev44/_deps`: imgui, the thread pool). Both pass.

## M9: wrap-up (A4 done)

- `docs/PORT_PLAN.md`: A4 marked done, with "A4 result: what later stages inherit" (the A5 graphics hook and what the
  game reads back from its own buffers; the A6 audio path; saves; testing; the port fixes and what A4 left out on
  purpose).
- `src/port/ultra_stubs.cpp`'s header says what is still a stub: `osSpTaskYield` (A5), `osAfterPreNMI` (reset, not
  sent on PC), the audio library and `osAiSetFrequency` (A6). In a run the stubs reached are `osAiSetFrequency`,
  `alInit`, `alSynAddPlayer`, `alSynAllocVoice` and `alAudioFrame`: all A6.
- Checked for the A4 result: libultraship's `osVirtualToPhysical` returns the pointer unchanged; a run sends one task
  per retrace (graphics only: with `alAudioFrame` a stub, the audio thread makes no task).

**Stage A4 in numbers:** 9 tasks; `--check-data` from 168 to 247 checks (scheduler, memory layout, controllers, sky
tables, heap guard, Controller Pak, save byte order); 5 crashes found by the Linux boot test and fixed (font lookup,
sky tables, voxel slots, Borg 6 re-connect, dialogue actors); the done test, `--script tools/port/scripts/new-game.txt`,
reaches the first map at retrace 3585 and passes a save round trip, the same on Windows and Linux.

# Stage A5: graphics

Planned with Jeremy (PORT_PLAN.md "Stage A5"). Before planning, a throwaway walker over `new-game.txt` on Linux
measured the lists: a frame every retrace, 10,212 commands on average and at most 14,806 (the list holds 25,600);
the only unmarked segment addresses were Anim.cpp's texture loads (segments 0xB and 0xC).

## G1: the display-list walker

Checked with g++ here (check: 257 passed; `--syntax` ok). `port/main.cpp`'s part: Windows.

- **`include/port/gfx_walk.h`, `src/port/gfx_walk.cpp`:** follows a frame's list as Fast3D will: segments
  (`G_MOVEWORD` `G_MW_SEGMENT`), calls and branches (`G_DL`, push or not), and Fast3D's rule that an address is
  segmented only with bit 0 set. Addresses are checked in `G_VTX`, `G_MTX`, `G_MOVEMEM`, `G_DL`, `G_BRANCH_Z` (its
  `G_RDPHALF_1` word), `G_SETTIMG`, `G_SETZIMG`, `G_SETCIMG`. Findings: an unmarked segment address
  (0x01000000-0x0FFFFFFF, bit 0 clear, not in the game heap), unresolved (a marked address in a segment never set, a
  call to nothing), bad segment (number past 15, a marked base), an unknown command (not F3DEX2: 0x00-0x07, 0xC0,
  0xD3-0xFF; libultraship's `G_INVALTEXCACHE`, `G_COPYFB`, `G_READFB` allowed for the port's own use in A5), a list
  past its buffer (`gGfxManager.dListSize`), nesting past F3DEX2's 18 levels, more than 2,000,000 commands in a frame.
  Counted for the log: commands, the longest list, depth clears, other colour images, texture invalidations. The
  first finding of each kind is logged when it happens; the report gives counts and 3 examples of each.
- **In scripted runs:** `port/main.cpp` (with `--script`) and the Linux test program (always) set
  `Port_GfxWalkTask` as the scheduler's graphics handler, so every frame's list is walked, then dropped as before. At
  the script's end `src/port/script.cpp` logs the walk, and any finding counts as one failure. The Linux `--boot`
  logs the walk at the end.
- **Check mode** (`port/check_gfx.cpp`, new; in `add_executable` and `build.sh`'s link line): "A5 G1 display-list
  walker", 10 checks on constructed lists: a clean list (segment, marked vertices, a call: 7 commands, no findings),
  one list per kind of finding, a branch that doesn't return, and the counts (depth clear, other colour image,
  invalidation).
- **Result on Linux, as expected:** `new-game.txt` now **fails**, on the walk only: 588,947 unmarked segment
  addresses, all `G_SETTIMG` in segments 0xB and 0xC (`borganim_LoadTextureImage`, Anim.cpp), from the title
  fly-through (retrace 784) on. Every state is reached on the same retrace as before (first map 3585, end 4185);
  4,184 frames walked, 10,212 commands a frame, at most 14,806, longest list 116,240 bytes. G2 fixes it.

## G2: run-time segment addresses marked

Checked with g++ here (check: 257 passed; `new-game.txt` passes on Linux, the walk clean).

- **`src/borg/Anim.cpp` `SEGMENT_ADDR`** (`// PORT:`): `| 1`, so `borganim_LoadTextureImage`'s texture image and
  palette loads (segments 0xB and 0xC, set with `gSPSegment` just before) are segmented for Fast3D. It was the only
  place the game makes a segment address at run time (no other code builds one from a shift or a constant).
- **Result on Linux:** `new-game.txt` passes again; the walk: 4,184 frames, 10,212 commands a frame, at most 14,806,
  **no findings**. States on the same retraces as before (first map 3585, end 4185).

## G3: the frame drawn

Checked with g++ here (check: 259 passed; `--syntax` ok for main.cpp, debug_window.cpp and the new gfx_draw.cpp;
`new-game.txt` passes on Linux, the walk clean). Drawing: Windows.

- **`include/port/gfx_frame.h`, `src/port/gfx_frame.cpp`** (portable): the frame the port gives Fast3D,
  `Port_GfxWrapFrame(gameList)`: `gSPDisplayList(game list)`, end (G5 puts the texture invalidations in front, G6 the
  last-frame copy after). The walker now walks this wrapper (`Port_GfxWalkFrame(task, frame)`; `Port_GfxWalkTask`
  wraps first, for the Linux program), so it checks what Fast3D runs: 2 more commands a frame (10,214 on average, at
  most 14,808 in `new-game.txt`).
- **`port/gfx_draw.h`, `port/gfx_draw.cpp`** (Windows; in `add_executable` and `build.sh --syntax`): the graphics
  handler. `Port_DrawTask` wraps the game's list, walks it in scripted runs, gives Fast3D the game's screen size
  when the video mode changes (`Interpreter::SetNativeDimensions(GetHRes(), GetVRes())`: 320x240, or 512x240 in High
  Resolution; logged), and draws (`DrawAndRunGraphicsCommands`), inside the retrace, before the done message.
  `Port_DrawEndRetrace`: a retrace with no game frame draws the GUI over an empty frame (counted, first 10 logged).
  Counted: frames drawn, dropped by libultraship (frame not ready), GUI only, two in one retrace.
- **`port/main.cpp`:** sets `Port_DrawTask` as the handler (always; it walks only in scripts); the empty frame each
  retrace is gone. The 10-second log line and the window-closed line give the draw counts; the debug panel shows
  them ("Frames drawn, dropped, GUI only").
- **Check mode:** "A5 G3 the frame": the wrapper calls the game's list (push) and ends; it walks clean (5 commands
  for a 3-command game list).
- **`CMakeLists.txt`, the MSVC pin:** the C++ headers and runtime libraries come from the compiler's own folder
  (`<MSVC>/include` with `include_directories(BEFORE SYSTEM)`, `<MSVC>/lib/x64` with `link_directories(BEFORE)`,
  found from `CMAKE_CXX_COMPILER`; a configure message says so), searched before the prompt's INCLUDE and LIB, so a
  prompt for another MSVC version can no longer mix them (the 14.38 link failure, A4).
- **`f3d.o2r`** (Jeremy's first run: the window opened, then the first frame aborted: "Failed to load default directx
  shader, missing f3d.o2r?"). Fast3D loads its shaders through libultraship's resource manager, from an archive.
  `CMakeLists.txt` now zips `libultraship/src/fast/shaders` into `build/dev44/f3d.o2r` (`cmake -E tar --format=zip`,
  as Starship does; target `f3d_o2r`, a dependency of the exe, remade when a shader changes). The resource manager
  opens every .o2r in the exe's folder (`archivePaths`), so nothing else changes. It has to ship with the exe.
  The second run aborted the same way: libultraship's app directory (`GetAppDirectoryPath`) is the folder the
  program is started from (the repo root, where its log and config also go), not the exe's. `port/main.cpp` now
  passes the exe's folder as the archive path (as it finds the ROM, the port log and the saves), which also stops
  libultraship opening the whole repo folder as an archive at start-up (half a second).
- **Result on Windows:** drawn. `new-game.txt` passes with the window showing the title fly-through, menus, name
  entry, cinematic, conversation and the first map; Jeremy (who played the game) found it all correct except the
  menu font's i, l and t, which look incomplete (below). 60.0 retraces a second; 4,178 of 4,184 frames drawn,
  6 dropped by libultraship (frame not ready; all in the first 20 seconds, the loading at the title), no GUI-only
  retrace, none with two frames; the walk clean.
- **The font's i, l, t** (open; found after the G3 commit): with filtering off (`gTextureFilter` 2) Jeremy's
  screenshots showed only the top row of the 4-pixel glyphs (i, l, t, I) drawn right, the rest rubbish: not
  filtering. A 4x9 IA8 glyph is 36 bytes, the width of the font sheet (36 pixels). Fast3D's texture imports take
  "total size = the image's row size" to mean a block load (`GfxDpLoadBlock` sets the row size to the total size)
  and then step rows by the tile's own width (`if (fullImageLineSizeBytes == sizeBytes) fullImageLineSizeBytes =
  width;`, `ImportTextureIA8` and the others), so every row after the first reads further along row 0. A
  libultraship bug: any tile load whose size equals its image's row size. Counted over `new-game.txt`: only the
  font's 4x9 glyphs (9,402 loads; 982,505 other tile loads fine). The font data and the game's widths are right.

## G3a: tile loads read as blocks (a libultraship fix)

Decided with Jeremy (who owns the project now): libultraship bugs are fixed in our repo, applied to the untouched
submodule by CMake, and offered upstream; not a fork. Checked here: the fix script with CMake 3.30 (downloaded into
the session), the patched Fast3D syntax-checked with g++, check 261 passed, `new-game.txt` passes on Linux.

- **`cmake/patch-libultraship.cmake`** (new; `CMakeLists.txt` includes it just before `add_subdirectory(libultraship)`):
  each fix is a list of exact one-line replacements with the number of places each must be found. Already applied:
  skipped (a second run changes nothing). Not found: configuring stops, naming the fix and the file ("libultraship has
  changed: redo or drop the fix"), as tested on a copy with one place changed. A file is rewritten only when it
  changes. `file(READ)` drops the CRs of CRLF line endings, and the submodule's files are CRLF on Windows, so the
  script puts them back when the file had them (tested: all 5,368 lines of `interpreter.cpp` keep CRLF; 12 lines
  change). `CMAKE_CONFIGURE_DEPENDS` on the patched files: if they change (a submodule reset), CMake configures again
  and re-applies the fix. `.gitmodules`: `ignore = dirty`, so the patched submodule stays out of `git status`.
- **Fix 1, tile loads read as block loads** (the font's i, l, t, I; see G3): `loaded_texture` gains `from_block`
  (`include/fast/interpreter.h`), set true by `GfxDpLoadBlock` and false by `GfxDpLoadTile` and the image-rectangle
  set-up; the eight `ImportTexture*` checks `fullImageLineSizeBytes == sizeBytes` (RGBA16, RGBA32, IA4, IA8, IA16,
  I4, I8, CI4) now also need `from_block`. A tile load of more than one row whose size equals its image's row size
  was always read wrong (the stride must be the image's row); block loads are unchanged.
- **The walker counts them** (`tilesAsBlocks`, logged with 3 examples; not a finding: with the fix they draw
  right): `new-game.txt` has 9,402, all the font's 4x9 glyphs from its 36-wide sheet. Check mode, "A5 G3a tile loads
  read as blocks": a 4x9 tile of a 36-wide 8-bit image counted, an 8x9 one not.
- To offer upstream (Kenix3/libultraship): the same change as a pull request or an issue with the font case.
- **The first two Windows builds failed** (`interpreter.cpp`: "Mac file format detected", then syntax errors):
  CMake's `file(READ)` drops CRs and, on Windows, `file(WRITE)` writes CRLF itself, so the CRs the script put back
  were doubled (`\r\r\n`; the first fix for it, tested on Linux only, still added one). The script now handles the
  text without CRs and writes it as it is, so the file gets the host's line endings (CRLF on Windows, as the
  checkout has); it writes only when the bytes on disk would change (SHA-256 of the file against the text with
  CRLF on Windows), which also repairs the broken files, and checks the file after writing (configuring stops if it
  isn't what was expected). Tested on Linux on copies (a fresh file, Jeremy's broken files: repaired, fixed once,
  identical to the fresh one; a second run writes nothing); the Windows half by Jeremy's build.
- **The black box** (Jeremy's screenshot, a widescreen window, from the exe before G3a): the N64's overscan borders
  (`Graphics::EndList`: 18 and 12 pixels in 320x240 units) inside the 4:3 picture, with Fast3D drawing the 3D scene
  past 4:3 to fill the window. Vanilla is a 4:3 picture: libultraship's "advanced resolution" with a 4:3 aspect
  (CVars `gAdvancedResolution.Enabled` 1, `.AspectRatioX` 4, `.AspectRatioY` 3) renders 4:3 and pillarboxes it.
  Set in Jeremy's `ship-of-amann.cfg.json` to try: Jeremy confirmed, no box. The port's own default for it comes
  next (G3b).
- **Result on Windows:** the third build worked: the libultraship files have their CRLF line endings back with the
  fix in all 12 places, the submodule stays out of `git status`. Jeremy: **the name entry's i, l, t, I are whole**.
  Check 261 passed; `new-game.txt` passes (walk clean, the 9,402 font loads counted; 4,179 frames drawn, 5 dropped).

## G3b: a 4:3 picture by default

Checked here: `--syntax` ok. Windows: Jeremy.

- **`port/main.cpp` `SetPictureDefaults`** (called right after the CVars load the config): when the config has no
  `gAdvancedResolution.Enabled`, sets libultraship's advanced resolution on with a 4:3 aspect
  (`gAdvancedResolution.Enabled` 1, `.AspectRatioX` 4, `.AspectRatioY` 3, `.VerticalResolutionToggle` 0): the
  game renders 4:3 and is pillarboxed in a wider window, with the N64's overscan borders framing it as on a TV
  (G3a's "black box"). A setting saved in the config wins (widescreen: a toggle later). The names are written out:
  `CVAR_PREFIX_ADVANCED_RESOLUTION` is defined for libultraship's own code only.
- Jeremy's `ship-of-amann.cfg.json`: the G3a test setting taken out again, so the port's default is what shows.
- **Result on Windows:** no box in a wide window: the 4:3 picture pillarboxed, with the overscan borders framing it
  (Jeremy's screenshot; the picture inside the borders measures 1266x964, 284:216 = 320x240 less the borders).

## G4: screenshots

Agreed with Jeremy: shots from scripts and with F12 during play; Jeremy looks at them (Claude can't open files from
his PC, but sees images pasted into the chat), and the log carries numbers about each. Checked here: check 265
passed (the PNG also read back by PIL), `--syntax` ok, `new-game.txt` passes on Linux with its timing unchanged (ends
at retrace 4185).

- **`include/port/screenshot.h`, `src/port/screenshot.cpp`** (portable): `Port_ScreenshotRequest(name)` (an empty name:
  `shot-<date>-<time>`; names keep A-Z a-z 0-9 - _) asks for the next frame drawn; the program reads it back and calls
  `Port_ScreenshotSave(pixels, w, h)`, which writes `<folder>/<name>.png` and logs the file, its size, the mean
  colour, the share of black pixels and how much it changed from the last shot (mean difference over 64x48 samples).
  `Port_WritePng`: 8-bit RGB, stored (uncompressed) deflate, written from the PNG specification: no library. On Linux
  nothing is drawn, so a request is logged "not taken". Shots are 16-bit colour: libultraship reads frames back as
  RGBA5551 (`ReadFramebufferToCPU`), the N64's own precision.
- **The last-frame buffer** (`port/gfx_draw.cpp`): a Fast3D frame buffer made at start-up (`CreateFrameBuffer(320, 240,
  320, 240, resize)`: it follows the render resolution); the frame wrapper (`Port_GfxSetLastFrameBuffer`) now copies the
  game's picture into it after the game's list (`gDPCopyFB(fb, 0)`), on the GPU and before libultraship draws its
  menus, so shots have no debug panel. A pending shot is read from it after the frame is drawn. G6 reads the game's
  last frame from the same buffer.
- **Scripts:** `screenshot <name>` (`include/port/script.h`), taken from the frame drawn in that retrace; it takes no
  time, so a script's timing doesn't change. `new-game.txt` takes `new-game-1-title`, `-2-name-entry`, `-3-cinematic`,
  `-4-dialogue` (as it starts), `-5-map`.
- **F12** (`port/debug_window.cpp`, checked every frame like F2; free in libultraship and the default key map): a shot
  named by the date and time. The panel's hint line says so. `port/main.cpp`: the folder is `screens/` next to the exe.
- **Check mode,** "A5 G4 screenshots": a 300x250 PNG (more than one deflate block) written and read back by an
  independent reader (every chunk's CRC, the stored blocks, the rows): the same pixels; the numbers of a known
  picture (25% black); "changed" 0 for the same picture, large for its inverse; the frame with a last-frame buffer
  copies to it and walks clean.
- **Result on Windows:** the shots come out upright and right (Jeremy: the title and the name entry with their
  menus coming up; the cinematic and dialogue shots were taken in their black fade-ins, as expected); F12 works.
  But `new-game-5-map.png` was missing: the map shot is followed only by commands that take no time (`expect`,
  `save-test`, `quit`), so the script ended in the step that asked for it, and the main loop stopped before drawing
  that retrace. **Fix:** the retrace in which a script ends still runs, in `port/main.cpp` and the Linux test
  program alike (a run is one retrace longer: `new-game.txt` ran 4185 retraces, was 4184; every state on the same
  retrace as before).

## G5: texture cache rules

Checked here: check 269 passed, `--syntax` ok, `new-game.txt` passes on Linux (unchanged).

- **What goes stale:** Fast3D's texture cache is keyed by the address of a texture's pixels and of its palette
  (`TextureCacheKey`: the palette's own memory address, `palette_dram_addr`), not by content. Texture pixels sit
  inside Borg files (`bmp` points into the file), which are shared and reference-counted, and every Borg file and
  texture copy comes from the game heap (`HALLOC`, the converters too). So the rule is by memory range, not by
  texture: **every game-heap free** (`N64HeapFree`, `// PORT:` one line) and **every in-place pixel write**
  (`moveBitmap16/32`, Anim.cpp: the moving textures, which write the other bitmap, then swap) report their range.
- **`include/port/tex_cache.h`, `src/port/tex_cache.cpp`** (portable): `Port_TexMemFreed` / `Port_TexMemChanged`
  queue `[start, end)` while the program takes them (`Port_TexSetTaken`; the check mode and the Linux program only
  count); `Port_TexTakeRanges` sorts and merges them; `Port_TexInRanges` looks an address up. Counts: frees,
  in-place changes, textures dropped; `Port_TexReport` logs them at a script's end (and after a Linux `--boot`).
- **`port/gfx_draw.cpp` `DropChangedTextures`:** before each frame is drawn, every cached texture whose pixels or
  palette lie in a queued range is dropped (`Interpreter::TextureCacheDelete`, by address), so the frame that may
  use that memory again uploads it again.
- **The debug switch:** "Clear the texture cache every frame (test)" in the debug panel; the frame wrapper then starts
  with `G_INVALTEXCACHE 0` (Fast3D clears the whole cache). If a scene looks different with it on, a writer is
  missing from the rules. The panel also shows the counts ("Textures dropped").
- **Moving textures in `new-game.txt`** (counted on Linux): 2,657 in-place changes: 604 at the title, 144 in the
  opening cinematic, 1,670 in the first conversation, 238 on the first map (4,294 frees in the run).
- **Check mode,** "A5 G5 texture cache": four ranges (two overlapping, one touching) merged into two and sorted;
  first/last bytes in, the bytes around them out, the queue empty once taken; a game-heap block freed is queued;
  with the switch on the frame starts with `G_INVALTEXCACHE 0`, off it doesn't.
- **Jeremy's first run:** no dark box behind the dialogue text, and a crash ("abort() has been called", nothing in
  any log) when he skipped the opening cinematic about two minutes in.
- **The missing boxes: libultraship fix 2** (`cmake/patch-libultraship.cmake`, "one-row tile loads read with the TMEM
  line width"). The dialogue box is a widget stretching `BORG8_Pixel`: a 1x1 IA8 image, `F8` (white, alpha 8/15),
  tinted black. Fast3D's `GetEffectiveLineSize` (each texture import's row width) also took "row size == loaded size"
  to mean a block load and then used the tile's TMEM line, padded to 8 bytes: a one-row tile as wide as its image got
  a row of 8 bytes, a height of 1 / 8 = 0, and Fast3D skips empty textures, so every box made from that pixel was
  never drawn (from the start menu on). The function now gets fix 1's `from_block` (`tileLoad`), and for a tile load
  the row is the loaded width (9 calls, all in the `ImportTexture*` functions). The walker counts the case
  (`oneRowTiles`): 1,697 in `new-game.txt`, all the 1x1 pixel. Check mode: a 1x1 tile counted, an 8x1 one not.
  Checked here: the script on a copy (fix 1 already in, fix 2 applied, a second run changes nothing), the patched
  Fast3D syntax-checked.
- **The crash:** not reproduced on Linux: `tools/port/scripts/late-skip.txt` (new: Jeremy's path, the cinematic skipped
  6954 retraces in) passes there with the walk clean (first conversation at 8400, map at 10419). So it is on the
  drawing side. An uncaught C++ exception gives exactly that dialog, and libultraship's DirectX code throws on a
  failed call or a shader that doesn't compile. **`port/main.cpp`** now sets a `std::terminate` handler that logs
  "CRASH: an uncaught exception at retrace N, while <phase>: <message>" before stopping; the phase
  (`Port_SetPhase`, `port/port_log.h`) says what was going on: libultraship's events, the game's retrace, dropping
  changed textures, drawing a game frame (Fast3D), a screenshot.
- **Jeremy's second run:** the boxes are back; the cache switch changes nothing; the late skip didn't crash (the
  crash logging stays, should it come back). One thing left: a light line across the top of the cinematic caption
  box. Measured on Linux (the rectangles the game sends in the cinematic): the gradient above the box is drawn from
  y 189.00 to **199.25**, the box from **200.00** (in the game's 320x240 pixels). The N64 drew whole pixels, so
  nothing was left between them; Fast3D draws at the window's resolution and left the strip 199.25-200 empty.
  **Fix** (`src/borg/Image.cpp`, `// PORT:` `PortRectEnd`): `N64BorgImageDraw` rounds every strip's right edge and an
  image's last bottom edge up to a whole pixel (not the strips' bottoms, where two strips meet: a translucent row
  would be drawn twice). After it: the gradient 189.00-200.00 and 0-301.00, as the box. Both scripts pass on Linux.
- **Result on Windows:** the line is gone (Jeremy). `late-skip.txt` passes, retrace for retrace as on Linux (first
  conversation at 8400, map at 10419, end 11019): walk clean, 6,910 cached textures dropped over the run (9,030
  frees, 11,431 in-place changes), the map screenshot taken (the G4 fix confirmed); no crash.

## G6: read-backs (the lens flare, the pause background, the save picture)

Checked here: check 275 passed, `--syntax` ok; `new-game.txt`, `late-skip.txt` and the new `pause.txt` pass on Linux
(the first two with the same retraces and command counts as before).

- **`include/port/gfx_readback.h`, `src/port/gfx_readback.cpp`** (portable): `Port_GfxPixelDepth(x, y)` and
  `Port_GfxLastFrame(pixels, w, h)`, answered by the program (`Port_GfxSetReadback`). Without one (Linux, check mode)
  the depth is 0xFFFC (nothing in front) and the last frame black.
- **`port/gfx_draw.cpp`:** the depth from Fast3D's `GetPixelDepth` (game-screen coordinates; the DX11 and GL
  backends give the N64's z with 0xFFFC for a cleared pixel); the last frame from the last-frame buffer (G4) with
  `ReadFramebufferToCPU`, scaled to the game's screen. The lens flare asks inside the task's done message, after the
  frame is drawn (G3), so the depth is the frame's own.
- **The lens flare** (`src/engine/App.cpp`, `// PORT:`): the sun's pixel's depth from `Port_GfxPixelDepth` instead of
  the game's own depth buffer, which Fast3D never draws into (it stayed 0: no flare ever).
- **`Graphics::getGfxLastFrame`** (`src/engine/Gfx.cpp`, `// PORT:`; closes A4's `PORT TODO (A5)`): first reads the
  last frame into the game's own frame buffer in its format (16-bit RGBA5551, or RGBA8888 for the 32-bit mode), so the
  copy and scaling run as they were; then writes the 32- and 16-bit pictures in N64 byte order (the pause background
  and the load menu's picture are drawn as textures, which Fast3D reads big-endian; the save picture goes onto the pak
  as it is) and reports the picture's memory to the texture cache (the pause background is rewritten at each pause).
- **Check mode,** "A5 G6 read-backs": the depth default; the depth from the program; `getGfxLastFrame` from a fake
  last frame, 4x3 from 320x240 at both colour depths: the right pixels in N64 byte order; the memory reported.
- **`tools/port/scripts/pause.txt`** (new): `new-game.txt` to the map, then Start: the pause menu, with screenshots
  before and in it. **Start while walking is game state 8**, not 3 (`GameTrek`: its menu branch takes the pause picture,
  `GetSnapshot_`, and goes to `GameStateA_8` by default); the debug panel now names 8 "pause menu".
- **Result on Windows:** `pause.txt` shows the pause menu; save and load work (the save loaded to the place it was
  made). The first fight crashed: libultraship's crash handler logged an access violation in
  `move_portrait_to_blip` (`src/combat/ui/Gui.cpp`), reached from the combat screen's first frame.
- **The fight crash (a 64-bit layout trap, as in A4):** `draw_radar_blip` set `isFree` by writing word 3 of the
  blip and `move_portrait_to_blip` cleared `forSummon` as word 5 (written that way to match the ROM's instruction
  order). In the N64 layout (a 4-byte widget pointer first) those are the fields; on PC the pointer is 8 bytes, so
  word 3 is `width`/`height` and word 5 is `side`. No blip was ever free, `get_combat_gui_index_` returned
  `NO_INDEX` (the crash's RCX = 0xFF), and the portrait went to blip 255, past the table. Fixed with the fields
  (`// PORT:`). The search for the same trick found one more, `borg14_func_b` (word 2 of a header), unreachable
  (no Borg type 14 files; noted in the code); no byte-offset writes of the kind. Check mode, "A5 G6 combat radar
  blips" (after the Borg checks, which set up the asset listing): two blips set up with the game's
  `draw_radar_blip` are free, with their sizes and sides, and found; against the old `Gui.cpp` both checks fail
  (255, 255). Check 277 passed.
- **Result on Windows:** the combat screen comes up right (portraits on the radar, the action text). Ending a turn
  (R) crashed: `Actor::UnsetFlag` from `CombatTurn::ClearShownDamage` (`src/combat/Turn.cpp`). The same kind of trap:
  the fighters' actors were read 0x34 bytes after `gGlobals.combatBytes` (`ACTORS_AFTER_COMBATBYTES`), where
  `combatActors` was in the N64 layout of `gGlobals`; on PC it lies elsewhere, so the "actor pointer" was garbage.
  Fixed: `gGlobals.combatActors` itself (`// PORT:`). The other uses of that `state` pointer index inside
  `combatBytes` (bytes 0 and 1); no other offset macros of the kind in the game's code.
- **Two Windows builds failed** before the turn fix could be tried: `Cannot open include file: 'stddef.h'`
  (`libultra/types.h`, compiling `Turn.cpp`): the prompt didn't have the Windows SDK set up, and G3's pin covers MSVC's
  own folder only. **`CMakeLists.txt`** now pins the Windows SDK too: its include folders (ucrt, um, shared, winrt) and
  library folders (ucrt, um; x64), found from the `mt.exe` CMake configured with
  (`<Windows Kits>/10/bin/<version>/x64/mt.exe`: 10.0.26100.0 here), searched before the prompt's.
- **Result on Windows** (after the SDK pin): a whole fight played through, no crash (Z ends a turn; R turns the
  camera); saved after. One artifact: a band of digit fragments above the floating damage number.
- **The damage numbers** (`src/combat/visuals/StatIndicator.cpp`, an original bug, fixed, `// PORT FIX:`): each number
  is a 64x16 IA8 bitmap the game builds from the 16x16 digit images and draws on a plane (`PlaneObj`). It said
  `lods = 1` (two mipmap levels) but allocates and fills only the first (0x400 bytes), so
  `borganim_LoadTextureImage` loaded 0x100 bytes past the bitmap as a second level. The planes draw with texture LOD
  off (`gPlaneObjDlist`: `G_TL_TILE`, combine TEXEL0 x SHADE), and the N64 clamped the tile at 16 rows, so nothing
  showed. Fast3D imports a block load as one texture (64x20 here), and the plane's top edge (t = 16: the bitmap is
  drawn upside down) blended its garbage rows in. Now `lods = 0`: the load is the bitmap itself. No other texture
  the game builds says more levels than it has.
- **Result on Windows:** the band is gone. Three fights played through, chests opened and gold picked up: no
  crash, nothing wrong seen. (The sun and the lens flare: not reached yet; checked when they come.)

## G7: video modes

- **The three modes** (`res_colormode`, `src/engine/globals/graphics.cpp`): Normal Resolution 320x240 16-bit, High
  Resolution 512x240 16-bit, 32 Bit Color 320x240 32-bit; the two high ones need the Expansion Pak, which the PC
  always has (`osGetMemSize` 8 MB). Since G3 Fast3D's native size follows the mode (`FollowVideoMode`), so 512x240 is
  drawn as the same 4:3 picture, as on a TV.
- **Fill colours** (`src/engine/Gfx.cpp`, `// PORT:`): on the 32-bit screen `SomeOtherInit` and `DebugDrawRect`
  packed the colour RGBA8888 (`gDPSetFillColorRGBA32`), as the RDP wants there; Fast3D reads every fill colour as
  RGBA5551 (`GfxDpSetFillColor`: the low 16 bits), so black (0x000000FF) came out blue. Both now pack RGBA5551 in
  every mode (`PORT_FILL_RGBA5551`; the N64 branch is kept). No other fill colours depend on the depth (the depth
  clear is a z value; `Ofunc_rspcode` is unused).
- **Reaching 32 Bit Color:** the options menu's Right goes from Normal to High only, and Left back down (vanilla:
  the 32-bit mode is in the table and `SetGfxMode` accepts it, but the menu never offers it). The save file keeps the
  mode as one bit (`QuestData.cpp`), so a 32-bit save would load as High; vanilla, and unreachable there. For testing,
  the debug window has "Video mode (test)" (shows the screen size and depth) and scripts have `video <0|1|2>`; both
  call the menu's own `selectResMode`, which the game applies between frames (`ResolutionCheck`).
- **Already right for the other modes:** `getGfxLastFrame` reads the 32-bit screen (G6, checked in both depths); the
  2D drawing scales by the screen width (`sImageHScale`); the lens flare's x uses `(u16)(GetHRes() / 320)`, which is 1
  at 512 wide too, so in High Resolution the flare tests the depth at the 320-wide position (vanilla; left as it is).
- **Check mode**, "A5 G7 video modes": fill colours from `SomeOtherInit` and `DebugDrawRect` (black, white, a colour)
  are RGBA5551 in both depths (the 32-bit case fails with the old code); the three modes are accepted by
  `SetGfxMode`. Check 280 passed.
- **`tools/port/scripts/video-modes.txt`:** a new game to the first map, then High Resolution (map, pause menu),
  32 Bit Color (map, pause menu) and back to Normal, with screenshots `video-*.png`. On Linux: passed, 4733
  retraces, walker clean.
- **Result on Windows:** `video-modes.txt` passed; the six screenshots look like the game in every mode, the
  borders black (also in 32 Bit Color), High Resolution the same 4:3 picture, the pause backgrounds right. The
  options menu's switch to High Resolution works too. G7 done.

## G8: wider coverage

- **Where the scripts can look now** (`Port_GameStatus`, `src/engine/Boot.cpp`; `<what>` in `include/port/script.h`):
  `pause` (the pause menu's page: 0 options, 1 party, 2 calendar; -1 closed), `options` (the options page's
  sub-page: 0 the list, 1 settings, 2 theatre, 3 the Controller Pak page) and `widgets` (open in the widget
  handler). Read only while the pause menu is in the widget handler's list (the pointer outlives the menu). The debug
  panel shows the pause and options page.
- **`hold <buttons>` / `release`:** buttons held across commands (the item details show only while C-down is held).
  `press` now adds to held buttons.
- **A script's own Controller Pak** (`Port_ContPakPath`, `src/port/contpak.cpp`): a scripted run uses
  `saves/script-pak-1.mpk`, deleted at the start, so every run starts from an empty pak and the player's saves are
  never touched (`new-game.txt`'s save round trip ran on the player's pak before).
- **What the pause menu offers on the map** (`WidgetOptionsMenu::MakeScrollList`): Load Game, Save Game, Options,
  Theatre, Credits, Help (Help is a conversation, game state 12). It opens on the options page; the list keeps its
  place between visits.
- **`tools/port/scripts/menus.txt`:** the options list; the load page (empty pak); the save page, a new save made
  through the menu (A, A); settings; theatre; the load page with that save, loaded back (game state 8 -> 1); the
  party page's four lists and an entry's details; the calendar. 14 screenshots `menus-*.png`. On Linux: passed,
  6462 retraces, walker clean; `new-game.txt`, `pause.txt`, `video-modes.txt` still pass (the save round trip on the
  script pak).
- **Result on Windows (first run of `menus.txt`):** it passed; the options, load, save, settings and theatre pages
  look right, but the **party page and the calendar were cut into shifted bands** (labels of the background picture
  twice, at two places), and **the save's picture on the load page was black**. Jeremy also saw the bands playing.
- **The bands: libultraship fix 3** (`cmake/patch-libultraship.cmake`): Fast3D's texture cache told textures apart by
  address, format, palette and size in bytes, not by shape. `N64BorgImageDraw` draws a picture in strips as wide as
  the visible part: while a pause page slides in, the background's strips are narrower (240x8 has the bytes of
  320x6), at the same addresses, so once the page stood still the full-width strips came back from the cache with
  the narrow ones' shape. The key now has the load's row length and the image's (`line_size_bytes`,
  `image_line_size_bytes`, set in `ImportTexture`). The walker counts such loads (`shapeClashes`, logged with
  examples: 240 in `menus.txt`, all while the party page slides in; none in the other scripts); check mode: a 320x6
  strip after a 240x8 one is counted, the same strip twice is not.
- **The black save picture:** both saves on Jeremy's PC (his own and the script's) hold an all-black picture
  (0x0001 in every pixel), while the pause background, read from the same last frame in the same retrace
  (`GetSnapshot_`: the background, then `QuestData::TakeSnapshot`), was right. With a fake last frame on Linux the
  picture comes out right, so the second read on Windows is the suspect. The last frame is now read once per drawn
  frame and kept (`Port_GfxLastFrame`, `src/port/gfx_readback.cpp`; `Port_GfxReadbackNewFrame` after each drawn
  frame); check mode: two reads in one frame call the reader once, a new frame reads again. Each read is logged
  ("read-back: the last frame, 320x240, N% black") so the next run shows what Windows gives.
- **Scripts that walk and fight** (`include/port/script.h`): `walk-to <x> <z> [within N] [timeout N]` steers the stick
  towards a whole-map position (the camera's look is the stick's up) and stops there or when the game stops walking;
  `press-until` takes a sequence of buttons pressed in turn (`A,A,Z`); `<what>` `combat` (`gGlobals.combatBytes[0]`).
  The game status has the player's position and the camera's direction while walking; the debug panel shows the
  player's position and the combat state.
- **`tools/port/scripts/fight.txt`:** the first map, south to the traders (a long conversation), north-east to the
  field, a Giant Rat; the fight played with A, A, Z; the results (B, B) and the loot (A); back on the map. Seven
  screenshots `fight-*.png`. Found on Linux by logging the wanderers' positions (13 on the first map: bats, rats,
  minotaurs, a goblin...) and trying routes. On Linux: passed, 11530 retraces (about 3.2 minutes), walker clean.
- (The `#`s after the hero's name in dialogue text are the game's name placeholder; the text widgets skip them.)
- **Result on Windows (second run):** 284 passed; `menus.txt` and `fight.txt` passed, walker clean. The party page and
  the calendar are right now (fix 3 works). The fight's screenshots look right (the traders, the field, the rat, the
  results and loot pages, the map). **The save picture is still black**, and the log shows why it isn't the second
  read: every read of the last frame is 100% black, the first one too. So the pause background has been black on
  Windows all along (hard to see: it is darkened, and the menu covers most of it). Screenshots, which read the same
  buffer right after a frame is drawn, are right. Next: a diagnosis run (`port/gfx_draw.cpp` logs each read at the
  game's size and at the buffer's own size, and a 320x240 read at each screenshot).
- **The diagnosis run** (Jeremy's own play, loading his save and pausing): the read was black at the game's size and
  at the buffer's own size alike, so it isn't the read. On Linux the walker showed why: **the frame drawn just before
  a pause is nearly empty** (80 commands, a black screen; the map's frames have ~12,400). The port kept only the last
  frame drawn. The game, though, reads `FrameBuffers[bufferChoice]`: the buffer it is about to draw into, which on
  the N64 still held the frame from two frames back, the map.
- **Fixed by keeping both:** two last-frame buffers (`port/gfx_draw.cpp`), one for each of the game's frame buffers;
  each frame is copied into the one standing for the buffer it was drawn into (`task->framebuffer`), and the game's
  read takes the copy of `bufferChoice` (`Port_GfxLastFrame(..., buffer)`, `PortReadLastFrame`), as on the N64.
  Screenshots read the frame just drawn. The diagnosis reads are gone; each game read is still logged ("read-back:
  frame buffer N, 320x240, N% black"). Check mode: with the game about to draw into buffer 1, buffer 1's copy is
  read. Check 285 passed.
- **The faint menu behind the Options and Theatre pages:** Jeremy checked in play: nothing shows through. The
  screenshots were taken during the pages' cross-fade (not a bug).
- **Result on Windows:** 285 passed; each game read now has the picture (20.6% black: the map), and the save's picture
  on the load page shows the map (`menus-07-load.png`). G8 done.

# The project's new name: Ship Of Amann (2026-10-24)

Jeremy renamed the project from Gwernia Reborn to **Ship Of Amann** (the repository too). Every reference to the old
name changed with it: the program is `ship-of-amann.exe` (CMake project and target `ship-of-amann`), its settings
`ship-of-amann.cfg.json`, the port's log `logs/ship-of-amann-port.txt` (lines start `[amann]`), libultraship's own log
`logs/Ship Of Amann.log`, the debug panel's CVar `gWindows.AmannDebug`, and in `cmake/patch-libultraship.cmake` the
helpers `amann_lus_replace` / `amann_count` / `AMANN_LUS_DIR` and the marker comments in the patched code
(`/* ship-of-amann fix */`). "Gwernia" in the game's own names (the castle, maps, flags, Borg files) is the game's
kingdom and stays. Earlier sections of this log were updated to the new names too.

## G9: wrap-up

- `docs/PORT_PLAN.md`: stage A5's status (done, the lens flare not yet seen), G4 and G9 ticked (G4 had been done and
  committed but not ticked), the screenshot format corrected (PNG), and "A5 result: what later stages inherit".
- The HANDOFF note (in the claude.ai project) brought up to date for the next stage.
- The project folder on Jeremy's PC was renamed to `Ship Of Amann` after the last build: the build folder
  (`build/dev44`) still holds the old folder's absolute paths (CMake cache, vcpkg), so it is configured afresh once.

# Stage A6: audio

Planned with Jeremy on 2026-10-24 (the plan is stage A6 in `docs/PORT_PLAN.md`): a native synthesizer doing what the
ROM's libultra synthesizer and the RSP's audio microcode did, mixing inside `alAudioFrame`, libultraship's audio
player for output.

## S1: reference notes from the ROM

- **How:** no MIPS disassembler on the PC and no network for pip there, so a small one was written for the session
  (Python, outside the repo), labelled with `docs/reference/symbol_addrs.rev1.txt`, run over the ROM's audio library
  (ROM 0xC4210-0xC8490: 57 functions, synthesizer to `alSynAllocFX`). What it showed is written up in PORT_PLAN.md
  ("The ROM's synthesizer"), as behaviour; no code was copied.
- **What differs from stock libultra:** the loader has a third type, 8-bit raw (its own pull at 0x800C4A24, addressing
  bytes), and hands the type to the game's sample loader as its state (that's how `dmaProc` tells 8-bit from 16-bit);
  setting a raw wavetable keeps the voice's sample position (the read pointer starts at `base + sample`), which DCM's
  sample-position command relies on. The rest (players, events, the envelope mixer, the resampler, the buses) is
  libultra's.
- **Settled by it:** the reverb gets nothing (the pan table's last entry is 0, and every voice has fxMix 0), so A6
  needs no reverb unit; the game's 1000 us is 44 samples between player calls but a 32-sample ramp; the game's volume
  is squared by the envelope mixer.
- **Tables from the ROM** (`include/port/audio_tables.h`, `src/port/audio_tables.cpp`): the resampler's 64 x 4
  coefficients in the microcode's data (ROM 0xD7F10) and libultra's `eqpower` (ROM 0xE5C50), read when first needed
  and checked by SHA-1 (`Rom::Sha1Of`, new in `include/port/rom.h`).
- **Check mode** (`port/check_audio.cpp`, section "A6 S1 synthesizer tables", 6 checks): both tables read and match;
  `eqpower[0]` 32767, `eqpower[127]` 0, `eqpower[64]` 23026; resampler rows sum to 32753..32784; phase p is phase
  63 - p reversed; phase 0 is (3129, 26285, ...). On Linux: 291 passed, 0 failed.

## S2: the synthesizer

- **`src/port/audio_synth.cpp`** replaces the `al*` stubs (`src/port/ultra_stubs.cpp` keeps `alHeapInit`,
  `alHeapAlloc` and `osAiSetFrequency`). One synthesizer, its records in the file (not the game's audio heap): 32
  voices, a pool of 96 updates (`maxUpdates`; changes beyond it are dropped, as libultra drops them).
  - CPU side, from the ROM's code: players called by time before the frame is made (ties to the list's head), times
    rounded down to 16, `_timeToSamplesNoRound` / `_timeToSamples`; events queued per voice and applied by the
    envelope mixer when the frame reaches them, in pieces of 160 samples; `_getRate` and `_getVol` transcribed with
    the ROM's constants; the raw loader with its loop, end and kept-start rules (16-bit big-endian, 8-bit signed);
    the resampler's ratio cap, 1/32768 steps and carried fraction.
  - Microcode side, from its documented behaviour: the 4-tap resampler over the ROM's table, keeping 4 samples and
    the position fraction; the envelope mixer's exponential ramps (a multiplier per 8 samples, linear steps inside,
    stopping at the target), gains rounded `(vol * dry + 0x4000) >> 15`, each voice added to the left and right
    buses with saturation. The effect bus is not made (always silent here).
  - `alAudioFrame` writes the frame straight into the game's buffer (interleaved left/right, host byte order) and
    returns one marker command, so `CreateAudioList` still sends its task.
  - Numbers for logs and the panel: `Port_AudioGetStats` (frames, samples, player calls, dropped changes, reads
    outside a sample, unsupported types, clipped samples, voices playing, peaks).
- **`include/port/libaudio.h`**: `PVoice_s` moved here from `include/audio/SFX.h` (the game's two reads and its one
  write keep their names: `decoder.sample`, `decoder.loop.count`); `ALPlayer` gains `samplesLeft`; `ALVoice` keeps
  its config; `AL_ADPCM_WAVE` (counted as unsupported); the stats. Header change: everything recompiled.
- **Check mode** (`port/check_audio.cpp`, "A6 S2 the synthesizer", 16 checks), changes made inside a test player's
  handler as the game makes them: 1004 player calls per player over 44,160 samples, the later-added player first;
  a 1 kHz tone at 1000.0 Hz with left 2851 / right 2887 (computed 2855 / 2891 from the squared volume and the pan
  table), click-free start (first 8 samples peak 2); pitch 0.5 at 500.0 Hz; pan 0: right exactly 0; an 8-bit tone
  at the same level; a 1000-sample one-shot stopping at 1056 (the 160-sample piece rule) with silence after; a loop
  of count 2 ending at exactly 5000 samples, count 0; a start at sample 500 kept (1236 a frame later); stop: silence
  and a frozen position; volume 0: silence; 32 voices clip at full scale with their signs kept; 100 changes at once:
  4 dropped. On Linux: 307 passed, 0 failed.
- **In the game (Linux, a throwaway harness writing what `osAiSetNextBuffer` gets):** over `new-game.txt` the title
  music comes out around -31 dBFS RMS (peaks about -18 dBFS), the first map quieter (-40 to -50); most energy under
  1 kHz; no clicks (the largest step between samples 2,255); no DC to speak of. 77 s of sound for 70 s of play: until
  S3, `osAiGetLength` is 0, so the game makes 816 samples a frame. `new-game.txt` passes.

## S3: output

- **`src/port/audio_out.cpp`** (`include/port/audio_out.h`, shared): the game's `osAiSetNextBuffer` and
  `osAiGetLength` now call `Port_AiSetNextBuffer` / `Port_AiGetLength` (`// PORT:` in `src/audio/Audio.cpp`;
  libultraship defines both as empty functions, so they can't be replaced by name). The samples go to an output
  (`Port_AudioSink`: frames held, play), set by `port/main.cpp` to libultraship's player through its bridge
  (`AudioPlayerBuffered`, `AudioPlayerPlayFrame`; WASAPI on Windows, 44100 Hz stereo). What the game is told:
  - with an output: what it holds beyond a latency target (CVar `gAmannAudioLatency`, 1600 frames by default, about
    36 ms; the output then holds about 70 frames over it);
  - in a scripted run, with no output, or with one that holds nothing for 120 retraces (logged once): a model of the
    N64's audio interface, ticked by `Port_SchedRetrace` (`Port_AudioOutRetrace`): buffers played in turn, 735
    samples a retrace, and **what is left of the buffer playing now**, as the N64's register reported. (A first try
    counted every buffer waiting, the one just handed over too: the game then always saw more than its 80 samples of
    slack and made the minimum, 720, every frame. Simulated before the fix: with the N64's rule it balances at
    exactly 735.)
  - Underruns are counted (the output empty after it had started). A line every 600 retraces: peak and RMS dBFS,
    buffer lengths, the pacing, the output's range, underruns, voices playing, player calls, tasks, clipped
    samples, dropped changes, bad reads.
- **The minimum per frame:** `audioLengthMin` is `samplesPerFrame - 16` (720; `// PORT:` in `AudioProcInit`). The
  N64's 59.83 retraces a second used about 737 samples a frame, so its 736 let the queue drain; at 60.00 a frame uses
  735, and without this the game could only make more.
- **The audio task:** `Port_AudioTask` is the scheduler's audio handler (`port/main.cpp` and the Linux harness): it
  checks the task's list is the synthesizer's marker and counts it. `osAiSetFrequency` returns the rate asked for (no
  longer a stub).
- **F2 panel:** a sound section (last 10 s's peak and RMS, voices playing, the queue and pacing, what the output
  holds, the last buffer's length, underruns, clipped samples, dropped changes, bad reads, the options' music and
  effect volumes).
- **Check mode** ("A6 S3 pacing", 2 checks): the game's own formula against the model clock (buffers 720-752 samples,
  735.00 on average) and against a fake output playing 735 a retrace (735.00 on average, the output holding
  1666-1681 frames for a target of 1600, no underruns). On Linux: 309 passed, 0 failed; `new-game.txt` passes, its
  buffers 720-752 samples after start-up, no underruns.
- **First Windows play: a crash at the intro's end** (retrace 786, the title appearing): an access violation reading
  a sample (`ReadSample`, from `alAudioFrame`). Reproduced on Linux with a throwaway harness whose fake output drains
  like Jeremy's PC (59.7 retraces a second, with jitter): voices' wavetables full of sample data. The cause was S3's
  pacing: with a real output, `Port_AiGetLength` could report more than 816 samples queued (the output holding more
  than its target, here over a load hitch), and the game's `(736 - queued + 80) & ~0xF`, stored in 16 bits, wrapped to
  about 65,000; `alAudioFrame` then wrote that many samples into an 816-sample buffer and over the game's audio
  records. The N64's register counted only the buffer playing, so it never reported more than one buffer. **Fixed:**
  the game is never told more than 816 (`kAudioOutMaxQueued`). With it the same harness plays 3,000 retraces through
  the intro's end clean.
- **A guard as well** (`SampleInMemory`, `src/port/audio_synth.cpp`): a sample is read only if it lies in the game's
  arena; otherwise silence, counted (`badSamples`, in the 600-retrace line) and the first 8 logged. On the N64 the RSP
  read samples by DMA with 24-bit addresses, so a stale pointer read other RAM and never crashed; on PC it could.
- Check mode, two more: an output holding 9000 frames tells the game 816; a sample outside the game's memory plays
  as silence, its reads refused. On Linux: 311 passed, 0 failed; `new-game.txt` passes.
- **Result on Windows** (Jeremy's play, about 10.7 minutes: the intro to the title by itself, a new game, the first
  map, cutscenes, a battle, a chest): no crash; to Jeremy it **sounds as he remembers it, at a good volume**. The log:
  buffers 720-768 samples (816 just after loads), the output 1636-1975 frames for its 1600 target, 0 clipped, 0
  dropped changes, 0 samples outside memory, all tasks the synthesizer's; 2 underruns, both in windows where the
  output dipped to its minimum (loads), none in steady play. 311 checks passed.
- **F2's sound lines** flickered (the queue moves 200-300 samples a frame as the output drains): they are now made
  twice a second, the queue and the output shown as their ranges over that half second.

## S4: WAV dumps and audio in scripts

- **Script commands** (`include/port/script.h`, `src/port/script.cpp`): `audio-dump <name>` records everything handed
  to the DAC as `audio/<name>.wav` (`build/dev44/audio/` on Windows, git-ignored) until `audio-dump stop` or the
  script's end, and logs its length, levels and the SHA-1 of its samples; `expect audio loud|silent [last N]` fails
  unless the last N retraces' sound (default 60) has an RMS above -60 dBFS (loud) or a peak below -80 dBFS (silent).
  Both in `src/port/audio_out.cpp` (`Port_AudioDumpStart/Stop`, `Port_AudioLevels`: a ring of the last 600 buffers'
  levels).
- **`new-game.txt`** records its sound from boot and expects it loud at the title, in the opening cinematic and on
  the first map. On Linux: RMS -32.0, -33.7 and -37.1 dBFS there; the dump is 69.72 s (4,185 retraces x 735 samples,
  the fixed clock exactly), SHA-1 `c6783eebf0f231caef69b856e22584904f94b28a`, the same on a second run, bit for bit.
- **`tools/port/audio_report.py <wav> [window s] [--compare other.wav]`** (numpy; Claude's side): levels per window,
  the longest silences, clicks (steps over 12000), DC, energy by band, a rough beat period, times in seconds and
  retraces. On the `new-game` dump every feature matches the script's log: the title music about -31 dBFS RMS; the
  largest step (3,826, no clicks) at retrace 1556, where the script skips the cinematic; short silences inside the
  first conversation (retraces 2452-2593) and as it ends and the map loads (3487-3584); the map about -39 dBFS; 83% of
  the energy under 250 Hz; DC -7 (about -73 dBFS; most likely the mix's truncating shifts: one to compare with an
  emulator some time).
- **Check mode** ("A6 S3 pacing", 2 more): the levels of a +-1000 square wave (-30.31 dBFS) and of silence. On Linux:
  313 passed, 0 failed.
- **Result on Windows:** 313 passed; `new-game.txt` passed with the same three levels, and its dump has **the same
  SHA-1 as Linux's** (`c6783eeb...f94b28a`, 69.72 s): the two make the same sound, bit for bit. In a script the model
  clock, not the output, paces the game, so the output ran about 0.1 s behind (4,558-4,894 frames queued) with one
  underrun near the start; only scripts do this (Jeremy's play held 1,636-1,975).

## S5: the listening pass

- **Every script records its sound** (`audio-dump <script>` at the top) and checks it is heard where it should be:
  `new-game` (the title, the opening, the first map), `pause` (the map, the pause menu: the map's sounds go on under
  it), `late-skip` (the opening nearly two minutes in, the map), `video-modes` (after each video mode change),
  `menus` (the settings page, and the volume test below), `fight` (the fight, the results, the map afterwards).
- **The options' volumes** (`menus.txt`, the settings page): effects 100 and music 65 to start; hold Left on each to 0
  -> `expect audio silent` passes (every sample 0); music to 100 -> loud again (-32.6 dBFS, louder than at 65);
  effects back to 100. Scripts can wait for and expect the volumes: `music`, `effects` (0-100; `Port_GameStatus`).
- **`expect audio heard`** (new): some sound in the window (peak above -50 dBFS), for places with sparse sounds. Found
  with `fight.txt`: after the fight its "loud" checks failed with a whole silent second. Traced (throwaway logging of
  the song player's adds and removes): the battle music (8 channels, looping) is removed by `clear_music_values` as the
  fight ends; the results' sounds come in bursts with 3-second gaps; and **this part of the first map has no area
  music at all**: nothing goes through `update_BGM_` there (that path adds the music at volume 165, until removed).
  The music heard on the first map is an audio bubble's (the same 8-channel piece added at volume 1-3 and raised with
  the distance, the traders' by its levels); the rest are one-channel ambient sounds. Before the fight the same field
  measured -42 to -55 dBFS with silences up to 3.9 s, so the quiet after it is how that place sounds. (The results'
  one-channel sounds that `playerdata_remove_dcm` removes before they play a frame are added and removed in the same
  game frame: never heard on the N64 either, where the audio also ran once a retrace.) The results and the map
  afterwards now use `heard` over 4 s and 10 s.
- **On Linux all six pass**, each with 0 clipped samples, 0 dropped changes, 0 bad reads, 0 samples outside memory.
  Their dumps' SHA-1s (what Windows must match): new-game `c6783eebf0f231caef69b856e22584904f94b28a`, pause
  `4e97a01443f1fb426f8f7bdfa723546fc94da70e`, late-skip `20787b36fbf2e84330693e9ef6f088a0f93bd48a`, video-modes
  `ae97823a2cc445716862850c2b10408c7f2d1c7f`, menus `cef178ba3a99ed0849e9be49da1b19b6039e2663`, fight
  `97ee76f122bf9f3a84b7dbb42d3f8a671cbce2ad`.
- **Result on Windows:** 313 checks passed; all six scripts passed; **all six dumps have the Linux SHA-1s** (hashed
  from `build/dev44/audio/*.wav`). Jeremy listened through them: "everything sounded as the old IP as much as I can
  possibly remember. crisp and good."

## S6: wrap-up

- `docs/PORT_PLAN.md`: stage A6 marked done; "A6 result: what later stages inherit" written (the sound path, the rules
  that must hold, pacing, the testing tools, what is left open, and the next pass: 2D texture filtering, a toggle,
  agreed with Jeremy).
- Stage A6 done: 313 checks; six scripts that record their sound, the same on Linux and Windows bit for bit; to
  Jeremy's ears the music and sounds are as he remembers them.

# Stage F: 2D texture filtering

Planned with Jeremy on 2026-10-25 (PORT_PLAN.md, "Stage F": what the code does now, the decisions, how we check). The
study used a throwaway copy of `src/borg/Image.cpp` that logged every `N64BorgImageDraw` with its callers
(`backtrace` + `addr2line`) over four scripts: it is what the kinds table in PORT_PLAN.md comes from. Clouds alone made
most of the 2D draws (continuous scales 0.2-1.1), which decided that untagged draws stay vanilla.

## F1: kinds, settings, pixel mode

- **`include/port/image2d.h`, `src/port/image2d.cpp`** (portable): the kinds (`PORT_2D_OTHER` untagged, `TEXT`, `MENU`,
  `HUD`, `COMBAT`, `LOGO`, `PICTURE`), `Port_Image2DScope` (an RAII tag; nested scopes restore the outer kind), the two
  settings (`Port_Image2DSetSetting(pictures, filter)`), the per-kind override, `Port_Image2DFilterFor(kind)` (OTHER is
  always vanilla), names and parsing, draw counts per kind and filter with a log line (`Port_Image2DReport`: in the
  600-retrace summary and at a script's end), and the `render` request.
- **The tags** (each one `// PORT (stage F)` line): `Font.cpp` (the three glyph draws: text), `WidgetBorg8::Render`
  (menu, or picture when the image is at least 128x128: the pause background, the intro and item pictures; keeps an
  outer tag), `WidgetBorg8Combat::Render` and `WidgetCombatRadar::Render` (combat), `draw_hud_elements` (HUD),
  `draw_screenshot_background` (picture), `TitleSplash::Borg8` (logo). The splash licence line (a 102x9 widget) counts
  as menu. Clouds and Skyobjects stay untagged.
- **`N64BorgImageDraw`**: five `// PORT` lines: the filter for the current kind, the count, `G_TF_POINT` before the
  image's rectangles in pixel mode and `G_TF_BILERP` back after them (borg8DlistInit's state). Sharp mode comes in F2.
- **Settings:** CVars `gAmann2DFilter` and `gAmann2DPictures` (0 vanilla, 1 sharp, 2 pixel), read at start by
  `port/main.cpp` and logged ("2D filter: ..."). The F2 panel: "2D filter" and "Pictures" combos (saved to the CVars) and
  a "2D kinds (override, test)" tree with a combo per kind and its draw count.
- **Scripts:** `filter-2d <vanilla|sharp|pixel> [2d|pictures|<kind>]` and `render <height>|window` (the frame drawn that
  high through libultraship's advanced-resolution CVars, applied by `port/main.cpp` before the retrace; Linux logs it).
  The Linux harness takes `FILTER2D=sharp|pixel` for both settings.
- **Linux:** 313 checks; the six scripts pass with the setting off, and new-game, pause, menus and fight pass with
  `FILTER2D=pixel` (the walker clean: the two extra commands per image are ordinary other-mode changes). The log's 2D
  line shows the tags working: e.g. menus' settings page "text 15864, menu 5796, hud 1680, picture 979", the fight
  "combat 3000", the title "logo 216"; "other" (the clouds) stays vanilla in every run.
- **Result on Windows:** build clean, 313 checks; the 14 `menus-*.png` screenshots pixel-identical to the A6 ones
  (vanilla unchanged; PIL diff); the play log shows the settings and the kinds switching. Jeremy: pixel mode fixes
  the dialogue text, the portraits, the map, the journal and the HUD; "Pictures" fixes a page image with text baked
  in behind the front menu (the >= 128x128 rule; which image, in F3). Claude couldn't view the screenshots this
  session (no file-staging tool); Jeremy's eyes judged F1.

## F2: sharp mode

- **`src/port/image2d_sharp.cpp`** (portable; the header's "Sharp mode" section): a copy of the image with every
  texel repeated kx by ky times (k = the final scale rounded, 1-8, and the copy no wider than the image command's
  4096), keyed by the source's pixels, palette, format, size and k. 4-bit pictures widen so a texel is a byte:
  I4 -> I8 (x 17), IA4 -> IA16 (intensity x 36, alpha 0 or 255: Fast3D's own conversions, so the picture is the
  same), CI4 -> CI8 with its 16 colours in a 256-colour palette of the copy's own. The rest keep their format and
  N64 byte order, so Fast3D loads them as it loads the originals.
- **The draw** (`Port_Image2DDrawSharp`, called from `N64BorgImageDraw`'s hook; nullptr when k would be 1 on both
  axes or the format is unknown, and the vanilla path draws): the same screen rectangle as the vanilla draw (10.2,
  the far edges rounded up as `PortRectEnd`), the copy's visible part loaded in blocks of at most 1016 texels each
  way (the tile fields are 12 bits, the tile's line field 9 bits of 8-byte words), each block from a pointer at most
  8 texels before its first texel (an odd pointer is a marked segment address to Fast3D: found by the walker in the
  pause menu, 285 findings, before the alignment), dsdx/dtdy = 1024 x k / the scale. Fast3D doesn't enforce the
  4 KB TMEM, so the blocks can be that big.
- **Lifetime:** `Port_TexMemFreed/Changed` now also call `Port_Image2DTexMemChanged`, which drops the copies of
  the freed or rewritten source (the pause snapshot) and reports each copy's own memory to the texture cache
  (reentry guarded); `Port_Image2DRetrace` (in `Port_SchedRetrace`) drops copies unused for 600 retraces. The
  walker treats a copy's address as a pointer (`Port_Image2DOwns`): the program's heap can sit in the 32-bit range
  it reads as a segment address (it did on Linux).
- **The frame scale** (`Port_Image2DSetFrameScale`): `port/gfx_draw.cpp` sets it after each frame from Fast3D's
  frame size over the game's screen (logged when it changes: the window resized, `render`, a video mode); the Linux
  harness has no frame, so 4.5 (k 5, like 1080p).
- **Check mode** ("F2 sharp 2D copies", 15 checks, `port/check_gfx.cpp`): every format's 3x2 copy of a 6x4 picture
  texel by texel; a 320x240 CI8 picture at 4.5x drawn as 4 blocks, the list walking clean, its outer edges equal to
  the vanilla draw's 48 strips', dsdx 5120; k rounded (1.35 -> the vanilla path), capped at 8, kept inside the
  width field (a 1000-wide picture at 6x: 4 across); the source rewritten dropping its copies and the cache told;
  the idle drop at the 601st retrace. A first version overran a 400-command vanilla list (48 strips x 11) and
  corrupted the heap: 1200 now.
- **The log's 2D line** gains the copies: menus' settings page "sharp copies 49 (7124 KB), made 154, dropped 105";
  the F2 panel shows the same.
- **Linux:** 328 checks; all six scripts pass with `FILTER2D=sharp`, the walker clean; `new-game.txt` with the
  setting off still makes the A6 sound dump (`c6783eeb...`), so the game's behaviour is unchanged.
- `filter-2d-quick.txt` now shoots each of its three places at vanilla, sharp and pixel (9 screenshots).
- **Found on Windows (Jeremy's play):** a "Debug Assertion Failed" dialog while skipping the opening with the F2
  panel's kinds tree open, and the per-kind dropdowns unusable while their counts changed. One cause: the combos'
  labels carried the live draw counts, and ImGui identifies a widget by its label, so an open dropdown lost itself
  each time a count changed (and ImGui asserted). Fixed: `PushID` per kind, a label-less combo, the counts as text
  beside it. (The 2D report line also got a bound before each entry.)
- **Result on Windows:** build clean, 328 checks, `filter-2d-quick.txt` passed (9 shots); Jeremy played with sharp
  and every kind's override (fights and pictures included; 93 copies made, 237k blocks drawn), no crash after the
  panel fix.

## F3: the looking pass

- Done by Jeremy's eyes at his window (1825x1369: 5.7x the game's screen, a fractional scale) with the F2 panel and
  the quick script, every kind at vanilla, sharp and pixel. **Pixel wins:** "everything looks much better with pixel:
  crisp, and the portraits look way better as pixel art than abstract art." Sharp stays as an option. The contact
  sheets at 720/1080/1440/2160 were not made: this session had no file-staging tool for Claude to view images; the
  `render` command is there for when it does.

## F4: wrap-up

- `docs/PORT_PLAN.md`: stage F marked done, "F result: what later stages inherit" (the toggle and Jeremy's choice,
  the kinds and the tagging rule for new 2D code, the rules that hold, the tools, what is left).
- Stage F done: 328 checks; the six scripts pass with the setting off and with sharp or pixel forced; vanilla
  pixel-identical to A6; Jeremy plays with pixel.

## F5: crisp and smooth (the names and the default)

- Jeremy, after F3: the smoothed 2D is not how the game looked on a console (the blur was one pixel there), so the
  choice is **crisp** (F1's pixel) or **smooth** (F1's vanilla), crisp the default, one setting (the pictures too).
  Decided and written up in PORT_PLAN.md ("Decided after the looking pass").
- `include/port/image2d.h`: `PORT_2D_SMOOTH` (0), `PORT_2D_SHARP` (1), `PORT_2D_CRISP` (2); one setting,
  `Port_Image2DSetSetting(filter)`, crisp until set; the names "smooth", "sharp", "crisp" (the old words vanilla and
  pixel still parse, so F1-era scripts and `FILTER2D` values work). `gAmann2DPictures` is gone; `port/main.cpp` reads
  `gAmann2DFilter` with default crisp. `filter-2d <filter> [<kind>]` (the words `2d` and `pictures` still accepted,
  both meaning the setting). The F2 panel's combo shows "Crisp (pixel art)" and "Smooth (the N64 filter stretched)",
  and "Sharp (CVar only)" only while the config has it. The log's 2D line: "setting crisp; other N smooth, ...".
- `filter-2d-quick.txt` shoots smooth, sharp and crisp (file names `-smooth`, `-sharp`, `-crisp`).
- **Linux:** 328 checks; new-game, menus, fight and the quick script pass at the default (crisp), the walker clean;
  pause passes with `FILTER2D=smooth` and `=sharp`.
- **Consequence for the regression check:** the six scripts' screenshots are crisp by default now; a pixel diff
  against `build/dev44/screens-a6/` needs `filter-2d smooth` at the script's top (or the CVar at 0).

# Stage G: the 2D filter in the options menu

Planned with Jeremy on 2026-10-25 ("Stage G" in PORT_PLAN.md): one line on the settings page, saved to the config.

## G1: the line

- `include/port/image2d.h`, `src/port/image2d.cpp`: `Port_Image2DOptionText()` ("2D Filter: Crisp" / "Smooth" /
  "Sharp"), `Port_Image2DOptionFlip()` (crisp <-> smooth, sharp -> crisp; calls the saver; logs "options: 2D filter
  ..."), `Port_Image2DSetSaver`. `port/main.cpp` sets a saver that writes the CVar `gAmann2DFilter` (libultraship
  saves the CVars with the rest of the config).
- `src/ui/menus/options/OptionsConfig.cpp`: `optionTitles[3]` is the filter line (`WClipTXTSafe`: the text is copied,
  as `ChangeWidgetText` replaces it), rename moves to `[4]`; `optionsMenu.h`: five lines. `OptionsConfigControl.cpp`:
  `Options_Filter2D` between the resolution and the name; a `case` in Left and Right (the same flip, with the cursor
  chirp). The resolution's Left case got braces so a case can follow its `u8 current` (g++ "jump to case label").
  Up/Down needed no change: the Expansion-Pak skip lands on the filter line, which always exists.
- `Port_GameStatus.filter2D`; script `<what>` `filter2d` (0 smooth, 1 sharp, 2 crisp).
- `menus.txt`: after the volume test, three Downs to the filter line, `expect filter2d 2`, Right -> `expect filter2d
  0` and `screenshot menus-05b-filter-smooth`, Left -> `expect filter2d 2`.
- **Linux:** 328 checks; menus (the flips logged both ways), new-game and pause pass. The session home had been reset
  (a new session id), so every object was rebuilt. menus' sound dump is now SHA-1 `ee2d499eafcad8c6195419de325592afe379f508` (the extra presses).
- **Result on Windows (G1 first build):** Jeremy: the line works in both menus and the setting survives a restart;
  everything is better crisp except one image: the save slot's picture in the load menu (the 64x32 captured frame
  stretched to 104x78, 1.6x2.4 then times the window: uneven blocks). Committed as G1.
- **The photo kind:** `PORT_2D_PHOTO`, always smooth; `Port_Image2DMarkPhoto(header, on/off)` marks a picture header
  (a small fixed list), and `N64BorgImageDraw` takes a marked header as a photo whatever the scope.
  `ControllerPakSliders::SetEntry` marks `screenshotBorg8`, `Free` unmarks it before the free. The pause snapshot
  stays a picture (320x240 at the screen's own scale: it looked fine crisp). Linux: menus' log shows "photo 120
  smooth" beside the crisp text and menus; 328 checks.

# Stage H: widescreen

Planned with Jeremy on 2026-10-25 ("Stage H" in PORT_PLAN.md). 32 Bit Color in the options was dropped first: a
no-op on PC (measured on the A5 screenshots; written up there).

## H1: the 3D and the setting

- `include/port/picture.h`, `src/port/picture.cpp` (portable): the shape (4:3 or wide), the frame's aspect as the
  program reports it (`Port_PictureSetFrame`, from `port/gfx_draw.cpp` with the frame-scale line, which now also
  gives the 2D its 4:3 width inside a wide frame), `Port_PictureAspectFactor()` (frame aspect over 4/3 when wide),
  the options text/flip/saver pair (as the 2D filter's).
- **The 3D:** `Anim.cpp`'s one `guPerspectiveF` takes `b3->dat.aspect * Port_PictureAspectFactor()`: Fast3D narrows
  every x back to a 4:3 centre, so a projection built for the window's aspect fills it.
- **The borders:** `Graphics::EndList` leaves the four overscan rectangles out when wide.
- **The settings page:** the Picture line (`Options_Picture`) in place of the resolution line (the modes stay in F2
  and scripts); the resolution's Expansion-Pak skips in Up/Down went with it. `menus.txt`'s three Downs still reach
  the filter line (sound, music, picture, filter).
- **The program:** `SetPictureDefaults` now reads `gAmannPicture` and applies it; `ApplyPicture` switches
  libultraship's `gAdvancedResolution.AspectRatioX/Y` between 4:3 and 0/0 (off: the viewport across the window),
  also from the options line's saver, so a flip shows at once.
- **Scripts:** `picture 4:3|wide` (flips as the options line does), `<what>` `picture`; `picture-wide.txt` shoots the
  title, the opening cinematic, the first conversation, the map and the pause menu at both shapes.
- **Linux:** 328 checks; menus, picture-wide and new-game pass, the walker clean.
- **Result on Windows:** Jeremy, with the window widened: "the window works perfectly" (the 3D fills it, the 2D
  square and centred). Committed as H1.
- **The splash skip** (Jeremy's ask: the logos cost real time over a week of test starts): `Port_SetSkipSplash` /
  `Port_SkipSplash` (`port/boot.h`), set by `--skip-splash` or the CVar `gAmannSkipSplash` (an F2 checkbox, "next
  start"); `TitleSplash::Show` goes to state 0 right after `Load` (so `Free` still runs), and the title comes at
  retrace 8 instead of ~783. Never in a script (their timing and sound dumps include the splash: new-game's dump is
  still `c6783eeb...`). Off by default: the logos stay for players.

## H2: full-screen 2D in wide

- `Port_PictureWideExtra()`: how far the window reaches past each side of the 320-wide screen, in the game's screen
  pixels (160 x (aspect factor - 1); 0 unless wide). `DrawRectangle` (Image.cpp: fades, the sky's rows, the splash
  and cinematic fills) and `Graphics::SomeOtherInit` (fill-mode fills) draw a rectangle that spans the screen's width
  from -extra to 320 + extra with libultraship's `gSPWideTextureRectangle` / `gDPFillWideRectangle` (24-bit
  coordinates; Fast3D narrows every x back to the 4:3 centre, so the extra lands on the window's edges). Other
  rectangles are unchanged. The walker knows the two commands (3 and 2 words).
- **The read-back in wide:** the last-frame copy is the whole wide frame; read scaled to 320x240 it was squeezed.
  `port/gfx_draw.cpp` `LastFrame` now reads it at its own shape and cuts out the 4:3 centre, so the pause background
  and the save picture show what the 4:3 middle of the window showed. (The pause background itself is still a
  320x240 picture drawn 4:3-centred over a wide black fill: the sides are black while paused. A wide pause
  background would need a wide copy of the frame on the port side: H3 decides whether it is worth it.)
- The Linux harness takes `WIDE=1` (the setting wide, the frame 1920x1080). new-game, pause and fight pass wide, the
  walker clean (so the wide commands' extra words are stepped over). 328 checks.
- **Found on Windows (Jeremy, H1+H2 wide):** "widescreen really warps the look: the environment doesn't look awful
  but the character is bad", and the pause scroll's 3D roll sits inward of the parchment's left edge. Measured on
  his `picture-wide.txt` shots (the wide frame 2560x1369, the 4:3 one 1825): the wide frame's middle is the 4:3
  picture at 0.71 of its width, i.e. squeezed by 1/1.4 (the aspect factor): the camera factor and Fast3D's own x
  adjustment don't combine as the plan assumed. Note also the script's `wait 2` after a flip was too short for the
  frame to change size (the "wide" title shot was 4:3): `wait 10` now. To pin the right factor: `--wide-camera <f>`
  fixes it for a run (a test switch), and the frame line in the log now shows the factor and the window viewport.
- **Measured with `--wide-camera`** (Jeremy's two runs, factor 1 and 2, the first map): **factor 1 is right**: the
  3D fills the wide window at the right proportions with more of the world at the sides; factor 2 squeezes it. So
  Fast3D, with its aspect CVar off, already shows the wider field through the game's unchanged 4:3 projection (the
  viewport across the window, the x adjustment undoing the stretch, the projection's field clipped only by the
  window). `Port_PictureAspectFactor()` is 1 (the test switch can still set one); `Port_PictureWideFactor()` (the
  frame's aspect over 4/3) feeds the wide rectangles and the read-back crop. The pause scroll's roll goes back to
  the parchment's edge with it.
- **The settings were never saved** (found when the splash tick "didn't work"): libultraship writes CVars to the
  config only on `ConsoleVariable::Save()` (its own window code calls it; nothing else does), so `gAmann2DFilter`,
  `gAmannPicture` and `gAmannSkipSplash` had never reached `ship-of-amann.cfg.json` (crisp and 4:3 being the defaults
  hid it). The options lines' savers and the F2 panel now call `Save()` after each change.

## H3: edges (first part: the pause menu)

- Jeremy, wide: "visually the game is good, but the roll-up isn't on the end": the pause menu's parchment page (a
  320x240 painted picture) stayed 4:3-centred while the scroll's 3D roll (a Borg7 scene, drawn at the field's edge)
  sat at the window's edge. A painted picture that covers the screen's width (kind PICTURE, drawn from x 0 with its
  whole width, at least 320 wide) is now stretched across a wide window, like a full-screen fill: `N64BorgImageDraw`
  moves it left by the extra and scales it by the wide factor, and its strips use the wide rectangle (the ordinary
  one clamps a left edge past 0 away; a local `PORT_TEXRECT` macro picks). Photos (the save slot's picture) and the
  sky are untouched; the pause snapshot (a 320x240 read-back) stays 4:3-centred: a wide one needs the frame kept
  wide on the port side, still to decide. Linux: menus passes wide and 4:3, the walker clean; 328 checks.
- **The rolls (Jeremy: "the roll is still too wide; the middle is fine, the ends are not"):** with the page spanning
  the window, the scroll's rolls still sat at the 4:3 field's edges, inside the page. The rolls' scene is now drawn
  with its field stretched to the window (`Port_PictureSpanScope` around `Borg7_Render` in `PauseWidget::Render`:
  the camera factor 1 / the wide factor while it lives; the scene's matrices are built inside the draw), so a roll
  sits at the window's edge as it sat at the screen's edge on the N64 (the roll is a cylinder, so the stretch is
  invisible). Linux: pause wide passes, walker clean.
- **The rolls, tuned:** at 1 / the wide factor the rolls stopped a little inside the window (the roll model sits a
  bit inside the field's edge). An F2 slider let Jeremy tune the extra stretch by eye: **1.14** puts both rolls'
  outer edges at the window's edges (`sSpanStretch`, `Port_PictureSetSpanStretch`); the slider is gone again.
- **Pop-in at the sides (Jeremy, wide):** trees appear only as they enter the 4:3 view. `RenderVoxelScenes`
  (ZoneEngine.cpp) fades map objects out past 37.5 degrees off the camera's aim (gone at 42.5), and `Actor.cpp`'s
  shadows past 42.5: a margin over the 4:3 view's 29 degrees, but inside a 16:9 window's 36 (21:9: 44).
  `Port_PictureViewCos(gameCos, angle)` widens the angle with the picture (atan(tan(angle) x the wide factor));
  in 4:3 it returns the game's own cosine, so new-game's dump is still `c6783eeb...`. Linux: fight passes wide.
- **The inventory page broken in wide, fine in 4:3** (Jeremy's screenshot: the hit-point bar out of its frame, the
  numbers overlapping, the level and gold values hidden). A dump of the frame's rectangles on Linux (a throwaway
  main printing every G_TEXRECT/G_FILLRECT of the list at retrace 7000 of menus.txt, 4:3 vs `WIDE=1`) showed the
  two lists identical but for the parchment strips and the borders: so the page's labels, bar frame and number box
  are painted *in* the page picture, and stretching it across the window moved them away from the live widgets at
  their fixed coordinates. Now the page picture is drawn as it is (4:3-centred) and a wide window's extra sides are
  filled with the picture's middle 32 columns stretched out (two more draws, `sPortWideStrip`, whose rectangles use
  the wide kind; the crisp filter is set again after them). The rolls cover the junctions.
- **The mouse "absorbed" by the F2 panel (Jeremy):** libultraship's own default shortcut for its mouse capture
  (the cursor locked to the window) is F2 too (`Shortcuts.MouseCapture`), so closing the panel with its X and
  pressing F2 toggled the capture instead. `port/main.cpp` sets the shortcut to Scroll Lock when the config has
  none (the game doesn't use the mouse). The panel's own F2 is unchanged.
- **The side bands** (Jeremy: "the middle is fixed, the outsides are broken"): the band was the picture's middle 32
  columns, which on the inventory and journal pages hold painted labels (and at only 1.7x stretch they read as
  labels). Now each side repeats the picture's own outermost 8 columns, the pages' plain margins, so the band is
  parchment with the same torn top and bottom.
- **The bands dropped** (Jeremy: tiled, they show as vertical lines, and the pause snapshot got them too, striping
  the paused world). Decided: the pause menu's pages stay 4:3, centred, their rolls at their own edges (the span
  stretch removed), and the paused world behind them is the one picture stretched across the window
  (`Port_PictureMarkSnapshot`, set by `draw_screenshot_background`; a dimmed backdrop, so the stretch is harmless):
  a scroll held up in the middle of a wide view, which is what a wide N64 would have shown. The span scope and the
  1.14 stretch stay in `picture.cpp`, unused, in case the look is wanted back.
- **Black squares at the sides** (Jeremy): once the page is up the game draws only the strips of the snapshot above
  and below it, with a black fill between (state 3 of `draw_screenshot_background`); the page hid the black in 4:3,
  a wide window's sides showed it. In wide the whole snapshot is drawn in that state too. And the snapshot is now a
  photo (always smooth): crisp pixelated the world during the menu's slide-in ("the filter is removed half a second
  early"). pause.txt's dump is unchanged (`4e97a014...`), the pause's draws log "photo 190 smooth".
- **The rolls again (Jeremy: "we just have to move the scrolls again"):** with the pages back at 4:3 the rolls sat at
  the 4:3 edges, in the middle of a wide view. The span scope is back on `PauseWidget::Render`'s `Borg7_Render`, with
  its own factor (`sSpanStretch`, less than 1: the rolls' scene is drawn narrower, so its rolls, centred at the 4:3
  edges, slide outward). Tuned by eye with a temporary F2 slider ("Pause rolls (test)", 0.5–1.2): 0.88 puts the rolls'
  outer edges at the page's edges in a 16:9 window ("everything is good"). Baked as the default; the slider is gone.
- **The paused world pixelated "when the settings change" (Jeremy, screenshot):** the snapshot's photo mark went into
  `sPhotos`, an 8-slot list of header pointers, but the game frees the snapshot's header every time the menu closes
  (`PauseMenu.cpp`, `GameTrek.cpp`) and makes a new one at the next pause, and nothing unmarked it: the list filled
  with dead pointers, and once a settings change moved the heap enough for a ninth address the mark silently failed
  and the snapshot drew crisp. Now `N64BorgImageDraw` takes the snapshot for a photo by its own single mark
  (`Port_PictureIsSnapshot`, set every frame by `draw_screenshot_background`), and the snapshot never enters the list
  (the list keeps only the pak menus' panels, which `ControllerPakSliders::Free` unmarks). Linux: the two files
  compile, `--syntax` ok, `--link` 328 passed, picture-wide.txt passes with WIDE=1 (the pause's draws log
  "photo 61 smooth").

## H5: corners in wide

- **Jeremy (screenshots, 2026-10-25):** in wide the combat portraits and blips, the radar and the caption box's
  portrait sit on the 4:3 frame's edges, with the window's space empty beside them; the dialogue box's portrait too.
  Those pieces are placed in the game's 320-wide coordinates (blips at x 21/35 and 270, the radar at 320 - 46, the
  portraits at x 20), and the boxes' bands (a 1-pixel image stretched across 320) covered the 4:3 middle only.
- **Done with a side scope rather than moved positions:** the widgets' `posX`/bounds are `s16`/`u16` and the
  health bars' are `u16`, and widgets clip themselves to 0..320, so positions past the edges would have broken
  clipping and wrapped. Instead `Port_PictureSideScope` (`port/picture.h`) shifts every rectangle drawn inside it by
  side x extra (53 px at 16:9) at draw time: `N64BorgImageDraw` and `DrawRectangle` add `Port_PictureSideShift()`;
  `BaseWidget` got `portSide` (-1/+1/0), applied by `RenderChildren` and `WidgetHandler::Render` around each widget;
  `WidgetBorg8Combat::Render` takes `Port_PictureSideOf(centre x)` so a portrait sliding out from the centre moves
  out in step; `CombatDrawHealthbar` opens the scope by the portrait's side. `portSide` set on the radar (+1), the
  combat text box (-1), and the dialogue box's portrait, frame, text and answers (-1). A band (an image up to 16
  wide drawn from x 0 across 300+ px: the boxes' pixel backgrounds and gradients) is stretched across the window as
  the snapshot is (the one rule now covers both). In wide every 2D rectangle is the wide kind.
- Linux: everything recompiled (`BaseWidget.h` changed), `--link` 328 passed; fight and new-game pass with `WIDE=1`
  and in 4:3; new-game's 4:3 samples still hash `c6783eeb...` (the file's own sha1sum differs from the logged
  sample hash: the header); the walker reports nothing.
- **Jeremy's look (H5):** the side pieces sit at the window's edges, but "don't need that much padding" (the
  game's 20 px margin, now against the window's edge), and in the pause menu "there is a gap and then it moves in":
  a page slid in from the 4:3 edge while the roll sat at the window's edge, with the dark gap between. The pieces are
  tucked 10 px further out (`kSideTuck` in `Port_PictureSideShift`). For the scroll, widening the pages' clip would
  not do (each widget clips itself to 0..320, and when idle the neighbouring page's strip would show beside the
  page), so the pause widget tree is drawn inside a **stretch scope** (`Port_PictureStretchScope`, k = the wide
  factor): `N64BorgImageDraw` and `DrawRectangle` map x' = 160 + (x - 160) k and widen by k for everything inside,
  the painted pages and the live widgets alike, which is what H3's page stretch lacked (it stretched the picture
  only). The rolls' span factor is now 0.88 x (4/3) / wide factor, so a wider window moves them out in proportion
  (tuned at 16:9 only). Linux: pause and menus pass wide; pause's 4:3 dump still `4e97a014...`.
- **Jeremy: "menu is broken" in wide** (the Menu page, and the combat pause): its roll sat inside the stretched page.
  In 4:3 (his screenshot) that page's one roll sits at the screen's left edge; the 0.88 span factor had been tuned
  for the party pages' rolls, not for this scene. Now the rolls' scene takes the camera factor 1 / k, the pages'
  own stretch: every pause page is its 4:3 composition stretched to the window. pause.txt passes wide.
- **Dropped (Jeremy: "it's still stretched and off"):** the stretch of the pause widget tree and the rolls following
  it. The pages are back to 4:3 centred with the rolls at 0.88 (the H5 state he liked), the 10 px tuck of the side
  pieces stays. The slide-in gap between a page and the roll is left as a known minor thing. The stretch scope is
  removed from `picture.h`/`Image.cpp` (this log keeps the idea: a uniform x map at draw time keeps painted labels
  and live widgets together, should a stretched look be wanted again).
- **The slide gap, done the other way (Jeremy: "the menu is great the way it is, but we don't want a gap between
  the scroll ends and the page... they need to spawn as soon as the end of the page comes into view"):** the rolls
  stay at the window's edges (0.87 by his slider; baked, slider removed) and `PauseWidget::Render` now draws its
  children itself: the two page pictures (`backgroundWidget`, `backgroundImage`) with their bounds and clip widened
  to the window's span (`Port_PictureWideX`), the pages' live widgets with the game's 0..320 clip. The parchment
  slides in from under the roll; its text appears as it crosses the 4:3 edge, 53 px inside the paper at 16:9.
  Linux: pause passes wide and 4:3 (dump `4e97a014...`).

## I0: sprinting

- Jeremy asked for a sprint before the controller stage ("most games have one; he moves very slow"): off by default,
  a toggle key, the pace ramping on and off. The engine moves Alaron by his animation's own step per tick
  (`Actor.cpp`, "walk with the animation's own step"), so the sprint is extra animation ticks for the player's walk
  or run in the world: `Port_SprintExtraTicks` (`src/port/sprint.cpp`) ramps a pace factor 1..2 by 1/30 a frame and
  carries the fractional extra ticks between frames. Shift toggles it (ImGui key in the debug window's update, next
  to F2/F12); the F2 panel shows "Sprint (Shift)" and the pace; CVar `gAmannSprint` 0 disables it; scripts get
  `sprint on|off`. New script `sprint.txt`: the same two legs on the first map at pace and sprinting; on Linux the
  leg back takes 115 retraces at pace and 71 sprinting (the first sprint leg, from a standing start on open ground,
  runs 2.2x the pace). new-game's dump is unaffected (the feature is off until the key). Jeremy's eyes: the ramp, the
  camera's follow, fences and slopes at 2x.
- **Jeremy: "he needs to move twice as far and the animation might look better":** stride, not tempo. The step
  (`overlap`, the animation's own step) is multiplied by the pace factor instead of the animation being ticked more
  often; the extra-ticks way stays as an F2 test checkbox ("Sprint by faster legs instead of a longer stride") for
  comparing. sprint.txt: the same timings (the leg back 115 vs 74 retraces).
- **Jeremy: the stride version is good.** The extra-ticks mode and its F2 checkbox are removed; `Port_SprintStep`
  is the one call. sprint.txt passes; 328 checks.

## I1-I2: the pad's study, dual sticks and the sprint button

- Plan agreed with Jeremy (PORT_PLAN.md, stage I): dual sticks, the D-pad as the C buttons, a Controls page in the
  game's own look, and the options menu as pages from the start.
- **I1 findings** are in PORT_PLAN.md. The surprise was how much libultraship already has: the right stick in the
  pad, a game-supplied default layout with extra button bits and names, the listen-for-a-press binding, config
  saving. libultraship's own Xbox defaults had the right stick on the C buttons and R on RT: that is why "it is the
  old N64 one stick" today.
- **I2:** `include/port/pad.h`, `src/port/pad.cpp` (new): the camera stick (dead zone 0.15) and the extra bits, read
  in `Controller::ReadInput` after the script's pad (so scripts drive the camera stick too: `camera <x> <y>`), the
  Sprint bit masked out of what the game sees. `ActorMove.cpp`: the camera stick branch beside the R + stick one,
  falling through to the walk; the "not holding" reset (yaw 0, pitch default, `holdCamera` 3) is skipped while the
  stick holds the camera, so it springs back on release as R does. `port/main.cpp`: the ControlDeck built with
  `MakePadDefaults()` / `PadButtonNames()` and `PORT_BTN_SPRINT`; `MigratePadLayout` clears port 1's old mappings and
  writes the layout once (`gAmannPadLayout` 1). The F2 window's Shift reading is gone (Shift is a keyboard mapping of
  the Sprint button now). New script `camera.txt`. Linux: new-game, sprint and camera pass, 328 checks; `--syntax`
  ok. The camera's turning itself is for Jeremy's eyes (the harness takes no screenshots).

## I3: the options pages

- Jeremy's OK on one group per page with C-left/right switching (L/R page the pause menu). `OptionsConfig.cpp`
  rebuilt around a table (`kGroups`: Audio, Graphics, Controls, Game; each a list of `OptionsLineDef`: slider,
  toggle with its text and flip, or an action): `ShowGroup` builds the header (`GroupTitle`, the game's upper-case
  strings or "CONTROLS"), the slider arrows (`BORG8_SliderArrowL/R`, only where a group lies that way) and the lines;
  `Render` draws a slider under each slider line; the control file works from the selected line's kind
  (`OptionsConfigControl.cpp`, `options_func_CLeft/CRight` added). The callers that reached into the old layout:
  `IntroMenu.cpp` (its shadow box now spans `GroupTitle` to `boxBottom`; C buttons forwarded to the page),
  `BigAssMenu::Control` and `IntroMenu::Control` (held Left/Right only on a slider line:
  `OptionsConfig_SliderSelected`), `OptionsMenu/OptionsControl.cpp` (C buttons forwarded). Sprint gets its options
  line (`Port_SprintOptionText/Flip`, saver -> `gAmannSprint`). The port's line texts are upper case now
  ("PICTURE: WIDE", "2D FILTER: CRISP"). A link error on the way: `sSaver` defined in two port files at file scope
  (static now). Linux: menus.txt walks all four groups and passes (the filter flips checked), pause and new-game
  pass, 328 checks.

## I4: the Controls page

- The Controls group grows the bindings: a `OptionsLine_Bind` kind whose text is made from the action's name and
  `Port_PadActionBinding` ("A: SOUTH / X"), and a DEFAULTS action. More lines than fit: the page now keeps
  `firstRow` and `LayoutRows` places 8 rows, the others at y -100 (their bounds clip them); Up/Down re-lay the rows.
- Listening: A on a bind line sets `listening`, `Port_PadBindBegin`; the page's `Tick` polls `Port_PadBindTick`
  (bound, or a five-second timeout) and refreshes the line. The press would also be a command to the widgets (B
  closes the page, L pages the pause menu, Start closes it), so `BaseWidget::Control` returns nothing while
  `Port_PadBinding()`, and the Sprint toggle in `Port_PadRead` is skipped then too. A key pressed after an earlier
  listening ended would bind at once at the next (libultraship keeps the last key event for a new mapping): the first
  poll's result is dropped.
- The libultraship side (`port/pad_bind.cpp`, given the ControlDeck by main.cpp): `AddOrEditButtonMappingFromRawPress`
  polled each frame; after a bind, the button's other mappings of the same device type are cleared and the ids
  saved; the names from `GetPhysicalInputName` (upper-cased), pad and keyboard separately. `Port_PadLayoutDefaults`
  clears and re-adds the three device types' defaults (the layout of main.cpp). Linux stand-ins in `lus_stubs.cpp`.
- menus.txt: on the Controls group it listens on A (times out on Linux), scrolls to DEFAULTS and presses it; passes.
  Everything recompiled (the header changed); 328 checks.
- **Jeremy (I4): "things only bind to A", and Defaults "lags hard for a second".** (1) The A press that chose the
  line was still down when the first poll ran, so libultraship bound it. Now listening is *armed* only once every
  mapped button is up (`sButtons == 0` in `Port_PadRead`), and a stale press taken at arming is undone: `Listen`
  keeps the new mapping apart (its id) until `Port_PadBindKeep` drops the bit's other mappings on that device or
  `Port_PadBindUndo` drops the press. (2) Defaults re-adds some 60 mappings and libultraship writes the config file
  for each (the file is 12 KB; the cost is Windows' per-write work), so it is done a step a frame now
  (`Port_PadLayoutDefaultsStep`: clear in memory, then one button and device type a step, then the sticks; about a
  second, with the pad ignored meanwhile and the lines refreshed at the end). The page's `listening` covers both.
  Found on the way: the Linux run hung in the page after Defaults because nothing ticked the steps: the page's Tick
  now drives them. menus.txt passes.
- **Jeremy (I4b): "B was triggering it to start to rebind. What cancels rebinding?"; Defaults still lags; "labels
  for what each section does".** B started a rebind because he had bound the game's A to the pad's B: pad B *was*
  A, and A selects a line (right, but confusing without a word). Now: the pad's View (Back) button and the keyboard's
  Escape cancel listening and are never bound (`Port_PadBindListen` returns 2 and undoes the press); every line
  carries a help text shown at the page's foot (`HelpText`, `OptionsLineDef::help`, `kBindHelp` for the actions;
  while listening: "PRESS A BUTTON OR A KEY. VIEW OR ESC CANCELS"); libultraship's binding names carry icon glyphs
  for the D-pad and stick directions (the game's font has none): `PlainName` turns them into words. The Defaults
  lag: libultraship's `ConsoleVariable::Save` rewrites all 190 CVars and the file for every mapping it adds (about
  60 times); a step a frame is still 2-4 of those a frame. The honest fix is a libultraship patch holding saves
  (proposed to Jeremy; his rule: patches for libultraship's shortcomings).
- **Jeremy: "fix it" (the Defaults lag), more room before the help line and a different look for it, bigger
  headers, the page higher and wider (bindings spilled past the page).** libultraship **fix 4** (cmake/
  patch-libultraship.cmake): `Config::HoldSaves` / `ReleaseSaves`; while held, `Save()` only notes a save is due and
  the release writes once. `Port_PadLayoutDefaultsStep` holds from its first step to its last: one file write for
  Defaults. The page: the title picture at y 22 (28 from the title screen), the header at x 56 scaled 1.3, the lines
  at 72 with their clip at the page's right edge, the help line at y 222 in the lines' brighter colour scaled 0.85;
  the title screen's shadow box spans the page's new width and foot. Verified with a patched copy of the header for
  the Linux syntax check (the real patch is applied when Jeremy configures). menus.txt passes.
- **Jeremy: binding several actions to pad A let him, then A both confirmed and backed out; "one button for each
  binding"; the help line greyish, the headers light blue; Defaults no longer lags.** `Port_PadBindKeep` now also
  clears the same press (device and input name) from every other action's button, under one held save; the action
  that lost it shows "-". Colours: the header and its arrows (150, 195, 240), the help line (185, 185, 185), on both
  the pause and the title screens.
- **Jeremy: stranded (A and B on one button; "a button could be more than one input"); reset the bindings; a
  lighter blue; "options for borders" to set the help line apart.** Binding now *swaps*: the action that had the
  pressed button gets this action's old mapping (`CopyMappingTo`: the mapping's saved CVars copied under a scratch
  id with the other bitmask, loaded, saved under its own id), so every action keeps a button and A <-> B is one
  step. `MigratePadLayout`'s version is 2: a config from before is reset to the defaults once at the next start
  (his rescue). The header (180, 215, 245); a one-pixel rule in the help line's grey above it, the page's width
  (`DrawRectangle` in `Render`). `CVAR_PREFIX_CONTROLLERS` is libultraship's own define: pad_bind.cpp supplies the
  default when absent. menus.txt passes.
- **Jeremy: centre the header; drop the "Options" picture ("you already hit the Options button; the header tells you
  where you are"); the help line in the header's colour and style at normal size.** The settings page has no title
  picture now (`TitleImage` NULL, `headerY`); the group's header is the page's title, centred, scaled 1.5, light
  blue, the arrows 8 px either side; the help line is a `WidgetShadowText` (a 1 px dark drop shadow) in the same
  blue at normal size, the rule above it in that blue. The title screen's shadow box starts at `OPTIONS_LEFT - 16`,
  `headerY - 12` (the define moved to optionsMenu.h). menus.txt passes.
- **Jeremy: the headers and the help line in the style of the game's "Menu" title; on the title screen L/R should
  page the groups as in game.** The title pictures are paintings (no font in that style), so the style is imitated
  with the font (`OptionsTitleMake/Place/Text` in OptionsConfig.cpp): ten `WidgetClipText` parts, eight drawn one
  pixel around in purple (the glow), then the letters bronze on their bottom half and gold on their top half (the
  widgets' vertical bounds split them); the arrows and the rule in the gold. The header at 1.5, the help line at 1.
  From the title screen the page's L/R are the group functions too (in game L/R page the pause menu; `IntroMenu`
  forwards them). menus and new-game pass.
- **Jeremy: the help line plain in the title's gold (the outlined one was hard to read); the page wider still (long
  sentences cut off); the real title style later from generated word pictures (his task).** The help line is a plain
  `WidgetClipText` in the gold at normal size; the page's left edge at 48; the long help texts shortened to fit.
  I4h (header pictures) noted in PORT_PLAN.md for when the art exists.

## J1-J3: bug and crash reports

- Planned and built in one go (Jeremy's OK on the three parts). `src/port/report.cpp` is game-side and portable
  (std::filesystem, no game code in the crash path beyond `Port_GetGameStatus`); `Port_Log` feeds its ring of the
  last 120 lines (`Port_ReportNote`). `port/main.cpp`: `Port_ReportSetPaths` (the exe's folder, the two logs, the
  config, `AMANN_BUILD` from CMake's `git rev-parse`), `OnTerminate` writes a report and `CrashMessage` (a box on
  Windows), `OnLusCrash` registered with libultraship's CrashHandler (its buffer, the stack, goes into our report and
  our folder's path into its log; its own box still follows ours), `OnCrtReport` through `_CrtSetReportHook`. F11 in
  the debug window asks for a report; `Port_ReportTakePending` on the draw side writes it and asks the screenshot
  at a full path (`Port_ScreenshotRequestPath`). The Linux harness sets the paths and takes pending reports (no
  screenshot there). Tested on Linux with a `report` line in a copy of new-game.txt: `reports/<time>/report.txt`
  with the state (player at (16, 62), the settings, 68 log lines) and the port log copy. The Windows-only parts
  (`MessageBoxA`, `_CrtSetReportHook`) are unchecked here: Jeremy's build tells.

## T1-T3: turbo, skip, win the battle

- Stage T planned with Jeremy (PORT_PLAN.md): eleven tools, debug-only, each a key or an F2 control and a script
  command. `include/port/tools.h`, `src/port/tools.cpp` (new) hold the shared state.
- **T1 turbo:** the main loop runs n retraces per frame with `Port_DrawSetSkip(true)` on all but the last (the draw
  task counts them as `skipped`; no GUI-only frame either); the audio output drops its samples while turbo is on so
  the sink runs dry (silence) rather than chipmunks. F5 held = 4 (the debug window's update); `turbo <n>`.
- **T2 skip:** `Port_ToolsSkipPad` ORs a press into port 1's pad every eighth read by the game's state (14 Start,
  12 A, 6 B/A alternating: B leaves the results pages, A takes the loot). F6 held; `skip on|off`. On Linux the
  opening cinematic goes in 7 retraces and the first conversation in half the scripted time.
- **T3 win/lose:** first try used `Entity::DecreaseHP`, which empties stamina and endurance only: HP is
  level + endurance + stamina, so the rat stayed "alive" and the next round counted it again. `Entity::DoubleTap`
  (the game's finishing blow) then `CombatEntity::Death`, `enemy_index = 12` against reinforcements, and Z pressed
  every 30 reads until the game leaves combat (one Z four reads after the deaths was not enough: the turn had to
  end). F7 / Shift+F7; `win-battle`, `lose-battle`. New script `tools-fight.txt` (the rat won and skipped through)
  passes on Linux; 328 checks.

## T4-T5: the warp and the save library

- **T5 first** (the bigger win): the save record the pak menu writes (`QuestData::InitSaveFile`, with the CRC table
  initialised as the menu does) goes to `saves/library/<name>.sav` with an 8-byte magic; loading reads it back,
  checks the checksum, and does what the pause menu's Load Game does: `QuestData::LoadFromMemPak` then
  `gameStateB = GameStateB_4` (the trek re-initialises at the saved place, `mapLoadBool` set by `LoadFile`), plus
  `Sky::ResetColors` as `PauseMenu_LeaveAfterLoad`. Requests from the keys (F9/F10 = "quick") and the panel are done
  at the next controller read, walking only. Linux: saved at (16, 62), walked to (6.9, 72.7), loaded: back at
  (16, 62) with the map reloaded.
- **T4 warp:** `set_teleport_obj_loadgame(map, cellX, cellY, pos)` with the player's y (TeleportPlayer snaps him to
  the ground), the game's own fade and teleport. The first try warped to cell (1, 3) of map 0, which doesn't exist:
  the game's CRASH ("Center scene not in Borg") fired and `crashes/<time>/` appeared with the report (J1's first
  real use). Now `Port_ToolsCellExists` (the current map's `gLoadedMapIndecies`, 21 x 29) refuses such a cell; the
  F2 panel shows the map's cells as a grid of buttons (@ the player's). `Port_GameStatus` gained the map, the cell
  and the position within it (the reports print them). A warp within the same cell left him where he was (the
  teleport's "move" is relative there); a neighbouring cell works: cell (10, 8) at (50, 50) reached. Script
  `tools-save-warp.txt`.

## T6: flags and party

- `Port_ToolsFlag*` over `getEventFlag`/`setEventFlag` with the 357 named flags of Flagindecies.h (the `.inc` made
  by a small script, included from `src/port/tools.cpp`); `Port_ToolsRecruit` through `Party::AddMember` (the 14
  recruits' `EntInd_*`); `Port_ToolsPartySetStat` as `CharStats::AddBase` without its cap (Base, magicMod and the
  modded health moved together); the panel's section, the script commands, `expect stat` / `expect flag`, the party
  in the reports. `Port_ToolsPartyStat` reads the raw `Base`, since `getBase` caps at 30 (the first run of the test
  read 30 after setting 35).
- **bug-b01.txt**: Sholeh recruited on the first map, INT 35, `save-as`, `load`: INT 3 — B01 reproduced without a
  single step of the real game past the first map. The script fails on purpose until the save layout is fixed.

## T7: an encounter

- The game starts a battle by filling `gGlobals.encounterDat` (a wanderer's `battle_setup_func`, the camp's
  `load_camp_ambush`) and setting `gameStateB` to its combat state; the tool fills the record as the camp ambush
  does with the chosen entities (`IDEnt(entityList[EntInd_x])`) and `combatBytes[2]`, then the state. The names
  come from the `EntInd` enum (221 entries) through a second `.inc` from the same generator. The panel takes names
  separated by spaces and finds names by a fragment. Linux: a Giant Rat and a Wolf on the first map, won with T3.
  The skip tool's after-battle presses are B, B, A in turn now (B, A alternating stalled on this battle's results).
  `tools-encounter.txt` and `tools-fight.txt` pass; 328 checks.

## T8-T11: cheats, god mode, time and weather, noclip

- **T8:** `Cheats::Check` only runs a word's function from the name entry; the functions are static members, so the
  tool calls them directly (`kCheats` table in `tools.cpp`). `_Cheater` and `_bingo` write into the pause menu's
  doll widgets (`PauseSub->dollmenu->...`) and set a once-per-game flag, so `exp` and `gold` are done by the tool
  (`Entity::AddExp` per member, `PARTY->Gold`), with an amount. `version` only toggles `version_flag` (App.cpp's
  position display).
- **T9:** `Party::HasEntity` ends with `return true` (a ROM quirk: anyone is "in the party"), so the god check
  compares the sheet with `PARTY->Members` itself. Hooked at the top of `DamageToLevel` and `DecreaseHP`.
- **T10:** time through the calendar so `SeveralTimeFuncs` does the rest (part of day, moon, flags, floats); the
  weather through `SetWithWeatherTemp` plus `windByte` (which the roll sets but the temp struct doesn't carry) and
  `terrainStruct_floats`. The part-of-day change in `SetTimeFromCalendar` rolls new weather, so `time` before
  `weather` in scripts.
- **T11:** `CSPHERE_NoVoxels` skips the voxel pass of `ProcessCollisionSphere` (and so the triggers); the height is
  put back after the move and `hits` set so the fall logic and the walk animation behave. Only the player's sphere.
- Linux: `tools-world.txt` runs through (5159 retraces, 0 failures; the screenshots are Windows-only); 328 checks.

## K0: docs/BUGS.md mirrors the bug tracker

- Read the sheet (`Tracker!A1:L70`) through the Sheets connector: 57 rows, B01-B31 (31; B07 and B18 typed QoL),
  E01-E07, Q01-Q19 (Q19 new and mostly blank). The HANDOFF's "29 bugs, 20 QoL" was a miscount.
- `docs/BUGS.md`: a head (the sheet, the stage K rule, the top-10 order, our status words), three tables (ID, title,
  type, preset, severity, where, flag, sheet status, ours, script) and a Details section with the repro, code
  location and source links verbatim. Generated from the sheet's JSON by a throwaway script (not in the repo);
  the next mirror can be done the same way or by hand per row.
- Nothing written back to the sheet (Status goes back after a fix lands).
- Linux: a fresh session home; `build.sh` rebuilt the 343 objects (no `.err`), `--link` 328 passed, `bug-b01.txt`
  still fails as it should (1 failure, INT 35 -> 3).

## K1: B01, stats saved in 5 bits

- **The bug:** `CharStats::Save` keeps WIL, INT, STR and DEX (Base and health) in 5 bits (`SaveBits_StatOther`);
  Sholeh starts with INT 35 and reloads as 35 & 31 = 3. A buffed current stat (modded cap 40-50) wrapped the same way.
- **Measured first** (a throwaway `QuestData.cpp` logging `sav.pos` after `Save`): the bit stream in
  `gameState[1984]` is a fixed 14957 bits of 15872 (every party and inventory slot is written, present or not).
  The fix adds 8 x 9 = 72 bits.
- **The fix:** `include/port/save_layout.h`, `src/port/save_layout.cpp`. A layout version in
  `SaveDatStruct::unk0x20[0]` (never written by the ROM, so 0 in every N64 and earlier port save): 0 the N64's
  layout, 1 ours. `QuestData::SaveToFile` calls `Port_SaveLayoutBegin` (writes 1, selects the new widths),
  `LoadFile` calls `Port_SaveLayoutRead` before `Load` and `Port_SaveLayoutEnd` after (logs "save: the N64's layout
  (5-bit stats); read as such"; a version newer than known is read as the newest, logged). `savefiles.h`:
  `#define SaveBits_StatOther (Port_SaveBitsStatOther())`, so `SaveBits_CharStats`, `_CharSheet` and
  `_CharSheetEffects` (the `Advance` sizes for absent members) follow without touching `SaveParty.cpp` or
  `Stats.cpp`. The MemoryMaker's record has the byte at the same offset (static_assert) and goes through the same
  two functions. The checksum is taken after the byte is written (`InitSaveFile`); `save_order.cpp` leaves the byte
  alone (a u8).
- **Audit of the other widths:** END and LV 6 bits (base caps 40, modded 50/40), STAM 8 (90/120), `SpellVarA` is
  masked `& 0x1F` on purpose, skills and spell levels fit a nibble, item charges 5 bits (B17's territory). Nothing
  else wraps.
- **Data check 329** (`port/check_data.cpp`, the characters section): the recruitable characters'
  (`EntInd_Farris..EntInd_Sholeh`) starting INT/WIL/DEX/STR fit 6 bits, listing those above 31: only Sholeh's INT 35.
  (The first draft checked all 221 entities: monsters go to STR 70, the Marquis and Pochanargat INT 40-50, but monsters
  are never saved.)
- **A T5 bug found on the way:** a script's `load` with no `save-as` earlier in the run aborted in CRC.cpp ("The crc
  table was not initialized"): `Port_ToolsSaveTick`'s load path now calls `CRCTable::Init()` as the save path does.
- **Linux:** `bug-b01.txt` passes (0 failures). An old-layout save made by a throwaway build that writes version 0
  (`K1_OLD=1`) loads through the old widths: Sholeh's INT reads 3 (the wrap happened when that save was written:
  nothing to recover), the flag survives, no crash. `late-skip.txt`'s save round trip: "the same bytes". 329 checks.
  Sound SHA-1s unchanged: new-game `c6783eeb`, pause `4e97a014`, late-skip `20787b36`, video-modes `ae97823a`, fight
  `97ee76f1`; **menus is `3e30186f0428c4c9154a9403835b90e1c7b7269a`** (twice, deterministic): the list in the A6
  section predates I3/I4's rewrite of `menus.txt` (the option groups and the Controls page), not a K1 change.
  Windows should match it.

## K2: B03, the Giant Rat battle crash (no port cause found)

- **The tracker's candidate** (`Combat_GetSpawnPoint` -> `get_refpoint_by_name` without a NULL check): the game's
  `FindReferncePointName(..., cantFail)` does `CRASH("Point Not Found")`, which *is* the System Crash screen, so the
  theory was worth a data check. **Check 330** (`CheckBattlefields`, `port/check_borg.cpp`): battles are fought on
  the 28 battlefield maps (`mapDataList_Battlefeild`, picked by `get_battle_terrain` from the cell's terrain, or by a
  dialogue's SetBattlefield); every one has all 32 points rows 1-4 (and the 8 of row 0, the reinforcements'). Cleared.
- **Check 331** (`CheckTerrains`): `get_battle_terrain`'s switch covers 0-27; a terrain outside would leave a stale
  battlefield index and `mapDataList_Battlefeild[portal]` out of range. All 543 cells of the 17 regions are 0-27
  (histogram in the report). Cleared.
- **Check 332** (`CheckDialogueBattles`): dialogues set the battlefield, the approach (`aniByte`, the spawn row is
  `4 - aniByte`), the ambush byte and the monsters by command with no range check (`DialogNode.cpp`). 112 commands
  in 21 dialogues, all in range. Cleared. The report lists them, and (`ListMonsterParties`) every monster party per
  region/cell with its enemies, sizes, flags, dialogue and position: 1079 parties.
- **Reproductions on Linux** (warp + the party attacks at once): Overworld (12,7), terrain 24 (the pines by the
  signposts: a 2-rat party with dialogue 921 and a Female Commoner avatar, the only rat party of that kind) and
  (13,8), the game's biggest rat party (10, four on the field and six reinforcements through `UpdateEnemyParty`):
  both fought through with god + turbo to the results and back to the map. No crash.
- **Conclusion:** nothing in the port's code or the ROM's data reaches the crash; the report (moviemistakes: "the
  screen going blank and a message that reads System Crash") is from a console. A 4 MB N64 (no Expansion Pak) has
  about 2 MB of heap after code, data and buffers; the 10-rat fight peaks at 3 MB on PC (bigger structs) and the
  Expansion Pak "means far fewer crashes" (B05). Most likely `heap.cpp`'s "no free block is big enough" CRASH: moot
  on the port (256 MB arena). B03 closes as *moot on PC, cause not reproducible*; if a player ever sees it on the
  port, the crash report (stage J) will name the line.
- `tools/port/scripts/bug-b03.txt`: the 10-rat fight as a regression test (about 2 minutes on Windows).
- Linux: 332 checks; `bug-b03.txt` passes (0 failures).

## K3: B02, Controller Pak saves corrupted or erased (guarded)

- **What the game does:** it never formats a pak. Its erasures are per note (`osPfsDeleteFile` from the pak manager,
  by the player), and its "repair" (`osPfsRepairId`, offered from the error boxes) rewrites the ID block only (the
  notes stay). The N64's real failure modes (a flaky pak or connector mid-write, libultra's checker deleting notes
  with broken chains, third-party paks) are hardware; on a file they can't happen. `check_controller_filestate` has
  nothing to do with it (the ROM-bytes remark in the tracker is stale: it's C++ since A4).
- **Already there (A4 M6):** `Save()` writes `<pak>.tmp` and renames it over the pak (a crash mid-write leaves the old
  pak); `osPfsInitPak` restores a damaged ID block from its three copies and a damaged page table from its backup;
  a file of the wrong size is never written.
- **K3 (`src/port/contpak.cpp`):** `Save()` first renames the current pak to `<pak>.bak` (the previous image; an
  erased note, a repair or a bad write are one restore away). `Port_ContPakOpen`: when the file isn't a usable pak
  (`ImageUsable`: a good ID copy, a good page table or backup, every note's page chain whole; or the wrong size) and
  `.bak` is, the bad file is kept as `<pak>.bad`, the backup copied into place and used, with a log line; with no
  good backup the file is left for the game's repair box as before (a wrong-size file still means "no pak").
  `osPfsRepairId` and `osPfsDeleteFile` log what they do and where the previous pak is. `Port_ContPakPath` deletes
  the script pak's `.bak` and `.bad` with it.
- **Checks 333-336** (`port/check_contpak.cpp`): after a second note `.bak` is the one-note pak; a truncated pak
  with a good backup opens as the backup with note A intact and the bad file kept; both page tables damaged with a
  good backup the same (note B intact); no backup: PFS_ERR_INCONSISTENT as before.
- Linux: 336 checks; `menus.txt` (saves through the menus; SHA-1 `3e30186f` unchanged) and `late-skip.txt` (the
  save round trip) pass; `saves/script-pak-1.mpk.bak` appears after the second write.
- A lesson: after editing a `src/` file, run `build.sh` (no arguments) before `--link`; `--link` recompiles only the
  check files, and the three new checks failed against the old object until it was rebuilt.

## K3b: the Windows rename, and the options page's accent colour

- **Windows failed check 334** ("a truncated pak with a good backup"): `Port_ContPakOpen` still had the pak's
  `ifstream` open when it renamed the file to `<pak>.bad`, and Windows refuses to rename an open file (Linux
  doesn't, so it passed there). The streams are closed in their own scopes before any rename or copy. 336 again.
- **Options page** (`OptionsConfig.cpp`): the group arrows, the rule and the help line were the header's gold;
  Jeremy: "the yellow doesn't look right". One define `OPTIONS_ACCENT` (175, 130, 240: the header outline's purple
  (110, 60, 190), lighter) for the three. To tune by eye.
- Linux: 336 checks; `menus.txt` passes.

## K4: B06, the Theatre's ending never unlocks

- **The bug:** `Cinematic::EndCase` sets the cinematic's event flag, and for the ending (`FLAG_Cinematic3` 601, the
  title "Coronation of Alaron") goes to the credits and the title; nothing saves after, and a load or a new game
  clears the flag. The other three unlock only because the player saves later. The title's Theatre reads the flags
  in RAM (`getEventFlag`).
- **The fix (port side, additive):** `src/port/theatre.cpp`. `Port_TheatreInit(pakPath)` (from `Port_ContPakOpen`)
  reads `<pak>.theatre` (one flag number per line, next to the pak; the script pak's deleted with it in
  `Port_ContPakPath`). `setEventFlag(flag, true)` calls `Port_TheatreFlagSet`: one of the four cinematic flags is
  appended and the file written at once. `AddAvailableCinematics`: `getEventFlag(flag) || Port_TheatreUnlocked(flag)`.
  So a cinematic seen on this pak stays unlocked whether or not the game is saved afterwards; saves and their flags
  work as before. (`setEventFlag` is a hot path: the hook is four compares.)
- **Checks 337-338** (`CheckJournal`, `port/check_data.cpp`): the four titles decrypt to "<flag> <title>" and name
  Cinematic0-3; with a temp pak path, `setEventFlag(601, true)` (the flag table loaded for it) writes the file and
  a new `Port_TheatreInit` reads it back, flags 590 and 1234 not.
- Linux: 338 checks; a new game notes the opening (flag 3) in `saves/script-pak-1.theatre`, the tool's
  `flag Cinematic3 on` notes 601; `menus.txt` and `new-game.txt` unchanged.

## K4b: C-up / C-down on the title menus

- Jeremy: the arrow keys (the C buttons) should move the title menus too. `IntroMenu` (`src/ui/menus/title/
  IntroMenu.cpp`) sets `CUpButtonFunc` / `CDownButtonFunc` to its Up / Down (the click sound included), as I4 did
  for L / R. Title only: no title page used C-up/down, and in game the C buttons keep their meanings. `menus.txt`
  presses C-down then C-up on the start menu: its sound SHA-1 is now `9223ae1e27112894489c183a640397c2b335197b`
  (two clicks more). (A first try put the press in the pause menu's options, where C-down isn't a menu key: the
  script failed there, as it should.)

## K5: E02, the buy/sell loop

- `Party::Barter` returns `(shopSkill - bestPartySkill) * 0.05` (the Stamina cost paid), no floor; `GetGoldPrice`
  buys at `price * (1 + b)` and sells at `price * (1 - b) * 0.5` (u16). Below b = -1/3 selling beats buying.
- **Fix:** `Port_BarterFloor` (`PORT_BARTER_FLOOR` -0.30) on the skill-difference return of `Party::Barter`: a 30%
  discount at most, the shop buying back at 65%. (-1/3 is the exact break-even; truncation ties at prices under 10
  either way, which is no gain.) The other two returns (no merchant, or one too tired) were never negative.
- **Check 339** (`CheckBarter`, `port/check_data.cpp`): every shop/party skill pair 0-20 and price 1-30000 through
  the two formulas: 0 loops with the floor, 3,149,543 without. A first version swept to 65535 and counted the
  u16 cast of a float above 65535 (undefined; 0 here) as loops: the sweep stops where the buy price fits.
- Linux: 339 checks; `menus.txt` passes.

(K4, K4b and K5 went in together as Jeremy's commit `236a0c6`, under the K4 title.)

## K6: E07, equipping on a buffed Strength

- `CharStats_s` keeps three values per stat: `Base` (trained), `magicMod` (Base plus spell and potion buffs) and
  `Modded` (the used value: magicMod plus equipment bonuses and damage). `getBase` returns `magicMod` capped at the
  base cap, so `canEquipWeapon` / `GearMinStatCheck` measured the requirement against a buffed Strength (or
  Intelligence): a Strength potion equipped anything, and the gear stayed. Equipment bonuses never counted (they
  go to `Modded` only; `ApplyEquipment`).
- **Fix:** `CharStats::getTrained` (`Base` capped) in both checks. No unequip when a buff ends: with the check
  right nothing illegal gets equipped; a save that already holds such a weapon keeps it.
- **Checks 340-341** (`CheckEquipRequirement`, `port/check_data.cpp`): an Alaron sheet from `Entity::Init` in check
  mode (it reads event flags: the flag table loaded around it), the first weapon needing more STR than his 15 within
  10 (the Cyclops Club, 25): `canEquipWeapon` 3; `AddModdedMagic(STR, 10)` (a Strength potion): still 3, where
  vanilla returned 0; Base +10: 0. Freed again.
- Linux: 341 checks (`CharStats.h` changed: FORCE rebuild); `new-game` and `fight` unchanged.

## K10: B17 / E04, wand and scroll charges (and a leak)

- **Order:** Jeremy, 2026-10-26: every bug before quality of life; K10 comes before K7-K9.
- **The data** (the check report's weapon, armour and gear lines now show each item's spell and its two numbers):
  wands 0x0Dxx 10 charges at rank 10 (the Wall of Bones wand 5), scrolls 0x11xx 1 at rank 5, charged weapons 2-10,
  the Stardrake Aegis 5. No count reaches the save's 5 bits. The armour record's `spellLV` / `SpellCharge` are the
  count and the rank (as gear's val1 / val2): comments in `armorDB.h`, no code change.
- **B17 / E04:** `SaveParty::LoadGear` did `slot = Entity::EquipGear(...)`, which returns 0 on success: every
  piece's saved charges went to gear slot 0. A wand in slot 0 ended with the last piece's count (0 for gear with no
  spell: the "dummy wand"); a wand in a later slot kept `InitGear`'s full count, so it refilled on every load (E04).
  Now the slot is `FindFreeSlot()` taken before `EquipGear`. `EquipGearWithCharges` (equipping from the inventory)
  found the piece by ID: with two of the same wand worn the second's charges went to the first; same fix, with the
  ID lookup kept as the fallback and a missing spell checked.
- **A leak (B05):** `ItemInstance::RemoveStatSpell` freed the `SpellCharges` record but not its `Spell`
  (`malloc_equip_spell`'s `SpellInstance`); the ROM has `FreeChargeSpell` for it, never called. Every free of an
  item with a spell leaked one (128 bytes on PC with the heap's tags): unequipping, every load (the party's gear
  is rebuilt), a scroll used up, shop and loot lists. Now `RemoveStatSpell` calls `FreeChargeSpell` first. On a 4 MB
  N64 this grows with play: a likely part of B05's "random crashes, fewer with the Expansion Pak" (not proven).
- **`Entity::UnequipAll`** looped `i < usedItems` while each `UnequipGear` lowers it: with two pieces worn the second
  stayed. Loops over `maxItems` now. No recruit starts with two pieces, so `LoadCharSheet` (which calls it after
  `Entity::Init`) was never hit.
- **Checks 342-345** (`CheckGearCharges`, `port/check_data.cpp`): Alaron (STR/INT set to 30) wears a piece without
  a spell (Map 18) or with one (Helm of Charisma, 5 charges), then the wand set to 3; `SaveCharSheet` /
  `LoadCharSheet`: the wand has 3, the helm 5. Two wands worn with 2 and 4 keep 2 and 4. Every recruit's starting
  gear comes off with `UnequipAll`. The heap is the same before and after all of it (it lost 128 bytes per item
  with a spell before the leak fix, which also made the font checks after it fail: they read the heap's layout).
- Linux: 345 checks; new-game, late-skip (the save round trip), fight, menus, bug-b01, bug-b03 pass, sound SHA-1s
  unchanged.

## K10a: a used wand keeps its own inventory slot

- The inventory (252 slots: 128 general, then the 80 stackables, the 31 key items, the 13 special pieces) kept one
  stack per ID with one `ItemInstance`: one charge count and one stat change for the whole stack. Putting a piece
  back (`RemoveArmorFrom`, `RemoveShieldFrom`, `RemoveWeaponsFrom`, `RemoveGearFrom`, `MoveEquipToInventory`) wrote
  its charges and stat change over the stack's: a used wand drained the fresh ones, a fresh one refilled the used.
- `PartyInventory::AddItemKeeping(id, charges, mod)`: a stack with the same charges and stat change (`FindStack`),
  else, when a stack of the ID already exists in the general slots, a new general slot (`FreeGeneralSlot`) with the
  item's own values; with none yet (or a special slot) the game's `AddItem` as before. `TakeItemAt(item)`: the slot
  whose `ItemInstance` is the menu's selection (the five equip paths: armour, shield, weapon, gear, `GetEquipError3`
  for rings), else a stack like it, else the first of the ID. `AddItem` (loot, shops, quests): when the ID's stack
  has charges or a stat change, the new item joins a stack still as new (compared with a fresh `InitItem`), else a
  new slot.
- No save change: every slot is saved with its own ID, charges and stat change already (and loaded back by
  position). Selling and quest/potion lookups by ID still take the first slot of an ID.
- Check 346 (`CheckInventoryCharges`): two fresh wands, one out and back with 2 charges: two slots (5 x1, 2 x1); a
  fresh one looted joins the 5s; an inventory save and load keeps 2 + 1; the 2 taken by its slot leaves the two 5s;
  0 bytes lost (the flag table loaded: the key items are event flags).
- Linux: 346 checks; new-game, late-skip, fight, tools-fight, menus pass, sound SHA-1s unchanged.

## K11a: B23, saving in glitchy spots

- **Tools:** `place <x> <y> <z>` (the player put there raw, velocity stopped) and `where [<note>]` (map, cell and its
  size, position, velocity, state, and which of the four cells beside exist) in `src/port/tools.cpp`, script
  commands in `script.cpp`.
- **Under the map** (start cell (9,8), y -60 where the ground is -16.6): the game's catch in
  `ConfirmPlayerWithinZone` (y < -50 or falling faster than 0.3) sets y 50 and finds the first surface below:
  harmless (a surface at 9.9 there; B13's "drops through, reappears").
- **Past an edge with no cell beyond** ((9,8) has none at y-1; z -1): `ConfirmPlayerWithinZone` calls
  `set_teleport_obj_A` for (9,7) and the game CRASHes in `loadGameBorgScenes` ("Center scene not in Borg"). A
  `save-as` in that frame keeps z -1, and the save crashes the same way on every load (Linux: a separate run).
  That is B23: B12's walk-through-wall spots and "under the desert" put a player past the world's edge.
- **Fix:** `include/port/map_guard.h`, `src/port/map_guard.cpp` (`Port_MapCellExists(region, x, y)` over the
  region's `mapDataList_*`, as `WriteMapIndecies` reads it; `Port_MapFirstCell`). `ConfirmPlayerWithinZone`: no cell
  beyond: the out-of-cell axes clamped one unit inside (0.05 left him wedged), sideways velocity stopped, a log line
  (eight at most). `QuestData::Teleport` (loading): a position that isn't a number, or a cell not in its region, ->
  the region's first cell (region 0 if unknown), its middle at y 50; a position past a near edge (x or z negative)
  -> one unit inside at the saved height.
- **Left for B13:** the world's edge has no ground (the start cell from about z 5 outward). A player held there
  falls; at about y -27 the game lifts him to his cell's start spot (16, 62) at y 10, he falls to about -3 and is
  lifted again, without end; walking doesn't work meanwhile. A save loaded one unit inside the edge does the same.
  The ground at (16, 62) is -16.6 and an ordinary walk from there works.
- `tools/port/scripts/bug-b23.txt`: place past the edge, `save-as`, `expect game 1`; `load` that save, `expect game
  1`. Linux and Windows (Jeremy, commit `4303261`): "held at the edge", "past the cell's edge: one unit inside it",
  script passed; 346 checks.

## K11b: B13, falling through the ground (the rescue loop)

- **The game's rescue** (`Actor.cpp`, the walk update): Alaron's last two safe spots (`player_coords`, `map_shorts`)
  are taken while `collision.hits` and every unit he moves; both are set to his spawn point when his actor is made
  (new game, load, door), which can be in the air (the start: y 10, the ground -16.6). Falling faster than 0.3 he
  is put on the older spot, velocity zeroed, and the cell numbers set to the spot's.
- **Bugs:** (1) the rescue ran again while he fell from the spot: from a spot in the air he passed 0.3 before
  landing and was rescued forever (the start cell's world edge: y 10 -> -3 -> 10 ...); (2) a spot in another cell
  only set `mapShort1/2`, without loading the cell; (3) a save made while falling or past the edge kept that spot.
- **Fix:** `gPortRescued` (one rescue per fall, cleared when `hits`); a spot in another cell ->
  `set_teleport_obj_loadgame` (the cell loaded, the absolute position, the warp's ground snap); a spot with nothing
  below (`Port_GroundBelow`: a sweep from the spot to 150 below) -> the map's nearest reference point that has
  ground (`Port_NearestGroundedRefpoint`), one unit above it. The game's own snap (`Actor::CheckCollision`, from
  y 100 down) wasn't used: it lands on the first surface from the top, roofs and tree tops (9.9 and 10.0 seen).
  `QuestData::CopyEngineZone`: outside the cell, or falling and not touching, the save's copy gets the last safe
  spot and its cell. (A first version did it in `SaveEngineZone`, which also runs when a battle starts: the return
  spot after the battle moved and `fight.txt`'s sound changed. Moved to the save's copy: unchanged again.)
- **Results (Linux):** held at the edge, he falls, is rescued once to (16, 10, 62), lands at -16.6 and walks to
  (5, 75); a save made past the edge keeps (16, -16.6, 62) and loads standing; an old save holding (16, -16, -1)
  loads one unit inside, falls, is rescued once to the nearest grounded reference point (27.2, -16.6, 20.2) and
  stands. `expect-standing` (not falling, above y -50; the contact flag flickers on slopes while walking).
- `bug-b13.txt` (the edge, the rescue, a walk); `bug-b23.txt` expects him standing after the load. 346 checks;
  new-game, late-skip, fight, menus unchanged.

## K11c: B24, swapping party members in Terminor (not reproduced)

- **How a swap works:** a dialogue's RemoveMember (`Party::removeAliveMemberByID` -> `RemoveAliveMember`: the
  equipment to the inventory, `SaveEntity::BenchParty` copies the party into the bench, the member freed, the rest
  moved up) and AddMember (`Party::AddMember`: `Entity::Init` kind 0, with the portrait; the stored copy from the
  character's fixed bench slot copied over). The bench (`gSaveEntity`, 9): 0-3 the party's places, 4-8 Abrecan,
  Arturo, Becan, Godric, Keelin.
- **Tools:** `dismiss <name>` (`Port_ToolsDismiss`, the dialogue's path, with the heap before and after), the heap
  in `where`, `warp <region> -1 -1` (`Port_MapFirstCell`: the region's first cell with a scene and a map;
  `Port_MapCellExists` now needs both too). **Two tool bugs found:** a warp into another region was a teleport
  inside the running trek, which loaded the new region's map with the old cell and crashed ("LoadGameBorgScenes:
  Center scene not in Borg", New Grid 8-I08: Terminor at the overworld's (9, 8)); it now goes as a load does
  (the zone's entry filled, `mapLoadBool`, `engineZone_flag` 0 so leaving the trek doesn't save over it, the trek
  restarted with `GameStateB_4`). Terminor's list starts at (1, 1) with a scene and a map (the report lists each
  region's first cells now).
- **The test:** Terminor (1, 1), Abrecan, Becan and Godric recruited, then ten cycles of dismiss Godric, recruit
  Niesen, dismiss Niesen, recruit Godric, with a library save and load after every third. No crash. A first run
  without waits showed the heap growing 4.3 KB a cycle; a throwaway `Party.cpp` with heap logs put it on
  `RemoveMember`: `Entity::Free` queues the portrait (`FREEQB8`), and the free queue (`ProcessFreeQueue`, every
  frame) hadn't run, since the cycle ran in one frame. With `wait 10` after each cycle the heap is flat (2,075,512
  after every cycle; 2,022,048 after every cycle following a load). The same with K10's leak fix taken out (the
  recruits' starting gear has no spells).
- **Check 347** (`CheckEntityLeak`): every recruit made (`Entity::Init`, kind 3: kind 0's portrait needs the game's
  file tables) and freed gives back every byte.
- **Fixed on the way:** `SaveEntity::BenchParty` with an empty party place freed the stored sheet's contents
  (`Entity::Free`) but not the sheet (`EraseEntry` does both): one sheet lost when the party shrinks and is benched.
  `TransferArmor` / `TransferWeapons` / `TransferGear` copied `source->base.statMod->mod` and the charges without
  checking the source has them.
- **Conclusion:** moot on PC like B03 (Jeremy: "we think we know where it comes from"): nothing in the port's swap
  crashes or grows; on a 4 MB N64 the memory (B05, K10's leak with gear that carries spells) is the likely cause.
- `bug-b24.txt` (the ten cycles, `expect game 1`, `expect-standing`). Linux: 347 checks; new-game, late-skip, fight,
  menus, tools-save-warp, bug-b13, bug-b23, bug-b24 pass, sound SHA-1s unchanged.

## K11d: B04, the first entry to the bog (not reproduced)

- **A flag finder** (`port/check_borg.cpp`, in the map and dialogue sweep): with `AMANN_FIND_FLAGS=<n>,<n>,...` the
  report lists every map object whose flag A, B or C is one of them (kind, position, size, dialogue file or
  trigger type, and each region and cell that uses the map file) and every dialogue line that checks, sets or
  unsets one. Report lines only; nothing when the variable is unset.
- **The bog's first entry** (flags 414 "JournalEnteredBog", 5128-5132 "entered the bog with ..."): triggers (type 1,
  set flag) at Overworld (12,16) (81.2, 53.3) and (12,17) (94.5, 51.7), 50 across, flag B and C 414; dialogue
  objects with flag A the party condition and B the "done" flag: 1139 (5128, Rheda and Godric) at (14,16), (14,17),
  (15,16), (15,17); 1140 (5129, Becan and Abrecan) at (15,17); 1142 (5130, Brenna) at (15,16); 1145 (5132, Keelin)
  at (16,16), (16,18); 1144 (5131) at (3,15).
- **On Linux:** the warp into the trigger sets 414 and opens the journal's notice (one widget; the player can't walk
  until it's closed with B: the game's own behaviour, and on screen a box). The conversations start on walking
  in (a dialogue object fires on the player's move into it) and end back on the map: 1139, 1140, 1145. 1142 wasn't
  reached: 5130 stayed off with Brenna alone, and the bog's monsters attacked on the way. No freeze.
- **Conclusion:** moot on PC like B03 and B24; if the notice failed to draw on the N64 (memory) the game would look
  frozen while it waited for a button, which fits "a cutscene failed to load" and "the second visit worked", but
  that is a guess. `bug-b04.txt`: the Rheda/Godric route (trigger, notice, conversation, `expect game 1`,
  `expect-standing`). 347 checks; new-game, fight, menus unchanged.

## K11e/K11f: B10 and B25, Sholeh (fixed)

- **Research tools** (data check, report lines only): `AMANN_FIND_VALUES=<n>,...` (every dialogue command with one of
  those values: an entity for AddMember, an item...), `AMANN_DUMP_DIALOGUE=<file>,...` (a dialogue whole: each line's
  type, value range, commands, next lines, text), `AMANN_EXPLAIN_FLAGS=<n>,...` (`port/check_data.cpp`: a computed
  flag's rule and inputs, two levels), and the monster-party list now shows each object's show bits and flags A/B/C.
- **How a flag-check line branches:** to its first next line when the flag is set, the second when not (dialogue 1197
  line 0: 491 set goes to 38 "You have returned"). Map objects: shown when `IsObjectShown(flagA, bits)`, flag A often
  a computed flag (5001 and up: LOG/VAL/CNT rules over other flags).
- **B25:** the desert talking Sholeh (Overworld (19,26) object 1, dialogue 1197) shows by flag 5432 = MSK 1 over
  (490, 622, 492): the group beaten, not 622 (set by nothing), not 492 (the Ugarit gate triggers, cell (13,5)). The
  battle party (object 0) by 5252, the inn Sholeh (Ugarit (5,9) object 5, dialogue 1220) by 5419 (neither 622 nor
  523). Joining sets 523 and 491, so the desert spot stayed; after a reload of the cell her line 38 path goes to the
  AddMember again. Reproduced (fix off): party 3, two Sholehs. Fixed: `Party::AddMember` returns false for a member
  already in the party (alone, the party stays 2); `some_monster_check` hides a talking NPC whose character is in
  the party. The check lists every talking NPC a dialogue can recruit: 36, of 14 characters (check 348).
- **B10:** dialogue 1220 line 5 checks 522: unset (the first talk) goes to 23 (her questions; with room "Will you join
  me in my quest?" -> "Then join." adds her, line 36-37), set goes to 6 ("Are you here to seek my aid?"). With a full
  party line 24 offers only her tales (48), which set 522; then line 6's "Will you join me?" -> 11 -> 12 ends the talk
  (34) without AddMember. Reproduced (fix off): party stays 3 after a member is sent away. Fixed:
  `src/port/dialogue_patch.cpp`, applied by `loadBorg13` (the file as `getBorgItem` gives it keeps the ROM's): line
  12's end becomes AddMember 024D and its next line 37 (sets 523, then 38 ends). Each fix names the ROM's command, so
  a second load (the cache shares the file) changes nothing (check 349).
- **Tools:** `expect party <n>`, `expect npc <hex> on|off` (the game's own show check for the cell's talking NPCs),
  `line` for `wait-until` / `press-until` (the conversation's line, -1 none); `where` adds the whole-map position,
  the talking NPCs (shown or hidden), the NPCs standing and the conversation's line;
  `warp` refuses during a conversation (a talk on the map keeps the walking
  state; warping out of one crashed in `MapTalkTick`).
- **A crash found on the way (Windows only):** `bug-b10.txt` crashed on Windows at Sholeh's "Which of our many tales"
  answers (an access violation animating her, then drawing her). Traced with throwaway logging and a hardware write
  watch (debug register 0 on her animation's pointer; the single-step exception's stack named the writer):
  `DialougeClass::ChooseAnswer` called `ClearScrollMenu` (which deletes the answer widgets) and then read the chosen
  answer's line from the deleted widget `w`. On Linux the freed memory still held 51; on Windows it was already
  reused, the line came out as 92 (of 61), its "text" was a run of 0xFC bytes 5369 long, and `N64strcpy` ran it over
  the 500-byte text box into her animation header. Fixed: the line is read before the answers are deleted. The ROM
  has the same order (harmless on the N64, where nothing reuses the memory in between); a likely part of B05's random
  crashes. Also a new data check: every animation branch goes to a set its file has (it does).
- `bug-b25.txt`, `bug-b10.txt` pass. 350 checks.

## K11g: faster test scripts

- `skip-splash` (`src/port/script.cpp`, read while the script loads, so before the splash): `Port_ScriptSkipSplash`;
  `port/main.cpp` skips the splash in a script run when the script asks or `--skip-splash` is given (it ignored the
  switch with a script); the Linux harness when the script asks. The recorded scripts don't ask: new-game's SHA-1 is
  still `c6783eeb...`.
- `start-game` expands at load into the preamble's commands (`kStartGame`), each logged as `start-game: <command>`,
  with `turbo 8` around it and `skip on` / `skip off` around the first conversation's presses. On Linux the game is
  walking at retrace 1777 (it was 3585; at turbo 8 that's a few seconds of wall time) at the same spot, (16, -16.6, 62)
  in Overworld (9, 8).
- The bug scripts b01, b03, b04, b10, b13, b23, b24, b25 now start `skip-splash` / `start-game`; all pass on Linux.

## K11h: B21, Tamberlain missing in Terminor (fixed)

- **Who and where:** Tamberlain (entity 0214, speaker 532) is the Staggering Ogre's innkeeper. Terminor (region 8)
  cell (3,5), the inn, has three talking objects at (12, 1) / (11, 1): object 19 (dialogue 1113, the first meeting,
  flag 5397), object 20 (1122, the innkeeper and merchant afterwards, 5398) and object 21 (901, the reunion, 5399).
  The town square, cell (7,1), has object 31 (1113 too, 5397) beside the well's conversation (1138).
- **The rules** (`AMANN_EXPLAIN_FLAGS`): 5397 = MSK 0 over (372, 400, 399, 402, 3149): none set. 5398 = MSK 1 over
  (372, 481): 372 and not 481. 5399 = MSK 3 over (548, 551). Who sets them (`AMANN_FIND_FLAGS`, which now also matches
  a trigger's own flags): 372 the Ardra answer of 1113 (line 32; line 92 is unreachable: 1113 line 0 goes there only
  with 372 set, when its object is hidden); 400 1113 line 102 (also unreachable); 399 the troll bridge (1131, Overworld
  (13,20)-(13,21)); 402 nothing, so the Terminor trigger at (92.6, 61) that would set 3149 never fires; 481 two
  triggers entering the desert (Overworld (16,24), (16,25)).
- **The gap:** with 399 and without 372 neither 5397 nor 5398 holds: no innkeeper until the reunion; he is seen only
  in the Pome cutscene (1137). Reproduced: `flag 399 on`, the inn: no 0214 shown.
- **The fix** (`src/port/flag_patch.cpp`, `Port_PatchFlagRules`, called by `load_gamestateFunnel` after the
  conversion, before the first computing): 5397 reads 5398's input list (372, 481) with its own test, "neither set".
  The ROM's input lists are shared (5606, a CNT over one input, reads 5397's second slot, 400), so changing the list
  in place would have changed 5606; pointing 5397 at 5398's list changes no list. Each fix checks the ROM's rule and
  inputs first. Checks: the ROM rule, the fixed rule, and every other record and list as in the ROM (check 351, and the
  event-flag table check now skips 5397's record).
- **New tool:** `AMANN_LIST_MAP=<map file>,...` lists a map's objects (kind, position, size, bits, flags A/B/C, and a
  trigger's type and own flags, a dialogue object's file, a party's avatar and dialogue).
- `bug-b21.txt` (the troll flag, the inn: he is there; the desert flag, back: away) passes; with the fix taken out
  it fails at `expect npc 0214 on`. 351 checks.

## K11i: B28, Cheat Death (works as designed)

- **The code:** `CombatEntity::TryCheatDeath` (after an attack's damage is worked out, before it lands): a killing
  blow on a character with the effect prints "cheats death" instead of killing. `Entity::DamageToLevel` (when it lands):
  dead with the effect: `addHP(varA * 2)` (varA is the casting power, `spellVal`: 1-22 from `gSkillCheck`, less what
  was resisted, never 0) and the effect is cleared. The effect is stored by `CalcSpellDamage` with level x 30 s;
  `TempEnchant::IncTimer` takes 10 s per combat round (Turn.cpp, per fighter) and `daySpeed` x frames on the map.
- **Checked:** damage over time (`IncEnchantments`: only damage that doesn't exceed the HP left, through
  `DamageToLevel`), splash damage (the potion path calls `TryCheatDeath` for the target), the Shadow's drain, area
  spells: all go through `DamageToLevel`, so the effect saves once on every path.
- **Check 352** (`CheckCheatDeath`): Alaron with the effect (level 1, power 5) survives a 255-point blow with 10 HP and
  the effect gone; the next blow kills; a level-1 cast lasts 3 rounds. The report fits the effect running out (cast
  early, or a low-level cast) or having been used up. Closed as not a bug.

## K11j: B22, a gold check stops the game (fixed)

- **Where the checks are:** command 31 (`B13Com_CheckPartyGoldU16`) in dialogues 901, 903, 912, 969, 983, 1008, 1038,
  1050, 1073, 1113, 1131 and 1200 (inns, boats, the troll bridge). The value goes to a value-check line whose next
  lines carry ranges (Tamberlain's room, 1113 line 21: 0-9 "you accept credit", 10-65000 the room).
- **The cause:** `DialogEvalCallback` returned `(u16)party->Gold` (`Gold` is a u32). With 0xFFFF in the low half only
  the 10-65000 line fits, so `DialogNode` keeps the value in `inst->checkValue` for the next step, where 0xFFFF means
  "no value": the next step treats the check line as a plain one, and type 4 there is the game's CRASH "Invalid node to
  evaluate" (on the N64 the retail build's CRASH stops the game: the freeze reported). Reproduced on Linux with 65535
  gold at Tamberlain's "We'll take a room" (the port's crash report); with 1000 gold the same path pays. 65536 gold
  read as 0 ("come back when you have sufficient gold").
- **The fix:** `DialogEvalCallback` returns the gold capped at 65000, the value ranges' "no upper limit", so a rich
  party fits every open range and never reads 0xFFFF or a wrapped value.
- **Tools:** `talk <hex entity>` (`Port_ToolsTalk`: the shown talking NPC of that character in the player's cell with
  a standing wanderer, used through `run_voxelFuncs0` as the A button does; for NPCs behind counters: a scripted
  walk can't reach Tamberlain, whose talk range is 1.5 and the counter 3 away), `gold <n>`, `expect gold <n>`.
- `bug-b22.txt` (65535, then 65536: the room paid both times) passes. 352 checks.

## K11k: B26, chests found already open (fixed); B09 (needs text)

- **What opens a chest for good:** `loot_func` returns at once (the chest shown opened) when its container `openFlag`
  or `explodeFlag` is set, or the voxel chart holds it as used (`some_ref_obj_lookup_func`; chests with flag 0 use only
  that, 133 of them). The header flags B/C matter only for reagent sources and misc loot.
- **The listing** (data check, `ListChestFlags`): 371 containers; opened flags shared by different chests: 1854
  (map 3818 object 20, Overworld (2,14), 50 gold, loot 0839, item 0113 / map 3914 object 37, Overworld (5,9), 100 gold,
  trap armed), 1654 (map 4028 object 56, Overworld (8,10), 50 gold, trapped / map 5272 object 14, MiscInteriors (1,9), 50
  gold, loot 0802; both blown-up flag 1655), 1928 (map 13703 object 14, GoblinCamp (3,9), loot 083D / map 13710 object
  12, GoblinCamp (3,5), loot 083C, whose blown-up flag is 1928 too). Kept: 1793 (maps 4524 / 4526, one room's two
  versions, the chest at the same spot), 1140 (maps 4328 / 4332, Overworld (15,16) / (15,17): the same chest, item 010E
  and 400 gold, blown-up 1141, twice).
- **Free flags** (`ListFreeFlags`): a flag value counts as used if any dialogue command value or file flag, any map
  object's header flag or 16-bit word of its data (so coordinates and counts count too: safe), or any computed flag's
  input holds it; the code names none in 4800-5000 but 4240. From 4990 down: 4990-4984, 4982-4971, ... All bit flags
  are saved (`GameStateFile`), so the new flags keep a chest opened across saves.
- **The fix** (`src/port/map_patch.cpp`, `Port_PatchMap`, called by `loadBorg9`; maps load as private copies, so on
  every load): map 3914 object 37 opened 1854 -> 4990; map 5272 object 14 opened 1654 -> 4989, blown-up 1655 -> 4988;
  map 13710 object 12 opened and blown-up 1928 -> 4987. Each checks the ROM's value first. Checks 353 (the flags are
  free) and 354 (the six chests load with the right flags; the sweep's own reads keep the ROM's).
- **Tools:** `use <object>` (`Port_ToolsUse`: the cell's map object, as the A button does next to it; logs a
  container's flags, trap and lock); `AMANN_LIST_MAP` lists containers' flags, loot, gold, type, lock and trap.
- `bug-b26.txt` opens the MiscInteriors chest: its own flag on, 1654 and 1655 off; without the fix it fails (1654 on,
  so the Overworld chest showed opened). Notes: the Overworld (5,9) and (8,10) chests are trapped (a script opening them
  gets the trap menu); a warp to near a cell's edge on the Overworld doesn't move the player (warp to the middle).
- **B09:** dialogue 1220 (the inn) checks flag 491 (met in the desert) only to choose its greeting; both following
  branches say "Once again I've brought my questions" / "I still owe you the life debt". There is no text for a
  first meeting at the inn, so a fix needs new lines (a dialogue editor). Left open: `needs text`.

## K11l: B27, Becan stays at the inn (fixed)

- **His places** (entity 0242, speaker 578): the shop's first meeting (Erromon (5,3), a dialogue object, 963, shown by
  5054: neither 131 nor 194; it sets 131 and opens the shop), the shop afterwards (the same cell, a talking NPC, 964,
  shown by 5551: neither 71 nor 194) and his table at the inn (MiscInteriors (9,7), 927, shown by 5003: 131, and
  neither 194 nor 375; 375 is set by nothing). 194 is a later story flag (triggers at Overworld (3,9) and Gwernia
  Castle (17,3), and many map objects' conditions).
- **The cause:** 71 is set by both endings of the inn talk (927 lines 81, 93: "...stop by the shop whenever you like")
  and read only by 927 line 219 (his special potion, once). In 5551 it took him out of his shop for good.
- **The fix** (`src/port/flag_patch.cpp`, the same table as B21; a `skip` field now lets a rule read part of a list):
  5551 reads its own list from slot 1, length 1: "not 194". Check 355 (the ROM rule and the fixed one; the record
  check skips 5551 as it does 5397).
- `bug-b27.txt` (131 and 71 on, the shop: 0242 shown) passes; with the fix taken out it fails. 355 checks.

## K11m: B11, the gate scene (fixed); B08 (map data); B15 (not a bug)

- **B11:** the Jundar Gate's scenes (Overworld (16,24)): the riddle scene 1187 (dialogue object 6 at (4.3, 77.5),
  flag 5157: 477 and 458 set, 480 clear) sets 4239 when the riddle is tried and 480 when it is solved (line 116);
  Pandara's scene 1188 (objects at (15,24) (96, 50) and (16,24) (0, 59), (12, 60), flag 5158 = MSK 5 over (458, 479,
  4239): Shamsuk dead and the gate tried, not yet played) ends by setting its file flag 479. Nothing in 5158 tests 480.
  The fix: a flag implication table in `src/port/flag_patch.cpp` (`Port_FlagSetImplies`, called by `setEventFlag`
  when a flag is set; `Port_ApplyFlagImplications`, called by `LoadGameState` before the computed flags are worked
  out): 480 -> 479. Check 356 (the ROM rule as described; a loaded 480 brings 479). `bug-b11.txt` (458, 4239, then 480:
  479 on and 5158 off; vanilla: 479 stays off). A scripted walk onto the beach from (5, 66) didn't move the player.
- **B08:** Farris joins in 1168 (Ehud Tower (7,17), AddMember 0299 at line 68) and leaves in 1174 (line 117 checks
  he's in the party, 118 removes him), a dialogue object at Overworld (9,8) (18.9, 39.6), size 14, flag 5144 = MSK 2
  over (462, 458, 450): Shamsuk killed (458, `FLAG_KilledShamsuk`), not played (462, its end flag), Farris not dead
  (450, `FLAG_PartyFarrisDeath`). The scene places its actors and camera on that map's reference points, so it can't
  be started elsewhere; more trigger spots on the other ways out need map data. `map data`.
- **B15:** the tower's destruction is the plan (1114 lines 67, 73, 126). `not a bug`.
- **Tools:** `AMANN_FIND_TEXT=<word>` lists every dialogue line whose text holds it (any case); `AMANN_DUMP_DIALOGUE`
  also lists where each dumped dialogue is placed (dialogue objects and talking NPCs, with flags and cells); the flag
  finder lists a dialogue whose end sets the flag (the file's own flag). 356 checks.

## K11n: B20, B29, B32 (fixed); B19 (not a bug)

- **B20:** `WidgetItemDetail` (src/ui/menus/party/ItemDetail.cpp) shows a scroll's "Wizard n" from
  `gSpellDBp->spells[gear->spell]`; four scrolls have spell -1 (Know Aspect, Detect Traps, Detect Chaos, the
  Lighthouse Scroll), so it read the record before the table (the "Wizard 11" or 0 reported). Now: no wizard line, and
  the footer isn't moved, for a scroll without a spell. Check 357 (63 scrolls; all but those four name a spell).
- **B29:** `ApplySpellEffect` adds level x 3 to the fighter's `mirrorVal`; `VSMagic` spends it on resisted spells; no
  code took it off when the effect ended. `ReverseSpellEffect` now takes the level x 3 back (not below 0) for Mirror.
  Which spells Mirror meets is the game's: only those `MagicCheck` passes (enemy-targeted, or aspect flag 0x10, or Wind
  on a foe), and only when the target's resist roll succeeds.
- **B32 (new):** the Air, Spirit and Starlight Shields add level x 2 protection; `ReverseSpellEffect` took back level x 2
  for the Air Shield but level x 1 for the other two (the decomp's own comment: "only half of the bonus"). Now level x 2.
  Check 358 (each shield at level 3: 0 -> 6 -> 0; Mirror at level 2: soak 6, then 0).
- **B19:** the banner is found in the Goblin Camp scene (977) and talked of at a campfire (978, flag 158); no dialogue or
  code adds item 0D00 (the "Banner of Gwernia", a gear record with no spell or stat). Not a bug: cut content (an enhanced
  row could give it). 358 checks.

## K11o: B14, the floating palm (fixed); B12, B31 (map data)

- **The finder** (`AMANN_FLOATERS=1`, `ListFloaters`): for every scene object of every map, the highest ground triangle
  (normal y above 0.3) under its (x, z) that isn't above it; objects more than 1.5 above it are listed (Overworld ones,
  largest gap first) with how many of their model's uses float. 388 in all (lamps, signs, birds and bridges among
  them). The reported spot ("where the bog meets the beach to its east, facing the ocean"): Overworld (17,18), map 4418
  object 11, model 2888, at y -24.9058, 2.5859 above the sand; the model is used 263 times and this is the only use off
  the ground. Other leads, not reported: a boulder (model 2062, 1 of 74 floats) 5.0 up at Overworld (1,15) (49, 47); model
  2288 (1 of 21) 18.3 up at (5,23) (33, 57); model 2196 (2 of 16) 5.7 up at (4,23).
- **The fix** (`src/port/map_patch.cpp`, a `kPosY` field): that object's height -24.9058 -> -27.49, if it reads as the
  ROM's (to 0.001). The scene is drawn from `header.pos` every frame (`RenderVoxelScenes`), so the map's load is enough.
  Check 354 now also loads map 4418 and finds the tree at -27.49; the player stands at y -27.5 beside it.
- `bug-b14.txt`: warp beside it, two screenshots (Windows), `expect game 1`.
- **B12, B31:** walls you can walk through and under the map, a hole in the sky, a texture wall across a path: the
  maps' geometry (collision triangles, models). `map data`.
- **The crash at that spot (Windows):** the first `bug-b14.txt` run stopped while drawing a frame, an assert in Fast3D's
  `GfxSpModifyVertex`: it handled only `G_MWO_POINT_ST`, and the game's particles (`Particles.cpp`, the beach's spray)
  set their corners' colours with `G_MWO_POINT_RGBA` too. libultraship **fix 5** (cmake/patch-libultraship.cmake):
  the colour is written (r, g, b, a from the high byte), the screen-position forms are left alone. Linux never draws
  a frame, so only Windows met it. Checked on Linux by replaying the replacement on a copy (found once) and running
  the function on stub types (colour 11 22 33 44, ST 64 32).

## K12: stage K closed

- `docs/BUGS.md`: a "K result" section (the tallies); the Sheet status column for B12, B14 and B31 brought in step.
  The sheet: B14 fixed (green), B12 and B31 map data.
- `docs/PORT_PLAN.md`: K12 done, "K result: what later stages inherit", and stage L (the `enhanced` rows as
  toggles) planned: decisions and order proposed, to be confirmed in L0. Docs only; no code.

## L0: the enhancements' framework; E01 (potion prices)

- **The table** (`include/port/enhance.h`, `src/port/enhance.cpp`): a row per tracker row (ID, flag name, script
  name, CVar `gAmannEnh<Name>`, label, settings with a help line each; setting 0 ORIGINAL). `Port_EnhanceLevel` /
  `Port_Enhanced` for the game's code; `Port_EnhanceSet(row, level, save)`, `Port_EnhanceStep` (wraps);
  `Port_EnhanceScripted()` (called by `Port_ScriptLoad`): every row ORIGINAL, nothing saved, the config not read.
- **The options page:** an ENHANCEMENTS group after Controls (title and pause menu), its lines made from the table at
  compile time (`kEnhanceLines`, line kind `OptionsLine_Enhance` with the row in `action`); Right/A step on, Left
  back; the help line follows the setting; a `titleOnly` row can't be changed from the pause menu.
- **Start-up** (`port/main.cpp`): each row's CVar read unless a script runs; the saver sets the CVar and `Save()`s.
- **F2:** an "Enhancements" section, a combo per row (this run only).
- **Scripts:** `enhance <name> <setting>`, `expect enhance <name> <setting>` (a setting by name, number or `off`;
  `on` only for two-setting rows; an unknown row or setting fails at load).
- **E01:** the research (a throwaway check build): spice 50, herb 10, gemstone 25; shops sell them at 0.5x-3x; the 15
  recipes' ingredients against the potions' prices (Restore 150 -> 1250). `WidgetInvShop::GetGoldPrice` now sells a
  potion from `Port_EnhancePotionSellBase(id, price, level)`: the list price capped at 4x, 2x or 1x the ingredients'
  list price (GENEROUS, FAIR, STRICT: the shop pays at most 2x, 1x, 0.5x of them). Ingredient prices through
  `search_item_array` and the gear table, as `ItemInstance::GetPrice`. Checks 359 (the table) and 360 (every potion in
  the four settings, listed; Restore 1250/300/150/75; none above its cap or raised; the cut potions have no recipe).
- **Scripts:** `enhance-options.txt` (new) passes on Linux; `menus.txt` pages the new group (a screenshot
  `menus-05e-enhancements`; its sound changes by the extra chirps).
- **The recorded sound SHA-1s** (HANDOFF) were already out of date at HEAD 09c7c71: a copy of HEAD built in the
  session gives the same dumps as L0 for new-game, pause, late-skip, video-modes and fight (so L0 changes none of
  them). The values now: new-game `5a416d9e18a69b2273f92ea150e2473f9567a178`, pause
  `05da7a08e72ce4ae0531c5019b2c958b0b89fa14`, late-skip `a7555c2a4fef166a81035352247b2df5f9d0b9e7`, video-modes
  `1146ad863cb3815f925660f3e5d6a7b47390ec53`, fight `fae9a4f3638cf52de456365b5abec232a7da1c78`, menus (L0)
  `ec04cfc367543ea6833d63a59820388e12197da6`. When they changed is not looked into.
- Found on the way: a copy of the repo made with `git archive` on a case-sensitive disk doesn't build:
  `src/port/tools.cpp` includes `world/Sky.h` and `world/World.h`, the repo has `sky.h` and `world.h` (Windows and the
  mounted folder don't mind; a Linux checkout would). Left as it is; noted for the Linux build.
- 360 checks on Linux.

## L1: B07, revival after the battle

- Research: `Party::BringOutYourDead` (GameCombat.cpp, after every battle) erases a fallen member (saved record, gear,
  death flag `FLAG_Party<Name>Death` through `CheckDeaths`). No revival text in the ROM (AMANN_FIND_TEXT for crystal,
  revive, resurrect; the item, spell and other string tables through a throwaway check build: the Sapphire Gem's
  description is a rare gemstone). Death flags read or set by dialogue: 617 read (1167), 448 and 582 set (1167, 1263).
- The **revival** row (`PORT_ENH_REVIVAL`, `gAmannEnhRevival`): AFTER BATTLE gives each fallen member 1 HP
  (`Entity::addHP`) before `CheckDeaths`, so nothing is erased, stripped or flagged. Logged ("revival: X gets up").
- Script setting names: `-` or `_` matches a space (`after-battle`); the table check parses each setting's script word.
- Tools: `hp <member> <n>` (down through `Entity::DamageToLevel`, up through `addHP`), `expect hp <member> <n>`.
- `bug-b07.txt` passes on Linux (ORIGINAL: Brenna gone, flag 613; AFTER BATTLE: Godric kept with 1 HP, flag 616 clear).
  `enhance-options.txt`, `menus.txt` pass (menus' sound unchanged: `ec04cfc...`). 360 checks.
- New rows from the talk: Q21 (Alaron's fall), Q22 (the Sapphire Gem in battle).

## L2: Q21, Alaron's fall needn't end the battle

- `CombatTurn::NextTurn` (Turn.cpp): with `PORT_ENH_ALARON_FALL` (`gAmannEnhAlaronFall`, FIGHT ON) Alaron at 0 HP
  doesn't call `Combat_AlaronDown` while another member stands, unless `gGlobals.goblinAmbush` or a Shadow is in the
  fight (`ShadowIndex != 0xFF`). `Party::BringOutYourDead` gets him up with 1 HP (slot 0 kept) with this row on,
  the others with REVIVAL.
- Tool `fall <member>` (`Port_ToolsRequestFall`, applied in `Port_ToolsBattleTick`): `Entity::DoubleTap`,
  `CombatEntity::Death`, `Combat_ActorDeath`, one Z. Found on the way: `hp <m> 0` on the player's turn leaves the turn
  waiting (a fighter at 0 HP can't act and the game never ends the turn), and `Death()` sets a member's death flag in
  the battle (`CheckDeaths`); B07's revival clears it after (bug-b07.txt now checks both).
- Scripts pass on Linux: `bug-q21.txt`, `bug-q21-fight-on.txt`, `bug-b07.txt`, `enhance-options.txt`, `menus.txt`
  (sound unchanged). 360 checks (the table check: 3 rows).

## L3: Q22, the Sapphire Gem as a life crystal

- `Port_EnhanceLifeCrystal` (enhance.cpp), called in `Entity::DamageToLevel` after Cheat Death: in a battle, a party
  member not yet saved in it, `Item_Sapphire` (010E) in the pack: `TakeItem`, `addHP(1)`, a combat box line, a log
  line. `Port_EnhanceBattleEnded` in `clear_combat_func` clears the marks. The gem is MISC (a pack item, not worn).
- Tools `give`, `expect item` (`Port_ToolsGive`, `Port_ToolsItemCount`). Check 361 (Item_Sapphire's gear entry is
  "Sapphire Gem").
- Scripts pass on Linux: `bug-q22.txt` (new), `bug-b07.txt`, `bug-q21.txt`, `bug-q21-fight-on.txt`,
  `enhance-options.txt`, `menus.txt` (sound unchanged). 361 checks.

## L4: E03 not a bug; B33 the Stamina spell fixed

- E03 research: `UpdateMoveFlag` (0 INT/WIL/DEX/STR: can't move), `LimitStatSub` (Endurance kept at 1), the hold spells
  (unset "can move"), `MagicCheck`/`VSMagic` (resist rolls; the Marquis has none against Wall of Bones). Not a bug.
- B33 (new): `Entity::ApplySpellEffect` `SpellInd_Stamina` now `EffectModStats(STAT_STAM, level * 2)` (was
  `-(level * 2)`); `ReverseSpellEffect`'s `RemoveStatBuff(STAT_STAM, lv * 2)` then takes exactly that back. The spell's
  description says the target gains 2 per rank. Reachable: the Scroll of Stamina (`1154`) in shops 32 and 70.
- Check 362 in `CheckSpellEnds` (ranks 1-10 on Alaron's sheet: +2 per rank on, back after). A throwaway build with the
  ROM's line fails it (rank 1: 30 > 28 > 26; Stamina reaches 0 and the byte wraps: rank 10 read 106 > 86 > 66).
- 362 checks on Linux.

## L5: E05, treasures that refill

- Research: `exploding_container_check` / `exploding_container_sub` (ObjectJumpTables.cpp) decide on load whether a
  container is shown: a chest by its opened flag (`container_open_check`) or the voxel chart; a loose item (misc) by
  header flag C (and A) or the chart. Taking one sets the opened flag, or flag B (`ref_obj_bitmask_flag`, VOXEL_Used
  saying which way), and writes the chart for 10 door trips. The chart (`VoxelChart.cpp`) is counted down in
  `TeleportPlayer` and saved with the game (`SET_PART(voxelChart, ...)`).
- A throwaway sweep listed the 133 containers with opened flag 0 or 1: 85 reagent plants (types 4-6), the rest
  remembered by flags B/C except six with none (two empty). The four with contents are patched in `map_patch.cpp`
  (new fields kFlagB, kFlagC, kBits); `Port_MapPatchFlag` now lists the eight flags the map fixes give out.
- Tools: `doors <n>` (`Port_ToolsDoors`: `memset_voxelChart_entries` n times); `use` now refuses an inactive object
  (found here: it ran the take function on a hidden pile and gave its gold).
- `bug-e05.txt` passes (the pile stays gone after 10 door trips); a throwaway build without the E05 patches shows the
  ROM's refill (888). `bug-b26.txt`, `new-game.txt` pass (sound unchanged). 362 checks.

## M1: loading mods

- New `include/port/mods.h`, `src/port/mods.cpp`: the mod file source (set by `port/main.cpp`, none in the data check
  and the Linux check) and `Port_ModBorgFile` (path `borg/<index>.b<type>`; logs each replaced file once).
- `src/port/borg_convert.cpp`: `Unpack(index, listing, line, &n64Size)` uses the mod's bytes when there are some;
  `Port_BorgDataSize` and `Port_LoadBorgFile` pass `n64Size` to the converter (was `listing->uncompressed`, which
  nothing else reads).
- `port/main.cpp`: `gResources` (a weak pointer to the resource manager), `ModFileFromArchives` (libultraship's
  `ArchiveManager::HasFile`/`LoadFile`: the raw bytes, `O2rArchive::LoadFile`), `LogMods`; `StartLibultraship(exeDir,
  withMods)` adds `<exe>/mods` (made if missing) after the exe's folder; called with `scriptPath.empty()`.
- Linux: all 351 `src/` files compile, `--syntax` ok (main.cpp with the change), 362 checks, `new-game.txt` passed with
  its sound `5a416d9e18a69b2273f92ea150e2473f9567a178` (unchanged).
- A throwaway build of the Linux check (`$HOME/k1/main_mod.cpp`: a fake source serving one file from disk) and a map
  made by the editor's writer (Overworld cell (9, 8), map 4059, every collision vertex +3): a script `start-game`,
  `wait 120`, `where` logged `mods: Borg file 4059 (type 9) from fake-mod (163584 bytes)` and Alaron at y -13.6;
  without the source -16.6.

## M3: Play here

- `include/port/script.h`, `src/port/script.cpp`: a **lead-in** (`Port_ScriptLoadLeadIn(lines, name, &why)`): script
  lines (`start-game`, `warp`...) whose end hands the controls to the player instead of closing the window (`Run.leadIn`;
  `Port_ScriptStep` returns true with the run inactive); the player's enhancements are kept (no `Port_EnhanceScripted`).
  `Port_PlayHereLines(args)`: `start-game`, `warp <args>`, `wait 30`. The script parser's line handling moved to
  `AddLine` (shared by both). `warp` takes an optional height.
- `include/port/tools.h`, `src/port/tools.cpp`: `Port_ToolsRequestWarp(map, x, y, px, pz, height = kPortWarpNoY)`; with
  a height the warp goes the loaded game's way (`MapFloatDatEntry`, as into another region) with the player at
  height + 1, also inside a region. Without one: unchanged.
- `port/main.cpp`: `--play-here <region> <cellX> <cellY> [<x> <z> [<y>]]` (the lead-in loaded before boot, the splash
  skipped, the scripts' pak: `Port_ContPakPath(exeDir, true)` empties it; mods on).
- `tools/port/linux_check/main.cpp`: `--play-here <frames> <exeDir> <args>` (logs where the player ends up).
- Linux: 351 files (FORCE=1: tools.h changed), `--syntax` ok, 362 checks; `new-game.txt` sound unchanged (below);
  scripts with warps passed: `bug-e05`, `bug-b21`, `bug-b10`, `bug-b22`, `tools-save-warp`. Play here: Overworld (9, 8)
  at (30, 60): there; Terminor (3, 5) (12, 5): there; Overworld (2, 9) at (71, 66) height 27.3 (ground 44 units above
  the start's): there (without the height: fell, rescued back to the start: why the height was added); Port Saiid
  (1, 1) at (30, 60): the region's way in (no ground there).
- A throwaway build with a fake mod source (`$HOME/k1/main_mod2.cpp`): the start cell with a chest copied from Overworld
  (2, 9) (with its linked model), a tree duplicated and object 13 removed by the editor's code: `use` found the chest
  and its model, object 13 inactive, no crash, the display lists clean. (A first try copied the chest alone: the game
  stopped, "GetVoxelObjectFromLink: Type: 0 Not Found": a chest's first link must reach its model. The editor copies
  links since.)

## L6: Q04 the camera (done by I2); a Watch list

- Research (a throwaway `Actor.cpp` logging the camera's owner when it changes): in four conversations (the opening,
  the traders, two village NPCs) every line runs script cameras (`gGlobals.scene.scriptcamera`, up to 6 at once); between
  them `cameraFocus` is -1, mode 2 and `camPtrArraySize` 0, so `ProcessGameCamera` doesn't run and the camera holds the
  last shot. The automatic framing (`CreateFocusFromMultiple`) never ran in a conversation. The right stick (I2) works
  while walking, through the held camera, which pulls in at walls.
- Q04 closed as done by I2. Bad conversation shots, unfound collision spots (B12, B31) and floating-model leads go on a
  **Watch list** (the tracker's new tab, sheetId 1188184751; `docs/WATCHLIST.md`, W01-W07), reported with F11.
- Found: `talk` from far across a cell (the NPC out of reach of the scripted shot's reference point) crashed in
  `processVoxelCamera` (`Vec3Copy` of a null point) in dialogue 913; likely only the tool (in play the player walks up to
  the NPC). Keep `talk` scripts near their NPCs. Not looked into further.

## L7: combat speed (Q23 ENEMY TURNS, Q24 BATTLE FADES)

- Timing (a throwaway `GameCombat.cpp` logging each combat state with its frame count): `init_combat_struct` 1.6 ms of
  CPU on Linux; per enemy turn state 8 (decide, 1 frame), 5 (walk, 0-195 frames), 6 (turn), then 24 (a fixed
  `gCombatEndWaitTimer` = 120) or 2 (attack, 116) and 4 (hits, 60); state 31 the fade-in (61), 12 the victory's fade.
  Map side: `FadeToTrekState` 1/30, `initGameTrek` 1/30. Everything advances by `delta` (combat: `combat_controls`'
  input count; the fades use `gGlobals.delta`).
- `Port_EnhanceCombatTimeScale(state, aiTurn)` (enhance.cpp) multiplies the delta in `Combat_GameState`: x2/x3 for a
  fighter with `aiP` in states 2-8, 19, and for anyone in 4, 24, 26 (ENEMY TURNS); x3 in 31 and 12 (BATTLE FADES; 13, the
  game over, never). `Port_EnhanceBattleFadeSpeed` x3 for the map's fade into a battle (`FadeToTrekState(GameStateB_2)`)
  and after one (`initGameTrek`, once, flagged by `Port_EnhanceBattleEnded`). `Port_BattleTimeMark` logs "battle:
  encounter / loading / first turn / victory / results closed / back on the map after N ms".
- Tested at x2/x3 (a throwaway multiplier first): no crash, walks end where they did (the first walk within 0.3 units at
  x1/x2/x3), attacks land; afterwards battles differ (the dice roll every frame). Walks ~2x only: `Actor::MoveTo` and
  `Actor::Move` steer once per drawn frame while the animation ticks per elapsed frame (left as the game does).
- Check 363 (the scale per state and setting). `combat-speed.txt` (FASTER, SHORT: the enemies' opening turns within 300
  frames; ORIGINAL took 606, FASTER 270). `fight` (sound unchanged `fae9a4f...`), `bug-b07`, `bug-q21-fight-on`,
  `bug-q22`, `tools-fight`, `enhance-options`, `menus` (sound unchanged) pass. 363 checks.

## L7b: ENEMY TURNS at x1.5 / x2

- Jeremy (2026-10-30): x3 "is getting to the territory we might as well auto decide the battle". FAST x1.5, FASTER x2.
- `Port_EnhanceCombatTimeHalves` (2 as shipped, 3, 4, 6 for SHORT fades) replaces `Port_EnhanceCombatTimeScale`;
  `Port_EnhanceCombatDelta` scales `combat_controls`' delta in half frames and carries an odd half to the next frame
  (cleared whenever the scale is 1). Check 363 (ORIGINAL 10 x 2 -> 20; FAST 10 x 1 -> 15, at most 2 a frame).
- The enemies' opening turns (`combat-speed.txt` with each setting, SHORT fades): ORIGINAL 565 frames, FAST 401, FASTER
  385; the battles differ (the dice roll every frame). `combat-speed` (FASTER, now within 450), `fight` (sound unchanged
  `fae9a4f...`), `bug-b07`, `bug-q21-fight-on`, `bug-q22`, `tools-fight`, `enhance-options`, `menus` (`ec04cfc...`) pass;
  `--syntax` ok.

## L8: CUTSCENE SPEED (Q25)

- Measured with a throwaway `DialogueMode.cpp` (frames and ticks per conversation, split by what hid the menu): the
  opening scene (kind 1) 1962 frames, 881 locked: script camera 321 (`scriptcamera.counter1`), timers 343
  (`timerFlag`: `HideMenuForStimulus`'s animation length, `DialogHideMenu`), moving 218 (`controlLock`). The `talk`
  conversations of the bug scripts end with the script, so were not counted.
- `Port_EnhanceCutsceneDelta(delta, locked)` (enhance.cpp; own carry, cleared whenever unscaled) scales
  `cutScene_control_func`'s delta in `Dialog_GameState` state 1 when locked; it reaches the world frame (actors, script
  cameras, sounds), the hide timer and the widgets (hidden then). The controller is ignored while locked either way.
- Check 364 (10 locked frames of 1: 10 / 15 (at most 2) / 20; unlocked at FASTER 10). `cutscene-speed.txt` (FASTER;
  the opening scene within 1000 frames: ORIGINAL 1179, FAST 867, FASTER 741 with A every 30 frames; with A every 120
  the presses hide the difference: 2019 / 1767 / 1761). `new-game` (sound unchanged `5a416d9e...`), `menus`
  (`ec04cfc...`), `enhance-options`, `fight`, `bug-b22` pass; `--syntax` ok. Header change: the files including
  `port/enhance.h` rebuilt (FORCE with a list).

## L9: hold Start 3 s to skip a conversation (Q26)

- Talks with people on the map (kind 0) don't enter `Dialog_GameState`: `dialoug_func` opens the box as a widget over
  the walking state (game state 1, trek state 3); `small_debug_menu_check` hands the controller to it (`isPaused`),
  `tick_trek_features` runs `run_dialougemode_funcs1`. So the skip's "in a conversation" is `dialougemode_pointer` set
  and either the dialogue state's state 1 or game state 1 / trek state 3. (CUTSCENE SPEED, in `Dialog_GameState`,
  covers scenes only.)
- `Port_DialogSkipPad` (Controller.cpp, after `Port_ToolsBattleTick`): 180 reads of Start (3 s; first 300) -> skipping; skipping feeds A
  one read in eight and stops when the box shows 2+ answers (`WSMSub::numChoices`), or when no conversation runs;
  `sNeedRelease` until Start is let go. `Port_DialogSkipRetraces` (8) raises the main loop's turbo and drops the audio
  as T1 does (`port/main.cpp`, `audio_out.cpp`); the Linux check has no turbo loop (the skip runs at x1 there).
  `Port_DialogSkipDraw`: `DrawRectangle` and `Font::PrintMain`, after the widgets.
- `conversation-skip.txt` passes: the opening skipped from its start to the map at retrace 1798 (read through with A every
  30: ~1180 frames of scene; the Linux skip, with the hold and no turbo, ~1000); a 1.5 s hold on Tamberlain leaves
  line 17; a 3 s hold stops at line 19 (answers 20, 27, 33). Opening skipped vs read: the saves differ in 15 of 7176
  bytes (play time, checksum, one small field). `new-game`, `menus`, `fight`, `late-skip`, `pause` sounds unchanged;
  `bug-b22`, `cutscene-speed` pass; `--syntax` ok. The bar itself is only seen on Windows (Linux draws no frames).

## I5: controls, layout 3 (Q27)

- Audit of the C buttons' jobs (`grep` of the widgets' C/L/R/Z functions and of `C_UP`.. in `src/`): C-down details
  (`WidgetDollMenu`, `WidgetInvShop`, `WidgetBarter`, the trainers, `WidgetPotionCraft`, `WidgetArmorCraft`;
  `WidgetItemDetail` closes when C-down is let go), C-up an appraisal (`WidgetBarter`), C-left/right another member
  (`WidgetDollMenu::CHorizontal`), the options groups (I3), the first / last page (`WidgetBufferedMenu`), L + C-up/down
  a page; combat C-up / C-down held (items / skills, `CVertMenus.cpp`), C-left/right a throw target; the pause menu
  pages with L/Z and R (`bigAssMenu_LZFunc`, `bigAssMenu_RFunc`). No C use on the map.
- `MakePadDefaults` layout 3; libultraship's axis-to-button mappings put the right stick on the C buttons (its own
  default; layout 2 had left them out), the right stick's raw values still reach `right_stick_x/y` (the camera). The
  mouse: the program loop reads `Fast3dWindow::GetMouseState(LUS_MOUSE_BTN_RIGHT)` and `GetMouseDelta()` each frame (not
  while libultraship's GUI has the mouse: `ControlDeck::MouseGameInputBlocked`), captures the mouse while the right
  button is held in game state 1, and hands it to `Port_PadSetMouse`; `Port_PadRead` adds the movement to the camera
  stick once; `Port_PadCameraHeld` stays true while looking (the camera holds still instead of swinging back).
- Check 365 (the mouse's C-down bit, 100 px -> 4.0 / 1.5, held still, let go). `camera`, `sprint`, `pause`, `new-game`,
  `menus`, `conversation-skip` pass, sounds unchanged; `--syntax` ok. The keyboard, pad and mouse are only seen on
  Windows.

- I5, second round (Jeremy tried it): the mouse captured whenever `Port_PadFreeWalking` (game state 1, trek state 3,
  no fade, `!isPaused()`) and the F2 panel hidden; the left button A when not walking free (`Port_PadMouseButtons`).
  `OPTIONS_ROWS` 11 (the help line still has a gap under the last). The Controls page's help (`kBindHelp`) for C and
  the D-pad.
- Q28 audio: `src/port/volume.cpp` (`gAmannVolMaster`, `gAmannVolAmbience`, saved by the options page's destructor
  when changed); `audio_out.cpp` scales a copy of the buffer just before the sink (the levels, the dump and the summary
  stay the game's); `renderAudioVoxel`: BGM x MUSIC, a one-shot's bubble (its voxel one of `pointerB`'s 16) as is (it
  carries SFX from `PlayAudioSound`), a map's object x SFX x AMBIENCE; `DialogueActors.cpp`'s four `PlayAudioSound(...,
  VolSFX, ...)` pass 1.0. Sounds unchanged: new-game, fight, pause, late-skip (all at SFX 100%); `menus.txt` changed:
  it now pages MASTER, MUSIC, SFX and its effects at SFX < 100% are scaled once: `7948a5c80fe506d1488fe2f6e3f7a83947f45f18`.
  Check 365; `enhance-options` passes; `--syntax` ok.
- I5, third round: Jeremy's mouse didn't turn the camera: his F2 panel was open (`gWindows.AmannDebug` 1), and the
  mouse look was off with the panel. Now it works with the panel too, without the capture (the cursor stays, the
  movement read from the cursor's position) and not while the cursor is over the panel (`MouseGameInputBlocked`).
- Mouse up/down 0.03 -> 0.045 of the stick's push a pixel (Jeremy: "a little more quickly"); check 365 (50 px -> 2.25).

## 2026-10-30: I5 closed; Q11 to Reimagined (R15); stage N planned

- Q27, Q28 done (commits `2fbff8b`, `d8af905`, `3cef4b6`); Q11 moved to Reimagined as R15 (the sheet's Reimagined tab
  and `docs/REIMAGINE.md`). The remaining Q rows planned as stage N in `docs/PORT_PLAN.md` (N1 Q08 ... N9 Q20).

## 2026-10-30: N1, Q08 DRAW DISTANCE (ORIGINAL / FAR / FARTHER)

- **Research (the ROM and the code):** scenery (trees, rocks, houses) is drawn only within its own `header.size`:
  over the 8,447 scenery objects, median 40 units, 90% at most 50, 2.5% at 100-120 (7,163 one level of detail, 1,284
  two; the last level's `renderProx` equals the size). The far plane is 180 while walking (`RenderZones`), 125 in
  conversations; the fog is `996 - fogTime x 40 .. 1000` of the screen-depth range (`SetSceneColors`), and N64 fog is
  linear in screen depth (1/distance): on a clear day it starts at ~105 units, in weather fog (0.1-0.75) at 25-43 (the
  "heavy fog" is design). Only the 3 x 3 cells are loaded: near a cell's edge the land ends 101 units out. The
  Expansion Pak only keeps models loaded. The Overworld is a thin strip (172 cells over 20 x 25, mostly 2-4 wide; the
  widest part around (7, 13): 39 cells within 3).
- **Built:** `include/port/draw_distance.h`, `src/port/draw_distance.cpp`. A row of the enhancements' table
  (`PORT_ENH_DRAW_DISTANCE`, script `draw-distance`, CVar `gAmannEnhDrawDistance`) shown in the options' **Graphics**
  group (presentation): rows from `PORT_ENH_FIRST_GRAPHICS` on are listed by hand in `kGraphicsLines`, the
  ENHANCEMENTS group counts `PORT_ENH_FIRST_GRAPHICS`. FAR: scenery x2, far plane 240, one ring of cells (5 x 5);
  FARTHER: x3, 330, two rings (7 x 7). `RenderVoxelScenes` multiplies `size` and the `renderProx` ranges by
  `Port_DrawDistanceScenery()`; `Port_FarSceneryRender` (after the game's centre pass) runs the same function over every
  section of the 9 cells in view (the game tests one section per cell; objects are drawn once a frame by their
  timestamp). The far cells are models only (`BorgAnimLoadScene` of the cell's two models, placed as
  `ZoneMoveSceneDat` places the neighbours), rebuilt at the end of `loadGameBorgScenes`, loaded one a frame (in view
  first), faded in like the game's neighbours, drawn first in `RenderZones` and with the second models in
  `renderTransZones_`, freed through the free queue when out of range, at once (`borganim_free`) when the engine
  starts over (`zonedat_clear_all`, `FreeZoneEngineMemory`), and dropped once the game's own 3 x 3 has the cell (a
  far cell that comes inside the 3 x 3 is kept until then: no gap). Cells behind a neighbour the centre's map hides
  (byte 0x1A) are skipped; outdoors only (the sky type). The far cells' view test (`InView`): the game's cone (a
  little wider, 50 degrees) out to the far plane, a Liang-Barsky ray test plus corners in the cone.
- **Limits raised on PC:** the display list `kPortGfxListCommands` (0x6400 x 4; `Gfx.cpp`, `App.cpp`'s overwrite
  check, `check_gfx.cpp`'s walks) and `gTransparentModels` (`kPortTransparentModels` 0x400, with a bounds check: a
  full table draws the model in place).
- **Checks:** 365 pass; `draw-distance.txt` passes (far cells: 2 at the start cell, 18 within two rings at (7, 13));
  `new-game` and `video-modes` sounds unchanged; `enhance-options`, `filter-2d-quick`, `picture-wide` pass;
  `--syntax` ok. Only Windows draws a frame: Jeremy judges the look.
- **Known:** the far cells use the map table's model, not the lit lighthouse variant (`checkToggleZoneScene`) until
  the cell comes into the 3 x 3; the editor's game view still shows the 3 x 3 (its own option, later).
- **Jeremy's first build and look (2026-10-30):** the first build failed on MSVC: `struct Gfx;` in the new header
  (`Gfx` is a union; g++ with `-fpermissive` let it pass: a forward declaration must say `union`). The first run at
  FARTHER fell to 18 frames a second: the extra scenery pass called `RenderVoxelScenes` once per section of nine
  cells, and the game's loop formats a debug line (`Gsprintf`) for every entry before the once-a-frame check: tens of
  thousands of `sprintf` a frame. Now `RenderVoxelScenesList` (the body over a given list) runs once per cell over
  every scenery object the sections list; 0.34 ms a frame on Windows, 3 frames dropped in the whole script (317
  before). Logged every 600 frames: the pass's cost and the longest display list (7,509 of 102,400 at FARTHER). Jeremy:
  FARTHER "appears to look good"; the values stay.
- **L / R in the in-game settings (Jeremy):** in the pause menu L and R page the pause menu's own tabs, and the ROM made
  L do nothing in the Options section at all; only the title's settings paged the groups with L / R (I4). Now
  `bigAssMenu_LZFunc` / `bigAssMenu_RFunc` pass L (and Z, the pause menu's other L) and R to the settings page's
  C-left / C-right when it is open (`PauseOptionsPageOpen`, `BigAssMenuOpen.cpp`).
- **The F2 mouse (Jeremy: "coming on and off with F2 still isn't working right"):** two of libultraship's own habits.
  Escape and F1 run `MouseStateManager::UpdateMouseCapture` (`Gui::DrawMenu`), which lets the mouse go, and Scroll
  Lock toggles it; our loop acted only when its own rule changed, so a release behind its back stuck. Now the
  capture is asserted every frame against `IsMouseCaptured()`. And an uncaptured cursor is hidden by libultraship
  after 3 s idle and shown on a move (`CursorVisibilityTimeoutTick`): with the panel showing the cursor is forced
  visible (`Window::SetForceCursorVisibility`), off again when it closes.

## 2026-10-30: N2, Q18 ONE-WAY WARNING (ORIGINAL / WARN); the object-use table fixed

- **Research (899 teleporters and 25,286 objects dumped from the ROM; flags explained):** Shamsuk's Tower is the
  "EhudTower" region (its door "climbtop" in the Darkling Bog, Overworld (16, 17), lock lv 10 behind flag 412):
  170 teleporters inside, none leading out: the story's own ending is the way out. The voyages are **scenes, not
  teleporters**: at Port Saiid's dock (Overworld (3, 15)) the dialogue spots 1057 (the Namer's Isle, Cradawgh) and
  1062 (the storm, Chaos Island) play on the ship's deck (MiscInteriors (5, 1)) and the next scene lands the party on
  the isle (a scene relocates the party through its own map: `DialogueModeInitPrescripted_set_map`). The ships back
  are the beach scenes 1071 (the Namer's Isle, shown by computed flag 5088) and 1065 (Chaos Island, 5031); the
  teleporters "beach" / "beacha" at the dock (flags 420 / 301) are the later quick trips, "portsa" / "portsai" the
  trips back. **Port Saiid's "bridge" is no one-way**: the knight's duel (1028) and nothing that closes; the engine
  can't make a bridge impassable (collision is fixed per map).
- **Built:** `include/port/no_return.h`, `src/port/no_return.cpp`: a table of one-ways (a teleporter by destination
  and name, a scene by its dialogue file; the flag that opens the way back; the question). `Port_NoReturnHold(v)` at
  the top of `teleporter_func` and in `dialouge_vobject_func`: with the row at WARN and the way back closed, the
  game's choice box (the trap menu's `WidgetChoiceDia`, light green, no B) asks "...Go on?" with Go on / Stay. Go on
  re-runs the object (`run_voxelFuncs0`, as the trap menu goes on with its door; a scene gets its object's number);
  Stay holds the object while the player stays on it (a frame gap of 5 ends the hold: stepping off and back asks
  again). Row `PORT_ENH_NO_RETURN` ("ONE-WAY WARNING", script `no-return`, CVar `gAmannEnhNoReturn`), Enhancements
  group (information). Script `no-return.txt`: the tower door at ORIGINAL (no question), at WARN Stay then Go on, the
  dock's voyage Stay then Go on. New script conditions `region` (mapDatA) and `cell` (x * 100 + y) for
  `expect` / `wait-until`; the port's log says which dialogue starts (`dialogue N starts (on map ...)`).
- **An original decomp bug found on the way (fixed):** `gVoxelUseFuncs` (`src/world/globals/vobjects.cpp`), the table
  "using" a map object calls by kind, had 11 entries where the ROM's has 13 (0x800DA430-0x800DA464): the teleporter
  (7) and camera (8) slots were missing, so `run_voxelFuncs0` on a door called the *dialogue* function on a teleporter
  and crashed (`command_bitmask_6`). The trap menu goes on with a disarmed door that way: a latent crash of the port
  (and the `use` tool's). The ROM's words confirm the 13 (NOOP, loot, NOOP x3, monster party, NOOP, teleporter, NOOP,
  dialogue, trigger, save point, NOOP).
- **Script lessons:** a warp lands the player in a dialogue spot's reach at times (the tower door's cell has the
  thought 1159, 10 wide): its text box takes the next presses; warp outside it (90, 42). The dock has its own scenes
  (1144 on arriving, the Captain's 1056) before the voyage: run them through with `press-until game 1 A`. Pressing A
  for a choice in a box another box may steal: `press-until <state> A every 30`.
- **Checks:** 365 pass; `no-return` passes (three runs in a row); `new-game`, `pause` sounds unchanged;
  `enhance-options`, `bug-e05` (the `use` tool), `draw-distance` pass; `--syntax` ok. The look (the box's text and
  position) is Jeremy's to judge on Windows.

## 2026-10-30: N3, Q13 PRICE DETAILS (ORIGINAL / SHOWN)

- **Found:** `Party::Barter`: the party's best living Merchant haggles when a shop opens: the factor is (the
  shopkeeper's Merchant - the party's) x 0.05, floored at -0.30 (K5); it costs that member 15 - skill Stamina, and
  without it the shop's own markup applies (shop skill x 0.05, as with no Merchant at all). `WidgetInvShop::GetGoldPrice`:
  buying list x (1 + b), selling list x (1 - b) / 2. Shown to the player: only "Value: N" (`WidgetBarter::UpdateGoldText`,
  `COMMONSTRING_ItemGoldValue`, red, the narrow font, at (30, 169)); C-up's Appraise gives one of seven words.
- **Built:** row `PORT_ENH_PRICE_DETAILS` ("PRICE DETAILS", `price-details`, `gAmannEnhPriceDetails`; Enhancements).
  `Port_PriceDetailsNote` (enhance.cpp) appends to the value line from `gBarterFloat`: " (Merchant -20%)" buying /
  " (Merchant +20%)" selling (the gain over the shop's usual half), " (shop +15%)" when the shopkeeper won, " (+15%, too
  tired)" / " (too tired to haggle)" when the Stamina wasn't there (`gPortBarterTired`, set in `Party::Barter`);
  nothing at an even trade. The log quotes each new line ("price details: ..."). **The value line's buffer:** the
  widget was made with 10 bytes and the ROM wrote "Value: %lu" into it (up to 13 bytes with a five-figure price;
  the heap's 8-byte rounding saved it): the line now goes through `Utilities::ChangeWidgetText(..., true)`, which
  sizes the buffer to the text, ORIGINAL included.
- **Tools:** script command `skill <member> <skill name|0-11> <n>` (`Port_ToolsPartySetSkill`, base and modded; a
  case-insensitive name compare of our own: MSVC has no `strcasecmp`).
- **Script `price-details.txt`:** Becan's shop in Erromon (as bug-b27; his talk 964's second answer opens the shop, game
  state 7): ORIGINAL plain; SHOWN with Alaron's Merchant 4 against Becan's 0: "Value: 200 (Merchant -20%)" buying,
  "Value: 120 (Merchant +20%)" selling; Stamina 1: "Value: 250 (too tired to haggle)".
- **Found, not fixed (for a K-style pass):** `warp 8 13 5` (Terminor's cell (13, 5), the always-open shopkeeper STTE06)
  **crashes in `BorgAnimDrawSceneRaw` from `RenderCellModel`** on Linux, also on the build before N1 (`6c56d3f`:
  not the draw-distance work). Terminor (3, 5) is fine. To look at: is it the warp (a cell the game never enters that
  way) or a real cell-model problem players would meet in Terminor?
- **Checks:** 365 pass; `price-details`, `new-game`, `pause` (sounds unchanged), `enhance-options`, `bug-b27` pass;
  `--syntax` ok.
- **Jeremy's screenshots (first build):** the note ran past the panel's edge (clipped) and the game's font has no `%`
  glyph (`textIndexies`: `%` shares cell 0x37 with `&`). Now a line of its own under the value (`WidgetBarter::portNote`,
  a second `WidgetClipText` at (30, 178), red), in words: "Merchant -20 percent" buying / "Merchant +20 percent"
  selling / "Shop +15 percent" ("-15" selling) / "Too tired to haggle"; " " when there is nothing to say. (A first
  wording, "Merchant: 20 percent more", reached the parchment's edge: 20 characters at most.)

## 2026-10-30: N4, Q14 SKILL DETAILS (ORIGINAL / WITH NUMBERS); two skill bugs as fix rows

- **The audit (Jeremy: "look over all of the skills and see if the displayed info is true"):** every skill's code
  read against its description: `docs/SKILLS.md` (the table, with the numbers; the Reimagined redesign's input).
  The descriptions are true but silent about size; the odd ones out: the **Thief's hit bonus** (+10 per level) comes
  from any side while the text says "from behind" (`TheifBackstabMod(chance, backstab, 1, 20)` adds `skill * 10`
  outside the backstab factor; ranged and thrown attacks pass factor 0, so it is melee only); the **Ranger's
  harvest** is dead (`Party::HarvestSkill` clamps `(INT + skill x 7) x d100 / 100` to 1.0, which any Intelligence
  above 10 reaches on nearly every roll: `get_loot_reagent` gives the plant's `Gold` amount whatever the skill); the
  **Diplomat never fails** (`Party::SkillCheck` returns at least 2: the lines for 0 and 1 of its 45 dialogue checks
  never play; Jeremy: design, "it has to be OP to be chosen"); eight dialogue checks (`AlchemistCheck`... `WizardCheck`)
  score `gSkillCheck(roll - target)`, backwards, but no dialogue uses them (only Diplomat, Loremaster and Troubadour
  are checked, the right way round). Jeremy (2026-10-30): the Thief's and the Ranger's are bugs; the Diplomat's floor
  stays.
- **Built:** three rows. `PORT_ENH_SKILL_DETAILS` ("SKILL DETAILS", `skill-details`): `src/port/skill_details.cpp`
  gives `WidgetItemDetail(CharSkills*, type)` a text with the numbers for each of the 18 SkillDetails lines (12 skills,
  5 weapon classes, the shield), under 280 characters (the panel's twelve lines of the narrow font); the Ranger's and
  the Thief's texts say what the current fix setting does. `PORT_ENH_THIEF_HIT` ("THIEF HIT BONUS", ORIGINAL / FROM
  BEHIND, `thief-hit`): `TheifBackstabMod` adds the skill only with the backstab. `PORT_ENH_RANGER_HARVEST` ("RANGER
  HARVEST", ORIGINAL / SCALED, `ranger-harvest`): `HarvestSkill` returns 1 + skill / 10 (Ranger 10 doubles a plant's
  amount; skill 0 as shipped). Both ORIGINAL by default with the help saying the original is a bug, as E01: they
  change the balance a player may remember. **Check 366:** none of the texts at ORIGINAL, all 18 with numbers, the
  longest 280, the two texts following their rows.
- The skills popup: the party menu's skill list, C-down (or the right mouse button) on a skill (`WidgetSkillTrain::CDownFunc`).
- **Checks:** 366 pass; `enhance-options`, `new-game`, `fight` (sounds unchanged), `price-details` pass; `--syntax` ok.
  The texts' fit in the panel is Jeremy's to judge.
- Jeremy's screenshots: the Troubadour's text (the longest) takes twelve of the panel's thirteen lines, the Thief's
  ten; both read well. The font draws `;` as `:` (`textIndexies` gives both cell 0x0a): the texts use full stops.


## 2026-10-30: N5, Q16 SPELL DETAILS (ORIGINAL / WITH NUMBERS)

- **Found:** the two battle messages hide two rolls (`CombatEntity.cpp`). "X fails to cast the spell" is the casting
  roll: `AspectMulti_check` makes the chance INT x 4 + cast level x 6 + level, x the time of day (solar casters:
  morning / evening / night 0.75, midday / afternoon 1.25) or the moon (lunar: 0.5, 0.75, 1.25, 1.5), x the Troubadour
  song, at least 5; `CheckSpellWizard` rolls d100 and `SkillCheckFloat` rescues a roll at or under min(Wizard,
  chance / 5) (roll - d100: negative); the cast level is **the spell's level capped by the Wizard skill**
  (`Entity::CheckSpellWizard`: Wizard 0 makes the level worth nothing, and the range too: Lightning at cast level 2
  reaches 4). The margin's step on the ladder `SkillCheckSteps` (0, 26, 46, 62, 81, 96, 111, 122, ...) is the spell's
  power (`spellVal`; a wand's power is the ladder step of a bare d100). "Y resists the spell" is `VSMagic`: will =
  WIL x 3 + END + LV, + 6 per level of a Vs spell (`CheckVSMagic`), x 1.25 (other aspect) / 0.75 (same) for aspected
  spells, against d100; a roll above it: nothing; otherwise the margin's ladder step is the strength: strength >=
  power resists, less takes that much off the power (silently; a Mirror soaks the difference first). The same text
  comes from `IsControlSpellBlocked`: control and petrify spells fail once 3 foes are already controlled (an enemy
  without COMBATENT_ALLY) or petrified; the decomp's comment said "3 or more enemies still stand". An empty wand or
  scroll prints "fails to cast the spell" too (`UseSpellCharge`). Resistances (`CalcMagicResist`, `MagicResistChecks`)
  multiply the damage with no message (a floor of 1 unless immune).
- **Built:** `PORT_ENH_SPELL_DETAILS` ("SPELL DETAILS", ORIGINAL / WITH NUMBERS, `spell-details`),
  `include/port/spell_details.h`, `src/port/spell_details.cpp`. The game's own messages carry the numbers: a failed
  cast "Alaron fails to cast: rolled 70 vs 48 (INT 1, spell lv 10, night x0.75)" ("of N" only when the Wizard
  skill capped the level; the song when one plays; the character level stays in the log: the box holds about 66
  characters, three lines of 11 px in its 40 px area); "Alaron has no spell charges left"; "Bandit Boss resists: will
  57 vs roll 5, strength 3 holds off power 3" (the Vs bonus when any); "Goblin resists the spell: 3 foes already
  controlled or stone"; and the second line "<spell> cast on <target>" gets ", power 6 - 2" (weakened) and
  ", resists: damage x0.50" / ", immune: no damage" / ", vulnerable: damage x2.00" (`Port_SpellNotesAppend`, pending
  notes cleared at each `MagicDamageResistCalc`). `PrintSpellResist` takes the reason text. The log: every roll in
  every setting ("spell: ...") and, WITH NUMBERS, each box message's height ("combat box: 33 px: ...").
- **Test tools:** `roll <1-100>` / `roll off` (`RollD` returns n per die, a smaller die its highest: a script picks
  the outcome), `spell <member> <SpellInd> <level>` (into the spell book), `expect text <words> [timeout <n>]` (the
  battle box's text, any case; waits up to n). **Script `spell-details`:** Alaron (INT 1, Wizard 10, Lightning 10,
  night: chance 48) against a Bandit Boss (will 57): dice at 70 fail the cast; dice at 5 are rescued (power 3) and
  resisted (strength 3); the boss's Tap Stamina on Alaron lands "power 6 - 2". Three screenshots
  (`screens/spell-details-*.png`) for the fit. Lessons: the spells menu remembers the last choice (the second time no
  D-down: it would wrap to Perform); the aiming state is 10 (A confirms the cursor's target); a spell out of range
  (the cast level caps it) does nothing at all; the first cast roll is the same every run (31) but shifts with the
  enemies' turns: forcing the dice is the only steady way.
- **Checks:** 367 pass (the new one: none of the texts at ORIGINAL, every message with its numbers, the longest 74,
  the notes appended once); `spell-details` passes; `--syntax` ok. The texts' fit (three lines) is Jeremy's to judge
  from the screenshots.

## 2026-10-30: N6, Q06 BATTLE INFO (ORIGINAL / SHOWN)

- **Found:** hit points are Endurance + Stamina + level (`Entity::getHPMax`, `getHPCurrent`) and damage drains the
  Stamina first, then Endurance (`Entity::DecreaseHP`): every health bar already holds the stamina as its first-lost
  slice, just unmarked; the number shows only in the pause menu's stats list. In a battle, stamina pays for spells
  (`Entity::SpellStaminaSubtract`: the spell's stamina - the cast level, at least 1, taken first from the equipment's
  stamina bonuses: `EquipStamina`) and the Troubadour's song (1 a turn, `Turn.cpp`); at 0 the fighter hits x0.8
  (ranged x0.9), is hit x1.15 easier (+10 for a thrown weapon), can't sing or cast. Out of battle the skills cost it too
  (`Party.cpp`). The battle's spell menu (`WidgetCombatSkills`, 120 px wide at the screen's centre) lists names only;
  `can_use_spell` leaves out a spell whose ingredient is missing; a spell the caster can't pay in stamina is listed and
  fails after aiming ("Not enough ST"). The pause menu's spell panel shows the wizard rank and "Requires [icon] Spice",
  no stamina, no count.
- **Built:** `PORT_ENH_BATTLE_INFO` ("BATTLE INFO", ORIGINAL / SHOWN, `battle-info`), `include/port/battle_info.h`,
  `src/port/battle_info.cpp`. SHOWN: (1) the battle portraits' bars (`CombatDrawHealthbar`, Gui.cpp) draw the stamina
  slice (STAM / HP max of the bar, from the top: the first-lost end) in yellow (230, 200, 40), blended with the
  brightness like the HP colour; the party menu's bar (`WidgetHealthGold`) gets a tinted 4 px band (`portStamina`, a
  BORG8_Pixel widget, alpha 0xD0) over the bar's right end, sized each Tick for the member shown (`portChara`, set in
  the constructor and `Update`). (2) The battle's spell menu is 220 wide and every entry reads "Fireball  14 ST
  Spice x3" (`Port_BattleInfoEntry`: the cost at the caster's cast level, the ingredient's name and the pack's count),
  dimmed (half the red) when the caster can't pay it now (`Entity::EquipStamina(..., false)` says what stamina would be
  missing; the ingredient absent); `can_use_spell` lists a spell without its ingredient too when SHOWN (the cast's own
  "Missing spell component" says why it fails). (3) The spell panel's "Requires" label reads "Spice x3, 14 ST" (the
  member whose book holds the spell gives the cast level; a spell without an ingredient gets a "Requires 14 ST" line).
  The log: each entry's cost against the caster's stamina ("battle info: ...").
- **Script `battle-info`:** Alaron at Stamina 5 with Fireball 5 and Lightning 5, three spice and no gemstone, in a rat
  fight: the spell menu (both dimmed: Fireball 14 ST against 5, Lightning's gemstone missing) and the bars, two
  screenshots. The pause menu's spell panel is judged in play (the party menu's path isn't scripted).
- **Checks:** 368 pass (the new one: Fireball's cost at Alaron's Wizard 1, the entry text, can't pay without a party,
  the panel line, the colour); `battle-info`, `enhance-options`, `pause` (its sound unchanged) pass; `--syntax` ok.
- **A build lesson:** the enum `PortEnhance` gained a value before `PORT_ENH_DRAW_DISTANCE`, so every object using the
  constants had to be rebuilt (`FORCE=1`): `build.sh` doesn't track headers.

## 2026-10-30/31: N7, the seams between cells (Q29): GBI_FLOATS and the seam weld

- **Jeremy's screenshots:** a thin sky-coloured line along a long straight ground edge, and one up a cliff face.
- **The census** (a throwaway `ZoneEngine.cpp` copy hooked after each cell's draw, `$HOME/k1/ZoneEngine_census.cpp`:
  every G_VTX / G_TRI1 / G_TRI2 of every piece walked, the vertices put through the draw's matrix (the part's world
  matrix `mfs[1]`, the 3 x 3 scaled by the piece's scale, the translation x16), then T-junctions (a vertex on another
  triangle's edge) and near-coincident pairs counted over the 3 x 3): 13 cells, 6,081 triangles: **0 T-junctions and 0
  near misses inside a cell**; 148 mismatches, all at **cell boundaries**: the vertices two cells share differ by
  0.03-0.06 units (e.g. (1704.58, -432.01, -958.32) against (1704.61, -432.01, -958.29)). So the splitter planned
  first would have fixed nothing; the fix is a weld, and a weld needs float vertices (a 16-bit vertex times a 16.16
  matrix can't hold the snapped position: the rounding is the size of the gap).
- **N7a GBI_FLOATS:** `CMakeLists.txt` `add_compile_definitions(GBI_FLOATS)` before `add_subdirectory(libultraship)`
  (Fast3D reads the same `Vtx` and `Mtx` structs: both sides must agree; `interpreter.cpp` has both paths);
  `build.sh` FLAGS `-DGBI_FLOATS`. `convert_b2.cpp`: 24-byte vertices (three floats, flag, tc, cn; `sizeof(Vtx)`
  asserted 24), each G_VTX's segment byte offset rescaled 16 -> sizeof(Vtx) (`PcVertexAddress`); `check_borg.cpp`
  compares the floats and the rescaled offsets. `ultra_gu.cpp`: `guMtxF2L` / `guMtxL2F` copy floats under the define.
  Everything else uses `sizeof(Vtx)` / the struct fields (`SetVtx`, `BorgMain.cpp`'s vertex copies). `playerData`
  grows 2064 -> 2128 bytes (its `PlaneObj` holds 8 `Vtx`); `Mtx` stays 64 bytes.
- **A build lesson (an evening lost to it):** the first `FORCE=1` build was cut by the shell's 120 s limit; the plain
  call after it said "left 0" because the test goes by file times, so **99 objects stayed compiled without the
  define** (`find $HOME/objs -name "*.o" ! -newer build.sh`). Mixed layouts: one unit indexed the actor pool with the
  old 2064-byte stride, actor 1's slot filled with floats from actor 0's tail, `state` read as 16256 (0x3F80: the
  top of a 1.0f), `envProps->Speed` garbage: the rat fight (`bug-b03`) crashed in `collisiondat_add_velocity`, and
  `new-game`'s sound SHA-1 changed (a random sound shifted). Found with a `collisionSphere` sanity log and an actor
  dump (`$HOME/k1/MapCollision_dbg.cpp`; an mprotect write watch was built too but not needed). With every object
  rebuilt both are back (`5a416d9e...`). `build.sh` now deletes every object on FORCE, so an interrupted FORCE can be
  finished by a plain call.
- **N7b the weld** (`include/port/seam_weld.h`, `src/port/seam_weld.cpp`): `Port_SeamWeldCell(cell)` after
  `BorgAnimDrawScene` in `RenderCellModel` (ZoneEngine.cpp), `Port_SeamWeldScene` after a far cell's draw
  (`Port_FarCellsRender`): for each piece, the draw's matrix and its 3 x 3 inverse (`ScenePieces`: the instruction
  list gives each piece its part; a piece under two parts or a billboard part is left alone); every vertex of the
  scene within 0.25 (`kReach`) of a vertex of a reference scene (the already-welded models of the 3 x 3 and the far
  cells, found through a grid of 0.25 cells) is moved in model space onto it: v = (target - t) * inv; the residual
  is checked (`left`, at most 0.0003). Welded scenes carry a mark in `SceneData::borg5_char[10]` (spare; the scene
  is cleared when made, so a freed and reused pointer can't look welded). The first cell drawn is the reference;
  later cells snap to it; a reloaded cell snaps to whatever is there. Typical: "62 of 2255 vertices moved ...;
  farthest 0.125, left 0.00017"; the second (transparent) models never need it. Always on; `AMANN_NO_WELD=1` for a
  comparison. `AMANN_HEAP_SHIFT=<bytes>` (game_heap.cpp) was added as a research knob (moves every heap block).
- **Checks:** 368 pass; `new-game` `5a416d9e...`, `pause` `05da7a08...`, `fight` `fae9a4f3...` unchanged;
  `draw-distance`, `bug-b03`, `battle-info` pass; `--syntax` ok. **Windows:** everything recompiles (the define
  reaches every unit and libultraship); the seams themselves are judged by eye, with and without `AMANN_NO_WELD`.
  **The editor** compiles `convert_b2.cpp` too: it must define `GBI_FLOATS` as well (the `sizeof(Vtx) == 24`
  assertion says so if not).

## 2026-10-30: N8, Q17 MOVEMENT EDGE (ORIGINAL / DENSE / RING)

- **Found:** in a battle the player's fighter is tethered: `CombatEntity::WalkActor` gives the actor its start point
  and `moveRange` as `Actor::SetCombatMove`'s speed, and every frame `edit_playerdat_combat_pos` (`Actor.cpp`) pulls
  the actor back onto the circle of that radius when the stick pushed it past. So the movement area is a hard
  circle of radius `moveRange` (grid cells = world units) around where the turn began. `SetMovementRange`: the count
  of `DEX_steps` (`[0,0,0,3,7,12,16,21,26,28,30,33,36,38]`, ROM 0xE1860) the modded DEX exceeds (DEX 1-3 → 3, 4-7 →
  4, 8-12 → 5, 13-16 → 6, 17-21 → 7, 22-26 → 8, 27-28 → 9, 29-30 → 10, 31-33 → 11, 34-36 → 12, 37+ → 13, capped 13);
  + Haste's level, - Stellar Gravity's (at least 1); an enemy adjacent at the turn's start (`NotNearEnemy`), playing
  music or `IsNearShadow` → 1; Pochanargat 0. The pennants (`CombatMarkers::Create`): `moveRange + actor->scaleRad`
  (two radii for a computer fighter) as the ring's radius, `SetCount`: 6 (≤ 3), 16 (≤ 7), 20; each dropped onto the
  map by a ray (`SetMarker`, 4 random retries; a miss takes its neighbours' average height). The model
  (`BORG5_CombatMarker` 0x794, measured with a throwaway `Markers.cpp`): one piece, 28 vertices, 0.41 wide, 1.08 tall,
  0.16 deep, red / white / cyan; 2 parts (a billboard). Only the Shadow re-makes the ring mid-move.
- **Done:** `PORT_ENH_MOVE_EDGE` (`move-edge`, MOVEMENT EDGE; before `PORT_ENH_DRAW_DISTANCE`: a FORCE build), settings
  ORIGINAL / DENSE / RING. `include/port/move_edge.h`, `src/port/move_edge.cpp`:
  - `Port_MoveEdgeCount(ringRadius, gameCount)`: DENSE = ceil(2π r / 0.75) pennants (at least the game's, at most
    `PORT_MARKER_MAX` 128, `markers.h`; `Init`, `Create`, `RenderMarkers` and `Free` run over `PORT_MARKER_MAX` now,
    `MARKERMAX` 20 stays the game's largest ring for `SetCount`). Instances are cheap: a 728-byte `SceneData` each, the
    model shared (`BorgAnimLoadScene`). A range-5 fighter: 48 pennants on a ring of 5.70.
  - `Port_MoveEdgeBandCreate(ent, mapDat)` (the end of `Create`): RING lays a line at radius `moveRange` (the real
    edge, not + the body's radius) around `GetCoord2X/Y`: ceil(2π r / 0.5) samples (24-256), each put on the map
    with `SetMarker(..., 0.05, 0)` (0.05 above the ground along its normal + the pennants' 0.01), a miss halfway
    between its neighbours; each sample an inner and an outer point ± 0.06. `Port_MoveEdgeBandRender` (after the
    pennants in `RenderMarkers`): double-buffered `Vtx` through `SetVtx` (world x16; white, alpha 150 x brightness),
    `PlaneObj_SetupGfx(g, 1)` (the damage numbers' depth-tested settings), the untextured combine, an identity
    modelview (`guTranslate` 0; the view sits in the projection, as `PlaneObj_Render` shows), 32 vertices a load
    (16 pairs, 15 quads, the last pair carried into the next load), `gSP2Triangles`. Cleared in `Free`.
  - The log: "move edge: N pennants on a ring of radius R (as shipped G)" and "move edge: <name>: range R, line of N
    points (M without ground) around (x, z)".
- **Script** `move-edge.txt`: a rat fight; Alaron's first turn with RING (screenshot `move-edge-01-ring`), the stick
  held 150 reads to be stopped at the edge (`-02-ring-edge`), then DENSE (`-03-dense`) and ORIGINAL (`-04-original`)
  on his next turns (`enhance` between turns: the ring is made at each turn's start). On Linux: Alaron range 5, a
  line of 63 points, 48 pennants; the rat (range 6) gets its line on its own turn.
- **Checks:** 368 pass (the new row's texts within 30 / 38); `--syntax` ok; `fight` `fae9a4f3...` unchanged (the 128
  slots change the heap, not the sound); `move-edge` passes. **Windows:** the line's draw is new Gfx (Linux never
  draws a frame): judged by the four screenshots and in play (a fighter near a wall or a slope: the line's samples
  that miss the ground, and whether the depth test hides the line behind a rise).

## 2026-10-30: N9, Q12 music gaps: research, closed as design (Reimagined R16)

- **Method:** a throwaway census (`$HOME/k1/music_census.cpp`, linked against the port's objects: `Rom::Load`,
  `Port_FillData`, `Port_InitGameHeap`, `SetBorgListing`, then `getBorgItem` on every region's cells through the
  `mapDataList_*` tables) listing every `VOXEL_Audio` object (position, `header.size` = its range, song, `soundFlag`,
  `flagC` show rule, pak bits) and sampling every cell at 5-unit steps for "within a BGM object's range, the object in
  the cell's 3 x 3 minus the hidden neighbours (byte 0x1A)". A second throwaway resolved `LoadMap`'s zone-id lists
  (cell scene file numbers, `gLoadedMapIndecies[x][y][0]`) to cells. A probed `update_BGM_` and `LoadMap` (with a
  backtrace) in a scripted walk between (18,21) and (17,21) (noclip: the edge there is blocked on foot) showed the
  song queued on entering the listed cell and `-1` on leaving: **a walk across a cell edge is a teleport**
  (`ZoneEngine.cpp` ~872 `set_teleport_obj_A` -> `TeleportPlayer` -> `LoadMap(map, -1)`), so `SetBGM` runs per cell.
- **Found:** 1,038 audio objects, 13 of them music (`VoxAudio_BGM`), all with the repeat flag, none on an event flag,
  all songs present (listing type 12). Overworld: (1,6) songs 1935 and 1527 (one per pak), (3,15) 1577 (0x629),
  (8,8) 1483 range 70, (9,13) 1490, (13,7) 1486 range 125, (16,17) 1503 (= `BORG12_Ehud`); Misc Interiors (3,3)
  1579 range 50, (5,5) 1481; Terminor (7,1) 1526, (7,3) and (7,5) 1525 (ranges 60-70 in 200-unit cells); Ehud (3,5)
  1509 range 20. Region songs: `LoadMap` sets `Borg12Next = -1` first (stop), then Gwernia Castle 0x5FD, Erromon
  0x790, Ehud 0x5DF, Ugarit 0x61B, Chaos Isle 0x5D5 / 0x5D7, battles random, Jundar's mage school cells (1,1) (9,7)
  (9,9) (11,1) (11,5) (11,9) (13,1) 0x61C, Overworld zones1 = (13,23) (14,23) (14,24) (14,25) (15,22) (15,23)
  (15,24) (15,25) (16,21) (16,22) (16,23) (16,24) (17,21) -> 0x62C / 0x62D, zones2 = the desert (14-20, 25-28, terrain
  3) -> 0x5EA / 0x5EB. `update_BGM_`: a new song replaces the old at once (`clear_music_values`: no fade). Coverage:
  the Overworld's mean 14 percent, 136 of 172 cells silent; every other region 0 except Terminor (3 cells) and Misc
  Interiors (2). Loudness: `Sound_Volume_proximity` = 1 - distance / range for the objects without `VoxAudio_0004`
  (the Overworld's 145-unit ones): faint past half way.
- **Decision:** design (Jeremy: "it is a remastered. It isn't a QoL"): Q12 closed, Reimagined R16 (`docs/REIMAGINE.md`).
  No code change. The sheet: Q12's status and green; the Reimagined tab's R16 row.

## 2026-10-31: N10, Q20: 16 save slots (four-bank pak) and each game's own settings

- **N10a, the pak (`src/port/contpak.cpp`, `include/port/contpak.h`):** `kContPakBanks` 4, `kContPakFileBytes` 128 KB;
  a page number is `bank * 128 + page`, stored as `bank << 8 | page` (`Enc`/`Dec`/`DataPage`); `Table(bank)`,
  `TableBackup(bank)`, `SealTable` over every bank, `EachDataPage`, `FreePages` across banks; `NotePages` and
  `ImageUsable` decode the chains (`ImageUsable(img, size, why)` accepts a one-bank or a four-bank image whose ID says
  so); `Format` makes four banks; `GrowToBanks` adds three fresh banks' tables and sets the ID's bank byte in every
  good copy (resealed); `Port_ContPakOpen` grows a one-bank file (also the first pak of a 128 KB four-pak file: the
  other three are dropped, the file kept as `.bak`) and writes it back at once; `osPfsInitPak` wants four banks and
  restores each bank's table from its backup; `osPfsRepairId` grows a one-bank pak it repairs; `osPfsAllocateFile`
  takes the first free pages of any bank. `Port_ContPakFreePages()` for the pak manager (`ContPakWidget.cpp`
  `PrintFreeSpace`); `Controller::GetPakFreeBlocks8` clamps at 255 (the game only asks "at least 28?"),
  `GetPakFreeBlocks16` at 0xFFFF (unused). `port/check_contpak.cpp`: 492 / 464 free, sixteen full saves then
  PFS_DIR_FULL, the sixteenth save round-trips (its pages in banks 3-4), bank 3's damaged table restored, a one-bank
  pak grown (`OneBankOf` makes one from the four-bank image), the four-pak file grown; 369 checks.
- **N10b, the settings (`port/enhance.h`, `src/port/enhance.cpp`):** two sets, `sLevel` (this game) and `sTemplate`
  (the new-game choices, the config's): `Port_EnhanceSet(row, level, newGame)` (the title's page: the template and
  the CVar; the pause menu, a tool: this game; a Graphics row: one setting, the config; a script: both sets),
  `Port_EnhanceLoaded` (the start: both), `Port_EnhanceNewGame` (`TitleFlycam.cpp` at `IntroM_NewGame`: this game's
  rows from the template), `Port_EnhanceSaveBits` / `LoadBits` / `LoadDefaults` (`QuestData::Save` / `Load` after the
  screen mode; `save_layout.h` `PORT_SAVE_LAYOUT_N10` 2; a count of 6 bits, 3 bits a row: a newer save's extra rows
  skipped, an older build's missing rows from the template), `Port_EnhanceOptionText(row, newGame)` and the help
  from the set the page shows. **The options page** (`optionsMenu.h`, `OptionsConfig.cpp`): a group's `where`
  (`OptionsWhere_Title | Pause | NewGame`) replaces `pauseOnly`; `WidgetOptionsConfig(OptionsPage_Title | Pause |
  NewGame)`; the ENHANCEMENTS group (pause only) is "ENHANCEMENTS: THIS GAME"; a new group "FOR THIS GAME"
  (`kNewGameLines`: the rows and a BEGIN action line, `Options_BeginAction`: A returns the page with `varU16` 1) for
  the new-game page; `OptionsStepEnhance` passes `fromTitle` as `newGame`. **The title** (`titleScreen.h`,
  `IntroMenu.cpp`, `IntroMenuControl.cpp`): `IntroM_NewGameSettings` (12), `IntroMenuSub::newGameConfig`,
  `ShowNewGameSettings()` after `ConfirmName`; B back to the name, A on BEGIN or Start -> `IntroM_NewGame`; the
  shadow box follows the page as the options page's does.
- **Scripts:** every script that presses through the title now waits for `title 12` and presses Start on the new
  page (16 scripts; `start-game` too). `game-settings.txt`, `save-slots.txt` new. The six recorded sounds have the
  page's select sound now, new Linux SHA-1s: new-game `6c1bc5754203de542a13a854e34dfab6b610620b`, pause
  `4b679e3e08c291bcf83969ecf141f5a43343274a`, late-skip `43a3d4020b03f5a29b8947ba1f1a19a7dade4725`, video-modes
  `3ba548298bd96bd2c89b78ce7caf2cdfe8a9fc2f`, fight `5c77549f26e9095d9ff1d8bb7a8a45dfae8a1bf0`, menus
  `db7ec4f4aae8f1cdeddd5737a5558f5798707650` (fight and new-game run twice: the same). Every script run passes (the
  enhancement, bug, tools and menu scripts). `--syntax` ok.
- **Lesson:** after editing a `src/` file, `build.sh` compiles it but `./check` is relinked only by `--link`: a
  script run before that uses the old binary (a stale log line gave it away).

## 2026-10-31: N10c, N10d: the save pages' room and the "More Files" arrow

- **N10c (`260cf0b`):** the Save page's blank panel says the room: "Create New Save: N of 16 free" (`ContPakData.cpp`
  `WidgetContPakDataSave::ShowSaveFiles`: the free notes of the directory's 16, or the free pages' worth, whichever
  is less; Jeremy: "Create New Save" alone reads as one slot). The text wraps inside the panel's 150 px.
- **N10d (`40ed6b3`, Jeremy: "much better. Good until final polish"):** the panels' arrow to the other files
  (`ControllerPakSliders::SetArrow`, `WidgetBlankFile::SetArrow` -> `PlaceMoreFiles`, `ContPakSliders.cpp`) sits
  right of the picture above the name, at (116, 36) in the panel, with a "More Files" label on its left, both in
  `OPTIONS_ACCENT_DARK` (110, 60, 170; `optionsMenu.h`, where `OPTIONS_ACCENT` moved too): the darker purple for the
  parchment. The first try put it at the panel's top-left, which is where the page's title ("Load Game") is drawn:
  it overlapped. The ROM had the arrow at (116, 77) in the panel's colour. **Lesson:** adding a member to
  `WidgetChild6.h`'s panel classes needs a FORCE build: rebuilding the direct includers only left `ContPakData.cpp`
  (which `new`s the panels) on the old size: a malloc abort in a script.
- Jeremy, later: PNGs for the fixed texts (I4h).

## 2026-10-31: O2: the autosave (`735bbad`)

- **The pak (`contpak.cpp`, `contpak.h`):** two `PakFile`s, `gPaks[PORT_PAK_NORMAL / PORT_PAK_AUTO]`, a `gPak` macro
  on the selected one (`Port_ContPakSelect`, `Port_ContPakSelected`); `Port_ContPakOpenAuto` and
  `Port_ContPakAutoPath` (`saves/autosave-pak.mpk`; a script's `script-autosave-pak.mpk`, emptied per run) opened
  after the player's pak in `port/main.cpp` and the Linux `main.cpp`; the label bytes (page 0's first 32, which
  libultra never reads) through `Port_ContPakLabelByte` / `SetLabelByte` for the ring's next slot. The Theatre list
  stays beside the player's pak only. Three new pak checks (372).
- **The autosave (`src/port/autosave.cpp`, `autosave.h`):** `Port_AutosaveRequest` from the battle's results closing
  (`GameCombat.cpp`, beside `Port_EnhanceBattleEnded`) and from a door (`ZoneEngine.cpp`: a teleport with no offset
  whose object isn't `loadgame_tp_obj`: a cell crossing, a load, a warp and a fall's rescue are not doors);
  `Port_AutosaveTick` (`Controller.cpp`, after `Port_ToolsSaveTick`) waits until the player is walking with no fade
  running and `PORT_AUTOSAVE_SETTLE` (45) reads more, or ten minutes (`steady_clock`) since the last; then
  `TakeSnapshot` (freed after: it is once), `CRCTable::Init`, `InitSaveFile`, the ring's oldest erased, `NewPakSave`
  "AUTOSAVE" ext "1".."5", the N64-order write, the label's next slot; the player's pak selected back. The log line
  `autosave: <why>: slot N of 5 (...)`. `Port_AutosaveDraw` (`GameTrek.cpp`, after the dialog-skip bar): "AUTOSAVING"
  bottom-right, two seconds, in `OPTIONS_ACCENT`, fading over the last half second (an icon later: O3).
- **The page (`ContPakData.cpp`, `ContPakData.h`):** `WidgetContPakDataAuto` (a `WidgetContPakDataLoad` that selects
  the autosave pak in its constructor and the player's in its destructor; `WContPakData_Autosaves`); `MakeWidgets`
  draws a text "AUTOSAVES" title in the "Menu" style (`OptionsTitleMake/Place/Free` made non-static in
  `OptionsConfig.cpp`, declared in `optionsMenu.h`; `autoTitle[10]` member) instead of the Borg8 picture;
  `ReadSaveFile` reads the pak in `Port_AutosaveReadOrder`'s order (newest first, from the label's next slot). The
  Save page selects the player's pak in its constructor. **The entries:** `OptionN_Autosaves` (9998) after Save Game
  in `OptionsMenu.cpp` (the list's capacity 6 -> 7: the seventh entry overflowed it, a bad heap tag in
  `WidgetClipText`'s destructor when the pause closed), `ContPakLoad(bool autosaves)`; the title's start menu entry
  "Autosaves" -> `IntroM_Autosaves` (13) -> `ShowContPakMenu(true)` (`IntroMenu.cpp`, `TitleFlycam.cpp`).
- **Scripts:** `autosave.txt` (a battle, the tower's door, the empty Load Game page, the Autosaves page, the newest
  loaded: region 12); `expect autosaves <n>`. The pause list's extra entry: one more DDown / DUp in `enhance-options`,
  `game-settings`, `menus` (one more move each; menus' new Linux SHA-1 `a804447b4665a46b1df3c5aed3cd46685c2d15c4`). After a battle the
  pause opens on the party's section (the results screen leaves it there): `press-until pause 0 L`.
- **Lesson:** the device shell stops a call at 120 s and a detached build with it; `build.sh`'s 150-second loop
  can't finish in one call. A chunked loop of my own (`~/build-rest.sh`, 95 s per call, `.tmp` objects moved into
  place when done) finished the FORCE build; every object checked with `objdump -h` before the link.

## 2026-10-31: O3a: the autosave note (Q30)

- The Windows screenshots: the note's box touched the compass's E; a pause right after the door's autosave had the
  note frozen into its background (the pause shows `GetSnapshot_`'s copy of the last frame). `autosave.cpp`: the
  note at 0.65 below the compass's letters ((314, 236) its bottom-right); `Port_AutosaveTick(u16 buttons)` (the
  controller read's port-1 buttons, `Controller.cpp`) clears it on Start; `Port_AutosaveDraw` skips a frame whose
  `gameStateB` isn't walking (3) and ends the note (a shop or a trainer opened from a conversation takes the frame
  too). `autosave.txt` pauses straight after the door's autosave. 372 checks; `autosave` passes.
- The tracker: Q30 (the autosave) added at row 73, green; `docs/BUGS.md` mirrored.

## 2026-10-31: O3b: the sundial and the compass at the edges when wide; the autosave note top-right

- Jeremy (Windows, wide): the compass and the time dial sat at their 4:3 places, inward of the window's edges;
  wanted "on the outside edge but not too far", and the autosave note top-right ("nothing is there"). Both are drawn
  with `Borg8_DrawSimple`, which already follows the H5 side scope (`Image.cpp`). `Port_PictureEdgeSide(dir)`
  (`picture.h/.cpp`): the fraction of the side scope that moves a piece by the wide extra only (the game's own
  margin kept; the H5 scope's 10 px tuck left out: "not too far"). `draw_hud_elements` (`GameTrek.cpp`) draws the
  sundial in a left scope and the compass in a right one (the portraits in between unchanged). The note
  (`autosave.cpp`): top-right, (306, 10) its top-right corner, in a right scope (its rectangle and font text both go
  through `Image.cpp`'s shift). 4:3: the extra is 0, nothing moves. The indoor minimap (in the compass's place
  indoors) is left where it was. 372 checks; `autosave`, `picture-wide` pass (placement judged on Windows).

## 2026-10-31: O3c, O4: the minimap at the edge; CUTSCENE SPEED for talks on the map

- **O3c:** `draw_hud_elements` (`GameTrek.cpp`) draws the indoor minimap in the right edge scope
  (`Port_PictureEdgeSide(1)`), as the compass: both of the map's sizes are anchored on the right (`mapRight` 297; the
  big one, B, only reaches further left and up), so the whole map moves out together.
- **O4:** a talk on the map runs inside the walking frame (`dialougemode_pointer` set, gameStateB 3; the box a widget
  over the map), so CUTSCENE SPEED (L8: `Dialog_GameState`) never saw it. `Port_MapTalkDelta` (`GameTrek.cpp`, case
  `GameStateB_3`) scales the frame's delta by `Port_EnhanceCutsceneDelta` while the talk is locked (`controlLock`,
  `timerFlag`, `scriptcamera.counter1`: the same test), capped at the game's own most (6), and logs each talk:
  `cutscene speed: map talk: N frames, M of them locked`. **Found:** Tamberlain (0214, 210 frames) and Becan (0242,
  201 frames, three times) have **0 locked frames**: map talks sampled have no pans, gestures or walks, only reading
  time on A; a conversation started by a spot (1139, the bog's) switches to the dialogue state (game state 12) after
  32 frames, where L8 applies. So the setting changes nothing in the talks sampled; it covers any map talk that does
  lock. The hold-Start skip (L9) already covered map talks.
- **The autosave (O2) fix found on the way:** its walking test didn't exclude a talk on the map, so the ten-minute
  floor (or a pending battle's or door's save) could fire mid-talk; `Walking()` (`autosave.cpp`) now needs
  `dialougemode_pointer` clear.
- 372 checks; `cutscene-speed`, `conversation-skip`, `autosave` pass; two throwaway runs of Tamberlain's talk.

## 2026-10-31: P1: the `warp 8 13 5` crash (B24's likely cause)

- **Reproduced:** `warp 8 13 5` crashes in `BorgAnimDrawSceneRaw` (`Anim.cpp`, the `B5INST_B2DLIST` case) from
  `RenderCellModel`: `list->words` read through a bad `dsplists[arg]` (a `-g` object of `Anim.cpp`, `addr2line`).
- **Found** (throwaway probes in `Anim.cpp` and `borg_convert.cpp`, removed): the cell is Terminor's (13, 5), the
  always-open shop STTE06's room (a cell on its own, no neighbours). Its model's Borg 5 (four materials: Borg 2 files
  5242 (8 lists), 5243 (2), 5244 (2), 5245 (1); 50 instructions) loads 5243 (`0401`) and draws its list 2 (`0502`),
  later 3, and 5244's 2-4: lists only 5242 has. The draw reads `dsplists[arg]` before its own `arg >= dsplistcount`
  check (the function is written to match the ROM: the ROM's order). File 5243 unpacked: the table at 0x8F8 holds
  0x7A0, 0x850, then the materials at 0x900 (flags 0x305C): the N64 read address 0x305C as a display list, an
  exception and the crash screen (B24: "black screen with yellow text and green lines", in Terminor).
- **Fixed:** the check first; a missing list is skipped and logged once per material and list
  (`Port_AnimMissingList`: "borg: material 5243 asked for display list 2 of 2: skipped (the ROM's data)"; six lines
  in the shop). Script `terminor-shop.txt` (into the shop, ten seconds, out to (3, 5) and back; the warp in at (9,
  15): the room's middle (100, 100) is off its floor). `bug-b24.txt` (K11c's swaps) still passes.
- **A slip, mended:** the new script was first written over `bug-b24.txt` (K11c's); restored from HEAD.
- **Fight's sound:** its Linux SHA-1 is now `b2cf2d075a80eda4e33d906a726d254d08c735b8` (was `5c77549f…` at N10). The
  same with HEAD's `Anim.cpp`, so not P1: a change between N10 and now (which one not checked). To re-check on
  Windows when convenient.

## 2026-10-31: P2-P4: the include paths, the title's shadow box, K10b

- **P2:** `src/port/tools.cpp` `world/Sky.h` -> `world/sky.h`, `world/World.h` -> `world/world.h`. A throwaway sweep of
  every `#include "..."` in `src/`, `include/`, `port/`, `tools/port/linux_check/` compared each path part with the
  folder's real names (the mount ignores case): none left.
- **P3:** no change: the title's Options page's shadow box reaches y 236 for every group because the help line sits
  at a fixed foot (`OPTIONS_HELP_Y` 222) since I4; the I4 note "sized for the tallest group" was stale.
- **P4 (K10b):** `tools.h/.cpp`: `Port_ToolsEquip` (the pack's first `item`, `Party::GetEquipError` as the party menu;
  logs the game's error number), `Port_ToolsUnequip` (`RemoveWeaponsFrom`, `RemoveArmorFrom`, `RemoveShieldFrom`,
  `RemoveGearFrom`), `Port_ToolsSetCharges` (`ItemInstance::SetMagicCharges`), `Port_ToolsCharges`; a `WornItem`
  helper. `Port_ToolsItemCount` sums every slot (it read the first slot's count: after K10a a used wand has its own).
  `script.cpp`: `equip`, `unequip`, `charges`, `expect charges`. `bug-b17.txt` passes (equip: 5 charges; 2 kept
  through `save-as` / `load`; unequip: two in the pack; the fresh one equipped next); `bug-q22.txt` still passes. The
  first run was refused with the game's error 2 (Intelligence below the wand's): the script raises Alaron's INT.

## 2026-10-31: P5 (J4): the freeze watchdog

- `src/port/watchdog.cpp`, `include/port/watchdog.h`: `Port_WatchdogStart(10)` before the main loop (`port/main.cpp`,
  `tools/port/linux_check/main.cpp`), `Port_WatchdogBeat()` after each retrace, `Port_WatchdogStop()` after the loop.
  The watch thread polls every 250 ms; 10 s without a beat (and no debugger: `IsDebuggerPresent`, Linux's
  `TracerPid`) -> `Port_ReportWrite("freeze", ...)` with the main thread's stack, then a box (Windows, not in a
  script) and "recovered after N s" when beats resume. `report.cpp`: kind "freeze" goes to `crashes/`, titled "freeze
  report". Windows stack: `SuspendThread` / `GetThreadContext` / `ResumeThread`, then `StackWalk64` with
  `SymFromAddr`, `SymGetLineFromAddr64` (dbghelp, `#pragma comment(lib)`); the main thread's handle duplicated at the
  start. Linux: `pthread_kill(SIGUSR2)`, the handler `backtrace()`s into a static array, the watch thread names the
  frames. `watchdog.cpp` declares `Port_ScriptActive` itself (keeps libultra's headers away from `windows.h`).
- Script commands `watchdog <s>`, `freeze <s>`, `expect freezes <n>`; `freeze.txt`: a 5-second freeze with a 3-second
  wait writes one report (its stack: `Port_WatchdogTestFreeze` from `Port_ScriptStep`), the game carries on
  ("recovered after 5.0 s"), a 2-second stall writes none. `fight.txt`: no false report. 372 checks; `--syntax` ok.
  The Windows half (DbgHelp) is compiled only on Windows: Jeremy's build checks it.

## 2026-10-31: the fight's sound, traced

- The P1 note above (fight's sound `b2cf2d07...`, not matched to a change): with today's check binary (HEAD 4f52323)
  `fight.txt` gives `5c77549f26e9095d9ff1d8bb7a8a45dfae8a1bf0` again, N10's value, on three runs in a row (each makes a
  fresh `script-autosave-pak.mpk`; the battle's autosave, slot 1 at (40, 61), happens in every run and leaves the
  sound as it was). So no code change moved it: most likely the P1-time binary was a mixed build (the chunked
  build's objects from before and after a header change). Nothing to fix; the expected SHA-1 stays N10's.
- Docs: K7 marked moved to Reimagined R07; K8 and K9 marked covered for this version by L7's ENEMY TURNS / BATTLE
  FADES and the REVIVAL / IF ALARON FALLS / SAPPHIRE GEM rows (Jeremy: "They cover it for the remastered, we will
  change a lot in the reimagined").

## 2026-10-31: stage S, the testers' build

- `CMakeLists.txt`: the build's name from `cmake/BuildStamp.cmake` on every build (was configure time); no console
  on Windows (`WIN32_EXECUTABLE`, `/ENTRY:mainCRTStartup`). Checked here: the stamp script with pip's CMake 4.4 gives
  `4f52323-dirty` (uncommitted edits) and leaves the header untouched on a second run; paths with spaces quoted and
  the custom target `VERBATIM` ("Ship Of Amann" split the first try).
- `port/main.cpp`: `AttachToTerminal`, `StartupError` (the ROM, its data, libultraship, the boot), the stamp header
  through `__has_include`. `build.sh --syntax`: main, debug window, draw, pad bind ok (the `_WIN32` parts aren't
  compiled on Linux: Windows build to confirm).
- `tools/port/package.ps1`, `tools/port/README-TESTERS.txt`, README "A build for testers". The PowerShell is not run
  here (no pwsh): Jeremy's first package run is its test.

## 2026-10-31: B34, a trainer's page crashed on closing

- Jeremy's release build (`Desktop\Build`, 67ea401): after Oriana's talk (dialogue 916) the game went to state 5
  (the training page); closing it ended the game. No `crashes/` folder: nothing ran. Linux, from his autosave
  (`autosave-pak.mpk` note 4, play time 102708, converted with `Port_SaveSwapOrder` into a library save and
  `load`ed): `free(): invalid pointer` in `WidgetMenuSpells::~WidgetMenuSpells` <- `~WidgetDollMenu` <-
  `~PauseWidget` <- `ProcessFreeQueue`.
- Cause: `delete pause->shopSkills` / `delete pause->ShopSpells` on game-heap pointers (`init_skill_trainer`'s
  ALLOC). Fixed with FREE (neither class has a destructor). The game heap 4499 -> 4437 KB after the close.
- `trainer-close.txt`: a new game, flags 48 and 49 (the 38 flags the ambush save adds over a new game, narrowed by
  dropping them in turns; flags are numbered with bit 0 the byte's lowest), warp to the hut, talk 0236, B. Passes;
  with HEAD's MenuSpells.cpp it aborts as above. `pause`, `price-details`, `bug-b24` pass.
- A gap left: a free of a foreign pointer on Windows ends the process with no report (heap corruption is not an
  exception the handlers see). Linux's allocator names it.


## 2026-11-02: S8 (B35), the right stick in battle
- Jeremy, testing: in battle a push of the right stick turned the camera and pressed a C button. Found: layout 3's
  defaults (`MakePadDefaults`) mapped the stick's axes to the C buttons (libultraship's axis-to-button mapping, 25
  percent), and `Port_PadRead` gave the same stick to the camera (`ActorMove.cpp`, the player's walk, battle too).
  The map reads no C button, so walking showed nothing; battle reads C-down / C-up held (the skills and items
  menus) and C-left / C-right (a throw's target).
- Fix (Jeremy's design): layout 4 drops the axis mappings; `Port_PadRead` returns the C bits the stick presses
  (menus always, walking free never, battle only with R3 = `PORT_BTN_RSTICK`, 0x0080, the camera zeroed then), and
  `Controller::ReadInput` ORs them in before masking the port bits. `MigratePadLayout`: a layout 3 config drops the C
  buttons' mappings whose id has `-SDLA2-` / `-SDLA3-` and gives R3 its default (rebinds kept); older ones reset.
- Script: button `RStick`; `camera <x> <y> held` (the camera stick stays pushed until the next camera line: a plain
  `camera` is reset each read). `battle-stick.txt`: stick down alone in battle leaves combat 1 (before: 22); with R3
  held it opens 22; letting go closes it, taking the cursor's entry as the C-down key does (Perform: 25).
- Linux: 372 checks; `battle-stick`, `camera`, `fight` (`5c77549f...`, unchanged) pass; `menus`
  `966767d6c7b1722687c45169a849fd4b57de4094`, the same as HEAD's build (it changed in stage S, not here: the
  handoff's `a804447b...` is older). `--syntax` ok (`main.cpp`, `pad_bind.cpp`).
- Not done: the Controls page can still bind a stick push to a C button by hand (its listening takes any input):
  that would bring the double back for that player.

## 2026-11-02: S9, Quit Game
- `include/port/quit.h`, `src/port/quit.cpp` (new); `IntroMenu.cpp` (the entry), `IntroMenuControl.cpp` (A / Start
  return NULL when the box opened), `OptionsMenu.cpp` (the entry, capacity 8), `OptionsControl.cpp`
  (`OptionN_Quit`), `optionsMenu.h`, `port/main.cpp` (the loop's break), `script.cpp` / `script.h` (`quit`).
- First run: a crash on the title right after the box opened (`Port_GetGameStatus` reading the freed title screen):
  the title's A handler returns its own widget, and the title's input loop frees what it gets when `freeWidgetFunc`
  is set, which the choice box's constructor sets. Fixed as above.
- Battle's pause list: Options, Flee (offered against the rat), Quit Game; the cursor starts on Options.
- Linux: 372 checks; `quit-game` passes (title Stay / Quit, map B / Quit, battle Quit: count 3); `menus`
  (`966767d6...`), `new-game` (`6c1bc575...`), `pause` (`4b679e3e...`) unchanged; `game-settings`, `autosave`,
  `enhance-options` pass; `--syntax` ok.

## 2026-11-02: S9b, the quit box and the title's shadow (Jeremy's screenshots)
- The title's shadow box ended above Quit Game: `ShowStartGameMenu`'s box is 22 px taller (`y + 68 + 22`).
- The choice box's fill (BORG8_Pixel stretched, black 255) draws as a light veil on PC, so over the menu the box
  read as an overlap: `quit.cpp` `Darken` puts a dark rectangle (10, 8, 6, alpha 225; `WidgetDebugBG`) in the box's
  children right after the fill, under the text and choices. Only the quit box; the game's other choice boxes
  (shops, trainers, traps) are as before.
- Seen: in the Windows script screenshots `quit-03-pause-box` and `quit-05-battle-box` the box isn't on screen at all
  (only the list's highlight differs from the shot before), though a Linux log shows every piece rendered with
  full colour. Not explained yet; Jeremy saw the boxes in play.
- Linux: `quit-game` passes.

## 2026-11-02: S10, Continue
- New: `include/port/continue.h`, `src/port/continue.cpp`. Changed: `save_layout.h/.cpp` (the stamp),
  `QuestData.cpp` (written in `SaveToFile`), `IntroMenu.cpp` (the entry, the shadow by entry count),
  `save_roundtrip.cpp` (the stamp carried before the compare), `script.cpp/.h` (`continue`).
- First run: `new-game`'s save round trip failed at byte 0x21 (the second save's later stamp): fixed as above.
- Linux: 372 checks; `continue`, `quit-game`, `save-slots`, `autosave`, `game-settings` pass; `new-game`
  (`6c1bc575...`), `menus` (`966767d6...`), `pause` (`4b679e3e...`) unchanged. A throwaway `checkkeep` (contpak.cpp
  with the script paks' removal taken out) ran a title-only script after `continue.txt`: "continue: 3 save(s); the
  newest: the player's note 1 (Alaron, play time 3639, stamped)", loaded, walking in (9, 8).
- S9b's note: Jeremy saw the quit boxes in play; only the Windows script screenshots miss them in the pause menu.

## 2026-11-02: S11, the controls pop-up
- New: `include/port/controls_help.h`, `src/port/controls_help.cpp`, `tools/port/scripts/controls.txt`. Changed:
  `port/main.cpp` (View, Tab, the device), `src/debug/N64Print.cpp` (the draw), `src/engine/Controller.cpp` (input
  blocked), `src/port/pad.cpp` (no mouse look under it), `script.cpp/.h` (`controls`), `port/check_data.cpp` (373).
- First run: on the title the B that closed the panel reached the "press start" screen on the next read (the panel
  had zeroed the read before, so the game saw a new press): buttons held at closing are now kept from the game until
  let go.
- Linux: 373 checks; `controls` passes (title, map, battle, the battle's menu; Start and A under the panel did
  nothing); `new-game` (`6c1bc575...`), `menus` (`966767d6...`), `pause` (`4b679e3e...`), `fight` (`5c77549f...`)
  unchanged; `battle-stick` passes; `--syntax` ok (`main.cpp`). The look is judged on Windows (Linux draws nothing).

## 2026-11-02: S11b, Start's name on the pad
- Jeremy's `controls.txt` screenshots: the map's "Pause menu" and the battle's "Battle menu" lines were missing on
  the pad: libultraship names the pad's Start (Menu) button by an icon alone (`ICON_FA_BARS`), which `PlainName`
  (`port/pad_bind.cpp`) dropped, leaving no name (the Controls page showed "-" for START's pad binding too). It
  is "MENU" now. `--syntax` ok.
- Seen again: in the Windows script screenshot of the battle's pause menu (`controls-04-menu-keys`) the panel isn't
  on screen, as the quit box wasn't (S9b), though the quit box shows in play: anything drawn after the pause menu's
  widgets is missing from script screenshots in the pause states. To look at.
- The panel's foot as a text per word with a 6 px gap ("VIEW / B: CLOSE", Jeremy's wording): the font's narrow space
  made "OR B" read as "ORB", and two spaces looked nearly the same (Jeremy's screenshots). `controls` passes; 373 checks.

## 2026-11-02: S12, ranged targets with the stick and the D-pad
- `src/combat/Controls.cpp` `combat_control_case_0x12` (state 18: bows, throwing weapons, flasks): left / right of
  the stick (`ANA_LEFT`/`ANA_RIGHT`) and the D-pad step the targets with C-left / C-right; the free-aim branch
  (`MoveSpellMarker` + `SelectNearMarker`) removed (both still serve area spells, state 11). A log line per step.
  `controls_help.cpp`: the battle page's "Pick a target" line. `tools/port/scripts/throw-target.txt` (new).
- Linux: 373 checks; `throw-target` passes (D-pad right, stick right, stick left, C-left: four steps logged);
  `fight` (`5c77549f...`, unchanged), `battle-stick`, `controls`, `battle-info`, `tools-fight`, `spell-details`,
  `bug-q22` pass.

## 2026-11-02: script screenshots in the pause menu (solved)
- Seen in S9b and S11: the Windows script screenshots of the pause menu missed the quit box and the controls panel
  (they show in play). Found with a research knob, `AMANN_SHOT_DIRECT=1` (`port/gfx_draw.cpp` `TakeScreenshot`:
  read the picture Fast3D drew into, not the port's copy), and a log line per panel draw: the log had "controls:
  drawn (MENU)", then "controls: closed", then the screenshot. A `screenshot` line only asks for a shot (taken
  from the frame drawn in that retrace), and the script ran its next line in the same retrace before the frame: in
  the pause scripts that line closed the box (`press B`, `press A` on Quit, `controls`). On the map and in battle the
  next press was one the panel blocks, so those shots looked right. Not the copy, not the drawing.
- Fix (`src/port/script.cpp` `Op::Screenshot`): the line waits until its shot is taken (at most 120 retraces, then
  a log line and on); where nothing is drawn (Linux) no shot is pending and it goes on at once, so the Linux
  scripts keep their timing (`new-game` `6c1bc575...`, `pause` `4b679e3e...` unchanged). On Windows each shot now
  costs the script one retrace. The knob stays (no cost unless set).
- The battle page's "Pick a target" keys shortened ("Stick or D-pad"): the S12 text made the panel the 4:3
  screen's full width.
- Linux: 373 checks; `controls`, `quit-game`, `new-game`, `pause` pass.

## 2026-11-02: U1-U5, the sweep's first fixes
- `src/port/dialogue_patch.cpp`: `OpPatch` has the ROM's next line (`oldChild`; 0xFF for B10's line, which ended); ten
  lines of dialogue 1233 (5, 6, 9, 10, 13, 14, 17, 18, 21, 22) jump one line back, so each member check runs (U1).
  `port/check_borg.cpp` `CheckDialoguePatches`: a second check for 1233.
- `src/combat/ai/Ai.cpp` `WalkStraightLine`: `*toX/*toY = lastX/lastY` in both branches (U2).
- `src/gameclasses/Entity.cpp` `RemoveStatBuff`: no `isDead` test (U3). `port/check_data.cpp`: "a spell ends on a
  fallen character".
- `src/combat/ShadowMerge.cpp`: the shield test without the `!` (U4).
- `tools/port/scripts/lugash-scene.txt` (new): Lugash's scene with Alaron alone, four screenshots (Windows: only Lugash
  and Alaron in them). Windows (Jeremy): the four shots show only Lugash and Alaron; script passed.
- U5 (S-08): `include/gameclasses/itemInstances.h` (comments only: `unkc`/`unk10` used), `src/gameclasses/Spells.cpp`
  `TempEnchant::Init` clears them, `src/gameclasses/Entity.cpp` Weakness keeps the change it made and gives that back.
  `port/check_data.cpp`: "Weakness gives back what it took". Linux: 376 checks; the 49 scripts pass; the recorded
  sounds as above (`fight` `59ef4ee3...`).
- Linux: 375 checks (two new). Scripts: the 49 non-recorded ones pass; `new-game`, `pause`, `late-skip`, `video-modes`,
  `menus` unchanged; `fight` `59ef4ee3bc7351ab727c429017094539faa6815e` (was `5c77549f...`: the enemies' moves; HEAD's
  `Ai.cpp` gives the old one). Throwaway runs: Lugash's scene with Alaron alone creates only Lugash and Alaron, with
  Dougal recruited Dougal too; five fight scripts, 52 enemy moves, none onto another fighter (was 5 of 40).

## 2026-11-02: U6-U8, the sweep's second round
- `src/port/data_patch.cpp`, `include/port/data_patch.h` (new): `Port_PatchData` (called at the end of
  `Port_FillData`, `src/port/data_image.cpp`): S-01 `key_item_flags_2` slots 14/15, S-12 the Charisma recipe's
  Gemstones; `Port_PatchItemName` (`src/data/ItemDB.cpp` `LoadItem`): 1105 / 0D15 names; `Port_PatchRomStrings`
  (`src/game/RomStrings.cpp` `RomString::Load`): the three shield descriptions, item texts 16 and 64;
  `Port_RomStringFixes(bool)` for the data check.
- `src/world/globals/ZoneEngine.cpp`: `EnvPropBools` 26 entries (U6, S-03).
- `src/combat/CombatEntity.cpp` `SetMovementRange`: Haste 2 per rank, Stellar Gravity to 0 (U7).
- `port/check_data.cpp`: `CheckSweepDataFixes` (the data and text fixes, the two names); the string tables' walk with
  the fixes off.
- `tools/port/scripts/spell-movement.txt` (new).
- `docs/REIMAGINE.md`: R17-R22 (the sweep's cut content and Wind; not on the sheet yet).
- Linux: 378 checks (two new); the 51 non-recorded scripts pass; the recorded sounds unchanged (`fight` `59ef4ee3...`).
  AddressSanitizer: no more `InitEnvProps` overflow (`autosave.txt`). Throwaway range log: Haste 5 -> 13 (cap), the
  rat under Stellar Gravity 10 -> 0.

## 2026-11-02: U9, hardening from the performance review
- Review (research, `claude/PERF_FINDINGS.md`): an `-O2` Linux check and a sampling profiler (`perf` is locked on the
  VM) over `fight`, `draw-distance`, `menus`, `pause`, `new-game`: 0.08-0.11 ms of CPU a retrace; no bottleneck in the
  game's code. Every `src` file compiled with 22 warning groups: about 70 warnings, four worth fixing (below), the rest
  as the ROM meant (fall-throughs, struct-spanning copies).
- `src/data/ChestDB.cpp`: drops 3-6 no longer read past `itemLo` / `itemHi` (2 entries). `src/ui/menus/TrapMenu.cpp`:
  `combined` 512 bytes, `snprintf`. `src/dialogue/DialogNode.cpp`: `break` after the Load Monster crash. 20 `%ld` /
  `%lu` with 32-bit values -> `%d` / `%u` (`App.cpp`, `crashInfo.cpp`, `CheatCodes.cpp`, `Entity.cpp`, `HealthGold.cpp`,
  `ItemDetail.cpp`, `Barter.cpp`, `BarterConfirm.cpp`, `InvShop.cpp`, `SkillTrain.cpp`, `SpellTrain.cpp`, `StatTrain.cpp`).
- Linux: 378 checks; the 51 non-recorded scripts pass; the recorded sounds unchanged (`new-game` `6c1bc575...`, `pause`
  `4b679e3e...`, `late-skip` `43a3d402...`, `video-modes` `3ba54829...`, `menus` `966767d6...`, `fight` `59ef4ee3...`).
  The changed files compile without their warnings (TrapMenu's bounded join leaves only g++'s truncation note).

## 2026-11-02: U10, sweep 2's fixes
- `src/gameclasses/Entity.cpp` `print_element_resist`: "Vulnerable to" above 1. `src/ui/menus/party/ItemDetail.cpp`:
  `PrintResistance` "Vulnerable:" / "+n" above 1; the armor panel's footers "Armor Protection" / "Shield Defense".
  `src/port/data_patch.cpp` `Port_PatchArmor` (the Chaos Shield 1,000 -> 2,500), called from `src/data/ArmorDB.cpp`
  `ArmorDB::Load`; `include/port/data_patch.h`. `port/check_data.cpp`: the price and Sense Aura's words (x0 Immune,
  x0.5 Resistant, x1.25 / x1.5 / x2 Vulnerable; the labels set for the check).
- `tools/port/scripts/item-details.txt` (new): the inventory's item panels, then Sense Aura on a Troll.
- Linux: 379 checks; `item-details` passes.

## 2026-11-02: U11, the Throwing Iron's range
- `src/port/data_patch.cpp` `Port_PatchWeapon` (0x071D range 100 -> 10), called from `src/data/WeaponDB.cpp`
  `WeaponDB::Load`; `include/port/data_patch.h`. `port/check_data.cpp`: the sweep 2 check also holds the range.
- `tools/port/scripts/item-details.txt`: `wait 240` after `game 2` (Windows took the Sense Aura shot during the
  fade-in), a seventh item panel.
- Linux: 379 checks; the 51 non-recorded scripts and `item-details` pass (the log: "Alaron casts Sense Aura at Troll");
  `fight`'s sound unchanged (`59ef4ee3...`).

## 2026-11-02: U12, the Sense Aura screenshot
- `src/port/script.cpp`: the condition `aura` (`What::Aura`); `src/port/tools.cpp`, `include/port/tools.h`:
  `Port_ToolsSenseAuraOpen`. `tools/port/scripts/item-details.txt`: `press-until aura 1 A`, the shot, `expect aura 1`,
  `press A`, `wait-until aura 0` (before, the next A closed the box before the shot).
- Linux: 379 checks; `item-details` passes (the log: `aura 1 at retrace 3290`, `aura 0 at retrace 3340`).

## 2026-11-02: U13, sweep 3's fixes
- Port bugs: `include/borg/borg9/b9voxel.h` (`LockLV` a `u16`), `src/world/Lockpick.cpp`, `src/world/ObjectJumpTables.cpp`,
  `src/port/tools.cpp`, `port/check_borg.cpp`; `src/save/SaveParty.cpp` (`LoadSpellEffect`, `LoadPotionEffect` read in
  order; `SaveTimer` 0xFFF for ever; `Port_LoadSheetEffects`), `include/save/savefiles.h`.
- ROM bugs: `src/combat/CombatEntity.cpp` (gear loops, fire flasks' resistances, "is unharmed"), `src/gameclasses/Entity.cpp`
  (gear loops, Endurance gear, holds, EXP ceiling), `src/gameclasses/Party.cpp` (gear loops), `src/gameclasses/Stats.cpp`
  (current Endurance saved at 0 or more), `src/ui/menus/shops/InvShop.cpp` (gear list, price cap), `src/dialogue/DialogueMode.cpp`
  (price cap), `src/ui/menus/shops/Barter.cpp` (Trahern's Sword), `src/ui/menus/TrapMenu.cpp` (the damage taken),
  `src/port/map_patch.cpp` (the Goblin Camp chest, flag 4981), `src/port/data_patch.cpp` (the Acid Flask's text).
- `port/check_data.cpp` `CheckSweep3Fixes`; `port/check_borg.cpp` the map fixes and free flags. Scripts (new):
  `tools/port/scripts/gear-slots.txt`, `tools/port/scripts/chest-lock.txt`.
- Linux: 384 checks; the 54 non-recorded scripts pass (with the two new ones); the recorded sounds unchanged (`new-game`
  `6c1bc575...`, `pause` `4b679e3e...`, `late-skip` `43a3d402...`, `video-modes` `3ba54829...`, `menus` `966767d6...`,
  `fight` `59ef4ee3...`).

## 2026-11-02: V1, the quest guide's step table and NEXT STEP
- New: `include/port/guide.h`, `src/port/guide.cpp`, `tools/port/scripts/quest-guide.txt`.
- `include/port/enhance.h` (`PORT_ENH_QUEST_GUIDE` before `PORT_ENH_DRAW_DISTANCE`: FORCE), `src/port/enhance.cpp` (the
  row), `src/engine/Controller.cpp` (`Port_GuideTick`), `src/game/GameTrek.cpp` (`Port_GuideDraw`), `src/ui/menus/Journal.cpp`
  (the lines), `src/port/controls_help.cpp` (the map page's line), `src/port/script.cpp` (`guide`), `port/check_data.cpp`
  (`CheckGuide`).
- Linux: 385 checks; the 55 non-recorded scripts pass (with `quest-guide`); the recorded sounds unchanged.

## 2026-11-03: V2, the quest guide's compass mark
- `src/port/guide.cpp` (the way's table, the search, the bearing, `Port_GuideCompassDraw`; the Shadow's place; M02's
  hint), `include/port/guide.h`, `src/port/enhance.cpp` (+ COMPASS), `src/game/GameTrek.cpp` (after `Compass::Draw`),
  `port/check_borg.cpp` (`CheckGuideWay`), `tools/port/scripts/quest-guide.txt`, `src/world/Compass.cpp` (a note: its east and west pictures' names are swapped); docs. The first Windows run had the mark mirrored east-west (the formula took the code's names); fixed.
- Linux: 386 checks (the way: 894 doors, all 45 main targets reached); the 55 non-recorded scripts pass; the recorded
  sounds unchanged.

## 2026-11-03: V3, the quest guide's world map marks
- `src/port/guide.cpp` (the search apart, `Port_GuideMapPlace`), `include/port/guide.h`, `src/port/enhance.cpp`
  (+ MAPS), `src/ui/menus/WorldMap.cpp` (the marks), `port/check_borg.cpp` (the world map places),
  `tools/port/scripts/quest-guide.txt`; docs.
- Linux: 387 checks; the 55 non-recorded scripts pass; the recorded sounds unchanged.

## 2026-11-03: V2b, the quest guide's dot on the corner map
- `src/port/guide.cpp` (`Port_GuideMinimapDraw`, `Port_GuideLogMinimap`), `include/port/guide.h`, `src/game/GameTrek.cpp`
  (after `MiniMap::Render`), `tools/port/scripts/quest-guide.txt`; docs.
- Linux: 387 checks; the 55 non-recorded scripts pass (the castle: "M05 dot drawn (section 5, at 244, 117)"); the
  recorded sounds unchanged.

## 2026-11-03: U14, sweep 4's port bugs
- `src/port/guide.cpp` (done flags for M06, M24, M30, M43, O17; the doors' show/lock data and `DoorOpen`, `SearchOpen`,
  `Port_GuideWayBlocker`; the log's step names), `include/port/guide.h`, `src/combat/GameCombat.cpp` (the throw marker's
  green), `src/ui/menus/shops/InvShopControl.cpp` (`PortRowSlot`, `PortRowGearSlot`), `src/ui/menus/shops/InvShop.cpp`
  (`AddItem` by slot), `port/check_data.cpp` (`CheckGuideClears`), `port/check_borg.cpp` (`CheckGuideWay` with the
  story's flags); docs.
- Linux: 389 checks; the 55 non-recorded scripts pass; the recorded sounds unchanged (`fight` `59ef4ee3...`, `new-game`
  `6c1bc575...`, `pause` `4b679e3e...`, `late-skip` `43a3d402...`, `video-modes` `3ba54829...`, `menus` `966767d6...`);
  sweep 4's `guide-m24`, `guide-m30`, `guide-m43` (failed before) pass.

## 2026-11-03: U15, sweep 4's ROM bugs (the desert party, parties cut short, herbs)
- `src/port/map_patch.cpp` (monster party sizes: maps 4345, 4034, 3911), `src/gameclasses/Party.cpp` (`HerbHeal`,
  `HealingFunc2`: the herb after the checks), `port/check_borg.cpp` (`CheckPartySizes`), `CHANGES.md` (62 bugs); docs.
- Linux: 390 checks; the 55 non-recorded scripts pass; the recorded sounds unchanged; the desert party (sweep 4's
  `desert` script, four first waits): the whole party each time (the ROM: a lone Skeleton in 3 of 4).

## 2026-11-03: U16, the 1-gold payments (sweep 4 B4-07)
- `src/port/dialogue_patch.cpp` (added lines, a line made a gold check: dialogues 913 and 1054), `port/check_borg.cpp`
  (`CheckDialogueGoldChecks`), `CHANGES.md` (63 bugs), `docs/BUGS.md` (B67-B69, E12 mirrored); docs.
- Linux: 391 checks; the 55 non-recorded scripts pass; the recorded sounds unchanged (`fight` `59ef4ee3...`: the
  first try, a new check line on 913's paying path, changed it to `a1acbba4...`; Yuli's own line as the check keeps
  it); the forest road with 0 and 1 gold (throwaway scripts in `$HOME/k1/u15/`).

## 2026-11-03: the cell tour (sweep idea 1) and C-01, the warp's camera
- `6508eb5`: the script-only `battles on|off` (`src/port/script.cpp`, `src/port/tools.cpp`, `include/port/tools.h`;
  off: `Wander.cpp` no party notices or chases, `ObjectJumpTables.cpp` touching one starts no battle) and the spot
  finder (`port/check_borg.cpp` `ListCellSpots`, the full check with `AMANN_CELL_SPOTS=<file>`); `dc32f55`: spots
  inside their cell (the region's cell size, placeholder cells). Throwaway scripts in `$HOME/k1/celltour/`; plan and
  results in the project's `claude/CELL_TOUR_PLAN.md`.
- The tour: 515 cells on Linux and on Windows (515 screenshots reviewed on contact sheets): no crash, no freeze, no
  visual defect; 18 cells without ground to stand on (16 Overworld placeholder cells, JundarInteriors (5, 3),
  Overworld (14, 20)).
- C-01 (`src/port/tools.cpp`): a warp with a height (the loaded game's way; also Play here) started the camera on the
  player (`cameraVec3 = pos`); at a world-edge corner (Overworld (9, 16) at (0.17, 0.17)) it couldn't pull back and
  the game stopped ("Focus, and Camera at same Spot!"). The camera now starts where it was, moved with the player. A
  real save and load at that corner was always fine.
- Linux: 391 checks; the tour (515 cells: 494 OK, 3 OK after a talk, 18 without a spot), the corner scripts and the
  22 scripts that warp pass; the recorded sounds unchanged (`fight` `59ef4ee3...`, `new-game` `6c1bc575...`, `pause`
  `4b679e3e...`, `late-skip` `43a3d402...`, `video-modes` `3ba54829...`, `menus` `966767d6...`).

## 2026-11-03: the door tour and U17 (D-01, the Chaos Isle tower's ladder)
- `e1d46c1`: the door list (`port/check_borg.cpp` `ListDoors`, the full check with `AMANN_DOORS=<file>`) and the warp
  and `load` tools clear the voxel camera (`src/port/tools.cpp`: a camera trigger floor's 60-frame voxel camera kept
  pointing into the old region's freed map when the tool restarted the trek at once; a real menu load gives it time
  to run out). Throwaway scripts in `$HOME/k1/doortour/`; plan and results in the project's `claude/DOOR_TOUR_PLAN.md`.
- U17 (`src/engine/camera/Camera.cpp` `Camera::Mode1`): with the camera straight above the aim (a door whose camera
  point is its arrival point: ChaosIsle (1, 3) "fromL2") the indoor camera's ground push had no direction, it climbed
  through the aim and the game stopped ("Focus, and Camera at same Spot!"); now out behind the player. Script
  `tools/port/scripts/chaos-tower.txt` (new); `CHANGES.md` (64 bugs).
- Linux: 391 checks; the 56 non-recorded scripts pass (with `chaos-tower`; the unfixed build crashes on it); the door
  tour: only "fromL2" changes (CRASH to OK); the cell tour unchanged (515 cells: 494 OK, 3 OK after a talk, 18 without a
  spot); the recorded sounds unchanged (`fight` `59ef4ee3...`, `new-game` `6c1bc575...`, `pause` `4b679e3e...`,
  `late-skip` `43a3d402...`, `video-modes` `3ba54829...`, `menus` `966767d6...`).

## 2026-11-04: the door tour's Windows screenshots and U18 (five door arrivals that hid Alaron)
- The door tour on Windows: 893 doors in three batches (`build/dev44/doortour/`, git-ignored), the same results as
  Linux door for door, no visual defect; five arrivals with the camera behind something (the project's
  `claude/DOOR_TOUR_PLAN.md`).
- U18 (`src/port/map_patch.cpp` `kPointPatches`): the two farmhouse exits and Ugarit's "weap_train_exit" turned to face
  their door (the outdoor camera settles behind the player from his facing), Jundar's "ApprenQtrL1" moved 1 clear of
  the pillar its room camera saw it through, Ugarit's "hallwayB" moved 2 into the room (the fallback camera stood past
  the drawn wall). `port/check_borg.cpp` `CheckArrivalPatches` (392 checks); script `tools/port/scripts/door-arrivals.txt`
  (new); `CHANGES.md` (65 bugs).
- Linux: 392 checks; the 57 non-recorded scripts pass (with `door-arrivals`), and a throwaway logging copy (`$HOME/k1/cam/`) shows the camera seeing
  Alaron at all five (the game's own check said hidden at four before); the recorded sounds unchanged (`fight`
  `59ef4ee3...`, `new-game` `6c1bc575...`, `pause` `4b679e3e...`, `late-skip` `43a3d402...`, `video-modes`
  `3ba54829...`, `menus` `966767d6...`).
- Windows (2026-11-04, `1a0795e`): 392 checks; `door-arrivals` passed, Alaron in view in all five screenshots. Ugarit's
  "hallwayB" still showed its cyan view: the floating room's design (the cell holds "zerog" and "zerogroom"), not the
  camera: its move put back (`map_patch.cpp`, `CheckArrivalPatches`, the script's notes, `CHANGES.md`: four doors).

## 2026-11-04: the story tour, phase A (the list of story-dependent map objects)
- `port/check_borg.cpp` `ListStoryObjects` (the full check with `AMANN_STORY_OBJECTS=<file>`; `--check-data` unchanged,
  392): every map object of the 16 playable regions whose showing or use reads an event flag of 2 or more (flag C:
  shown, `VoxelObjectIsVisible`; flag A: a door's, trigger's or dialogue spot's use, a monster party's showing), with
  its state at a new game and whether the flag is a computed one. Plan and results in the project's
  `claude/STORY_TOUR_PLAN.md`.
- Linux: 2,684 objects in 374 cells; sorted (throwaway `$HOME/k1/story_an.py`): 1,085 depend on the story (in 258
  cells, 784 hidden or unused at a new game), the rest on a won battle (400), a looted chest (721) or the time of day
  and weather (478). The two doors in Overworld (4, 8) ("D08upToPath", "D08downFromPath") are never shown: no flag, the
  shown bit off, no model (a cut climb).

## 2026-11-04: U19, the script tools and the map's popups (the story tour's long-script "freeze")
- The story-4 save made as one long script "froze" twice (Alaron ignored the stick and `walk-to` from M21 on; later the
  island's walk-in scenes didn't start). Found with a throwaway `where` that printed the trek's pause state: the game's
  "A new journal entry has been added." popup was open (`text_window`), so `isPaused()` kept the pad from the player
  and the walk-in objects waited. A journal entry is a computed flag, worked out when flags are next read (often on
  arriving in a cell), so the popup opens well after the talk; `talk` and `warp` never pressed A or B. One A closed it
  and the beach monsters attacked at once. Not a game or port bug: a player presses A.
- U19 (`src/port/tools.cpp`, `src/port/script.cpp`, `include/port/tools.h`): the script state `popup`
  (`Port_ToolsTrekPopup`: 0 nothing (also off the map), 1 a text popup, 2 another popup widget, 3 a conversation's
  menu, 4 a debug menu, -1 no game) for `expect` / `wait-until` / `press-until`; `where` names what holds the game;
  `talk` and `use` refuse under a popup; `walk-to` fails at once naming it; `stick` logs that it reaches nothing.
  Script `tools/port/scripts/trek-popup.txt` (new: the lock-8 chest's message as the popup; B closes it; Alaron walks).
- Linux: 392 checks; all 64 scripts pass (with `trek-popup`); the recorded sounds unchanged (`fight` `59ef4ee3...`,
  `new-game` `6c1bc575...`, `pause` `4b679e3e...`, `late-skip` `43a3d402...`, `video-modes` `3ba54829...`, `menus`
  `966767d6...`). The story scripts (throwaway) close a popup before each `talk`, `use`, `walk-to` and `stick`: the long
  story-4 script passes its battles, scenes and talks, and the stage scripts make the four story saves again with no
  failure.
- Windows (2026-11-04, `228acb2`): 392 checks; `trek-popup` named the popup, the stick note and B closing it, but its
  last walk (3 units across the castle room) stopped at (8.1, 6.7), caught on the room's furniture (on Linux it got
  through; a second Linux try at a nearby point caught too): the walk now goes on the open ground of `bug-b25.txt`
  (Overworld (19, 26)) after a warp, which doesn't close a popup.
- Windows (2026-11-04, `c0d26ea`): `trek-popup` passed (the popup named, the stick note, B closing it, the walk on
  open ground reached (18.6, 75.5)).

## 2026-11-04: U20, `warp` and `place` refuse under a popup (the story tour's phase C)
- The phase-C scripts (`build/dev44/storytour/`, git-ignored; `$HOME/k1/storytour/winshots.py`) on Linux: story-4-3
  crashed (signal 11, `WidgetHandler::Tick` on a freed widget). A throwaway `WidgetHandler.cpp` logging every add, free
  and tick (`$HOME/k1/fz/w/`, linked as `$HOME/lt/checkw`) showed the cause: a journal popup carried by a `warp` into a
  cell whose arrival started a scene under it; the scene's reused choice menu kept stale links (ROM-matched handler)
  and a later free wrote through a freed widget. Repro: two cells (the Terminor inn, then EhudTower (7, 13)) from
  story-4; with the popup closed before the warp: no crash.
- U20 (`src/port/script.cpp`, `src/port/tools.cpp`, `include/port/tools.h`): `warp` and `place` fail at once under a
  popup, naming it; the tools refuse too. Scripts: `bug-b21`, `bug-b25` (close the popup before their warps),
  `no-return` (waits for the voyage question with `press-until popup 2`). The phase-C scripts close a popup before each
  warp and each shot.
- Linux: 392 checks; the repro now fails the warp instead of crashing; the recorded sounds unchanged (`fight`
  `59ef4ee3...`, `new-game` `6c1bc575...`, `pause` `4b679e3e...`, `late-skip` `43a3d402...`, `video-modes` `3ba54829...`,
  `menus` `966767d6...`). `bug-b21` and `bug-b25` pass; `no-return` stops after Stay: see U21.

## 2026-11-04: U21, the one-way warning's Stay survives a pause
- U20's `no-return` rewrite showed it: after Stay a text box opens; closing it with B brought back "asking (scene 1057)"
  without Alaron moving (the hold was "the spot checked again within 5 frames", and a pause stops the spot's checks).
- U21 (`src/port/no_return.cpp`, `include/port/no_return.h`, `src/world/VoxelFuncs.cpp`): `Port_NoReturnFrame` clears the
  Stay when a map frame sees the player outside the spot's circle (`header.size`) or the spot isn't in the current map;
  called at the start of `ProcessVoxelObjects` (a PORT line in the ROM-matched file; `build.sh` with the two files, then
  `--link`).
- Linux: 392 checks; `no-return` passed (log: Stay (scene 1057), placed off and back, asking, Go on); all 64 repo
  scripts passed; the six recorded sounds unchanged (`new-game` `6c1bc575...`, `pause` `4b679e3e...`, `late-skip`
  `43a3d402...`, `video-modes` `3ba54829...`, `fight` `59ef4ee3...`, `menus` `966767d6...`).
- Windows (2026-11-04, `5efa37a`): `no-return`, `bug-b21`, `bug-b25` and `trek-popup` passed.

## 2026-11-07: U36, BATTLE TEXT (Q38)
- New: `include/port/battle_text.h`, `src/port/battle_text.cpp`, `include/port/battle_text_lines.inc`, script
  `tools/port/scripts/battle-text.txt`. Setting row Q38 `battle-text` (`enhance.h` `PORT_ENH_BATTLE_TEXT`, before the
  GRAPHICS rows; a FORCE build). Hooks: `CombatEntity.cpp` (the three attacks, `STRTheifCheck`, the four prints and
  U13's unharmed), `Encounter.cpp` `copy_to_textbox_1`, `GameCombat.cpp` `CombatStateFunc_4`.
- The box measured: the combat box's log line ("combat box: 11 px" for one line, N5) and Font::GetHeight with the
  first face give 11 px a line, 3 lines in its 40. The game's "<target> loses N hit points" after a description
  didn't fit three lines with long names (Chaos Spellweaver: 44 px), so a hit ends "N damage." (the line names the
  target), and the numbers are "(62 vs 48)". At play time a line that doesn't fit is skipped.
- A resistance is named only when big (x0.67 or below, x1.33 or above): Alaron's starting gear resists blows x0.75,
  which named every hit on him at first (the script's log: "hit parts").
- The rolls: a throwaway log of every attack's chance and roll (`AMANN_K1_ROLLS`) in a natural fight (Wolf, Skeleton,
  Troll; 6 rounds): ORIGINAL and WITH NUMBERS the same 16 attacks, rolls and results, though the described lines hold
  state 4 longer.
- Linux: 401 checks (the battle text's two); 91 repo scripts pass (`battle-text` new: a forced miss, critical and
  hit, each found in the box; each line up 85-100 frames), the 32 `dialogue-shots-*` fail at their old lines; the six
  sounds unchanged (`new-game` `6c1bc575...`, `pause` `4b679e3e...`, `late-skip` `43a3d402...`, `video-modes`
  `3ba54829...`, `fight` `59ef4ee3...`, `menus` `966767d6...`).

## 2026-11-07: U35g, the walled open-air cells (B90)
- Ehud's Tower (3,9) (door `climbtop`), measured (throwaway `K1V` log): sky type 3 (outdoor; terrain 4), the view the
  camera's own, which the turn took to (20.7, 2.6, 15.1), 4 from the aim (24.6, 1.6, 14.0), outside the walls.
- The map lists' terrains (ROM, `data_placeholders.cpp` offsets; indoor terrains 6, 8, 9, 11, 13-16): 17 cells off the
  Overworld (and the battle maps) are outdoor: GwerniaCastle 3, MiscInteriors 2, Terminor 3, JundarInteriors 1,
  EhudTower 1, Ugarit 7.
- `Port_CameraViewPos` and `RenderZones`' near plane: `mapDatA != MAPA_Overworld` in place of "not the outdoor sky".
- Measured (probe `$HOME/k1/u35e/u35g.txt`: a turn there and back at Ehud (3,9), Terminor (7,3), Gwernia Castle
  (9,7), Ugarit (13,5), and on the Overworld (13,8)): no reversals, largest step 0.28 a frame; the view short of the
  walls in those cells; on the Overworld the view equal to the camera every frame.
- Linux: 399 checks; 90 repo scripts pass, the 32 `dialogue-shots-*` fail at their old lines; the six sounds
  unchanged (`new-game` `6c1bc575...`, `pause` `4b679e3e...`, `late-skip` `43a3d402...`, `video-modes`
  `3ba54829...`, `fight` `59ef4ee3...`, `menus` `966767d6...`).

## 2026-11-07: U35f, the indoor view without jitter (B89)
- Jeremy: in every smaller room the camera has jittered since U35b. Not seen in the tours: still shots. Measured
  (throwaway `K1V` log in `handleZoneEngineFrame`, every frame: view, aim, camera; `$HOME/k1/u35e/probe2.txt`: the
  tour's warps at Port Saiid (5,9), (7,1), (7,5), (1,5) and Terminor (1,5), the turn there and back, a walk along a
  wall): U35e: 5-64 reversals of the view's direction per segment, steps up to 3-5 a frame (the camera pulled in by
  `Port_CameraKeepInside`, pushed out by the game's follow, the hit point moving each frame; `CheckCollision` returns
  the first wall in cell order, not the nearest).
- `Port_CameraKeepInside` and `Port_CameraViewLift` gone (and their calls in `HeldCamera`, `Mode0`, `Mode1`): the
  camera moves as shipped. `Port_CameraViewPos(cam, delta, &view)` gives `SceneSetCameraLookAt` its point: indoors
  on the map, on the aim-camera line, 0.3 short of the nearest wall (`Port_CollisionNearest`, new in
  `MapCollision.cpp`: every shape, the smallest fraction), also of the nearest on the line turned +-12.5 and +-25
  degrees (a throwaway `K1R` log showed corners appearing on the line in one frame: a door jamb at 0.54), and not
  past the last point with floor within 3 below (0.2 steps); eased: 0.25 of the gap a frame in, 0.06 out, never past
  the camera line's own wall (+0.3); the lift (0 at 1.8, 1.3 at 0.6, by the eased ground distance) under the ceiling
  (`Port_CollisionNearest` up), eased 0.15 a frame. Outdoors, battles and off the map: the camera's own position.
- Measured after: no reversals of the view's direction (one in a segment where the game's camera itself turns back);
  the largest step 0.83 a frame (a pull-in easing), against 3-5 before.
- Linux: 399 checks; 90 repo scripts pass, the 32 `dialogue-shots-*` fail at their old lines; the six sounds
  unchanged (`new-game` `6c1bc575...`, `pause` `4b679e3e...`, `late-skip` `43a3d402...`, `video-modes`
  `3ba54829...`, `fight` `59ef4ee3...`, `menus` `966767d6...`).

## 2026-11-07: U35e, the indoor camera never left outside a wall (B89)
- The fourth tour (after U35d, `c94205b`; `v4-sheet-*`, pairs `v3v4-pairs.jpg`): the turned shots with black edges look
  as in v3 (Port Saiid (5,9), (7,1), (7,5); Terminor (1,5)); the arrival shots vary between runs (timing), so the
  sheets' black totals (93 tiles over 10 percent in v4, 76 in v3) say little.
- Measured (throwaway `K1CAM` log in `RenderZones` before `SceneSetCameraLookAt`, `AMANN_K1_CAMLOG`; a probe of the
  tour's warps, `$HOME/k1/u35e/probe.txt`): at the turned shots the camera 2-3 units beyond the wall behind the player
  (Port Saiid (7,1): wall z 1.07, aim z 1.74, camera z -2.21; the aim-to-camera line through the wall). The player
  0.6-0.7 from that wall: the hit plus 0.6 came within 0.6 of the aim, so the guard left the camera outside.
- `Port_CameraKeepInside`: margins 0.6, then 0.3 (each also its own least distance from the aim); after the tries,
  if the aim-to-camera line still crosses a wall, the last position that was clear (kept each frame), when it is
  still clear and 0.3 from the aim. Measured after: the five turned shots clear, 0.37-0.72 from the aim, the view lift
  1.0-1.2.
- Linux: 399 checks; 90 repo scripts pass, the 32 `dialogue-shots-*` fail at their old lines (three end a few dozen
  retraces apart: their walks); the six sounds unchanged (`new-game` `6c1bc575...`, `pause` `4b679e3e...`,
  `late-skip` `43a3d402...`, `video-modes` `3ba54829...`, `fight` `59ef4ee3...`, `menus` `966767d6...`).

## 2026-11-07: U35d, the indoor near plane (B89)
- The third camera tour (after U35c, `d5f075e`; `build/dev44/claude-view/camtour/v3-sheet-*`, pairs in
  `v2v3-pairs.jpg`): the close shots now look over the player's head, but the near-black area of the tiles barely moved
  (tiles over 10 percent black: 72 in v2, 76 in v3; 34 better, 41 worse): the lifted, wider view takes in side walls
  0.6-1.0 from the camera, nearer than the near plane (1.0), and they are clipped open onto the void.
- `RenderZones`: `Scene::SetNearFarPlanes` 0.2 (far `Port_DrawDistanceFar()`) when the game state is the map's and the
  sky isn't the outdoor one; dialogue keeps 0.1/125, everything else 1.0 as shipped. At 0.2 the near plane's half
  width (wide screen) stays under the 0.6 wall margin.
- Linux: 399 checks; 90 repo scripts pass, the 32 `dialogue-shots-*` fail at their old lines (the same as U35c's
  run, one by one; `freeze` differs only in its report's time); the six sounds unchanged (`new-game` `6c1bc575...`,
  `pause` `4b679e3e...`, `late-skip` `43a3d402...`, `video-modes` `3ba54829...`, `fight` `59ef4ee3...`, `menus`
  `966767d6...`).

## 2026-11-06: U35c, the indoor camera farther from walls, over the head when close (B89)
- The second camera tour (after U35b, `1d4edf1`): the turned camera inside every room; ~16 of 160 turned shots with a
  thin black edge (Port Saiid (5,7), (7,1), (7,9); Terminor (3,3), (3,9); JundarInteriors (7,3), (7,5); two in the
  Goblin Camp): the camera 0.3 from a wall, nearer than the near clip; and close shots (a wall at the player's back,
  most tour spots being doors) filled by Alaron's shoulders and head.
- `Port_CameraKeepInside`: 0.6 along the wall's normal (the 0.6 guard from the aim stays). It also sets the view's
  lift target from the camera's ground distance to its aim: 0 at 1.8 and beyond, rising to 1.3 at 0.6; 0 outdoors,
  in battle and off the map. `Port_CameraViewLift(cam, delta)`: eases a lift towards it (8 percent of the gap a frame
  at delta 1), capped by a ceiling above the camera (`CheckCollision` up from the camera, 0.3 under the hit), added
  to the camera's y in `SceneSetCameraLookAt` only. Measured (a throwaway log): Terminor (11,3), Port Saiid (7,3),
  Terminor (5,1): distances 0.7-1.6, targets 0.2-1.2, the lift following within a fifth of a second.
- Linux: 399 checks; 90 repo scripts pass, the 32 `dialogue-shots-*` fail at their old lines (compared one by one
  with U35's run); the camera tour runs; the six sounds unchanged (`new-game` `6c1bc575...`, `pause` `4b679e3e...`,
  `late-skip` `43a3d402...`, `video-modes` `3ba54829...`, `fight` `59ef4ee3...`, `menus` `966767d6...`).

## 2026-11-06: U35b, the indoor camera kept inside the room (B89)
- The camera tour's Windows shots (U35, `a9c374c`; contact sheets `build/dev44/claude-view/camtour/`): on arrival
  almost every room right; with the camera stick turned, many small rooms show the camera outside (Port Saiid's houses,
  Terminor's, the Goblin Camp; worst: Terminor (5, 1) black, (11, 3) the room seen through its wall). Ehud's Tower
  (3, 9) is black on arrival (its door's camera point; with the follow camera it is right after the turn).
- Measured (a throwaway `Port_Log` in `HeldCamera`, `$HOME/k1/q37/cammeasure.txt`: Terminor (11, 3), Port Saiid
  (7, 3), Terminor (5, 1)): camera mode 0 indoors (sky type 4 alone sets mode 1), the held distance 5.35 / 4.98 /
  5.67 against rooms 3-4 wide; `CheckCollision(aim, pos)` found the wall on most frames, but the held camera moves
  only `(dist - wall) / 8` closer a frame while the turn carries it on, and the follow modes test only the last step
  (`oldPos` to `pos`), so once outside it stayed outside.
- `Port_CameraKeepInside` (`src/engine/camera/Camera.cpp`): when the sky isn't the outdoor one and the game state is
  the map's, after `HeldCamera`'s wall step and at the ends of `Mode0` and `Mode1`: `CheckCollision(aim, pos, 0.25,
  ..., 0)` (all triangles: some interior walls carry 0x200, which the camera's own tests skip), the camera to the hit
  plus 0.3 along the wall's normal, again until clear (4 tries); not within 0.6 of the aim horizontally. Measured
  after: the camera 0.17-0.3 inside the walls, 0.64-2.1 from the aim in those rooms.
- The 0.6 guard: the first try put the camera on its aim when a wall touched the player's sphere: "SceneSetCameraLookAt:
  Focus, and Camera at same Spot!" in 19 repo scripts (bug-b10's Ugarit, the dialogue shot scripts, the shop and save
  tours).
- Linux: 399 checks; 90 repo scripts pass, the 32 `dialogue-shots-*` fail at their old lines (compared one by one
  with U35's run); the camera tour's six scripts run; the six sounds unchanged (`new-game` `6c1bc575...`, `pause`
  `4b679e3e...`, `late-skip` `43a3d402...`, `video-modes` `3ba54829...`, `fight` `59ef4ee3...`, `menus`
  `966767d6...`).

## 2026-11-06: U35, indoors the camera stays the player's
- Jeremy (playtesting): inside houses the camera moves by itself and fights the right stick; never outdoors.
- The camera objects (throwaway `AMANN_K1_CAMS`): 244 in the game, 211 indoors (GwerniaInteriors, MiscInteriors,
  Erromon's, Terminor's, Port Saiid's and Talewok's interiors, Ehud's Tower, the Goblin Camp...), 33 in the Overworld.
  Flags: 0xA001 (121 indoors: `CamOBJ_CopyPos`, `TrackOn`, `MoveCut`: the camera cut to a reference point, then aimed
  at the player), 0xA010 / 0xA004 (pans and swings to the point), 0x0300 (distance and pitch forced each frame, the
  rest point moved). Bits 0x4380: listed by the sections (`ProcessVoxelObjects`, within its size); 0x0380, size 200:
  triggered by floor triangles (`check_trigger`: `set_camera_voxel_pointer`, 60 frames, refreshed while standing).
  `processVoxelCamera` sets camera mode 2 (back to the mode before: no follow step that frame), copies the point on
  entry and the aim each frame: the stick's yaw (`Actor::Move`, `holdCamera`) never ran, and the next zone cut again.
- `src/port/pad.cpp` `Port_PadRoomCamerasOff`: game state 1, not `isDialougeMode()`, no script camera
  (`scriptcamera.counter1`), and more than 120 ticks (a second) since `Port_PadRoomCameraArrival` (`InitGameTrek`'s end,
  `TeleportPlayer`); `VoxelFuncs.cpp` and `ZoneEngine.cpp` skip the camera object then. Indoors the follow camera is
  mode 1 (2-4 units back, its wall checks), the camera stick and mouse turn it as outdoors.
- The arrival second: without it `dialogue-shots-overworld` stopped with "SceneSetCameraLookAt: Focus, and Camera at
  same Spot!" in Oriana's hut (MiscInteriors (5, 3)): after the goblin ambush the map entry puts the camera on the
  player (`GameCombat.cpp`: `cameraVec3` = `playerVec3`), and dialogue 914 starts at once; the room camera had moved
  it. With the second the script fails at its old lines only (it is a Windows shot script).
- Script `room-camera.txt` (Talewok's inn, JundarInteriors (3, 5): arrival, walk to the counter, the camera stick,
  walk along it; state dumps `room-camera-a`, `-b`). The camera tour (not in the repo): `build/dev44/camtour/scripts/
  camtour-1..6.txt` and `run-all.bat`: 160 interior cells with room cameras, each by the first door arriving there
  (5 have none: Erromon (2,12), (2,14), (2,15), (3,15), Terminor (13,5)), a shot on arrival (`cam-<region>-<x>-<y>-a`)
  and one after the camera stick held right 40 frames (`-b`); all six run on Linux.
- Linux: 399 checks; 90 repo scripts pass with `room-camera`, the 32 `dialogue-shots-*` fail at the same lines as
  before; the six sounds unchanged (`new-game` `6c1bc575...`, `pause` `4b679e3e...`, `late-skip` `43a3d402...`,
  `video-modes` `3ba54829...`, `fight` `59ef4ee3...`, `menus` `966767d6...`).

## 2026-11-06: U34, HUNT (Q37)
- Research (throwaway `$HOME/k1/allobjs.inc`: `AMANN_K1_CAMP`, `AMANN_K1_PARTIES`, `AMANN_K1_NAMES`): the camp ambush
  table, all 270 entries with the enemies' levels. Over the 13 terrains that can be ambushed, tier by tier, the
  average level: 0 1.3, 1 6.8, 2 12.2, 3 14.2, 4 15.8; the unused 5 1.5, 6 7.5, 7 11.2, 8 14.2, 9 19.0; the highest
  22 in both halves. So 5-9 are a second set (tier 5 the same Giant Bat and Giant Rat everywhere), not later tiers.
  The 658 placed battle parties reach 25-30 (the Chaos Majors, the Marquis; the Barrow averages 20.5). The story saves'
  parties: levels 1-8 (story-1) to 8-12 (story-6, Roog's Cave). The experience table (ROM 0xE3844): level 20 at
  1,435,000, 40 (the cap) at 11,070,000. An ambush picks its tier by the party's average level (above 5, 10, 15, 20).
- Camping only works where the terrain's risk is above 0 (`campMenuController`: "The party cannot camp here."), so
  HUNT is never offered where an ambush can't happen. A camp ambush sets `collisionByte` 2 (the party placed by
  `AmbushDamage`, the Ranger's roll) and `canFlee` false, and skips the rest; a camp without one heals half
  (`CampAmbushCheck`'s `CampHeal(true)`) and plays the camp scene (the campfire: a full heal, 8 hours).
- `src/port/hunt.cpp`: the label (`WidgetClipText` "HUNT", the month title's font, red as the pictures, pulsing when
  chosen) under CAMP, its right edge on CAMP's, JOURNAL moved down a line (17 below HUNT; the shipped gap was 19);
  Up / Down: CAMP, HUNT, JOURNAL (the `quest-guide` script presses Down twice for the journal now). First committed
  (`f7a8e98`) right of CAMP, where the scroll's rolled-up edge covered it (Windows shot `hunt-01`): moved
  (Jeremy, 2026-11-06: "I do want hunt to be underneath camp"). A on HUNT: refused where the party can't camp
  or before flag 5004 ("Too few to hunt yet."), else as CAMP with `sChosen`. `checking_camping_safety`: the hunt's
  battle (the terrain's row, the band, `RollD(1, 2)` for the twin; `collisionByte` 1, `canFlee` true, the combat
  state); `CombatStateFunc_12` marks a win; the battle's end logs it; on the first walking frame back
  (`GameTrek`, no fade, no widget) the camp state is set again and `checking_camping_safety` runs the rest:
  `CampHeal(true)`, `dialoug_ref_obj_func` (the camp scene). Log "hunt: ...".
- Script `hunt.txt`: refused before flag 5004; Godric and Rheda, the forest road (terrain 2): `roll 1` the game's
  tier 0 (Giant Rat, Goblin), won, the rest and the campfire (dialogue 6235); `roll 2` the twin tier 5 (Giant Bat,
  Giant Rat), fled from the battle's pause menu, no rest; refused in Gwernia's village (terrain 19).
- Linux: 399 checks (HUNT's tiers); 89 repo scripts pass with `hunt` (`menus` and `quest-guide` with the new label
  too), the 32 `dialogue-shots-*` as before; the six sounds unchanged (`new-game` `6c1bc575...`, `pause` `4b679e3e...`,
  `late-skip` `43a3d402...`, `video-modes` `3ba54829...`, `fight` `59ef4ee3...`, `menus` `966767d6...`).

## 2026-11-06: U33, CART TRAVEL (Q36)
- Choices (Jeremy): a carter and a cart outside every town; fares by distance, less the Merchant skill; about an hour
  for 4 cells; a town counts as reached by its story arrival flag (the quest guide's: Gwernia 63, Erromon 122, Talewok
  204, Port Saiid 250, Terminor 372, Ugarit 518). The cart: model 3246 (3248 from afar), the cart by the statue in
  Gwernia's village (Overworld (13, 7) object 56, size 30, reach 10 / 30, bits 0x43C0; 9 in the game; a first try took
  3281, GwerniaCastle (9, 7) object 49, which is a thin decoration);
  the carter: avatar 0204, the Male Commoner of 31 talking NPCs (the shopkeeper Jeremy showed, STAI01 in Gwernia's shop,
  wears his model 10160; a first try took 0231, which is the Mirari Male). Found with
  a throwaway object dump of every cell (`$HOME/k1/allobjs.inc`, `mkobjs.sh`: a copy of check_borg.cpp with it, put
  back after the build) and height maps around candidate spots (`AMANN_K1_SPOTS`).
- Scenery is drawn only from the map's section lists (`RenderVoxelScenesList`), which sit packed in the file and can't
  take another entry; talking NPCs aren't listed at all (their wanderers are). So: `convert_b9.cpp` lays the sections
  after room for `kPortMapSpareObjects` (4) more objects, the first spare's type `kPortMapRoomMark` (the count stays
  the ROM's); `Port_CartAddObjects` (from `Port_PatchMap`, the row on, a town cell's file) fills three: the cart (flag
  C = the arrival flag, bits 0x4300: shown once it is set), a wander node that leads to itself (where the carter
  stands; he turns to a close player as every standing NPC), and the carter (flag A the same, bits 0x0080; dialogue
  `kPortCartMarker` 0xCA27, his town in `globalLoot`). `Port_CartRender` (after the far scenery pass) draws each loaded
  cell's cart through `RenderVoxelScenesList` with a one-entry list. Heights from the cell's triangles at load.
- `monsterpary_func`: the carter opens a `WidgetChoiceDia` (the one-way warning's): "Where to?" with the gold (and
  "Merchant -n percent" under PRICE DETAILS), a line per other town reached ("Erromon: 100 gold, 3 hours"; grey when too
  dear: A there closes the box with the carter's "100 gold to Erromon, and not a coin less."), Stay; B closes.
  `Port_CartFrame` (each map frame) starts the chosen trip once the box is gone: the gold paid, the clock moved as at
  camp (`World::IncGameTime`: the world's time only, as `Lapse8Hours`), the party warped (the warp tool: a loaded
  game's arrival, with the fade) by the other carter. Fare: cells = the longer of the two distances between the cart
  cells, 10 gold each, less 5 percent per point of the best living member's Merchant (no Stamina paid: no haggle), at
  most 30; hours = cells / 4 rounded up. Log "cart travel: ...".
- Script `cart-travel.txt`: the six towns reached, Gwernia to Erromon (100 gold, 3 hours), Erromon to Ugarit at
  Merchant 3 (153 gold, 5 hours), Ugarit with 10 gold (every line grey, the carter's line, B), the Talewok, Port Saiid
  and Terminor carts, ORIGINAL (no carter); 10 screenshots on Windows.
- Linux: 398 checks (the fares; Gwernia's cell with the room after its 164 objects, and the three added with the row
  on); 88 repo scripts pass with `cart-travel`, the 32 `dialogue-shots-*` as before (the same as at U28 run for run);
  the six sounds unchanged (`new-game` `6c1bc575...`, `pause` `4b679e3e...`, `late-skip` `43a3d402...`,
  `video-modes` `3ba54829...`, `fight` `59ef4ee3...`, `menus` `966767d6...`).

## 2026-11-06: U32, GEAR COMPARE (Q35)
- The shipped panel (C-down held on an item; `WidgetItemDetail`, the party menu's lists and the shops'): the item's own
  numbers; only armour and shields add two "now (with)" lines at its foot (Armor Protection, Shield Defense).
- The row `PORT_ENH_GEAR_COMPARE` (`gear-compare`: ORIGINAL / SHOWN, help "AS SHIPPED: ARMOR AND SHIELDS ONLY" /
  "EVERY ITEM AGAINST WHAT IS WORN"; before DRAW DISTANCE: a FORCE build), 18 settings now.
- `src/port/gear_compare.cpp` `WidgetItemDetail::PortGearCompare(item, contentEnd, floor)`, called at the end of the
  weapon, armour and gear panels: the member is `PARTY->Members[gPartyPicker]` (the party menu's and the shop's chosen
  member). "With" = now - the piece the item replaces + the item, from what equipping adds (`ApplyEquipment`'s stat and
  skill changes; armour's Dexterity and Stealth, `EquipArmorOrShield`; gear's damage and protection, `EquipGear`): no
  copy of the member is equipped (a copy has no effects, B85's gap). The piece replaced: the weapon, the armour or
  shield, gear of the same type (rings add, two at most). Weapon lines: Damage, Base Hit, Weapon Skill (the class's).
  `Port_GearWhyNot`: the aspect, then `canEquipWeapon` ("Needs STR n", "No <class> skill", Niesen's "Only her own
  staff"), `NoSheildSkill`, `GearMinStatCheck` ("No free gear slot", "Needs INT n", "Needs STR n"), two rings worn.
  The list builds the panel on a copy of the row's item, so `WidgetInvShop::CDownFunc` passes the row's owner (its
  portrait, `gPortGearOwner`): "Worn by <name>", and the wearer isn't in "Also: ...". Lines laid out from the foot up
  (the armour panel: above its two lines); what doesn't fit between the item's lines and the foot is left out: the
  "also" line, then the stat changes, then the numbers (the last first); the equip line stays. Log "gear compare: ...".
- Script `gear-compare.txt`: Alaron and Godric, 13 rows (worn, Godric's, a too-heavy bow, a long panel (Ice
  Stiletto: Damage and the equip line fit), rings, an amulet, a helm, the Platemail, the Chaos Shield), Godric's view,
  ORIGINAL, and four lines of Becan's shop; 19 screenshots on Windows.
- Linux: 395 checks (the new row's texts within their limits); 84 repo scripts pass (with `enhance-options` and
  `game-settings`: the list has a line more), the 32 `dialogue-shots-*` as before; the six sounds unchanged.

## 2026-11-06: U31, a companion's potions end as he leaves (E13)
- Found in the save tour (B6: Godric's bench copy held a Dexterity Potion's +10 without the potion), confirmed by a
  throwaway (`$HOME/k1/dismiss/`): recruit Godric, `drink 1 100A`, `dismiss`, `recruit`: DEX 25 with no potion, still
  25 at 15:14 after 12:04 (past the three hours) and after a won battle; a save and load cleared it (the load builds
  the magic layer from the base), as did a load between the leaving and the rejoining. The cause: `RemoveAliveMember`
  calls `SaveEntity::BenchParty`, whose copy (`SaveEntity::Copy`) takes the stats with the bonus in them and no
  effects; on rejoining (`CopyMember`) nothing is left to take the bonus off. Only the five with a bench slot (Abrecan,
  Arturo, Becan, Godric, Keelin). Who it helped: the player (one potion, a bonus until the next load).
- `src/gameclasses/Party.cpp` `RemoveAliveMember`: `Entity::ClearAllPotionEffects` on the member before
  `BenchParty` (each potion reversed and freed, as when it runs out). Spell effects: none outlives a battle except the
  gear's, and the gear is stripped first.
- Script `dismiss-potion.txt`: Godric leaves and rejoins once (his gear to the pack), state dumped, a Dexterity Potion,
  leaves and rejoins: `state-compare` finds only the pack changed; on U28's build it fails on DEX 15 -> 25.
- Linux: 395 checks; 83 repo scripts pass, the 32 `dialogue-shots-*` as before; the save tour's B7 (members joined and
  dismissed) passes; the six sounds unchanged.

## 2026-11-06: U30, no button on a stick (B88)
- The handoff's leftover: the Controls page's listening (`Port_PadBindListen`, libultraship's
  `AddOrEditButtonMappingFromRawPress`) took any press, a stick's direction too. The default layout has none since S8
  (B35: the port makes the right stick's C buttons, `src/port/pad.cpp`: menus always, walking never, battle only with
  R3), but a player could bind one by hand: a C button on the right stick turned the camera and pressed C in battle
  (down opened the spells menu), a button on the left stick pressed it while walking.
- `port/pad_bind.cpp`: a binding whose mapping id names a stick axis (`-SDLA0-` to `-SDLA3-`: left x, left y, right x,
  right y) is undone at once and the page keeps listening ("pad: a stick can't be bound to a button (axis N): still
  listening"); the triggers (axes 4, 5) stay bindable (LT is Z by default).
- `port/main.cpp` `MigratePadLayout`: layout 5. A layout 3 or 4 config loses every button mapping on a stick axis (the
  player's other rebinds kept); a button left with no pad mapping gets its default pad button back; logged per button.
  A layout 3 config gets the layout 4 step first, as before; older configs are reset to the defaults, as before.
- Windows-only files: `build.sh --syntax` passes (main, debug window, draw, pad_bind). The Linux check doesn't build
  them: 395 checks, unchanged. Windows by hand: Controls, C-down, push the right stick (nothing bound, still listening),
  a button (bound); the left stick the same; LT binds.

## 2026-11-07: M5, the mods' load order
- `include/port/mods.h`, `src/port/mods.cpp`: `Port_ModLoadOrder(folder, &missing)` (std::filesystem; the sort and the
  name match lower-cased), `kPortModOrderFile`, `Port_ModNextOrder`, `Port_ModMove(file, delta)` (writes the file with
  a two-line `#` header and every mod; logs), `Port_ModOrderChanged`; `Port_Mod` gains `file` and `opened`;
  `Port_SetMods` fills `file` from the path and starts the next order as the loaded one; the summary's lines numbered,
  "COULD NOT BE OPENED" for a file libultraship didn't open.
- `port/main.cpp`: `StartLibultraship` passes each mod file to `archivePaths` (libultraship's `GetArchiveListInPaths`
  takes a regular file as is; a folder it lists with `directory_iterator`, no set order, and a folder with no archive
  becomes a folder archive). `LogMods(resources, folder, order, missing)` matches each file to its archive by path.
- `port/debug_window.cpp`: Up / Down (`ImGui::SmallButton`, `BeginDisabled` at the ends), the position, the next
  start's order when changed; `<algorithm>` included.
- `port/check_data.cpp` `CheckModOrder` (called from `CheckModList`): a folder under the temp folder with `b.o2r`,
  `A.O2R`, `d.o2r`, `c.zip`, `notes.txt` and a folder `e.o2r`; a CRLF `load-order.txt`; removed after.
- Linux: 412 checks; `--syntax` ok for main.cpp and debug_window.cpp; the six recorded sounds unchanged.

## 2026-11-07: U37, the L and R button icons
- `src/ui/Font.cpp`: `SetupBorg8` (the original, matching) followed by `PortWidenBlankCells` (a template on the pixel
  type: 32 and 16-bit sheets keep the original's key from the next cell's first pixel, 8-bit its own last top-row
  pixel; 4-bit sheets untouched: no font uses one). Only a cell measured 0 or past its width is re-measured.
- `include/ui/font.h`: `extern bool gPortFontTopRowOnly`; the notes on 0x88 / 0x89 corrected.
- `port/check_borg.cpp` CheckFontFaces measures each face twice (the original's way, then the port's), lists the cells
  that changed and checks only blank ones did; face 0's L and R cells (from `textIndexies`) 0 -> 11. Includes
  `unkStructs.h`.
- Throwaways (`$HOME/k1/fontdump`, `lrtext`, `lrdlg`, `lrjrn`): the cells drawn as text; the string tables, the
  journal and the dialogue files scanned for button characters: no L or R anywhere.
- Linux: 409 checks. No text uses the two cells, so nothing drawn changes (sounds not affected).

## 2026-11-07: M4, the loaded mods listed (F2, the log, the reports)
- Planned with Jeremy (editor round E8, last task): mods stay always on; the list is for organization and debugging.
- `src/port/mods.cpp` keeps plain data only (no libultraship types): `Port_Mod` (path, manifest fields, ROM SHA-1,
  editor, files, loaded so far), `Port_ModConflict` (a Borg file in two or more mods, and the one used). `Port_ModBorgFile`
  counts a load against the mod whose archive gave the file.
- `port/main.cpp` `LogMods`: an archive's `ListFiles()` parsed as `borg/<n>.b<t>`; "used" is
  `GetArchiveFromFile(path)` being this archive (libultraship: the last archive added wins); `amann/mod.json` read
  with nlohmann. The summary goes to the log: `mods: N in folder`, a line per mod (`; MADE FOR ANOTHER ROM` when the
  SHA-1 differs) and a line per conflict.
- `port/debug_window.cpp`: F2 > Mods (N). `src/port/report.cpp`: the state report adds the summary.
- `port/check_data.cpp` `CheckModList` (5 checks, built from fake lists: no mod file is needed).
- Linux: 406 checks; 91 scripts passed (the `dialogue-shots-*` are Windows shot scripts, as always); the six recorded
  sounds unchanged.

## 2026-11-06: U29, the save tour's three findings fixed (B85-B87)
- **B85 (SV-02): a potion drunk on the map is kept by a save.** `QuestData::Save` writes each member from the copy
  `SaveEntity::BenchParty` has just made (the ROM's way, kept for the sheet), but `SaveEntity::Copy` copies no effects:
  the ROM's save always wrote empty effect slots. `Port_SaveSheetEffects` (`src/save/SaveParty.cpp`, declared in
  `include/save/savefiles.h`) writes the same bits with the effects from the member himself; an effect with no end
  (the gear's own: the boots' Haste) is left out, as the gear makes it again on load (U13 drops a saved copy anyway).
  No format change.
- **B86 (SV-01): the wind is kept.** Save layout version 3 (`include/port/save_layout.h` `PORT_SAVE_LAYOUT_U29`; a
  version 2 save is now read as 2 and logged) adds, after the enhancements' settings: the wind byte (2 bits). Loading is
  not enough on its own: after a load the clock's jump back can make the first tick re-roll the weather, which is why
  the game applies the saved weather again once the map is back (`QuestData::SetWeather`, `LoadedGameSaveFlag`); the
  wind goes with it (`Port_SaveExtraWeatherAgain`). An older save takes the wind from its weather as the roll pairs
  them (rain or snow: a storm; fog alone: fog). Found on the way: the library route passed by luck (no re-roll); the
  menu routes showed it.
- **B87 (SV-03): the party's spell lists keep their order.** Layout 3 also keeps each party member's list (6 bits a
  count, 6 a spell's place in the spell table), written only where it fits the stream's 15,872 bits with room for the
  counts after it (logged otherwise); the load reorders the list the school-by-school load built. Benched characters
  still load in the save's order (their slot is a mirror while they are in the party).
- `src/port/save_extra.cpp`, `include/port/save_extra.h` new; `src/save/QuestData.cpp` (Save, Load, SetWeather),
  `src/save/SaveParty.cpp`, `include/save/savefiles.h`, `src/port/save_layout.cpp`, `include/port/save_layout.h`.
- Tools: `state-compare` allows an effect's timer to come back up to two in-game minutes lower (the save's step) plus
  the clock's run; the party's spell-order allowance is gone (the bench keeps one); a bench slot whose character is in
  the party is dumped as a mirror (it holds the member's buffs, which a load rebuilds without: the next save writes it
  again from him); an empty spell book always has its order line.
- Data check 395: a member with Boots of Speed and a Strength Potion saved through a bench copy: the ROM's way keeps 0
  potions, U29's 1 with STR as live, the boots' Haste once from the gear.
- Script `save-fixes.txt`: Lightning then Fireball, a Strength Potion drunk, saved through the Save page in a new game's
  storm wind with no rain; the state changed (fog, among others) and the save loaded from the Load page:
  `state-compare` with nothing ignored. On U28's build it fails on exactly the three (wind storm -> fog, the potion and
  its STR gone, Fireball first). `save-tour-tools` and `save-tour-keep-2` ignore nothing now.
- Linux: 395 checks; the save tour again with nothing ignored: 30 scripts (`$HOME/k1/savetour/A`, `B`; B6 teaches
  Godric spells of his own school: the `spell` tool can teach any, the trainers and scrolls only the member's school)
  and the three Windows scripts pass; 82 repo scripts pass, the 32 `dialogue-shots-*` fail as before; the six sounds
  unchanged (`new-game` `6c1bc575...`, `pause` `4b679e3e...`, `late-skip` `43a3d402...`, `video-modes` `3ba54829...`,
  `fight` `59ef4ee3...`, `menus` `966767d6...`).

## 2026-11-06: U28, the save round-trip tour's tools (tools only; no game change)
- The tour (`claude/SAVE_TOUR_PLAN.md`, sweep 8): the live game dumped before a save and compared after the load, on
  Linux: the six story saves and nine odd moments (mid-talk, a shop buy and two lessons, a full pack of 128 kinds,
  night with snow, fog and rain, Ugarit at night, after a battle, spells and charges, members joined and dismissed),
  each by four routes: the save library, the pause menu's Save and Load pages, the autosave and its page, and a fresh
  process (the title's Continue, the Load page, the library): 30 scripts, every compare passed but for the ROM's own
  three (below). `save-test` passes at every one.
- Findings (the ROM's own save code; for Jeremy): **SV-01** the weather's wind byte (clear / fog / storm, read by a
  ranged attack's penalty) isn't saved: after a load it is what the game had before (clear in a fresh process);
  **SV-02** potions drunk on the map (Strength, Dexterity, Defence, Clarity, Charisma, Stealth: three hours) are lost
  by any save and load: the save writes the bench copies (`SaveEntity::BenchParty`), and `SaveEntity::Copy` copies no
  effects, so `SaveCharSheetEffects` always writes none; **SV-03** a load rebuilds each member's spell list school by
  school: the spells and ranks are kept, the menu's order isn't (the learned order).
- Not found (checked): the stale weather of a save after a shop, a trainer or a battle's results (they take the
  snapshot too: the Save page's weather was fresh every time); the thousandths of the weather (0.37, 0.613, 0.777, a
  thunder 0.388 came back exact).
- Tools (`src/port/state_dump.cpp`, `include/port/state_dump.h` new; `script.cpp`, `tools.cpp`, `tools.h`,
  `contpak.cpp/.h`, `autosave.cpp/.h`, `save_roundtrip.cpp`, `script.h`): `state-dump <name>` (position, clock,
  weather, settings, party and order, each member and the bench: EXP, stats, skills, gear with charges and stat
  changes, spells by ID and the list's order, spell and potion effects; the pack slot by slot, gold, every flag and
  computed flag set, the minimap, the voxel chart), `state-compare <name> [ignore <prefix>...]` (allowed: play time and
  the clock running on, never back nor faster than the frames; the calendar flags where the date or part of the day
  moved; the camera; the ground snap; the weather's thousandths; the journal flag the load clears), `pak keep [new]`
  (`Port_ContPakUseKept`: `saves/script-keep-pak-1.mpk` and `script-keep-autosave-pak.mpk`), `autosave due`
  (`Port_AutosaveDue`), `drink <member> <hex>`; `save-as` refuses mid-talk; `save-as` and `save-test` take the weather's
  copy fresh (`TakeSnapshot`; `save-test` holds it for both saves: the picture is compared).
- Scripts: `save-tour-tools.txt` (the round trip with potions and a dirtied state, the mid-talk refusals),
  `save-tour-keep-1.txt` then `save-tour-keep-2.txt` (a fresh process loads the first's save from Continue).
- Windows (Jeremy, 2026-11-06, `6a6a012`): 394 checks; `build/dev44/savetour/run-all.bat` (`savetour-1..3`, generated,
  not in the repo): story-3 and story-6 through the Save and Load pages, the party / spells / wands / full pack and the
  autosave, then a fresh process's Continue and Load page: all passed with Linux's allowed differences (the wind byte,
  the spell list's order). 11 shots `build/dev44/screens/savetour-*.png` reviewed: the pages, their pictures, play
  times and portraits as saved; the title offers Continue. One shot artefact (`savetour-06`): the autosave's picture holds
  a small copy of the Load page shown just before: under `turbo 8` most frames aren't drawn and the read-back copy is
  stale (the shop tour's artefact); at normal speed every frame is drawn.
- Linux: 394 checks; 81 repo scripts pass, the 32 `dialogue-shots-*` fail as at HEAD, line for line (Windows shot
  scripts); the six recorded sounds unchanged (`sha1sum`: `new-game` `6c1bc575...`, `pause` `4b679e3e...`,
  `late-skip` `43a3d402...`, `video-modes` `3ba54829...`, `fight` `59ef4ee3...`, `menus` `966767d6...`).

## 2026-11-06: U27, the shop and trainer tour (tools only; no game change)
- The tour (`claude/SHOP_TOUR_PLAN.md`): every shop and trainer line of the 70 placements (232 + 232) opened by
  script from its NPC on Linux, 464 runs + the edge cases at Becan's: the list shown equals the data's stock (count > 0;
  a shop's stock is unlimited by design), every price equals (u16)(marked x barter + marked) and every sale
  (u16)(price x (1 - barter) x 0.5), a buy, a sale, the 0-gold refusal, a full stack (99), a full pack (128 kinds),
  Trahern's Sword, the tired haggle, Merchant 0/4/8; each trainer's lists equal its entity record (skills, weapons,
  shield, spells), a lesson trained and refused at the teacher's level or the Wizard rank. **No port bug.** Settled:
  the Jundar hermit (1236, avatar 0x140D, a dialogue-entity ID) trains with STUG02's record (`GETINDEX` of that ID is
  its place in `DialougEntList`, read into `gEntityDB->entities[]`: the ROM's way; REIMAGINE); Becan's 255 skills are
  hidden (`capSkillBaseMax`); Ugarit's 1204 keepers and Terminor's STTE10 spots show only at night (flags 5283 / 5284
  follow the clock: `time 23`; the dialogue tour had 1204 as unstartable).
- Tools (`src/port/tools.cpp`, `script.cpp`, `include/port/tools.h`): `shop-log`, `trainer-log` (every line with the
  game's own prices, the keeper, the barter value, the PRICE DETAILS note), `buy <k>`, `sell <k>|item <hex>|bought`,
  `train spells|skills <k>` (the real menu driven by button presses, a popup's text quoted and closed), conditions
  `shop`, `trainer`, `menujob`; `dialogue <n> at <object> line <line>` (a map talk moved to its line; a scene still waits
  for the conversation state). Script `shop-tour-tools.txt` (Becan's shop and trainer: a buy, an equipped-item refusal,
  a sale, a lesson).
- Lessons: a scene restarted from its object after it played (963) crashes in `AllocScriptCamera` (a tool-only path:
  flag 131 hides the object); a placement's spot can lie outside its cell (Erromon (2,14) STEU02 at z 33.9).
- Linux: 394 checks; the six recorded sounds unchanged (`sha1sum` of the WAV files: `new-game` `6c1bc575...`, `pause`
  `4b679e3e...`, `late-skip` `43a3d402...`, `video-modes` `3ba54829...`, `fight` `59ef4ee3...`, `menus` `966767d6...`).
  (Corrected 2026-11-06: this entry first listed other hashes taken from the log's "audio dump ... SHA-1" line, which
  hashes the PCM samples only, without the WAV header; the standing list is the files' `sha1sum`. Both agree run to
  run; compare like with like.)
- **The sound SHA-1s settled (2026-11-06):** the old six (new-game `6c1bc575...` and the rest) were last measured at
  U21 (`5efa37a`, 2026-11-04); U25 and U26 said "unchanged" without hashes. U21's own tree, built in this session
  (`git archive` into `$HOME/k1/u21`, the repo's libultraship linked in, 392 checks), gives `pause` `b358b4e9...`
  too, and a script run twice gives the same hash: **the hashes are a property of the Linux build environment**
  (the session's g++ 11.4.0 and whatever the earlier sessions had; the ROM is the same, `f80e135e...`), not of any
  commit since U21. The six above are the list to compare against from now on, as long as the toolchain stays;
  a new set that appears together with a new toolchain means nothing, a change in one script's hash alone does.
- Windows (2026-11-06, Jeremy, `ace70b7`): `build/dev44/shoptour/run-all.bat` (127 runs, not in the repo): all 9 scripts
  passed, 259 screenshots (`screens/shop-*`, `train-*`, `edge-*`; contact sheets `claude-view/shoptour/`), the buys,
  sales, refusals and lessons the same as on Linux run for run. The pages draw whole (names, values, the 65,535 cap,
  the 128-kind pack's scroll arrow, the price notes). Two shots carry a faded copy of the previous trainer page behind
  the shop: under `turbo 4` the port skips drawing most frames, so the kept copy of one frame buffer can be a run old
  when the pause background reads it back; at normal speed every frame is drawn (a shot-script matter: `turbo 1` first).

## 2026-11-05: U26, the dialogue tour (tools, the line log, four fixes)
- The tour (`claude/DIALOGUE_TOUR_PLAN.md`): generators over the dialogue dump wrote 3,324 scripts for the 422 placed
  dialogues (every answer at least once; then party, skills, gold, items and flags chosen from the checks met); on
  Linux a run is 1-5 s. 90% of the placed dialogues' lines ran. Four crashes, all fixed with Jeremy's OK.
- Tools (`src/port/tools.cpp`, `script.cpp`, `include/port/tools.h`): condition `answers`, `expect line <n>`,
  `answer <k>` (drives the box's list by its highlight: the first version pressed down blind and 30% of picks were
  wrong), `dialogue <n> at <object>`, `flag <n> on` for a computed flag (`FlagSolve`: the flags its rule reads, set so
  the rule gives the value). `src/dialogue/DialogNode.cpp` logs every line a conversation reaches and every line it
  shows (`dialogue <data ID> line <n>`); `DialogueMode.cpp` logs the data ID at a start; the dump (`port/check_borg.cpp`,
  `AMANN_DUMP_DIALOGUE`) prints each dialogue's data ID and scene kind.
- Fixes: `src/world/ObjectJumpTables.cpp` `monsterpary_func` (DL-01), `src/port/map_patch.cpp` map 4731 object 2
  (DL-02, check "placeholder scene": 394), `src/dialogue/DialogueActors.cpp` `DialogCallbackC` (DL-03),
  `src/engine/camera/CameraVoxel.cpp` `AllocScriptCamera` (DL-04); see PORT_PLAN U26.
- Scripts: `dialogue-tour-tools.txt`; `dialogue-shots-<region>.txt` (19: a Windows screenshot of each placed dialogue's
  first box) and `dialogue-shots-again-<region>.txt` (16: the retakes). For the shots: condition `box` (1 while a text
  box is up, 0 before one, -1 none) and `answer last` (the last option: closes a book whose option count depends on the
  Loremaster level). The spreadsheet of every line: `out/Aidyn dialogue.xlsx` (not in the repo: `out/` is ignored).
- Windows (2026-11-06, Jeremy): 419 dialogues shot over eleven passes (`build/dev44/screens/dlg*-<n>.png`, contact sheets
  `claude-view/dlgf/`); no port fault in the frames; 19 shipped cameras inside geometry and the second "isn't BORGED
  yet" placeholder (1327) go to REIMAGINE R21 and the watch list (W09); two access violations inside libultraship's
  `Context::Tick` (a freed tickable, 0xDDDD...; `crashes/2026-11-05-192351`, `2026-11-06-111407`), reruns passed: W08.
- 2026-11-06, after the commit (U26a): `answer <k>|last` pending at a text line (a book's title still up at the shot) now
  presses A every 12 frames to read on to the node, as a player does (`src/port/tools.cpp`); before, the wait ran out
  and the press-through re-entered the book's first chapter for ever (a book's contents come back after each chapter),
  so the nine dialogues after Ugarit's 1211 showed its page. The generator gives `answer last` to every book
  (1209's node is at line 17). Linux: the Ugarit script runs all twelve; 394 checks.
- Linux: 394 checks; the six recorded sounds unchanged.

## 2026-11-05: U25, the spell tour's fixes (Escape, Wraith Touch, the Detect phases, god)
- Found by the spell tour (`claude/SPELL_TOUR_PLAN.md`: every spell cast at levels 1 and 10 by script, every item used,
  the R32 numbers, 103 Windows screenshots). Three stops in the game as shipped and one tool gap.
- `src/combat/GameCombat.cpp`: `CombatStateFunc_2` ends a fled caster's turn (`EndTurnAfterWait`) and sends a fled
  target on to state 4; `FinishAttack` takes a fled target as finished (no actor to wait for). Escape at level 10 takes
  several party members at once (the first freed before the others are reached): both paths are needed.
- `src/borg/Scene.cpp`: `SceneGetLocatorPos` / `SceneGetLocatorMtx` return false for an undefined locator (the ROM
  crashed; the particle callback and `Actor.cpp` already handle false). `src/ui/Sundial.cpp`: the toggles guard NULL.
  `src/combat/CombatEntity.cpp`: `TryCheatDeath` returns for a god-protected member (`port/tools.h` included).
- `port/check_data.cpp`: the spell list prints each spell's special (1 true name, 2 heavy, 3 solar target, 4 lunar).
- Linux: 393 checks; `spell-escape`, `spell-wraith-touch`, `spell-detect-phase`, `spell-tour-tools`, the five
  `spell-tour-<school>`, `battle-tour-tools`, `item-details`, `hold-spell` passed; the six recorded sounds unchanged.

## 2026-11-23: T0c from Eternal Chaos, each game its own mods (and mods matched on Windows)
- Brought over by hand from Eternal Chaos `42c0094`, `0aefd92`, `2fc28a1` (its patch applied with offsets, then turned
  round: `kPortModGame` "ship-of-amann"; see `docs/PORT_PLAN.md`, "Brought over from Eternal Chaos").
- `include/port/mods.h`, `src/port/mods.cpp`: `Port_Mod::game` (`amann/mod.json` "made_for"), `kPortModGame`,
  `Port_ModGameId` / `Port_ModGameName` / `Port_ModForThisGame`; another game's mod is in no conflict and its summary
  line reads "MADE FOR <game>, NOT LOADED (<kinds>)". A mod without the field is Ship Of Amann's.
- `port/main.cpp` `LogMods`: `FindModArchive` (the same path, else case and slashes folded, else the file name; logs
  libultraship's archives when none matches): M4's `std::filesystem::path` equality failed on Windows (Eternal Chaos,
  2026-11-08). Another game's archive is taken back out (`ArchiveManager::RemoveArchive`, which rebuilds the file
  table) before the game reads a file; the kept mods' files are marked again by which archive serves them, matched with
  `FindModArchive` too (Eternal Chaos compares paths there: the same Windows slip, not yet seen).
  `port/debug_window.cpp`: F2 > Mods lists another game's mod in red, "Made for Eternal Chaos, not loaded".
- `port/check_data.cpp` `CheckModList`: three mods (one without "made_for", one "Ship-Of-Amann", one Eternal Chaos's):
  the first two load and compete, the third is listed as not loaded (1 new check).
- Linux (2026-11-23, objects in `/tmp/soa`: the session disk was full): 413 passed. The scripts run without mods
  (unchanged). Windows: a mod made for Eternal Chaos in `build/dev44/mods` is listed as not loaded; Ship Of Amann's
  load as before.

## 2026-11-23: M23 from Eternal Chaos, F11's report keeps the moment
- Brought over by hand from Eternal Chaos `670c152` (`docs/PORT_PLAN.md`, "Brought over from Eternal Chaos"): its patch
  applied with offsets where the files matched; `src/port/report.cpp`'s `Port_ReportTakePending` merged by hand with
  Q46b's on-screen note (the flags and the save are written after the screenshot is asked for, only when the folder was
  made); `port/main.cpp` (`--load-save`) and `port/debug_window.cpp` (the note box, Report) by hand.
- Left out: Eternal Chaos's move of libultraship's full-screen key to F3 (Q46a: Alt+Enter here, F11 never switched
  the window); `flags.txt` names `include/game/Flagindecies.h` (Eternal Chaos's `docs/FLAGS.md` is its own).
- `include/port/tools.h` includes `<string>` (Eternal Chaos's has it; `Port_ToolsSetFlagsText` returns one, and
  `src/world/Wander.cpp` didn't compile without it).
- Fixed on the way: `load <name>` read one word, so `--load-save <a save.sav path with spaces>` (the lead-in line
  `load <path>`) failed; `load` now takes the rest of the line (`src/port/script.cpp`). Eternal Chaos has the slip.
- Ship Of Amann's own: Q46b opens the reports folder at the quit when a report was written; a script's `report` line
  (new here) doesn't count for that (`port/main.cpp`: not after a `--script` run).
- Windows (Jeremy, 2026-11-23): `--load-save` went to the newest autosave. The log: `continue: loaded the autosaves'
  note 3`, then `start-game`'s waits failed one by one (title 2, 12, 6; game 14, 12) while its presses went on at
  turbo 8. The lead-in ran on the player's own paks, and with saves on them the title's first choice is CONTINUE;
  `start-game` presses through the empty pak's title (every script runs on an empty pak). Now `--load-save` uses the
  scripts' throwaway paks, as `--play-here` does (`port/main.cpp`); its saves don't reach the player's pak, which
  suits a save from another player's game too. Eternal Chaos has the same slip. The same run was given a report's
  `flags.txt` for its save (`no such save (...flags.txt.sav)` in the log only): a missing save is now a box before
  the game starts.
- Linux: 413 checks; `report-save` passed (the report's folder: `flags.txt` 113 lines, `report.txt`'s note and "the
  save" section, `save.sav`); a throwaway script loading a `save.sav` from a folder with spaces passed; `bug-b01`,
  `bug-b17`, `bug-b23`, `bug-b24`, `save-tour-tools`, `tools-encounter`, `tools-save-warp` (the scripts using `load`,
  `save-as` or `report`) passed.

## 2026-11-23: the test tools from Eternal Chaos (M16, M17, M18, M20, M25, --try)
- Brought over by hand (`docs/PORT_PLAN.md`, "Brought over from Eternal Chaos"). Copied whole, with this game's exe
  name and title in their texts: `include/port/story.h`, `src/port/story.cpp`, `include/port/check_all.h`,
  `src/port/check_all.cpp`, `include/port/record_steps.h`, `src/port/record_steps.cpp` (as at `58463ff`: Eternal
  Chaos's M24 later marked its texts for its text table, which isn't here), `tools/port/story/main.txt` and
  `profiles.txt`, `tools/port/scripts/record-steps.txt`, `check-everything.bat`; M25's patch to
  `include/port/screenshot.h` and `src/port/screenshot.cpp` applied whole. Put in by hand: `src/port/script.cpp` (the
  `story-*` lines and their expansion, `record-steps`, a failed lead-in told in a box, the changed shots counted at a
  script's end), `port/main.cpp` (`--story-run`, `--story-point`, `--record-steps`, `--check-everything` with
  `RunSelf` and `ExePath`, `--approve-screens`, `--try`), `src/port/tools.cpp` (`Port_ToolsSavePath`, the recorder's
  warp, `Port_ToolsDialogueHighlight`), `src/port/watchdog.cpp` (`Port_ProblemBox`), `port/debug_window.cpp` (F4),
  M20's hooks (`Controller.cpp`, `GameTrek.cpp`, `ObjectJumpTables.cpp`), `port/check_data.cpp`
  (`CheckScreenshotCompare`), `tools/port/linux_check/main.cpp` (the folders, `--check-everything`), `.gitattributes`.
- Ship Of Amann's own: `tools/port/check/everything.txt` (every repo script that passes on Linux, 93; the five
  sounds below), `tools/port/try/example.txt` (Eternal Chaos's `merge.txt` tries its own gameplay), the three docs.
  Q46b's crash box (and the report's folder opened) is left out of a `--script` run (`sScriptRun`, `port/main.cpp`):
  nobody may be there to press OK, and check everything's run would wait for its timeout (half an hour); the report,
  the log and the exit code still say it, as the freeze watchdog's box already does in scripts.
- The sounds (`sha1sum`, Linux, this session): new-game `6c1bc575...`, pause `4b679e3e...`, late-skip `43a3d402...`,
  video-modes `3ba54829...`, fight `59ef4ee3...` (the standing ones), menus `9157bd01...` (the build before these
  changes gives the same; the last value in this log, `966767d6...`, is older). menus isn't on the check's list: it
  differs between Windows and Linux.
- Checked (Linux, objects in `/tmp/soa2`: the session disk was full): 417 checks (4 new); `--syntax` ok (main,
  debug window, draw, pad); all 93 repo scripts pass (the 91 older ones also pass on the build before these changes;
  the seven recorded sounds the same on both); the story run (M01-M03: 221 s of game time, 294 s `slow`, 4 s on the
  clock); a story point with the example profile (its gold and flags); `record-steps` (its step written);
  `tools/port/try/example.txt` run as a script; check everything with a throwaway list (all rows; the data check
  from another working folder; a missing script, a sound from an earlier run and a wrong SHA-1 each FAILED and said
  why) and the real list read (100 rows). Not tried on Windows yet: the runs started by the exe (SDL's processes),
  F4, `--try`, `--approve-screens`.
- Windows (Jeremy, 2026-11-23): the fast story run failed at M02 (`press-until game 1 A`: "game never became 1 (it is
  12)", 123.7 s). Between the goblin battle and Oriana's talk the game is on the map (state 1) for 5 retraces; the
  program's turbo loop (T1) stepped the script after each retrace but with the state read at the frame's start, so
  at turbo 16 a state that short was never seen; the Linux check reads the state each retrace, so it passed. Shown
  on Linux with a throwaway copy of the check stepping as the program does (`/tmp/soa2/k1/turbo`): the same failure
  at 123.7 s; with the state read each retrace, the run passes (221 s, the same flags). `port/main.cpp`: the turbo
  loop reads the state before each script step. Older than M17 (every turbo script ran so; the states they wait for
  last longer); Eternal Chaos has the same loop.

## 2026-11-23: the test audit's items 1-3 (TA1-TA3)
- TA1: `src/world/globals/ZoneEngine.cpp` (`static_assert`), `port/check_data.cpp` (`CheckAuditFixes`: B39, B55,
  B56, B69; includes `gameclasses/party.h` and `globals.h`), `src/port/tools.cpp` / `include/port/tools.h`
  (`Port_ToolsPopupText`), `src/port/script.cpp` / `include/port/script.h` (`expect popup-text`, sharing `expect
  text`'s code), scripts `bug-b59`, `bug-b61`, `bug-b62`. The data checks put back what they borrow: `PARTY`,
  `gCombatP`, the combat actors, `gGlobals.CommonStrings` (B69 loads the common strings for its messages; B55 loads
  the combat strings into its made-up fight, as `Encounter.cpp` does), the Shadow merge's flag. The Fire Elemental's
  row: physical x0, fire x0 (the entity table's resistances, listed once in a throwaway run).
- TA2: the 35 `tools/port/scripts/dialogue-shots-*.txt` moved to `tools/port/tours/dialogue-shots/` (no other change;
  nothing named their path); `CheckEverythingLists` (`port/check_data.cpp`). `tools/port/scripts/guide-o19.txt` (the
  quest guide's O19, written alongside) is put on the list: the new check found it missing.
- TA3: `tools/port/check/quick.txt`, `src/port/check_all.cpp` / `include/port/check_all.h` (the list's name),
  `port/main.cpp` (`--check-everything [<list>]`), `tools/port/linux_check/main.cpp`, `check-everything.bat` (`quick`),
  `docs/CHECK_EVERYTHING.md`.
- Checked (Linux, objects in `/tmp/soa`): 423 checks (6 new); `--syntax` ok (main, debug window, draw, pad); all 97
  scripts in `tools/port/scripts` pass; check everything with the quick list (35 rows: the data check, 29 scripts, the
  five sounds, all ok in 65 s) and a throwaway list of three (its head "(the mini list)"); the lists' check with a
  wrong name and a changed SHA-1 in copies of the lists (both FAILED and said what). Without the fixes (the fixes taken
  back in copies of `ShadowMerge.cpp`, `CombatEntity.cpp`, `Entity.cpp`, `Barter.cpp`, `TrapMenu.cpp`, `Party.cpp`,
  linked into a throwaway check): the four data checks FAILED (Shield 3 -> 3; the flasks took 10 each; freed at the
  first hold's end; the herb used while too tired), `bug-b59` FAILED (no "is unharmed"), `bug-b61` FAILED (sold for
  750: no sword, 1,750 gold), `bug-b62` FAILED ("Alaron took 8 damage!"); the ROM's 25-entry table stops the build at
  the `static_assert`. The five standing sounds unchanged.
- Committed in `15a570d` (its title the quest guide O19's: the same working tree).

## 2026-11-23: one set of sound SHA-1s for Windows and Linux
- Windows (Jeremy): `check-everything.bat quick` FAILED 5 of 35, the five sounds, all with other SHA-1s; the data
  check and the 29 scripts passed (1,435 s). The Windows dumps were longer (new-game by 3,680 samples, 5 retraces;
  pause 2, late-skip 3, video-modes 6, menus 23: each script's number of screenshots), `fight` 332 retraces shorter
  (its battle went another way). The scripts' logs: each `wait-until` reached a retrace or more later on Windows,
  from the first `screenshot` on: on Windows a shot waits a retrace for its frame (2026-11-02); the Linux check took
  none ("not taken (nothing is drawn here)") and went on in the same retrace.
- `src/port/script.cpp` (`Op::Screenshot`): the next line waits a retrace where nothing is drawn too;
  `include/port/script.h`'s note. Linux then: new-game `ab4615d4...`, pause `db278d83...`, late-skip `f7a1c2c0...`,
  video-modes `0819cb24...`, fight `5811209d...`: each WAV equal to Windows' byte for byte (sizes too). menus:
  Windows `fd0ed0a7...`, Linux `25c970a1...` (the same length; its Controls page). `everything.txt` and `quick.txt`
  take the five; `docs/CHECK_EVERYTHING.md`.
- Checked (Linux): 423 checks; all 97 scripts pass; check everything's quick list PASSED (35, 64 s).
- B65: Jeremy ran `throw-target` and approved its shot (`screens/approved/throw-target-01-aim.png`); in it the
  marker round the middle rat is a see-through cylinder that darkens the grass evenly (inside / outside: R, G, B
  about 0.73-0.93 alike; magenta at the same alpha would raise red and blue). `src/port/check_all.cpp`: `KeepLog`
  also keeps a script's `screenshot <name>: CHANGED from its approved copy` lines; the summary counts them ("passed;
  1 screenshot(s) CHANGED from the approved copies") and a failed run's "N FAILED line(s)" counts FAILED lines only
  (`Row::failedLines`, `changedShots`). Checked with a throwaway host (`/tmp/soa/k1/ca_test.cpp`, not in the repo): a
  passing run with a changed shot stays ok with the line under it; a failed one lists both; FAILED lines alone as
  before. `quick.txt`: `script throw-target` (36 rows; Linux: PASSED, 66 s); `docs/CHECK_EVERYTHING.md`,
  `docs/SCREENSHOTS.md`.

## 2026-11-24: the story path to M43 (TA8), the Test column (TA5), U40, the sweep's tools (TA9)
- Why: Jeremy, while away: the test audit's item 8 (warps; "test the story not the fights"), then items 5 and 9, the
  editor's CLAUDE.md line, and the flask's line on an immune target ("change the language that they are immune no dmg").
- `tools/port/story/main.txt`: 42 steps from the story tour's scripts (converted by a throwaway, then fixed where the
  run failed; each fix commented in its step), `battles off` in the setup, a note on how the steps were made.
- `src/port/story.cpp`: a step's `compare-ignore <prefix>...` lines become `ignore` words on the run's
  `state-compare` (not run as script lines).
- `src/port/state_dump.cpp`: `FollowsClock` (a flag that only follows the calendar and the weather, down a computed
  flag's rule); the calendar allowance also takes the weather (`weather.*`, flags 2319-2320 and what follows them) when
  the part of the day moved; an empty bench slot filled by a party member's mirror is allowed; `where.x` / `where.z`
  0.1. Each was a step's compare: M15 (09:00 came during the 121 frames: rain), M06 (Abrecan and Rheda joined since
  the last load), M20 (0.05 on the sewer's floor).
- `src/combat/CombatEntity.cpp` (U40): `PortPrintImmune` in `FlaskAttack` for a splash of 0. Shown first: B55's
  section with the line read gave "Fire Elemental loses 1 hit point" twice (FAIL, 442 / 1); with the fix 443 passed.
- `port/check_data.cpp`: B55's section reads the battle text's line (the "U40" check).
- `docs/BUGS.md`: the Test column; `docs/STORY_RUN.md`: writing steps, the path, what the run found; `CHANGES.md`: the
  B55 row; `docs/PORT_PLAN.md`: TA5, TA8, TA9, U40.
- Checked (Linux, objects in `/tmp/soa`): 443 checks; the story run, 45 steps from a new game, fast and `slow`; the
  quick list (36 rows, its five sounds unchanged) and the other 67 scripts: all 97 pass. The sweep's builds as TA9 says.

## 2026-11-24: one wording for an immune target, two guide gaps (V4), the last four tests (TA10)
- Why: Jeremy on the story run's findings: one wording for a target immune to the blow ("3 sounds good"), the guide's
  gaps where the change is certain ("If you know #2 is the correct change then yes"), tests for the four fixed rows
  that had none ("more work is a good thing"). Eternal Chaos took the story run's compare and `heap-poison` in its own
  repo the same day.
- `src/combat/CombatEntity.cpp`: B59's `PortPrintUnharmed` folded into U40's `PortPrintImmune` ("<target> is immune:
  no damage."), for the two weapon cases and the flask; `include/port/battle_text.h`'s comment; `bug-b59` expects the
  new words; `CHANGES.md`'s B59 row, `docs/BUGS.md`'s B59 note, `docs/PORT_PLAN.md` U40.
- `src/port/guide.cpp` (V4): M10 needs 140 and 154 (was 156), M28 needs 323 (was 321, 327, 335); the rows' comments
  say why. `tools/port/story/main.txt`: M09's and M27's comments name the talks that want the flags they go on for.
  Seen with the `guide` line after Kitarak's death (M10 now, nothing before) and after the voyage back (M28 before M30).
- TA10: `tools/port/scripts/bug-b57.txt`, `bug-b83.txt`, `bug-b84.txt` (on both check lists); `port/check_data.cpp`
  B74 (`CheckAuditFixes`) and `heap-poison`'s own check (`CheckHeapGuard`); the `heap-poison on|off` line
  (`include/port/game_heap.h`, `src/port/game_heap.cpp`, `src/engine/Heap.cpp` `N64HeapFree`, `src/port/script.cpp`,
  `include/port/script.h`); `src/dialogue/DialogueActors.cpp`'s comment (the book sets 503: `expect flag 503 on`
  after it, from off). `docs/BUGS.md`'s Test column for B57, B74, B83, B84.
- Shown first: each test against a build with its fix taken back in a copy of the file (a throwaway
  `/tmp/soa/link_nofix.sh` links the copy's object in place of the repo's): `bug-b57` FAILED (gold 51,751 and 82,287:
  paid 48,249 and 17,713; with only `GetGoldPrice`'s hold taken back 73,787 twice); B74 FAIL ("THE OLD POINTER KEPT,
  count 4; the room was taken again, FREED AS A WANDERER"); `bug-b83` signal 11 in `get_map_referencepoint` from
  `DialogCallbackC` (without `heap-poison` the old code passed: the freed map was still intact); `bug-b84` "the game
  stopped: AllocScriptCamera: No Free Cameras!".
- Checked (Linux, objects in `/tmp/soa`): 445 checks; the 100 scripts of the list pass (299 s in all), the five
  recorded sounds equal the lists; the story run's 45 steps pass (2,136 s of game time, the same flags).

## 2026-11-24: the quest guide's sub-steps M30a, M30b, M33a (V5)
- Why: Jeremy, on the two gaps left: "Add the steps in the sequence and I'll write them"; "I rather have too many than
  annoying gaps".
- `include/port/guide.h`: `PortGuideStep::sub` (a trailing field, 0 for the old rows) and `Port_GuideLabel`;
  `src/port/guide.cpp`: the three rows (draft hints), the logs' labels, `MainSignature` by table index (a sub-step
  shares its id); `src/port/story.cpp`: `GuideIndex` and `GuideLabel` by the label, the check's next main step by the
  table (the first not done); `port/check_data.cpp` `CheckGuide`: order by id and sub, 48 main steps.
- `tools/port/story/main.txt`: M30 split into M30 (Niesen, 412), M30a (Tamberlain's scene, 413), M30b (the road
  south, 403); M33-shamsuk renamed M33.
- Checked (Linux): a throwaway `script.cpp` logging each moment the player walks with no main step current, over
  the story run: before, two gaps (M30's 892 retraces, M33's 932); after, none. 445 checks (the guide's section: 68
  steps, 48 main); the 100 scripts pass, the five sounds unchanged; the story run's 47 steps pass (2,156 s of game
  time); `--syntax` ok. The files that include `guide.h` built again (the struct grew).

## 2026-11-24: U41, the Shadow merge's protection kept by a load (B93)
- Why: the story run's M42 compare found the merge's +5 protection lost at a load; Jeremy: "yes please".
- `src/save/QuestData.cpp` `QuestData::Load`: +5 to Alaron's `EXP->protection` after his sheet while flag 566 is set.
  `tools/port/story/main.txt`: M42's `compare-ignore member0.exp` removed. `CHANGES.md`, `docs/BUGS.md` (B93),
  `docs/STORY_RUN.md`, `docs/PORT_PLAN.md` U41. Tracker row B93 (row 94).
- Checked (Linux): 445 checks; the story run's 47 steps pass with M42's compare whole; with `QuestData.cpp` from HEAD
  (a throwaway link) M42 fails on member0.exp, protection 5 -> 0. `save-fixes`, `bug-b07`, `new-game` pass.

## 2026-11-24: the optional steps as side steps (TA8b), check everything for the release build (TA7), one frame loop and one way in (TA6)
- Why: Jeremy, while his full check everything ran: "I would do all of these back to back" (the optional story
  steps, the test audit's items 7 and 6, and the decisions for the art audit's picks 1 and 4, written up only:
  `claude/SOA_ART_PICKS_1_4.md` in the claude.ai project).
- TA8b: `src/port/story.cpp`: `step <id> side` (`IsSide`; a side step plays from the point of the main step before
  it, sides passed over, and the run loads that point again after its checks; its lines are left out of the main
  steps' path hashes; a side step needs a main step before it). `tools/port/story/main.txt`: M16 and the 18 O steps
  but O07 as side steps (66 steps); `M21-keeper`'s three parties fought with `fight <object>` (walking into them missed
  after a side step's load), its `battles on` / `off` gone. `src/port/state_dump.cpp` `ClockOrSame`: a computed flag
  whose inputs are calendar flags or the same in both counts as the clock's (M30a's compare, the night falling between
  its dump and its load: 5006, 5022, 5255, 5378). `src/port/guide.cpp` `Port_GuideLabel` by the id (V5's went by
  `main`: M16 read "O-84" and `story-run from M16` found no step); `port/check_data.cpp` `CheckGuide`: every label
  names its step (it fails with the old label code).
- TA7: `check-everything.bat [<folder>] [quick|<list>]` (a folder under `build\`: its exe, its report; dev44's
  approved screenshots copied for a folder other than dev44); `tools/port/package.ps1` warns when the build hasn't
  passed the full list since its exe was built. README, `docs/CHECK_EVERYTHING.md`.
- TA6: `include/port/run_frame.h`, `src/port/run_frame.cpp` (`Port_RunFrame`, `Port_FrameRetraces`); `include/port/launch.h`,
  `src/port/launch.cpp` (`PortLaunch`, `Port_LaunchLeadIn`, `Port_LaunchLoad`, `Port_LaunchThrowawayPaks`,
  `Port_LaunchBox`, `Port_LaunchSaveFile`, `Port_LaunchStoryRunText`); `port/main.cpp` and
  `tools/port/linux_check/main.cpp` use both (the Linux check: frames of the turbo's retraces; `--story-point`, `--try`,
  `--load-save` like `--play-here`). `port/check_data.cpp` `CheckLaunch` ("the way in", 3 checks).
- The same day in Eternal Chaos: `check-everything.bat`, `tools/port/package.ps1`, README, `docs/CHECK_EVERYTHING.md`
  (TA7) and `src/port/state_dump.cpp` (`ClockOrSame`).
- Checked (Linux, objects in `/tmp/soa`): 448 checks; check everything's 100 scripts pass with the five sounds equal
  to the lists (run in three parts: 50, 47 and 3); the quick list 39 of 39; the story run's 66 steps pass, fast
  (2,673 s of game time, about 80 s) and slow (2,704 s); the lead-ins `--story-point` (with a profile), `--try`,
  `--load-save` (and a missing save refused) and `--play-here`; `--syntax` ok. Shown first, with throwaway builds:
  `--load-save` left out of the throwaway paks fails the paks' check; the old turbo loop (the frame's first state)
  stops the Linux fast story run at M02, as it stopped Windows'. Eternal Chaos: 572 checks, its 3 story steps pass.

## 2026-11-24: U42, the art audit's picks 1 and 4 (B91, Q49, B92)
- Why: `claude/SOA_ART_PICKS_1_4.md`; Jeremy: "I like these" (every pick as recommended).
- `src/combat/ui/CombatTextbox.cpp`: `CombatTextboxWidget_Tick` draws the box inside its own side scope (B91) and sets
  the text's right edge from `CombatTextbox_TextRight` (Q49, declared in `include/ui/widgets/WidgetCombatTextbox.h`).
  `src/port/enhance.cpp`: REVIVAL's ORIGINAL help line. `include/ui/widgets/optionsMenu.h`: `OPTIONS_HELP_X`,
  `OPTIONS_HELP_X1`, `Options_HelpLines`; `src/ui/menus/options/OptionsConfig.cpp`: the help line placed by them,
  `Options_HelpLines`. `port/check_borg.cpp`: `CheckHelpLines`, and `CheckBattleText` measures the wide column;
  `port/check_data.cpp`: the 38-character rule gone. `CHANGES.md`, `docs/BUGS.md`, `docs/PORT_PLAN.md` U42.
- Checked (Linux, `/tmp/soa`): 450 checks; the help-line check fails with the old words (a throwaway build: "274");
  check everything's 100 scripts pass with the five sounds unchanged (in three parts), the quick list 39 of 39, the
  story run's 66 steps (2,673 s of game time); a throwaway probe in the box's draw: side -1, shift 63.3, the text from
  76 to 315 (the Linux check's picture is wide too, since Q46). The changed `src/` files syntax-checked without
  `-fpermissive`.
- Windows: built, 450 checks; the four shots seen (the box at the window's left edge). `battle-text`'s first shot, named
  a miss, showed a hit (every die at 70 against the Skeleton's chance of 77): `tools/port/scripts/battle-text.txt` rolls
  100 for it now; on Linux it passes and its first line is "Alaron slips clear of the blade. (100 vs 77)".
- Committed by Jeremy: `eba3a7f`; the four shots approved on Windows (tracker B91, B92, Q49 green).

## 2026-11-24: U43, BATTLE TEXT's damage and numbers kept on one row (B94)
- Why: U42's battle-text shots showed "(100 vs" / "77)" and "18" / "damage." split across the box's rows (the wrap
  breaks at any space); Jeremy: "Sure we can fix it".
- `src/port/battle_text.cpp`: `kNoBreak` (character 0x8A: the font table draws it with the space's cell, and the wrap
  breaks only at ' '), `Port_BattleTextAddDamage` and `Port_BattleTextAddNumbers` (each group joined by it),
  `Port_BattleTextReadable` (for the log); the reading time counts 0x8A as a space. `include/port/battle_text.h`.
  `src/port/tools.cpp`: `Port_ToolsCombatText` reads the box's text as it reads. `port/check_borg.cpp`: `WrapRows`
  (the box's wrap, as `Font::PrintMain`) and `SplitsGroup`; `CheckBattleText` builds its lines with the game's own
  adders and checks no group splits, and 0x8A's cell and width. `CHANGES.md`, `docs/BUGS.md` B94, `docs/PORT_PLAN.md`.
- Checked (Linux, `/tmp/soa`): 451 checks; the new check fails with plain spaces (a throwaway build: 1,146 of 3,116
  lines split); `battle-text` passes with the same lines at the same retraces, `bug-b59`, `spell-details`,
  `spell-detect-phase`, `spell-tour-tools` and `spell-wraith-touch` (the other `expect text` scripts) pass; the five
  sounds unchanged. The changed `src/` files syntax-checked without `-fpermissive`.
- Committed by Jeremy: `ccb2c41`; Windows: 451 checks, battle-text's shots approved (tracker B94 green). Brought to Eternal Chaos: its `f4899b7`.

## 2026-11-24: U44, the UI pass's first round (Q47, Q44, Q43, Q41)
- Why: Jeremy, "lets start with these" (Q48 to plan: a shown pointer clicking menus).
- `src/ui/menus/options/OptionsConfig.cpp` (the highlight's second colour); `include/typedefs.h` `COLOR_PORT_SELECT`;
  the 20 pulse calls in `ContPakWidget.cpp`, `ArmorCraft.cpp`, `HealerMenu.cpp`, `PotionCraft.cpp`, `OptionsMenu.cpp`,
  `Barter.cpp`, `InvShop.cpp`, `SkillTrain.cpp`, `SpellTrain.cpp`, `StatTrain.cpp`, `TrainShop.cpp`; `Calendar.cpp`.
  `src/ui/widgets/ChoiceDia.cpp` (`Render`: the dark fill). `src/port/quit.cpp` (`WidestLine`, `Centre`, the room;
  `Darken` gone). `src/ui/menus/party/ItemDetail.cpp`, `include/ui/widgets/ItemDetails.h` (`portMouse`,
  `portClicks`), `src/port/pad.cpp`, `include/port/pad.h` (the right button's presses). `CHANGES.md`, `docs/BUGS.md`.
- Checked (Linux, `/tmp/soa`): 451 checks; all 100 scripts pass; the five sounds unchanged. The changed `src/` files
  syntax-checked without `-fpermissive`. The look is Windows' (screenshots); Q41 by hand.
- Committed by Jeremy: `bead755`; Windows: 451 checks, the menus and quit-game shots seen (tracker Q47, Q44, Q43, Q41 green).

## 2026-11-25: U45, the mouse in menus (Q48)
- Why: Jeremy's spec (the pointer where a menu is, hover highlights, a click chooses, empty space nothing, the wheel,
  conversations' answers with a cue, MOUSE IN MENUS for a pad-only game).
- New: `include/port/mouse_menu.h`, `src/port/mouse_menu.cpp`, `tools/port/scripts/mouse-menus.txt`. Changed:
  `src/ui/widgets/WidgetScrollMenu.cpp`, `src/combat/ui/CombatScrollMenu.cpp`, `src/ui/widgets/ChoiceDia.cpp`,
  `src/engine/Gfx.cpp` (`EndList`), `src/ui/menus/options/OptionsConfig.cpp`, `include/ui/widgets/optionsMenu.h`,
  `src/port/pad.cpp`, `port/main.cpp`, `src/port/script.cpp`, `include/port/script.h`, `port/check_data.cpp`
  (`CheckMouseMenus`), `tools/port/check/everything.txt`, `tools/port/scripts/menus.txt`, `CHANGES.md`, `docs/BUGS.md`,
  `docs/PORT_PLAN.md`.
- Checked (Linux, `/tmp/soa`): 452 checks; all 101 scripts pass (`mouse-menus` new); the five sounds unchanged; a copy of
  `bug-b84` with the mouse on: the pointer shows exactly while its answers are up. `port/main.cpp` syntax-checked
  (`--syntax`), the other changed `src/` files without `-fpermissive`.
- Committed by Jeremy: `caab82b`. Windows: the hover worked, clicks didn't (U45b).

## 2026-11-25: U45b, the mouse's clicks on Windows
- `src/port/pad.cpp` `Port_PadSetMouse`: the press compared before the new state is stored. `include/port/mouse_menu.h`,
  `src/port/mouse_menu.cpp`: `Port_MouseLeftPresses` (for the check). `port/check_data.cpp`: the clicks counted.
- Checked (Linux): 453 checks; the new check fails with the old order (a throwaway build: 0 clicks of 2).

## 2026-11-25: U45c, the page arrows light up under the pointer
- `include/ui/widgets/optionsMenu.h` (`PortMouseArrowHover`, `portArrowHover`), `src/ui/menus/options/OptionsConfig.cpp`,
  `src/port/mouse_menu.cpp`, `tools/port/scripts/mouse-menus.txt` (a shot on the arrow).
- Checked (Linux): 453 checks; `mouse-menus`, `menus`, `enhance-options`, `game-settings` and the five sound scripts pass,
  the sounds unchanged (everything rebuilt: the options page's class grew a field).

## 2026-11-25: U46a, dragging a volume slider
- `include/port/mouse_menu.h`, `src/port/mouse_menu.cpp` (`PORT_MOUSE_OPTION_SLIDER`, the drag, the held button,
  `Port_MouseSliderValue`), `include/ui/widgets/optionsMenu.h` + `src/ui/menus/options/OptionsConfig.cpp`
  (`PortMouseSlider`, the bars as targets), `src/port/pad.cpp` (the held button), `src/port/script.cpp` +
  `include/port/script.h` (`mouse ... hold | release`, the condition `master`), `port/main.cpp` (the volumes' saver off in
  a script), `port/check_data.cpp`, `tools/port/scripts/mouse-menus.txt`.
- Checked (Linux, `/tmp/soa`): 454 checks; `mouse-menus` (the drag: 25, 50, held off the bar, let go, full), `menus`
  and the five sound scripts pass, the sounds unchanged; `port/main.cpp` syntax-checked, the changed `src/` files without
  `-fpermissive`.

## 2026-11-25: U46b, the party pages' lists, a shop's other side, a trainer
- `include/port/mouse_menu.h`, `src/port/mouse_menu.cpp` (`Port_MouseTargetFastList`, the fast lists' kinds, the party
  menu's roles, `AfterHighlight`, targets off the window dropped), `src/ui/widgets/FastScrollMenu.cpp` (the hook),
  `include/port/tools.h` + `src/port/tools.cpp` (`Port_ToolsMenuPick`, `Port_ToolsMenuFresh`), `src/port/script.cpp` +
  `include/port/script.h` (`menu-pick`, `menu-fresh`), new `tools/port/scripts/mouse-shops.txt` (on
  `tools/port/check/everything.txt`).
- Checked (Linux): 454 checks; `mouse-shops` passes, and fails without `AfterHighlight` (the value line and the
  lesson's costs stale: three `menu-fresh` lines); `mouse-menus`, `shop-tour-tools`, `trainer-close`, `bug-b57`,
  `item-details` and the five sound scripts pass, the sounds unchanged; the changed `src/` files without `-fpermissive`.

## 2026-11-25: U46c, the party page
- `include/port/mouse_menu.h`, `src/port/mouse_menu.cpp` (`Port_MouseTargetDollMenu`, `PORT_MOUSE_PARTY`, `DollSlotEntry`,
  the portrait's steps, the lit picture, `AMANN_MOUSE_LOG=2`), `include/ui/widgets/DollMenu.h` +
  `src/ui/menus/party/DollMenu.cpp` (`portPageArrows`, the hook), `include/port/tools.h` + `src/port/tools.cpp`
  (`Port_ToolsMenuList`, `Port_ToolsMember`, `Port_ToolsWeapon`, the party page in `Port_ToolsMenuPick`),
  `src/port/script.cpp` + `include/port/script.h`, new `tools/port/scripts/mouse-party.txt` (on everything.txt).
- Checked (Linux): everything rebuilt (`WidgetDollMenu` grew two fields); 454 checks; `mouse-party`, `mouse-shops`,
  `mouse-menus`, `pause`, `enhance-options`, `game-settings` and the five sound scripts pass, the sounds unchanged.

## 2026-11-25: U46d, the calendar page and the page arrows
- `include/port/mouse_menu.h`, `src/port/mouse_menu.cpp` (`PORT_MOUSE_CALENDAR`, `PORT_MOUSE_PAGE_ARROW`),
  `include/ui/widgets/Calendar.h` + `src/ui/menus/Calendar.cpp` (the targets, `Port_CalendarMouseSelect`, the new left
  arrow), `include/ui/widgets/optionsMenu.h` + `src/ui/menus/options/OptionsMenu.cpp` (the list's arrow as a target),
  `include/port/tools.h` + `src/port/tools.cpp` (`Port_ToolsCalendarChoice`), `src/port/script.cpp` +
  `include/port/script.h` (`calendar`), `tools/port/scripts/mouse-party.txt`.
- Checked (Linux): everything rebuilt (two substructs grew a field); 454 checks; `mouse-party` (round the pages by their
  arrows), `hunt`, `menus`, `quest-guide`, `trek-popup` and the five sound scripts pass, the sounds unchanged.

## 2026-11-25: U46e, choosing a battle target with the mouse
- New `src/port/mouse_battle.cpp`; `include/port/mouse_menu.h`, `src/port/mouse_menu.cpp` (the battle's kinds, Apply
  with the pointer), `src/world/ZoneEngine.cpp` (the camera handed over), `src/combat/CombatCamera.cpp` (held while the
  mouse aims), `src/combat/Controls.cpp` (the pad lets it go), `src/port/script.cpp` + `include/port/script.h`
  (`target`), `port/check_data.cpp`, new `tools/port/scripts/mouse-battle.txt` (on everything.txt).
- Checked (Linux): 455 checks; `mouse-battle` passes (before the camera was held, the first choice slid the rats away
  from the pointer); the projection equals the camera scene's own matrices; `throw-target`, `battle-stick`,
  `spell-movement`, `battle-tour-tools`, `combat-speed` and the five sound scripts pass, the sounds unchanged.

## 2026-11-25: U46f, Jeremy's pointer pictures
- New `include/port/cursor_art.h`, `src/port/cursor_art.cpp`, `assets/cursor/README.md`; `port/main.cpp` (`PointerArt`,
  `PointerLoad`, `PointerShow`), `CMakeLists.txt` (the exe links `stb`), `port/check_data.cpp`, `tools/port/package.ps1`
  (the pictures in the zip), `tools/port/linux_check/build.sh` (`--syntax` finds `stb_image.h`).
- Checked (Linux): 456 checks; `port/main.cpp` syntax-checked with `build/dev44/_deps/stb`. Not run: the pictures on
  Windows (a throwaway arrow in `build/dev44/cursor/` to try them).

## 2026-11-25: U46g, a script never touches the player's settings
- `port/main.cpp`: in a script the 2D filter, MOUSE IN MENUS and SPRINT start at their defaults; the 2D filter's, the
  mouse's, sprint's and the enhancements' savers do nothing. Found by check everything on Windows (`menus`: the 2D filter
  at SMOOTH, written into the config by an earlier script). `port/main.cpp` syntax-checked.
- Windows (2026-11-25): built, 456 checks; the shots of `mouse-party`, `mouse-shops`, `mouse-battle` and `menus` seen (the
  doll's hover, the lit page arrows, the shop's value line and the lesson's costs following the pointer); the pointer's
  pictures loaded. The calendar's added arrow doubled one already in its background: now the background's is the target,
  lit by the same picture drawn over it (`Port_MouseIsLit`); `mouse-party` and `hunt` pass on Linux.

## 2026-11-25: U46h, the pointer pictures in the DirectX 11 window
- `port/main.cpp`: with libultraship's Win32 window (DirectX 11) the pictures are Win32 cursors set as its class's
  cursor (SDL's never reached that window). Checked: the Win32 part compiled with MinGW (all warnings), `main.cpp`
  syntax-checked; Windows (Ship Of Amann and Eternal Chaos): built, the hand shown, logged "as Windows cursors".

## 2026-11-25: U46i, the sword's, a spell's and an area spell's choice by the mouse
- New `tools/port/scripts/mouse-battle-2.txt` (on everything.txt). No code change.
- Checked (Linux): `mouse-battle-2` passes; 456 checks (the new script on the list).

## 2026-11-25: U47, the art audit's picks 2 and 3 (Q52, Q58)
- `src/combat/visuals/StatIndicator.cpp` (the numbers without the depth test), `src/ui/menus/options/OptionsConfig.cpp`
  (the pause menu's lines BROWN2, `OptionsArrowColor`), `CHANGES.md`.
- Checked (Linux): 456 checks; `menus`, `mouse-menus`, `game-settings`, `enhance-options`, `battle-text` pass. Not run:
  Windows (the pictures: the options pages on the scroll, a number in front of its fighter).

## 2026-11-25: U48, AIM INFO (Q56)
- New `include/port/aim_info.h`, `src/port/aim_info.cpp`, `tools/port/scripts/aim-info.txt` (on everything.txt);
  `include/port/enhance.h`, `src/port/enhance.cpp` (the row), `src/ui/menus/options/OptionsConfig.cpp` (the BATTLE
  page), `src/combat/GameCombat.cpp` (the hook), `port/check_borg.cpp` (`CheckAimInfo`), `CHANGES.md`, `docs/BUGS.md`.
- Checked (Linux): 458 checks; `aim-info` and the battle and options scripts pass; `aim_info.cpp` syntax-checked
  without `-fpermissive`. Not run: Windows.

## 2026-11-25: U49, the menus' pictures without the HUD (Q62), the battlefield beside the after-battle pages (Q64)
- `include/port/gfx_readback.h`, `src/port/gfx_readback.cpp` (the world-only frames tracked per buffer),
  `src/engine/Gfx.cpp` (`Port_GfxTaskBuilt`), `port/gfx_draw.cpp` (`Port_GfxBufferDrawn`; `AMANN_SNAPSHOT_LOG`),
- `src/game/GameTrek.cpp` (two world-only frames before a menu's picture; `gPortSnapshotVictory`), `include/game/game.h`,
  `src/combat/GameCombat.cpp` (`Port_CombatRenderWorld`; states 14, 27; the victory's picture before the fade),
  `src/game/PauseMenu.cpp` (the middle black over the victory's picture), `tools/port/check/everything.txt` and `quick.txt` (three
  sounds), `CHANGES.md`, `docs/BUGS.md`.
- Checked (Linux): 458 checks; `pause`, `menus`, `fight`, `game-settings`, `new-game`, `late-skip`, `video-modes` pass;
  the three changed sounds compared with the release run's (two frames later, nothing else). Not run: Windows (the
  pictures).

## 2026-11-25: U50, BUTTON ICONS (Q61)
- New `include/port/button_icons.h`, `src/port/button_icons.cpp`; `src/ui/font.cpp` and `include/ui/font.h` (the three
  draws, `Port_FontCellOf`), `src/port/controls_help.cpp` / `.h` (`Port_ControlsDevice`), `src/port/pad.cpp` (the
  names looked up again after a binding), `src/ui/menus/options/OptionsConfig.cpp` (the Controls line),
  `port/main.cpp` (the CVar), `port/check_data.cpp` (`CheckButtonIcons`), `src/ui/menus/party/BigAssMenu.cpp` (the
  key cap over the background's painted C-down), `tools/port/scripts/menus.txt` (one more
  DDown), `CHANGES.md`, `docs/BUGS.md`.
- Checked (Linux): 459 checks; `menus`, `controls`, `mouse-menus`, `sprint` pass; `button_icons.cpp` syntax-checked
  without `-fpermissive`, `port/main.cpp` with `--syntax`. Not run: Windows.

## 2026-11-25: U51, TURN ORDER (Q57)
- New `include/port/turn_order.h`, `src/port/turn_order.cpp`, `tools/port/scripts/turn-order.txt` (on everything.txt);
  `include/port/enhance.h`, `src/port/enhance.cpp`, `src/ui/menus/options/OptionsConfig.cpp`, `src/combat/GameCombat.cpp`,
  `CHANGES.md`, `docs/BUGS.md`.
- Checked (Linux): 459 checks; `turn-order` (its log lists the tags each turn), `enhance-options`, `game-settings`,
  `combat-speed` pass. Not run: Windows (the strip's look).

## 2026-11-26: U52, the enhancement pages' ALL switch (Q65)
- New `tools/port/scripts/enhance-all.txt` (on everything.txt); `include/port/enhance.h`, `src/port/enhance.cpp`
  (`Port_EnhanceAllState` / `AllNext` / `AllHint`), `include/ui/widgets/optionsMenu.h`,
  `src/ui/menus/options/OptionsConfig.cpp` (the line, its hover), `OptionsConfigControl.cpp` (`options_func_CUp`),
  `OptionsControl.cpp` / `OptionsMenu.cpp` (`WidgetOptions_CUp`), `include/game/title/titleScreen.h`,
  `src/ui/menus/title/IntroMenu.cpp` / `IntroMenuControl.cpp` (`IntroMenu_CUpFunc`), `include/port/mouse_menu.h`,
  `src/port/mouse_menu.cpp` (`PORT_MOUSE_OPTION_ALL`), `tools/port/scripts/game-settings.txt`, `docs/BUGS.md`,
  `docs/PORT_PLAN.md`. CHANGES.md and this entry in a follow-up.
- Checked (Linux): 459 checks; `enhance-all`, `game-settings`, `enhance-options`, `menus`, `mouse-menus` pass; the
  five sound SHA-1s unchanged; the changed files syntax-checked without `-fpermissive`. Not run: Windows (the line's look).

## 2026-11-26: U52b, the ALL line in the dark purple on the parchment
- `src/ui/menus/options/OptionsConfig.cpp` (the line's colour and its unlit colour after hover), `docs/PORT_PLAN.md`.
- Checked (Linux): 459 checks; `enhance-all`, `game-settings` pass.

## 2026-11-26: U52c, C-up and C-down's icon characters
- Windows showed the ALL line's icon (character 0x84) as a down triangle: the font draws 0x83 as C-up and 0x84 as
  C-down, the other way round from `include/ui/font.h`'s list. Fixed: the list, the ALL line's hints (0x83),
  `src/port/button_icons.cpp` `kIconBits` (U50 labelled them swapped; its log line), the DETAILS key cap
  (`src/ui/menus/party/BigAssMenu.cpp`: 0x84, still the C-down binding), `port/check_data.cpp`'s cases.
- Checked (Linux): 459 checks; `enhance-all`, `game-settings`, `menus`, `controls` pass. Not seen: Windows (the icon).

## 2026-11-26: U53, the name entry with the mouse (B95)
- New `tools/port/scripts/mouse-name.txt` (on everything.txt); `include/ui/widgets/InputMenu.h`,
  `src/ui/menus/InputMenu.cpp` (the keys as targets, `PortMouseKey`), `include/port/mouse_menu.h`,
  `src/port/mouse_menu.cpp` (`PORT_MOUSE_NAME_KEY`), `CHANGES.md`, `docs/BUGS.md`, `docs/PORT_PLAN.md`.
- Checked (Linux): 459 checks; `mouse-name` (its clicks land on B and OK), `mouse-menus`, `game-settings`, `new-game`
  pass; the new-game sound unchanged; the changed files syntax-checked without `-fpermissive`. Not seen: Windows.

## 2026-11-26: U54, the options pages' foot in the lines' colour
- `src/ui/menus/options/OptionsConfig.cpp` (the help line, the ALL line, the rule), `docs/PORT_PLAN.md`.
- Checked (Linux): 459 checks; `enhance-all`, `menus`, `mouse-menus` pass. Not seen: Windows.

## 2026-11-26: U55, the F2 panel hidden at start
- `port/debug_window.cpp` (hidden, its CVar cleared at start), `port/debug_window.h`, `docs/PORT_PLAN.md`.
- Checked (Linux): `--syntax` (main, debug window, draw, pad bind) ok. Not seen: Windows.

## 2026-11-26: U56, the quest guide's journal lines marked "Main:" / "Side:"
- `src/ui/menus/Journal.cpp` (`JournalGuideLine`), `port/check_data.cpp` (a comment), `tools/port/scripts/quest-guide.txt`
  (its comment), `CHANGES.md`, `docs/PORT_PLAN.md`.
- Checked (Linux): 459 checks; `quest-guide` passes; `Journal.cpp` syntax-checked without `-fpermissive`. Not seen:
  Windows (the colours).

## 2026-11-26: U56b, the guide's label on its own line in the journal
- `src/ui/menus/Journal.cpp` (a newline after "<diamond> Main:" / "Side:"), `docs/PORT_PLAN.md`.
- Checked (Linux): 459 checks; `quest-guide` passes. Not seen: Windows.

## 2026-11-26: U57, the page arrows and "More Files" in the text colour
- `src/ui/menus/options/OptionsConfig.cpp` (`OptionsArrowColor`), `src/save/contpak/ContPakSliders.cpp`
  (`PlaceMoreFiles` takes the panel's colour), `docs/PORT_PLAN.md`.
- Checked (Linux): 459 checks; `menus`, `mouse-menus`, `save-slots`, `autosave` pass. Not seen: Windows.

## 2026-11-26: U58, the save's picture, sharp (Q66)
- New `include/port/save_picture.h`, `src/port/save_picture.cpp`; `src/save/QuestData.cpp` (the capture, the
  write), `src/save/contpak/ContPakSliders.cpp` (the HD picture in the box), `port/main.cpp` and
  `tools/port/linux_check/main.cpp` (the folder), `port/check_data.cpp` (`CheckSavePicture`), `CHANGES.md`,
  `docs/PORT_PLAN.md`.
- Checked (Linux): 460 checks; `save-slots`, `autosave`, `menus`, `game-settings`, `pause` pass; the pause sound
  unchanged; the new and changed files syntax-checked without `-fpermissive`, `port/main.cpp` with `--syntax`. Not
  seen: Windows (the pictures).

## 2026-11-26: U58b, the Windows build of U58
- `include/port/save_picture.h`, `src/port/save_picture.cpp`, `port/check_data.cpp`: a parameter named `small` broke
  `port/main.cpp` on Windows (`rpcndr.h` defines `small` as `char`; Linux's `--syntax` has no Windows headers, so it
  passed there): renamed `thumb`. Keep `small`, `near`, `far`, `interface` out of the port's headers.
- Checked (Linux): 460 checks, `--syntax` ok. Windows: the build failed at U58 (the old exe ran).

## 2026-11-26: U59, F11 asks what happened (Q67)
- `include/port/report.h`, `src/port/report.cpp` (`Port_ReportNoteBoxOpen`, `Port_ReportNoteBoxDone`: the note in
  `report.txt` and `note.txt`), `port/debug_window.cpp` (`DrawNoteBox`), `port/main.cpp` (the pointer up, no capture,
  no mouse look while it's open), `src/engine/Controller.cpp` (no input to the game while it's open), `CHANGES.md`,
  `docs/BUGS.md`, `docs/PORT_PLAN.md`, `tools/port/README-TESTERS.txt`.
- Checked (Linux): 460 checks; `--syntax` ok for `port/main.cpp` and `port/debug_window.cpp`. Scripts never open the
  box. Not seen: Windows (the box, the pointer).

## 2026-11-27: U60 + U61, the pause pages' mouse targets (B96); the options' colours (Q68)
- `include/port/mouse_menu.h`, `src/port/mouse_menu.cpp` (`Port_MouseTargetsOff`), `src/ui/menus/party/BigAssMenu.cpp`
  (the pages not shown add no targets), `src/ui/menus/options/OptionsConfig.cpp` (COLOR_RED1 lines, the white help
  line in the pause menu), `docs/BUGS.md`, `docs/PORT_PLAN.md`.
- Checked (Linux): 460 checks; `mouse-menus`, `mouse-party`, `menus`, `pause` pass. Not seen: Windows. The note box
  (U59) hadn't been seen either: the exe Jeremy ran was built before it.

## 2026-11-27: U62, BACK on the name entry, the F11 box bigger, the pointer half, the input blocks logged (B97, Q69)
- `include/ui/widgets/InputMenu.h`, `src/ui/menus/InputMenu.cpp` (BACK), `include/port/mouse_menu.h`,
  `src/port/mouse_menu.cpp` (`PORT_MOUSE_BACK`), `port/debug_window.cpp` (the box's size and text),
  `include/port/cursor_art.h`, `src/port/cursor_art.cpp`, `port/check_data.cpp` (the pointer at half),
  `port/main.cpp` (the input-block line always), `src/ui/menus/options/OptionsConfigControl.cpp` (the name entry's
  opening and closing logged), `tools/port/scripts/mouse-name.txt`, `docs/BUGS.md`, `docs/PORT_PLAN.md`.
- Checked (Linux): 460 checks; `mouse-name` (BACK clicked), `mouse-menus` pass; `--syntax` ok. Not seen: Windows.

## 2026-11-27: U63, BACK rows on the options pages, the name entry's BACK white, the purples white (Q70)
- `include/ui/widgets/optionsMenu.h`, `src/ui/menus/options/OptionsConfig.cpp`, `OptionsConfigControl.cpp` (the BACK
  rows), `include/port/mouse_menu.h`, `src/port/mouse_menu.cpp` (`Port_MousePressButton`, the yellow), 
  `include/ui/widgets/InputMenu.h`, `src/ui/menus/InputMenu.cpp`, `src/port/autosave.cpp`, `src/port/controls_help.cpp`,
  `src/port/dialog_skip.cpp`, `port/debug_window.cpp`, `port/main.cpp`, `docs/BUGS.md`, `docs/PORT_PLAN.md`.
- Checked (Linux): 460 checks; `menus`, `game-settings`, `enhance-all`, `mouse-name`, `mouse-menus`, `new-game` pass;
  `--syntax` ok. Not seen: Windows.

## 2026-11-27: U64, one BACK button for every menu, bottom-left (Q71)
- `include/port/mouse_menu.h`, `src/port/mouse_menu.cpp` (`Port_MouseBackDraw`, `Port_MouseBackShown`, the modal
  rule, `AnyTarget`), `src/engine/Gfx.cpp` (drawn in `EndList`), `port/debug_window.cpp` (side button, Escape),
  `include/ui/widgets/InputMenu.h`, `src/ui/menus/InputMenu.cpp`, `include/ui/widgets/optionsMenu.h`,
  `src/ui/menus/options/OptionsConfig.cpp`, `OptionsConfigControl.cpp` (U62's and U63's BACKs out), new
  `tools/port/scripts/mouse-back.txt`, `tools/port/scripts/mouse-name.txt`, `tools/port/check/everything.txt`,
  `docs/BUGS.md`, `docs/PORT_PLAN.md`.
- Checked (Linux): 460 checks; `mouse-back`, `mouse-name`, `menus`, `game-settings`, `enhance-all`, `mouse-menus`,
  `mouse-party`, `mouse-shops`, `mouse-battle`, `mouse-battle-2`, `new-game` pass; `--syntax` ok. Not seen: Windows
  (the side button and Escape, the wide margin).

## 2026-11-27: U65, the triage's fixes (B98-B101, Q72, Q73)
- `include/port/mouse_menu.h`, `src/port/mouse_menu.cpp` (the tint back at a click, `PORT_MOUSE_BUTTON`, BACK once a
  frame), `src/ui/widgets/WidgetHandler.cpp` (BACK drawn there), `src/engine/Gfx.cpp` (no longer), 
  `include/ui/widgets/WidgetChild6.h`, `src/save/contpak/ContPakSliders.cpp` (MORE FILES), 
  `src/ui/menus/options/OptionsMenu.cpp` (no 25 px), `src/ui/menus/options/OptionsConfig.cpp` (titles, BEGIN),
  `docs/BUGS.md`, `docs/PORT_PLAN.md`.
- Checked (Linux): 460 checks; 10 scripts pass (`menus`, `mouse-back`, `mouse-name`, `game-settings`, `enhance-all`,
  `mouse-menus`, `mouse-party`, `new-game`, `save-slots`, `autosave`); MORE FILES clicked in a throwaway. Not seen:
  Windows (BACK's plate, the gold back after a click).

## 2026-11-27: U66, an F11 report records the frame's HD draws
- `include/port/image2d.h`, `src/port/image2d_sharp.cpp` (`Port_Image2DTraceNextFrame`), `src/port/report.cpp`
  (`text-draws.txt` in each report), `docs/PORT_PLAN.md`.
- Checked (Linux): 460 checks; `report-save` passes.

## 2026-11-27: U67, text at the window's side on whole pixels (B102)
- `src/port/picture.cpp` (`Port_PictureSideShift` rounded), `src/port/image2d_sharp.cpp` (a comment at the edges),
  `docs/BUGS.md`, `docs/PORT_PLAN.md`.
- Checked (Linux): 460 checks (a first try ending the rectangles where the picture does broke three checks that hold
  the vanilla draw's edges: dropped). Not seen: Windows.

## 2026-11-28: U68, the narrow font made from a redrawn main one (Q74)
- New `include/port/font_slim.h`, `src/port/font_slim.cpp`; `src/engine/App.cpp` (made after the faces load),
  `src/ui/Font.cpp` (`Font::Free` leaves it), `port/check_data.cpp` (`CheckFontSlim`), `docs/BUGS.md`,
  `docs/PORT_PLAN.md`.
- Checked (Linux): 461 checks; `mouse-party`, `menus` pass (no mod in scripts: the narrow face as shipped); a
  throwaway built the narrow sheet from the Lettering mod's main sheet. Not seen: Windows.

## 2026-11-28: U69, the port's dark boxes as the game's ragged shadow (Q75)
- New `include/port/shadow_plate.h`, `src/port/shadow_plate.cpp`; `src/port/mouse_menu.cpp` (BACK),
  `src/port/autosave.cpp`, `src/port/dialog_skip.cpp`, `src/port/guide.cpp`, `src/port/controls_help.cpp`,
  `docs/BUGS.md`, `docs/PORT_PLAN.md`.
- Checked (Linux): 461 checks; `controls`, `conversation-skip`, `mouse-back`, `quest-guide`, `autosave` pass.
  Not seen: Windows.

## 2026-11-28: U69b, the plate black and centred, BACK centred, the DETAILS key cap on it
- `include/port/shadow_plate.h`, `src/port/shadow_plate.cpp`, `src/port/mouse_menu.cpp`, `src/port/button_icons.cpp`,
  `docs/PORT_PLAN.md`.
- Checked (Linux): 461 checks; `mouse-back` passes. Not seen: Windows.

## 2026-11-28: U70, DETAILS without the painted C button, the player's button bare in brown (Q76)
- `include/port/button_icons.h`, `src/port/button_icons.cpp` (the badge bare and brown),
  `src/ui/menus/party/BigAssMenu.cpp` (the parchment patch), `docs/BUGS.md`, `docs/PORT_PLAN.md`.
- Checked (Linux): 461 checks; `mouse-party` passes. Not seen: Windows (YOURS draws only there).

## 2026-11-28: U70b, the parchment patch out; the guide's lines centred in their plate
- `src/ui/menus/party/BigAssMenu.cpp` (no patch), `src/port/button_icons.cpp`, `include/port/button_icons.h`
  (comments), `src/port/guide.cpp` (the lines 3 down), `docs/PORT_PLAN.md`.
- Checked (Linux): 461 checks; `quest-guide` passes. Not seen: Windows.

## 2026-11-28: U71, GEAR COMPARE's "No one else can" only with others in the party (Q77)
- `src/port/gear_compare.cpp`, `docs/BUGS.md`, `docs/PORT_PLAN.md`.
- Checked (Linux): 461 checks; `gear-compare`, `gear-slots` pass. Not seen: Windows.

## 2026-11-28: U72, stamina in pale blue, on the party page as the rope itself (Q78)
- `include/port/battle_info.h`, `src/port/battle_info.cpp` (the colour, `Port_BattleInfoStaminaRope`),
  `include/port/image2d.h`, `src/port/image2d_sharp.cpp` (`Port_Image2DDecode`), `src/ui/menus/party/HealthGold.cpp`,
  `port/check_data.cpp` (the colour's check), `docs/BUGS.md`, `docs/PORT_PLAN.md`.
- Checked (Linux): 461 checks; `battle-info` passes. Not seen: Windows.

## 2026-11-28: U73, the stamina rope with its page; no right arrow in the battle's pause menu; question boxes on the plate (B103, B104, Q79)
- `src/ui/menus/party/HealthGold.cpp` (the rope a child again), `src/port/battle_info.cpp` (the ropes kept),
  `src/ui/menus/options/OptionsMenu.cpp` (the arrow), `src/ui/widgets/ChoiceDia.cpp` (the plate), `docs/BUGS.md`,
  `docs/PORT_PLAN.md`.
- Checked (Linux): 461 checks; `battle-info`, `mouse-shops`, `quit-game`, `fight` pass. Not seen: Windows.

## 2026-11-28: U74, the quest guide's world-map marks half size, a shape each (Q80)
- `src/ui/menus/WorldMap.cpp`, `docs/BUGS.md`, `docs/PORT_PLAN.md` (also B104's two ways into the battle's pause).
- Checked (Linux): 461 checks; `quest-guide` passes; a throwaway: Start on the turn opens the party page, L to the
  options, R back. Not seen: Windows.

## 2026-11-28: U75, the quest line's letter stubs; the K with its page; a left click is A walking; a longer F11 note (B105-B107)
- `src/port/image2d_sharp.cpp` (a part's texels fill its rounded rectangle), `port/check_gfx.cpp` (the three steps),
  `include/port/button_icons.h`, `src/port/button_icons.cpp`, `src/ui/menus/party/BigAssMenu.cpp` (the K clipped),
  `src/port/pad.cpp` (the walking click), `port/debug_window.cpp` (the note's length), `docs/BUGS.md`,
  `docs/PORT_PLAN.md`.
- Checked (Linux): 461 checks; `quest-guide`, `guide-o19`, `chest-lock`, `mouse-back`, `mouse-menus`, `mouse-party`,
  `mouse-battle` pass. Not seen: Windows.

## 2026-11-28: U76, TURN ORDER as portraits along the top (Q81)
- `include/port/turn_order.h`, `src/port/turn_order.cpp` (the row), `include/port/shadow_plate.h`,
  `src/port/shadow_plate.cpp` (`Port_ShadowPlateTinted`), `src/combat/ui/Gui.cpp` (the side portraits hidden),
  `include/port/enhance.h`, `src/port/enhance.cpp` (ORIGINAL / PORTRAITS), `port/check_data.cpp` (the row's list),
  `tools/port/scripts/turn-order.txt`, `tools/port/scripts/enhance-all.txt`, `CHANGES.md`, `docs/BUGS.md`,
  `docs/PORT_PLAN.md`.
- Checked (Linux): 462 checks; `turn-order`, `enhance-all`, `fight`, `aim-info`, `battle-info` pass. Not seen: Windows.

## 2026-11-28: U76b, the portrait row centred, spaced, filling the top (Q81)
- `include/port/turn_order.h`, `src/port/turn_order.cpp`, `docs/BUGS.md`, `docs/PORT_PLAN.md`.
- Checked (Linux): 462 checks; `turn-order` passes; a throwaway fight with 8 rats. Not seen: Windows.

## 2026-11-28: U76c, the row's bars, no plate; the world map's quest marks in colours that show (Q81, Q80)
- `include/port/turn_order.h`, `src/port/turn_order.cpp` (the bars, no plate), `include/port/shadow_plate.h`,
  `src/port/shadow_plate.cpp` (the tinted plate taken out), `src/ui/menus/WorldMap.cpp` (the marks), `CHANGES.md`,
  `docs/BUGS.md`, `docs/PORT_PLAN.md`.
- Checked (Linux): 462 checks; `turn-order`, `quest-guide`, `battle-info` pass. Not seen: Windows.

## 2026-11-28: U76d, the row's rims back, a pixel wide; the bars' stamina darker; the main quest mark amber (Q81, Q80)
- `include/port/turn_order.h`, `src/port/turn_order.cpp`, `include/port/shadow_plate.h`, `src/port/shadow_plate.cpp`
  (the tinted plate back), `src/ui/menus/WorldMap.cpp`, `CHANGES.md`, `docs/BUGS.md`, `docs/PORT_PLAN.md`.
- Checked (Linux): 462 checks; `turn-order`, `quest-guide`, `battle-info` pass. Not seen: Windows.

## 2026-11-28: U76e, TURN ORDER shows the next round as it will be; the row closes when the battle ends (Q81)
- `src/combat/Turn.cpp` (the next round drawn ahead and used), `src/combat/Encounter.cpp` (forgotten at a battle's
  start), `include/port/turn_order.h`, `src/port/turn_order.cpp`, `port/check_data.cpp`, `CHANGES.md`, `docs/BUGS.md`,
  `docs/PORT_PLAN.md`.
- Checked (Linux): 462 checks; `turn-order`, `fight`, `enhance-all`, `aim-info`, `battle-info` pass; a throwaway of
  four rounds (each began as shown). Not seen: Windows.

## 2026-11-28: U76f, the side portraits hidden in the battle's pause too (Q81)
- `include/ui/widgets/WidgetBorg8Combat.h`, `src/combat/ui/Gui.cpp`, `docs/BUGS.md`, `docs/PORT_PLAN.md`.
- Checked (Linux): 462 checks; `turn-order`, `fight`, `battle-info` pass. Not seen: Windows.

## 2026-11-28: U77, the stone portals: "Portal found", and a question to travel; the victory's black with its page (Q82, B108)
- `src/game/PauseMenu.cpp` (B108), `include/port/portal.h`, `src/port/portal.cpp` (new), `src/world/ObjectJumpTables.cpp` (the trigger's hook),
  `src/world/VoxelFuncs.cpp` (the frame), `port/check_borg.cpp` (`AMANN_CELL_OBJECTS`), `tools/port/scripts/portals.txt`
  (new), `tools/port/check/everything.txt`, `CHANGES.md`, `docs/BUGS.md`, `docs/PORT_PLAN.md`.
- Checked (Linux): 462 checks; `portals`, `chest-lock`, `trek-popup`, `quest-guide`, `tools-world`, `door-arrivals`,
  `guide-o19`, `fight`, `turn-order`, `battle-info` pass. Not seen: Windows.

## 2026-11-28: U78, the victory's darkening over the whole window; pad labels on connecting; a click to aim, a click to attack (B108, B109, Q83)
- `src/game/PauseMenu.cpp`, `port/main.cpp`, `src/port/mouse_battle.cpp`, `tools/port/scripts/mouse-battle.txt`,
  `tools/port/scripts/mouse-battle-2.txt`, `tools/port/scripts/aim-info.txt`, `CHANGES.md`, `docs/BUGS.md`,
  `docs/PORT_PLAN.md`.
- Checked (Linux): 462 checks; `mouse-battle`, `mouse-battle-2`, `aim-info` pass. Not seen: Windows.

## 2026-11-28: U78b, the victory's darkening at 90% (B108)
- `src/game/PauseMenu.cpp`, `docs/BUGS.md`, `docs/PORT_PLAN.md`.
- Checked (Linux): 462 checks. Not seen: Windows.

## 2026-11-30: U79, the camera smoothed near objects; the hut's quest line (B110, B111)
- `src/engine/camera/Camera.cpp` (`Port_CameraViewPos`), `src/port/guide.cpp`, `CHANGES.md`, `docs/BUGS.md`,
  `docs/PORT_PLAN.md`.
- Checked (Linux): 462 checks; `camera`, `room-camera`, `door-arrivals`, `chaos-tower`, `bug-b84`, `quest-guide`
  pass; throwaway walks in Gwernia Castle (7, 5) and the Overworld (11, 8) with the view's step logged. Not seen:
  Windows.

## 2026-11-30: U79b, U80: the camera round pillars; a conversation's far plane with DRAW DISTANCE (B110, B112)
- `src/engine/camera/Camera.cpp`, `src/world/ZoneEngine.cpp`, `docs/BUGS.md`, `docs/PORT_PLAN.md`.
- Checked (Linux): 462 checks; `camera`, `room-camera`, `door-arrivals`, `chaos-tower`, `bug-b84`, `cutscene-speed`
  pass; throwaway walks round Gwernia Castle's pillars with the view's step logged. Not seen: Windows.

## 2026-11-30: U79c, the camera not so close, not straight down (B110)
- `src/engine/camera/Camera.cpp`, `docs/BUGS.md`, `docs/PORT_PLAN.md`.
- Checked (Linux): 462 checks; `camera`, `room-camera`, `door-arrivals`, `chaos-tower`, `bug-b84` pass. Not seen:
  Windows.

## 2026-11-30: U81, a free camera: the N64's one-stick helpers taken out (B110)
- `include/engine/camera/Camera.h`, `src/engine/camera/Camera.cpp` (`Port_CameraFree`, Mode0, Mode1), `src/world/Actor.cpp`,
  `src/world/ActorMove.cpp`, `CHANGES.md`, `docs/BUGS.md`, `docs/PORT_PLAN.md`.
- Checked (Linux): 462 checks; `camera`, `room-camera`, `door-arrivals`, `chaos-tower`, `bug-b84`, `cutscene-speed`,
  `quest-guide`, `fight`, `tools-world` pass. Not seen: Windows.

## 2026-11-30: U82, the free camera slides round what's in its way; the AUTOSAVING note centred (B110, B113)
- `include/engine/camera/Camera.h`, `src/engine/camera/Camera.cpp`, `src/world/Actor.cpp`, `src/port/autosave.cpp`,
  `docs/BUGS.md`, `docs/PORT_PLAN.md`.
- Checked (Linux): 462 checks; `autosave`, `camera`, `room-camera`, `door-arrivals`, `chaos-tower`, `bug-b84`,
  `cutscene-speed`, `quest-guide`, `fight` pass; a throwaway walk in Gwernia Castle (15, 9) with the view logged. Not
  seen: Windows.

## 2026-12-01: U83, the camera's last pull (a floor test looking too shallow); a note when a pad connects (B110, Q84)
- `src/engine/camera/Camera.cpp`, `include/port/controls_help.h`, `src/port/controls_help.cpp`, `port/main.cpp`,
  `port/debug_window.cpp`, `CHANGES.md`, `docs/BUGS.md`, `docs/PORT_PLAN.md`.
- Checked (Linux): 462 checks; `camera`, `room-camera`, `door-arrivals`, `chaos-tower`, `bug-b84`, `cutscene-speed`
  pass; throwaway runs in Gwernia Castle (15, 7) and (15, 9) with the view logged. Not seen: Windows.

## 2026-12-01: U84, the camera through low things; a sprint note; the pointer back when the pad goes (B110, Q85, B114)
- `include/engine/collision/collide.h`, `src/engine/collision/MapCollision.cpp`, `src/engine/camera/Camera.cpp`,
  `include/port/sprint.h`, `src/port/sprint.cpp`, `src/game/GameTrek.cpp`, `port/main.cpp`, `CHANGES.md`,
  `docs/BUGS.md`, `docs/PORT_PLAN.md`.
- Checked (Linux): 462 checks; `camera`, `room-camera`, `door-arrivals`, `chaos-tower`, `bug-b84`, `cutscene-speed`,
  `sprint`, `mouse-menus`, `mouse-back` pass. Not seen: Windows.

## 2026-12-01: U85, the sprint note's space; the pointer with MOUSE IN MENUS off (Q85, B114)
- `src/port/sprint.cpp`, `src/port/mouse_menu.cpp`, `include/port/mouse_menu.h`,
  `src/ui/menus/options/OptionsConfig.cpp`, `port/main.cpp`, `CHANGES.md`, `docs/BUGS.md`, `docs/PORT_PLAN.md`.
- Checked (Linux): 462 checks; `mouse-menus`, `mouse-back`, `menus` pass; `port/main.cpp` syntax. Not seen: Windows.

## 2026-12-01: U86, the camera: no snap, no hang-back, no bob near walls (B110)
- `src/engine/camera/Camera.cpp`, `CHANGES.md`, `docs/BUGS.md`, `docs/PORT_PLAN.md`.
- Checked (Linux): 462 checks; `camera`, `room-camera`, `door-arrivals`, `chaos-tower`, `bug-b84`, `cutscene-speed`
  pass. Not seen: Windows.

## 2026-12-01: U87, OLD CONTROLLERS: SDL's DirectInput off by default (Q84)
- `include/port/old_pads.h` (new), `src/port/old_pads.cpp` (new), `src/ui/menus/options/OptionsConfig.cpp`,
  `port/main.cpp` (also the temporary timing taken out), `CHANGES.md`, `docs/BUGS.md`, `docs/PORT_PLAN.md`.
- Checked (Linux): 462 checks; `menus` passes; `port/main.cpp` syntax. Not seen: Windows.

## 2026-12-01: U88, a menu's upscaled pictures made in the background (Q86)
- `src/port/image2d_sharp.cpp`, `src/port/upscale.cpp`, `include/port/image2d.h`, `port/main.cpp`, `CHANGES.md`,
  `docs/BUGS.md`, `docs/PORT_PLAN.md`.
- Checked (Linux): 462 checks; `menus`, `mouse-menus` pass; `menus` with async on passes; `upscale.cpp`'s output the
  same bytes as before (40 random pictures). Not seen: Windows.

## 2026-12-01: U89, every report holds the camera's last 10 seconds (B115)
- `src/engine/camera/Camera.cpp`, `src/port/report.cpp`, `docs/BUGS.md`, `docs/PORT_PLAN.md`.
- Checked (Linux): 462 checks; a scripted `report` writes `camera.txt`. Not seen: Windows.

## 2026-12-01: U90, the held camera turns from where it is (B115)
- `src/engine/camera/Camera.cpp`, `docs/BUGS.md`, `docs/PORT_PLAN.md`.
- Checked (Linux): 462 checks; `camera`, `room-camera`, `door-arrivals`, `chaos-tower` pass. Not seen: Windows.

## 2026-12-02: U91 and U92, the tree walls stop the view on the Overworld; menus keep the land loaded (B116, B117)
- `src/engine/camera/Camera.cpp`, `src/game/GameTrek.cpp`, `docs/BUGS.md`, `docs/PORT_PLAN.md`.
- Checked (Linux): 462 checks; `camera`, `room-camera`, `door-arrivals`, `chaos-tower`, `bug-b84`, `trainer-close`,
  `menus`, `mouse-menus`, `pause` pass; `pause`'s recording differs in its last 2 seconds (the menu open). Not seen:
  Windows.

## 2026-12-02: U93, the skip's hold is 3 seconds on Windows too (Q87)
- `include/port/dialog_skip.h`, `src/port/dialog_skip.cpp`, `docs/BUGS.md`, `docs/PORT_PLAN.md`.
- Checked (Linux): 462 checks; `conversation-skip` passes. Not seen: Windows.

## 2026-12-02: U94, the held camera keeps its turn across a cell edge (B118)
- `src/engine/camera/Camera.cpp`, `docs/BUGS.md`, `docs/PORT_PLAN.md`.
- Checked (Linux): 462 checks; `camera`, `room-camera`, `door-arrivals`, `chaos-tower` pass; the report's save over
  the cell edge: 1.4 degrees a frame at most (48 before). Not seen: Windows.

## 2026-12-02: U95, the pause menu opens in a battle (B119)
- `src/port/guide.cpp`, `tools/port/scripts/bug-b119-battle-pause.txt` (new), `tools/port/check/everything.txt`,
  `docs/BUGS.md`, `docs/PORT_PLAN.md`.
- Checked (Linux): 462 checks; `bug-b119-battle-pause`, `quest-guide`, `guide-o19`, `battle-info`, `pause` pass
  (`pause` gave 980bac85..., as since U92). Not seen: Windows.

## 2026-12-02: U96, RUN SPEED (Q88)
- `include/port/sprint.h`, `src/port/sprint.cpp`, `src/world/Actor.cpp`, `src/engine/camera/Camera.cpp`,
  `src/ui/menus/options/OptionsConfig.cpp`, `port/main.cpp`, `src/port/script.cpp`, `src/port/report.cpp`,
  `tools/port/scripts/run-speed.txt` (new), `tools/port/scripts/menus.txt`, `tools/port/check/everything.txt`,
  `docs/BUGS.md`, `docs/PORT_PLAN.md`, `CHANGES.md`.
- Checked (Linux): 462 checks; `run-speed`, `sprint`, `menus`, `camera`, `room-camera`, `door-arrivals`,
  `chaos-tower` pass; the follow's gap about 0.5 at paces 1, 1.5 and 2.5. Not seen: Windows.

## 2026-12-02: U97, party members in a shop (B120); RUN SPEED's help line (Q88)
- `src/ui/menus/party/DollMenuControl.cpp`, `src/ui/menus/party/DollMenu.cpp`, `src/port/tools.cpp`,
  `src/ui/menus/options/OptionsConfig.cpp`, `tools/port/scripts/bug-b120-shop-members.txt` (new),
  `tools/port/check/everything.txt`, `docs/BUGS.md`, `docs/PORT_PLAN.md`, `CHANGES.md`.
- Checked (Linux): 462 checks; `bug-b120-shop-members`, `mouse-shops`, `shop-tour-tools`, `terminor-shop`,
  `mouse-party` pass. Not seen: Windows.

## 2026-12-02: U98, INVENTORY SECTIONS (Q89)
- `include/port/inv_sections.h` (new), `src/port/inv_sections.cpp` (new), `include/ui/widgets/DollMenu.h`,
  `include/ui/widgets/WidgetTrainShop.h`, `src/ui/menus/party/DollMenuLists.cpp`, `src/ui/menus/shops/InvShop.cpp`,
  `src/ui/menus/shops/Barter.cpp`, `src/ui/menus/options/OptionsConfig.cpp`, `port/main.cpp`, `src/port/script.cpp`,
  `src/port/report.cpp`, `tools/port/scripts/inventory-sections.txt` (new), `tools/port/check/everything.txt`,
  `docs/BUGS.md`, `docs/PORT_PLAN.md`, `CHANGES.md`.
- Two headers' layouts changed (`DollMenuLists::menus[8]`, `WidgetInvShop::portSection`): on Linux the 243 files that
  include them were built again.
- Checked (Linux): 462 checks; `inventory-sections`, `mouse-party`, `menus`, `mouse-shops`, `shop-tour-tools`,
  `battle-info`, `bug-b120-shop-members` pass; the pages in a battle's pause menu. Not seen: Windows.

## 2026-12-02: U99, equipping in a shop (Q90)
- `include/port/shop_equip.h` (new), `src/port/shop_equip.cpp` (new), `include/ui/widgets/WidgetBarter.h`,
  `include/ui/widgets/PauseWidget.h`, `src/ui/menus/shops/Barter.cpp`, `src/ui/menus/party/BigAssMenu.cpp`,
  `src/ui/menus/party/BigAssMenuOpen.cpp`, `src/port/controls_help.cpp`, `src/port/script.cpp`,
  `tools/port/scripts/shop-equip.txt` (new), `tools/port/check/everything.txt`, `docs/BUGS.md`, `docs/PORT_PLAN.md`,
  `CHANGES.md`.
- `WidgetBarter` gained a member: on Linux the 242 files that include it were built again.
- Checked (Linux): 462 checks; `shop-equip`, `shop-tour-tools`, `mouse-shops`, `inventory-sections`, `menus`,
  `price-details`, `bug-b120-shop-members`, `mouse-party` pass. Not seen: Windows.

## 2026-12-03: U98b, the inventory's pages to the right of ALL (Q89); U98c, their titles 3 lower
- `src/ui/menus/shops/InvShop.cpp`, `src/ui/menus/party/DollMenuLists.cpp`, `include/ui/widgets/DollMenu.h`, `include/port/inv_sections.h`,
  `tools/port/scripts/inventory-sections.txt`, `docs/BUGS.md`, `docs/PORT_PLAN.md`, `CHANGES.md`.
- Checked (Linux): 462 checks; `inventory-sections`, `mouse-party`, `shop-equip`, `menus` pass. Not seen: Windows.

## 2026-12-03: U98d, the inventory's sections as tabs, changed with C-up (Q89)
- `include/ui/widgets/DollMenu.h` and `src/ui/menus/party/DollMenuLists.cpp` (back as before U98),
  `include/ui/widgets/WidgetTrainShop.h`, `src/ui/menus/shops/InvShop.cpp`, `src/ui/menus/party/DollMenuControl.cpp`,
  `src/port/mouse_menu.cpp`, `src/port/tools.cpp`, `include/port/tools.h`, `src/port/script.cpp`,
  `src/port/controls_help.cpp`, `include/port/inv_sections.h`, `tools/port/scripts/inventory-sections.txt`,
  `docs/BUGS.md`, `docs/PORT_PLAN.md`, `CHANGES.md`.
- Two headers' layouts changed again: on Linux the 245 files that include them were built again.
- Checked (Linux): 462 checks; `inventory-sections`, `mouse-party`, `menus`, `shop-equip`, `gear-compare` pass; C-up in
  a battle's pause menu. Not seen: Windows.
- U98e (the same day): the INVENTORY picture smaller between its lines with the tabs, the C-up icon before ALL:
  `src/ui/menus/shops/InvShop.cpp`, `include/ui/widgets/WidgetTrainShop.h` (244 files built again on Linux); 462
  checks; `inventory-sections`, `mouse-party`, `menus` pass.
- U98f: the hint in brackets and bigger (`src/ui/menus/shops/InvShop.cpp`); 462 checks; `inventory-sections`,
  `mouse-party` pass.
- U98g: the (Y) brown and the DETAILS badge "(K)": `src/port/button_icons.cpp`, `include/port/button_icons.h`,
  `src/ui/menus/shops/InvShop.cpp`, `src/ui/menus/party/BigAssMenu.cpp`; 462 checks; `inventory-sections`,
  `mouse-party` pass.

## 2026-12-03: U100, sections in a shop's list (Q91)
- `src/ui/menus/shops/InvShop.cpp`, `include/ui/widgets/WidgetTrainShop.h`, `src/ui/menus/shops/Barter.cpp`,
  `include/ui/widgets/WidgetBarter.h`, `src/port/shop_equip.cpp`, `src/ui/menus/party/DollMenuControl.cpp`,
  `src/port/mouse_menu.cpp`, `src/port/tools.cpp`, `include/port/tools.h`, `src/port/script.cpp`,
  `src/port/controls_help.cpp`, `tools/port/scripts/shop-sections.txt` (new), `tools/port/check/everything.txt`,
  `docs/BUGS.md`, `docs/PORT_PLAN.md`, `CHANGES.md`.
- Two headers' layouts changed: on Linux the 244 files that include them were built again.
- Checked (Linux): 462 checks; `shop-sections`, `shop-equip`, `shop-tour-tools`, `mouse-shops`, `inventory-sections`,
  `price-details`, `bug-b120-shop-members` pass. Not seen: Windows.

## 2026-12-03: U101, a shop's party list by who has it (Q92)
- `src/ui/menus/shops/InvShop.cpp`, `include/ui/widgets/WidgetTrainShop.h`, `src/ui/menus/shops/Barter.cpp`,
  `src/port/mouse_menu.cpp`, `src/port/tools.cpp`, `include/port/tools.h`, `src/port/script.cpp`,
  `src/port/controls_help.cpp`, `tools/port/scripts/shop-member-tabs.txt` (new), `tools/port/check/everything.txt`,
  `docs/BUGS.md`, `docs/PORT_PLAN.md`, `CHANGES.md`.
- `WidgetInvShop` changed again: on Linux the 244 files that include it were built again.
- Checked (Linux): 462 checks; `shop-member-tabs`, `shop-sections`, `shop-equip`, `shop-tour-tools`, `mouse-shops`,
  `inventory-sections`, `bug-b120-shop-members`, `price-details` pass. Not seen: Windows.
- U101b: the party list's tab row 12 in and fitted (`src/ui/menus/shops/InvShop.cpp`, `include/ui/widgets/WidgetTrainShop.h`;
  244 files built again on Linux); 462 checks; `shop-member-tabs`, `inventory-sections`, `shop-sections` pass; four
  members with the longest names: the row at 0.57.

## 2026-12-03: U102, skills in sections (Q93)
- `include/ui/widgets/WidgetTrainShop.h`, `src/ui/menus/shops/TrainShop.cpp`, `src/ui/menus/shops/InvShop.cpp`,
  `src/ui/menus/shops/SkillTrain.cpp`, `src/ui/menus/party/DollMenuControl.cpp`, `src/port/mouse_menu.cpp`,
  `src/port/tools.cpp`, `include/port/tools.h`, `src/port/script.cpp`, `src/port/controls_help.cpp`,
  `tools/port/scripts/skill-sections.txt` (new), `tools/port/check/everything.txt`, `docs/BUGS.md`,
  `docs/PORT_PLAN.md`, `CHANGES.md`.
- `WidgetTrainShop`'s layout changed: on Linux the 244 files that include it were built again.
- Checked (Linux): 462 checks; `skill-sections`, `inventory-sections`, `shop-sections`, `shop-member-tabs`,
  `mouse-party`, `shop-tour-tools`, `mouse-shops`, `menus` pass. Not seen: Windows.


## 2026-12-08: U103, BATTLE INFO shows every Stamina cost
- `include/port/battle_info.h`, `src/port/battle_info.cpp`, `src/combat/ui/CombatSkills.cpp`,
  `src/combat/ui/CVertMenus.cpp`, `src/ui/menus/crafting/HealerMenu.cpp`, `src/ui/menus/TrapMenu.cpp`,
  `src/gameclasses/Party.cpp`, `src/ui/menus/party/ItemDetail.cpp`, `src/port/enhance.cpp`,
  `tools/port/scripts/stamina-costs.txt` (new), `tools/port/check/everything.txt`, `docs/SKILLS.md`,
  `docs/PORT_PLAN.md`, `CHANGES.md`.
- `battle_info.h` gained declarations only (no layout change): only the changed files were built again.
- Checked (Linux): 462 checks; `stamina-costs`, `battle-info`, `price-details`, `chest-lock`, `bug-b62`,
  `item-details`, `spell-details`, `bug-b57`, `bug-b61`, `bug-b120-shop-members`, `new-game`, `pause`, `late-skip`,
  `video-modes`, `fight` pass. The five sounds' SHA-1s differ from the list (new-game 15d46b78, pause 37cf05ab,
  late-skip f1419bd1, video-modes aa05e6a4, fight 61237dda) on this session's Linux, and new-game gives the same
  15d46b78 with the last commit's files: not this change. Not seen: Windows.


## 2026-12-08: U104, STAMINA COSTS and the skills' Stamina sentences (Q94)
- `include/port/enhance.h`, `src/port/enhance.cpp`, `src/ui/menus/options/OptionsConfig.cpp`,
  `include/port/battle_info.h`, `src/port/battle_info.cpp`, `include/port/skill_details.h`,
  `src/port/skill_details.cpp`, `src/ui/menus/party/ItemDetail.cpp`, `src/gameclasses/Party.cpp`,
  `src/combat/CombatEntity.cpp`, `src/combat/ui/CombatSkills.cpp`, `src/ui/menus/crafting/HealerMenu.cpp`,
  `src/ui/menus/crafting/ArmorCraft.cpp`, `src/ui/menus/TrapMenu.cpp`, `port/check_data.cpp`,
  `tools/port/scripts/stamina-costs.txt`, `docs/SKILLS.md`, `docs/PORT_PLAN.md`, `CHANGES.md`.
- `enhance.h` gained a row: on Linux everything was built again (FORCE=1).
- Checked (Linux): 463 checks (new: the skills' descriptions at ORIGINAL); `stamina-costs`, `price-details` (and a
  copy with STAMINA COSTS on: "Merchant -20 percent, -11 Stamina", "Too tired: needs 11 Stamina"), `battle-info`,
  `chest-lock`, `bug-b62`, `item-details`, `spell-details`, `bug-b57`, `enhance-all`, `enhance-options`,
  `game-settings`, `menus` pass; new-game, pause and late-skip sound as before this change (15d46b78, 37cf05ab,
  f1419bd1: all differ from the list, as found at U103). Not seen: Windows.


## 2026-12-08: U105, the Stamina findings fixed and the rope's notch
- `src/combat/CombatEntity.cpp`, `src/gameclasses/Entity.cpp`, `src/gameclasses/Party.cpp`,
  `include/gameclasses/party.h` (a method added, no layout change), `include/port/battle_info.h`,
  `src/port/battle_info.cpp`, `src/port/skill_details.cpp`, `src/ui/menus/TrapMenu.cpp`,
  `src/ui/menus/party/HealthGold.cpp`, `src/world/Lockpick.cpp`, `tools/port/scripts/stamina-costs.txt`,
  `tools/port/scripts/stamina-pick.txt` (new), `tools/port/check/everything.txt`, `docs/SKILLS.md`,
  `docs/PORT_PLAN.md`, `CHANGES.md`.
- Checked (Linux): 463 checks; `stamina-costs`, `stamina-pick`, a price-details copy (Alaron too tired: "haggle:
  Alaron too tired (needs 11): Brenna haggles (Merchant 2)", "Merchant -10 percent, -13 Stamina"), `price-details`,
  `battle-info`, `chest-lock`, `bug-b62`, `item-details`, `menus`, `mouse-party`, `aim-info`, `battle-stick`, `fight`,
  `new-game` pass; new-game and fight sound as before (15d46b78, 61237dda). Not seen: Windows (the notch).


## 2026-12-08: U106, HUNT's Ranger roll
- `src/port/hunt.cpp`, `include/port/hunt.h`, `src/combat/GameCombat.cpp`, `tools/port/scripts/hunt-ranger.txt` (new),
  `tools/port/check/everything.txt`, `docs/PORT_PLAN.md`, `CHANGES.md`.
- `hunt.h` gained a function: its six files built again.
- Checked (Linux): 463 checks; `hunt-ranger` ("alaron leads the party in unseen (-2 stamina). giant rat begins
  action"), `hunt`, `new-game`, `fight` pass; new-game and fight sound as before (15d46b78, 61237dda). Not seen: Windows.


## 2026-12-09: U107, bug sweep 5's port bugs (B126-B129)
- `src/ui/menus/shops/BarterConfirm.cpp`, `src/gameclasses/PartyInventory.cpp`, `include/gameclasses/PartyInventory.h`
  (a method added, no layout change), `src/port/shop_equip.cpp`, `include/port/shop_equip.h`, `src/port/save_picture.cpp`,
  `include/port/save_picture.h`, `src/port/autosave.cpp`, `src/save/contpak/ContPakData.cpp`,
  `src/save/contpak/ContPakWidget.cpp`, `src/port/cart_travel.cpp`, `include/port/cart_travel.h`,
  `src/world/ObjectJumpTables.cpp`, `src/port/report.cpp`, `include/port/report.h`, `port/check_data.cpp`,
  `port/check_contpak.cpp`, `tools/port/scripts/bug-b126-two-stacks-sell.txt`, `bug-b126-two-stacks-equip.txt`,
  `bug-b128-cart-off.txt` (new), `tools/port/check/everything.txt`, `docs/PORT_PLAN.md`, `docs/BUGS.md`, `CHANGES.md`
  (its "New since" count caught up with U105's five as well: 61 more, 92 in all).
- `shop_equip.h`'s two functions gained a slot (with a default): their only callers are in `shop_equip.cpp`.
- Checked (Linux): 466 checks (new: the save pictures' rule; real saves on both paks; F11 in the note box); the three
  new scripts, `bug-b17`, `bug-b61`, `bug-b120-shop-members`, `shop-equip`, `shop-sections`, `shop-member-tabs`,
  `mouse-shops`, `terminor-shop`, `inventory-sections`, `shop-tour-tools`, `cart-travel`, `autosave`, `save-slots`,
  `save-fixes`, `report-save`, `stamina-costs`, `price-details`, `chest-lock`, `new-game`, `fight` pass.
- Sounds: this session's machine (after the desktop app's restart) gives new-game 89a24b28 and fight 2a3c3746, for
  U107 and for a build of HEAD's versions of the changed files alike (U106's machine: 15d46b78, 61237dda); so U107
  changes no sound. Not seen: Windows (the pictures need its frames).


## 2026-12-09: U108, a cart ride wears potions and spells down (B130)
- `src/port/cart_travel.cpp`, `include/port/cart_travel.h` (a constant added), `src/port/tools.cpp`,
  `include/port/tools.h`, `src/port/script.cpp`, `port/check_borg.cpp`, `tools/port/scripts/bug-b130-cart-effects.txt`
  (new), `tools/port/check/everything.txt`, `docs/PORT_PLAN.md`, `docs/BUGS.md`, `CHANGES.md`.
- Checked (Linux): 466 checks (the free-flag check holds 4980 too); `bug-b130-cart-effects`, `cart-travel`,
  `bug-b128-cart-off`, `dismiss-potion` pass. Not seen: Windows.


## 2026-12-09: U109, Gwernia's cart on the bluff by the tree
- `src/port/cart_travel.cpp` (Gwernia's row of `kTowns`), `port/check_borg.cpp` (`CheckCartObjects`: map 4247),
  `port/check_data.cpp` (the fares: Gwernia-Talewok 5 cells), `tools/port/scripts/cart-travel.txt`,
  `bug-b128-cart-off.txt`, `bug-b130-cart-effects.txt`, `docs/PORT_PLAN.md`.
- The spot: Jeremy's report 2026-12-09-204008 (moved to reports/old), its save loaded on Linux with a throwaway floor
  probe (a copy of tools.cpp in $HOME/k1/probe: the floor's height around the player, walls at body height).
- Checked (Linux): 466 checks; `cart-travel` (Ugarit to Gwernia arrives at (58.2, -25.8, 19.8) in (13, 8)),
  `bug-b128-cart-off`, `bug-b130-cart-effects` pass. Not seen: Windows.


## 2026-12-09: U110, Gwernia's cart there from the start
- `src/port/cart_travel.cpp` (Gwernia's flag 63 to 1), `port/check_borg.cpp` (`CheckCartObjects`: flag C 1),
  `tools/port/scripts/cart-travel.txt`, `bug-b128-cart-off.txt`, `bug-b130-cart-effects.txt` (no flag 63),
  `docs/PORT_PLAN.md`, `CHANGES.md`.
- Why: Jeremy's report 2026-12-09-205347 (moved to reports/old): flags 51 set, 63 not (`AMANN_FIND_FLAGS=63` in the data
  check: 63 is set only by dialogue 923, the castle's return scene).
- Checked (Linux): 466 checks; `cart-travel`, `bug-b128-cart-off`, `bug-b130-cart-effects` pass; a new game with no
  flags set: the carter on the bluff (object 104 at (62.0, 24.5)) and his box ("0 towns"). Not seen: Windows.


## 2026-12-09: U111, the two decompressors replaced by MIT-licensed ones
- `src/lib/LZ01.cpp`, `src/lib/LZB.cpp`, `include/lib/decompress.h` (the result codes; the unused unpackers' declarations
  gone), `port/check_data.cpp` (28 fillers), `THIRD_PARTY.md`, `src/lib/README.md`, `docs/PORT_PLAN.md`.
- The room given is now a limit; 0 means none (`RomString::Load` and `CinematicText::LoadNextLine` pass 0).
- Checked (Linux): HEAD's two files against the new ones: the 14,047 packed Borg files, 1,726 LZO streams found in the
  ROM outside the Borg files, and the streams the data check, the story run and ten scripts load: no differences. 40,000
  rounds of damaged data under the address and undefined-behaviour sanitizers: none found. 466 checks; the story run;
  new-game 15d46b78 and fight 61237dda, as before. `menus` fails with HEAD's files too (since U108 `expect effects 100`,
  the volume, is taken as U108's `expect effects <member> <n>`). Not seen: Windows.


## 2026-12-09: U112, the `menus` script passes again
- `src/port/script.cpp`, `include/port/tools.h` (a comment), `tools/port/scripts/bug-b130-cart-effects.txt`,
  `docs/PORT_PLAN.md`: U108's `expect effects <member> <n>` is now `expect active-effects`.
- Checked (Linux): 466 checks; `menus` and `bug-b130-cart-effects` pass. Not seen: Windows.

## 2026-12-12: U113, a trainer says why a lesson can't be bought (Q95)
- `include/ui/widgets/WidgetTrainShop.h`, `include/ui/widgets/DollMenu.h`, `src/ui/menus/shops/SkillTrain.cpp`,
  `src/ui/menus/shops/SpellTrain.cpp`, `src/ui/menus/party/MenuSpells.cpp`, `src/port/tools.cpp`,
  `tools/port/scripts/trainer-reasons.txt` (new), `tools/port/check/everything.txt`, `docs/BUGS.md`,
  `docs/PORT_PLAN.md`, `CHANGES.md`.
- Built from clean on Linux (the work folder was cleared); 466 checks; `trainer-reasons`, `skill-sections`,
  `shop-tour-tools`, `mouse-shops`, `mouse-party`, `inventory-sections`, `trainer-close` pass. Not seen: Windows.
