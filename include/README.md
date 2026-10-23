# include/: the game's headers, sorted by system

The headers follow the same folders as `src/` (see [src/README.md](../src/README.md)): the types, classes
and function declarations of one system live in `include/<system>/`, and code includes them as
`#include "<system>/name.h"`. Each header starts with a short block saying what it describes, and a
`// Code:` line naming the `.cpp` files that define its functions (`none` for a pure data layout).

| Folder | What it holds |
|---|---|
| `engine/` (+ `camera/`, `collision/`) | graphics, maths, memory, controllers, ROM copying, particles, the camera, collision |
| `borg/` (+ `borg9/`) | the Borg asset formats (one header per Borg type) and the loader |
| `audio/` | sound effects |
| `world/` | the zone engine, maps, sky and weather, map objects, actors, wanderers |
| `game/` (+ `title/`) | the game loop and states, event flags, cheats, game over, the title screen |
| `gameclasses/` | characters, the party, items, stats, skills, spells, potions, inventories |
| `data/` | the databases (armor, weapons, items, chests, shops, dialogue entities) |
| `combat/` | combat entities, turns, the grid, AI, combat menus and effects |
| `dialogue/` | dialogue and cinematics |
| `ui/` (+ `widgets/`, `menus/`, `menus/crafting/`) | the font, GUI animations, the widget classes, the menus |
| `save/` (+ `contpak/`) | save files and the Controller Pak |
| `lib/` | strings, sorting, CRC, decompression |
| `debug/` | debug printing |

**At the top** (used everywhere): `typedefs.h` (the basic types), `globals.h` (the big global state),
`include_rom.h` (parking a function: the build uses the ROM's bytes), `versions.h` (game version
switches), `debug.h`, and `unkFuncs.h` / `unkStructs.h` (functions and structs whose system isn't known yet).

**Rules** (the game's compiler, GCC 2.95, accepts nothing else): no namespaces (use `struct X { static ...; };`),
no global variable definitions (only `extern`), no member default values, no field named like its own type,
forward declarations as `struct X;` / `class X;`, GNU `args...` macros, `__typeof__` instead of `decltype`,
and no anonymous structs inside unions. Every header must compile on its own:
`bash legacy/n64/scripts/header_check.sh` (also run by `legacy/n64/scripts/eg291_all.sh`) ends `HEADERS: OK`.
