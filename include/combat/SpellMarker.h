// The marker that shows where a spell will land.
// Code: src/combat/visuals/SpellMarker.cpp

#pragma once

#include "borg/SceneData.h"

extern SceneData* gCombatSpellMarker;
extern float CombatCurrentEnt_Y;

// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct CombatSpellMarker {
    static Gfx * Render(Gfx *g,SceneData *sceneDat,vec3f *rotate,vec3f *pos,vec3f *scale,u8 alpha,u32 col);
    static void Init(void);
    static void Free(void);
    static Gfx * Tick(Gfx *g,u8 delta,u8 range,u32 col);
};