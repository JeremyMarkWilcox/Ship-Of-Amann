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
