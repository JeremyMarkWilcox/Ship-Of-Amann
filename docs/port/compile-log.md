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
the latest tag. `port/main.cpp` opens a window titled "Gwernia Reborn (DirectX 11)", runs empty frames and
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
- **The window title gets the renderer's name appended** ("Gwernia Reborn (DirectX 11)"): libultraship's
  DXGI backend builds it as `"<name> (<API>)"`. Changing that needs a libultraship change.
- **Debug builds on Windows open a separate console window**: libultraship's Logger frees the program's
  console and allocates a new one, so stdout/stderr go there, not to a pipe or CLion's run window. The log
  file is `logs/Gwernia Reborn.log` next to the executable.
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
