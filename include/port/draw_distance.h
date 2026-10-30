// PORT (stage N1, Q08): DRAW DISTANCE. Code: src/port/draw_distance.cpp.
//
// The N64 shows a short world three ways (measured 2026-10-30): every tree, rock and house has its own draw distance
// (header.size: median 40 units, 90% at most 50, of the ROM's 8,447 scenery objects), the camera's far plane is 180
// units with the fog (996 - weather x 40 to 1000, linear in screen depth) starting at about 105 on a clear day, and
// only the 3 x 3 cells around the player are loaded (100 units each), so near a cell's edge the land ends 101 units
// out. The setting, a row of the enhancements' table shown in the Graphics group (ORIGINAL the default):
//   FAR      scenery reaches 2x, the far plane 240 (clear fog from about 123), the ring of cells outside the 3 x 3
//            drawn too (5 x 5): the land is guaranteed to 200 units, 79% fogged there at worst
//   FARTHER  scenery 3x, the far plane 330 (clear fog from about 143), two rings (7 x 7): land to 300 units, 92% fogged
// The far cells are models only (no collision, objects, monsters or sounds): the game's 3 x 3 (ZoneDatMtx) is not
// touched. They are loaded one per frame once the centre cell is known, drawn with the game's tint and fog, faded in
// as the game fades its neighbours, and freed when out of range or when the game's own 3 x 3 has the cell. Cells
// behind a neighbour the centre's map hides (Borg 9 byte 0x1A) are skipped. Outdoors only (the sky type).
// Weather fog keeps its character: the fog planes are the game's own.
#pragma once
#include "typedefs.h"
union Gfx;   // (libultra's gbi.h)
struct vec3f;

// The N64's limits that more drawing would overflow, raised on PC: the display list (0x6400 commands with the
// Expansion Pak: "GLIST OVERWRITE" past it) and the table of transparent scenery models drawn after the opaque ones
// (0x20 entries, no bounds check).
constexpr u32 kPortGfxListCommands = 0x6400 * 4;
constexpr u32 kPortTransparentModels = 0x400;

u8 Port_DrawDistanceLevel();          // 0 ORIGINAL, 1 FAR, 2 FARTHER
float Port_DrawDistanceFar();         // the camera's far plane while walking (180 as shipped)
float Port_DrawDistanceScenery();     // what a scenery object's draw distance and its detail ranges are multiplied by (1 as shipped)
int Port_DrawDistanceRings();         // rings of cells drawn outside the game's 3 x 3 (0 as shipped)

// The far cells (ZoneEngine.cpp calls these).
void Port_FarCellsCentre(s16 cellX, s16 cellY);   // the end of loadGameBorgScenes: the centre cell is (cellX, cellY)
void Port_FarCellsClear();                        // the zone engine starts over or frees its memory: drop them all
void Port_FarCellsTick(s16 delta);                // once a frame before drawing: load one cell, free the ones out of range
Gfx* Port_FarCellsRender(Gfx* g);                 // the far cells' main models (before the game's cells)
Gfx* Port_FarCellsRenderTrans(Gfx* g);            // their second (transparent) models (with the game's)
// The scenery of every section of the loaded cells (the game tests one section per cell: the one the player stands
// in, and the neighbours' nearest); needed once scenery reaches farther. After the game's own scenery pass.
Gfx* Port_FarSceneryRender(Gfx* g, vec3f* pos);
// App.cpp: a frame's display list is `commands` long (logged every 600 frames: the longest, against the limit).
void Port_DrawDistanceNoteList(u32 commands);
