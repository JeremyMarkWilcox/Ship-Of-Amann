// Markers drawn under fighters in combat.
// Code: src/combat/visuals/Markers.cpp

#pragma once

#include "combat/CombatEntity.h"
#include "borg/n64Borg.h"

extern vec3f sMarkerTempV3A,sMarkerTempV3B,sMarkerTempV3C,sMarkerTempV3D; // SetMarker's collision test (ray start, end, hit, normal)

struct CombatMarker {
    SceneData* borg;
    vec3f coords;
    float alpha;
    u32 time; // (unsigned: Tick compares it with sltiu)
    u8 active;
    //3 align bytes
};
extern vec2f CombatMarkerVec2;
extern CombatMarker* gCombatMarkers;
extern Borg9Data* mapmarker_borg9;

#define MARKERMAX 20
#define PORT_MARKER_MAX 128   // PORT (N8): the markers allocated and drawn; MARKERMAX stays the game's largest ring (port/move_edge.h)

#define CMarkSet 1  //marker is set
#define CMarkYAvg 0x80 //marker fought with map collision

// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct CombatMarkers {
    static u8 SetMarker(Borg9Data *mapDat,vec3f *pos,float radius,u16 iter);
    static u8 Init();
    static void Create(CombatEntity *ent);
    static s8 SetCount(float range);
    static Gfx * RenderMarkers(Gfx *G,u16 delta);
    static void Tick(CombatMarker *marker, u16 delta);
    static Gfx * RenderMarker(Gfx *G, CombatMarker *marker);
    static void Free(void);
};