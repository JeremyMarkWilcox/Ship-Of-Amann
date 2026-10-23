# The world system (`src/world/`)

This folder holds the code that runs while you walk around the game world:
the map around the player, the things on it (chests, doors, people,
monsters), the actors, and the sky and weather above it.

Every file here is one original file of the game, compiled so that it
rebuilds the ROM byte for byte. Each file starts with a comment that says
what it does and where it sits in the ROM.

## The big picture

The world is a big grid of square **cells** (map pieces). Each cell has a
3D scene (what you see) and collision data (what you bump into). Both are
**Borg files**, the game's asset format (see `src/borg/`).

Only the cell the player stands in and its 8 neighbours are loaded at a
time. Together they form a 3 x 3 block. When the player walks into another
cell, the block moves: the cells on the far side are freed and new ones are
loaded on the near side.

On each cell sit **voxel objects** (the game's name for map objects):
chests, doors, teleporters, triggers, lights, sounds, cameras, monster
parties and more. Each one has a type, and each type has its own
functions.

People and creatures that move are **actors**. The player's party,
villagers and monsters are all actors.

Above it all are the **sky** (colours by time of day, sun, moon, stars,
clouds, lens flare) and the **weather** (rain, snow, fog, wind).

## One frame in the world

Roughly, this is what happens every frame while you walk around:

1. **The zone engine** (`ZoneEngine.cpp`, `handleZoneEngineFrame`) keeps
   the 3 x 3 cells loaded and in place, and draws them.
2. **The actors** (`Actor.cpp`, `ActorMove.cpp`) read the controller (or
   their AI walk queue), move, collide, animate and are drawn.
3. **The wanderers** (`Wander.cpp`) decide whether a roaming monster has
   noticed the player and starts a chase.
4. **The voxel objects** near the player are checked
   (`VoxelFuncs.cpp`). Pressing A uses the best one in front of you
   (`ZoneEngine1.cpp`), and its behaviour comes from
   `ObjectJumpTables.cpp`.
5. **The world clock** moves on (`Terrain.cpp`): time of day, date, moon
   phase, and now and then new weather.
6. **The sky and weather** are drawn: `Sky.cpp`, `SkyObjects.cpp`,
   `Clouds.cpp`, `Lensflare.cpp`, `Weather.cpp`.
7. **The screen extras**: the compass (`Compass.cpp`) and the minimap
   (`MiniMap.cpp`).

## The zone engine in more detail

(This part is based on the notes written while matching `ZoneEngine.cpp`.)

- **Regions and cells.** The world is split into map *regions*: the
  overworld, Gwernia castle, caves, towers and so on. Each region is a grid
  of cells. `BorgMaps::LoadMap` loads a region:
  - it fills `gLoadedMapIndecies[x][y]` from the region's list,
  - it sets the cell size, the background music and the minimap.
- **The 3 x 3 window.** `gGlobals.gameVars.ZoneDatMtx[3][3]` holds one
  `ZoneDat` per loaded cell (scene models, collision data, fade, flags).
  When the player crosses into another cell, the window moves
  (`move_zonedat`, `MakeGameZoneNames`, `loadGameBorgScenes`). Without the
  Expansion Pak this is spread over several frames, and memory is freed
  sooner (`FreeActorsIfLowMemory`, `ShouldFreeZoneEngine`).
- **Every frame**, `handleZoneEngineFrame`:
  - moves the player and the actors,
  - checks triggers and teleporters (`TeleportPlayer`),
  - updates lights, weather and particles,
  - draws the cells in view: `RenderZones` skips cells outside the
    camera's view (`IsCellOutOfView`), then `RenderVoxelScenes` draws each
    cell's scene objects.
- **Safe spots.** It also remembers the player's last positions, so that
  after fleeing a battle the party can be put back somewhere safe
  (`FindSavedPosition`).
- **Setup.** `InitZoneEngine` sets everything up for a game mode: walking
  around, combat, or the title screen.

The collision against the map lives in `src/engine/collision/`
(`MapCollision.cpp`: the section grid, `CheckCollision`,
`ProcessCollisionSphere`). The layout of the map data itself is described
in `docs/formats/borg9-map.md`.

## The files

### Zones and maps

| File | What it does |
|---|---|
| `ZoneEngine.cpp` | Keeps the 3 x 3 cells around the player loaded, moves their models into place, draws them, and handles teleporters, triggers, music and the player's recent positions (used when fleeing a battle). |
| `ZoneEngine1.cpp` | The A button: picks the map object the player is touching and facing, and uses it. |
| `BorgMaps.cpp` | The lists of which Borg files make up each map region (one entry per cell), and loading a region. |
| `MiniMap.cpp` | The small map in the corner: one picture per cell and floor, shown once you have been there, and saved with the game. |

### Map objects (voxel objects)

| File | What it does |
|---|---|
| `ObjectJumpTables.cpp` | What each kind of object does: opening and looting chests, trapped chests, locked and secret doors, dialogue and event triggers. Three tables hold one function per object type. |
| `VoxObjects.cpp` | When a map part loads: decides which objects are active (event flags, Expansion Pak, already used). |
| `VoxelFuncs.cpp` | Follows an object's links to a linked object, and runs the objects near the player every frame. |
| `VoxelChart.cpp` | A short memory (19 entries) of objects that were just used, so the same object doesn't trigger again right away. |
| `Light.cpp` | Light objects (one colour, or blending between two colours over time) and 16 extra "dynamic" lights for effects. |
| `Lockpick.cpp` | Picking the lock of a chest or door. |
| `ChestBoom.cpp` | Particle effects: the exploding trapped chest, embers and an unused smoke column. |

### Actors

| File | What it does |
|---|---|
| `Actor.cpp` | Sets up, moves, collides, animates and draws every actor (with shadows, lights and items in their hands). In the ROM it was called `player.cpp`. |
| `ActorMove.cpp` | Turns the controller (or the AI's fake controller) into walking, running, sneaking and turning, and walks AI actors through a queue of destinations. |
| `Wander.cpp` | Wanderers: monsters and people that roam between "wander nodes", notice the player and chase them into a battle. |

### Sky, time and weather

| File | What it does |
|---|---|
| `Terrain.cpp` | The world clock (time of day, date, moon phase), the kind of land you're in, and rolling the weather and wind. |
| `Sky.cpp` | The sky background. Its colours come from small "day" pictures: one column per time of day, the sky from top to horizon, plus the light colours for the world. It also does lightning and thunder in storms. |
| `SkyObjects.cpp` | The sun, the moon (with its phases) and about ninety stars. |
| `Clouds.cpp` | 55 clouds that drift with the wind and fade in or out with the cloudiness. |
| `Lensflare.cpp` | The sun's lens flare (rings along a line through the screen) and glare. |
| `Weather.cpp` | Shows the weather `Terrain.cpp` rolled: rain or snow particles, splashes, the rain sound, and fog. |
| `Compass.cpp` | The compass ring whose letters turn with the camera. |

`globals/` holds global variables that belong to these files but can't be
built in yet (our build can't place a file's data yet). Each file there
lists the variables' addresses in the game.

## Key structs and headers

The world headers are in `include/world/`. Some structs it uses live
elsewhere:

| Struct | Header | What it is |
|---|---|---|
| `ZoneDat` | `world/ZoneEngine.h` | One loaded cell: its scene, collision data and flags. The 3 x 3 block is `gGlobals.gameVars.ZoneDatMtx`. |
| `mapDataList` | `world/borgMaps.h` | One cell of a map region: its place, Borg files and terrain. |
| `Borg9Data` | `borg/borg9.h` | A cell's collision data: triangles, the grid of sections and the voxel objects. |
| `voxelObject` | `borg/borg9/b9voxel.h` | One map object: a common header (position, type, flags, links) plus the data for its type. |
| `playerData` | `gameclasses/PlayerData.h` | One actor. The player handler (`PHANDLE`) owns them all. |
| `Wanderer`, `WanderManager` | `world/wander.h` | A roaming monster group, and the list of them. |
| `VoxelChartEntry` | `world/voxelChart.h` | One entry of the "recently used" chart. |
| `TerrainStruct`, `Calendar` | `world/world.h` | The world clock, moon, land type and weather state. |
| `SkyStruct` | `world/sky.h` | The sky type, the day pictures and the brightness fade (`gGlobals.sky`). |
| `WeatherStruct`, `Weather` | `world/weather.h` | The rain and snow emitters and fades. |
| `MiniMap`, `MinimapSec_dat` | `world/MiniMap.h` | The minimap and its sections. |

Particles (rain, embers) come from `src/engine/Particles.cpp`. Collision
(spheres against map triangles) comes from `src/engine/collision/`. The
cameras come from `src/engine/camera/`.

## Words you will meet

- **Cell**: one square map piece. Cells inside the 3 x 3 block are
  numbered `0xRC` (row R, column C). The centre one is `0x11`
  (`ZoneCenter`).
- **Section**: a square of the collision grid inside one cell. Collision
  tests only look at the sections a moving sphere can reach.
- **Voxel object**: a map object (chest, door, light, trigger, ...). It has
  nothing to do with voxel graphics.
- **BCD byte**: a small step stored in one byte, with x in the high half and
  y in the low half (used by the voxel chart).
- **Expansion Pak**: with it, the game keeps more loaded and frees less.
  Without it, the zone engine is more careful with memory.

## What is still parked

A "parked" function is built from the ROM's own bytes for now. Its C++
attempt is in the file, marked `// NOT MATCHING YET (reason)`, and has a
row in the maintainers' STUCK notes (not in this repository). Almost all of them already have the same
instructions as the ROM. Only the compiler's choice of registers or the
order of a few instructions differs. State on 2026-10-19 (12 functions):

| File | Function | Why (short) |
|---|---|---|
| `ZoneEngine.cpp` | `RenderVoxelScenes` | right size; register choices and stack slots |
| `ZoneEngine.cpp` | `RenderZones` | the ROM keeps some values on the stack |
| `ZoneEngine.cpp` | `loadGameBorgScenes` | the ROM walks the cell rows with pointers; 8 words off |
| `ZoneEngine.cpp` | `FindSavedPosition` | same instructions, a few in another order |
| `ZoneEngine.cpp` | `LineCrossesEdge` | register choices only |
| `Clouds.cpp` | `Render` | same instructions; float registers differ |

All other functions in this folder match the ROM exactly.

## Where to start reading

If you are new, read these first:
- `Terrain.cpp`: plain code, easy to follow.
- `VoxelChart.cpp`: very short.
- `Weather.cpp`: shows how the world uses particles.

Then read `ZoneEngine.cpp` (the heart of it all) and `Actor.cpp`.
