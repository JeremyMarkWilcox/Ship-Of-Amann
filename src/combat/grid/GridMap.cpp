// =============================================================================
// Combat: reading the battlefield grid from the map
//
// The combat grid (see CombatGrid.cpp) has one cell per map unit. These
// functions read its size from the current map, and the ground height of
// every cell by dropping a line from high above onto the map's collision.
//
// Used by: the combat grid (init_combat_substruct, ResetGroundHeights).
//
// ROM: 0x5F350-0x5F600 (Rev 1); yaml name "unk_5f350"
// =============================================================================
// BUILD: unk_5f350 5f350   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "combat/CombatStruct.h"
#include "engine/collision/collide.h"

// Width of the battlefield grid, rounded to whole cells (the battlefield
// number is not used).
u32 get_borg9_floatB_X_ShortA(u8 battlefield) {
    Borg9Data* map = &MAPCENTER.mapPointer->dat;
    float size = map->floatsB.x * (s16)map->shortA;
    u32 cells;
    if (size > 0.0f) cells = (u8)(int)(size + 0.5);
    else cells = (u8)-(int)(0.5 - size);
    return cells;
}

// Depth of the battlefield grid, rounded to whole cells.
u32 get_borg9_floatB_Y_ShortB(u8 battlefield) {
    Borg9Data* map = &MAPCENTER.mapPointer->dat;
    float size = map->floatsB.y * (s16)map->shortB;
    u32 cells;
    if (size > 0.0f) cells = (u8)(int)(size + 0.5);
    else cells = (u8)-(int)(0.5 - size);
    return cells;
}

// Fill the grid's cells with the ground height under each cell's middle
// (in half units), or 0x80 where there is no ground.
void Grid_FillHeights(u8 battlefield, CombatSubstructA* grid, u8 sizeX, u8 sizeY) {
    vec3f top;
    STACK_PAD(top);
    vec3f bottom;
    STACK_PAD(bottom);
    vec3f hit;
    STACK_PAD(hit);
    vec3f up;
    STACK_PAD(up);
    for (u8 y = 0; y < sizeY; y++) {
        for (u8 x = 0; x < sizeX; x++) {
            float xMid = x + 0.5f;
            float zMid = y + 0.5f;
            Vec3Set(&top, xMid, 100.0f, zMid);
            Vec3Set(&bottom, xMid, -100.0f, zMid);
            Vec3Set(&up, 0.0f, 1.0f, 0.0f);
            // as an address sum, index first: the ROM adds the spilled `grid` second
            u8* cell = (u8*)(x * CStructALen + (uintptr_t)grid + y);   // PORT: uintptr_t (was a 32-bit cast of a pointer)
            *cell = 0x80;
            if (CheckCollision(&MAPCENTER.mapPointer->dat, &top, &bottom, 0.5f, &hit, &up, 0))
                *cell = (u8)(hit.y * 2);
        }
    }
}
