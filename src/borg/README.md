# borg/ — the Borg asset system

"Borg" is the name the game uses for its **asset files**: textures, models,
animations, 2D pictures, map collision data, sounds, music and dialogue
scripts. They are stored in the cartridge ROM, mostly compressed, and are
loaded into RAM when needed. This folder has the code that loads, frees,
prepares and draws them.

## The 15 Borg types

Every Borg file has a number (its *index*) and a *type*. A listing table in
the ROM (`BorgListing`, see `include/borg/borgHead.h`) gives each file's
type, compression, size in ROM, size in RAM and position.

| Type | What it holds | Header (`include/borg/`) | Code |
|---|---|---|---|
| 0 | unused ("GEN") | — | BorgMain.cpp |
| 1 | a texture (pixels for the RDP; some are "moving" textures that scroll) | borg1.h | BorgMain.cpp, Anim.cpp (loading into texture memory, scrolling) |
| 2 | geometry: vertices, display lists, materials of one model piece | borg2.h | BorgMain.cpp, Anim.cpp |
| 3 | a camera perspective (projection matrix, viewport) | borg3.h | BorgMain.cpp, Scene.cpp |
| 4 | a light | borg4.h | BorgMain.cpp, Anim.cpp |
| 5 | a model ("scene"): its parts (transforms), lights, geometry, textures, camera | borg5.h | BorgMain.cpp, Anim.cpp, Scene.cpp |
| 6 | an animation: tracks that move a model's parts over time | borg6.h | BorgMain.cpp, Anim.cpp |
| 7 | an animated object ("actor" model): animation sets, and branches between them | borg7.h | BorgMain.cpp, Anim.cpp |
| 8 | a 2D picture (menus, fonts, logos, portraits) | borg8.h | Image.cpp |
| 9 | a map's collision data (triangles, sections, voxel objects) | borg9.h, borg9/ | CollisionZone.cpp |
| 10 | collision material (unused by the game) | — | CollisionMaterial.cpp |
| 11 | a sound sample | borg11.h | Sample.cpp |
| 12 | a piece of music (and the samples it plays as instruments) | borg12.h | DCMModule.cpp |
| 13 | a dialogue script (commands, actors, text) | borg13.h | Dialog.cpp |
| 14 | "game states" (unused by the game) | — | GameStates.cpp |

## How loading works

`getBorgItem(index)` in **BorgMain.cpp** is the heart of it:

1. It looks the file up in the listing table.
2. Some types are shared: if the file is already loaded, it only counts up a
   user counter and returns the same header.
3. Otherwise it allocates memory, copies the file from the ROM and unpacks it
   (`decompressBorg`).
4. Then it calls the type's two set-up functions from the tables
   `borg_funcs_a` / `borg_funcs_b`:
   - **func_a** turns the offsets stored in the file into real pointers
     ("fix-ups"),
   - **func_b** makes the header and loads any files this one needs (a model
     loads its textures, geometry, lights and camera; music loads its
     samples).

Every type also has a **free** function. Shared files are only freed when
the last user lets go (`dec_borg_count`). `borg_mem[]` and `borg_count[]`
keep the memory used and the number of files loaded per type.

Two helper queues sit next to the loader:

- **AllocQueue.cpp**, the load queue: requests to load something later, a
  little each frame, so the game doesn't stall.
- **FreeQueue.cpp**, the free queue: things to free a few frames later, once
  nothing draws them any more (the `FREEQ...` macros in `freeQueue.h`).

## Models, animations and drawing (Anim.cpp, Scene.cpp)

A **scene** (`SceneData`, `include/borg/SceneData.h`) is one model being
drawn: a loaded Borg 5 file plus everything needed to draw it:

