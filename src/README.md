# src/: the game's code, sorted by system

Each `.cpp` file here is one source file of the original game (one piece of the ROM), rewritten in C++
that compiles back to the same bytes. The folders group the files by the part of the game they belong to.
Each folder's README explains its system in plain words; each file's header block says what the file does,
who uses it and where it sits in the ROM.

| Folder | What it is | Guide |
|---|---|---|
| `engine/` | between libultra and the game: start-up, main loop, drawing, controllers, memory, maths, camera, particles, collision | [engine/README.md](engine/README.md) |
| `borg/` | the "Borg" asset files (textures, models, animations, pictures, map data, sounds, scripts): loading and freeing them | [borg/README.md](borg/README.md) |
| `audio/` | music, map sounds, sound effects, the sound thread | [audio/README.md](audio/README.md) |
| `world/` | walking around: the map near the player, things on it, actors, sky and weather | [world/README.md](world/README.md) |
| `game/` | which part of the game runs each frame (title, trek, combat, pause, dialogue...), story flags, title screen | [game/README.md](game/README.md) |
| `gameclasses/` | characters, the party, items, stats, skills, spells, potions | [gameclasses/README.md](gameclasses/README.md) |
| `data/` | the game's tables (weapons, armor, items, spells, monsters, chests, shops), copied from the ROM at start-up | [data/README.md](data/README.md) |
| `combat/` | battles: set-up, the grid, turns, AI, menus, effects, loot | [combat/README.md](combat/README.md) |
| `dialogue/` | conversations, scripted scenes, signs and books, cinematics and their captions | [dialogue/README.md](dialogue/README.md) |
| `ui/widgets/` | the widget classes every menu is built from (text, pictures, lists, menus) | [ui/widgets/README.md](ui/widgets/README.md) |
| `ui/menus/` and `ui/` | the menus (pause, shops, crafting, options, title...); `ui/` itself: font, icons, menu animations, portraits, sundial | [ui/menus/README.md](ui/menus/README.md) |
| `save/` | save files on the Controller Pak and the menus for it (`contpak/`) | [save/README.md](save/README.md) |
| `lib/` | general helpers: strings, sorting, checksums, decompression, text unscrambling | [lib/README.md](lib/README.md) |
| `debug/` | the debug tools the retail game still calls (switched off inside) | [debug/README.md](debug/README.md) |

**`<system>/globals/`** folders hold global variables whose original file isn't known yet. They are not
built; each moves into its real file once that file is written.

**Reading a file**
- `// BUILD: <name> <ROM offset>` under the header block: the file is finished and built into the ROM.
- `INCLUDE_ROM(...)` or `// PARKED:`: a function that doesn't compile to the ROM's bytes yet. The build
  uses the ROM's own bytes for it, and the C++ below it shows what it does.
- `// NOT MATCHING YET (<kind>): <why>`: an unfinished function.
- `// written this way to match the original: <what>`: an odd-looking shape that the original compiler
  needs to give the same bytes.

The headers are in `include/` (included as `"<system>/name.h"`; map: [include/README.md](../include/README.md)). How to build: [the main README's Building section](../README.md#building). The old N64 build and its checking scripts are archived in [legacy/n64/](../legacy/n64/scripts/README.md).