- matrix A (the model's place in the world) and matrix B (its camera)
- colour, tint and fog
- the scene's own lights
- the animations attached to it
- the locators (named points, like the hand that holds a weapon)

**Scene.cpp** is the `Scene` class: about 80 small functions that read or
change a scene.

**Anim.cpp** does the work:

- **Matrices:** each model part (`Borg5Transform`) has a transform type
  (`Borg5Transform_op0`..`op4`). `ComputeSceneMatrices` builds every part's
  matrix from its parent's. Each part keeps its matrices in a
  `Borg5Struct2` (`Borg5Transform::matrices`).
- **Animations (Borg 6):** an animation has tracks (`Borg6Struct4`), and each
  track has channels (`Borg6Struct5`). Each channel steps through key frames
  (`Borg6Struct3`: frame number, a bit mask of which values the key has, and
  the values). `AdvanceTrack` moves one tick, and `ApplyTrack` writes the
  values into the model part (or the material, or any float) the track
  animates (`target`).
- **Animated objects (Borg 7):** an object has animation sets (`sets`, the
  one playing is `current`). Branches (`Borg7Struct2`: a `weight` and the set
  to go to) pick the next animation at random when one ends.
  `Borg7_TickAnimation` also reports how far the model moved
  (`lastPos`/`moved`), which the actors use to walk.
- **Drawing:** `BorgAnimDrawSceneRaw` sets up the lights, then runs the
  model's instruction list:
  - load a texture,
  - load a part's matrix,
  - load vertices,
  - draw a display list.

  The render state wanted now (`gRenderState`, an `AnimRenderState`) is
  compared with the one last sent to the RDP (`gRenderStateSent`), so only
  changes are sent. `setStaticMode` and `SetRenderModeAndColor` build each
  material's render mode, combiner and colour.

## 2D pictures (Image.cpp)

Borg 8 pictures are drawn as textured rectangles. `N64BorgImageDraw` cuts a
big picture into strips that fit into the RDP's 4 KB texture memory. It is
used by every widget, font and menu. Positions are given for a 320x240
screen, and `borg8DlistInit` scales them to the real screen size.

## Files at a glance

| File | ROM (Rev 1) | What |
|---|---|---|
| BorgMain.cpp | 0x994D0-0x9B300 | the loader; types 0-7 set-up/free |
| Image.cpp | 0x9B300-0x9DB90 | type 8, drawing pictures and rectangles |
| CollisionZone.cpp | 0x9DB90-0x9DE20 | type 9 |
| DCMModule.cpp | 0x9DE20-0x9E080 | type 12 |
| CollisionMaterial.cpp | 0x9E080-0x9E170 | type 10 |
| Sample.cpp | 0x9E170-0x9E280 | type 11 |
| Dialog.cpp | 0x9E280-0x9E430 | type 13 |
| GameStates.cpp | 0x9E430-0x9E550 | type 14 |
| Scene.cpp | 0x9E550-0x9FF50 | the Scene class |
| Anim.cpp | 0x94320-0x994D0 | matrices, animation, drawing |
| AllocQueue.cpp | 0xCC960-0xCCCB0 | the load queue |
| FreeQueue.cpp | 0xCCCB0-0xCCF20 | the free queue |
| globals/ | — | this folder's global variables, waiting for their real files (not compiled yet) |

## What is still parked (2026-10-13)

These functions are built from the ROM's own bytes for now; the reason is
written above each one in its file.

- **Anim.cpp (11 of 76):**
  - `BorgAnimDrawSceneRaw`: right size and layout, but the registers differ,
    and the ROM saves one more float register.
  - `Borg7_TickAnimation` (35 lines left), `AdvanceTrack` (43),
    `SetRenderModeAndColor` (15), `BorgAnimLoadScene` (10), `takeBranch` (5):
    register and instruction-order choices.
  - `borganim_LoadTextureImage`: the ROM keeps four identical small branches
    apart, but our compiler merges them.
  - `setStaticMode`: our compiler folds a chain of type conversions.
  - `ComputeModelMatrices`: the ROM's stack frame is 8 bytes bigger.
  - `moveBitmap16`, `moveBitmap32`: the order of steps in the inner loops.
- **BorgMain.cpp (4 of 38):**
  - `InitBorgScene` (12 lines), `borg6_func_b`: register choices.
  - `borg5_free`: two registers are swapped.
  - `getBorgItem`: merged tails.
- **Scene.cpp:** `SetLightData`, where the ROM keeps its stores in source
  order.
- **DCMModule / Dialog / GameStates:** `borg12/13/14_func_a`, where the ROM
  finishes each fix-up before starting the next. That looks like a compiler
  difference.

Most of these look like small differences between our GCC 2.95.2 and the
game's real compiler, not mistakes in the logic.
