// =============================================================================
// Engine: collision setup helpers ("collide")
//
// Small helpers for the collision system: reset the two collision settings
// structs, set up a collision sphere (the hitbox of actors and particle
// emitters), and find a map's collision section (the map is split into a grid
// of sections, shortA wide and shortB deep) from grid coordinates.
//
// Used by: actors, particle emitters, the zone engine, collision tests.
//
// ROM: 0xA6150-0xA6300 (Rev 1)
// =============================================================================
// BUILD: collide a6150   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"

// Reset collision settings A: scale 1, no callbacks.
void init_collisionTypeA(collisionTypeA* col) {
    col->unusedC = 0.0;
    col->unused10 = 0.0;
    col->skin = 0.0;
    col->flag = 0;
    col->unused18 = 0;
    col->callbackA = NULL;
    col->callbackB = NULL;
    col->callbackC = NULL;
    col->friction = 1.0f;
    col->bounce = 1.0f;
}

// Reset speed settings: no gravity, no acceleration, velocity scale 1.
void set_CollisionTypeB(SpeedProperty* speed) {
    speed->velScale = 1.0f;
    speed->gravity.x = speed->gravity.y = speed->gravity.z = 0.0f;
    speed->Accel.x = speed->Accel.y = speed->Accel.z = 0.0f;
}

// Set up a collision sphere with radius r, position p and velocity v.
void set_collisionSphere(collisionSphere* sphere, float r, float px, float py, float pz, float vx, float vy,
                         float vz) {
    sphere->radius = r;
    sphere->pos.x = px;
    sphere->pos.y = py;
    sphere->hits = 0;
    sphere->flags = 0;
    sphere->pos.z = pz;
    sphere->vel.x = vx;
    sphere->vel.y = vy;
    sphere->vel.z = vz;
    sphere->polyNormal.x = sphere->polyNormal.y = sphere->polyNormal.z = 0.0f;
    sphere->contact.x = sphere->contact.y = sphere->contact.z = 0.0f;
}

// The index of grid cell (x, y) in the map's section grid (crashes when outside).
s16 GetVoxelOffset(Borg9Data* map, s16 x, s16 y) {
    if (x < 0 || y < 0 || x >= map->shortA || y >= map->shortB) {
        CRASH("GetVoxelOffset", "Invalid Zone");
        return 0;
    }
    return x + y * map->shortA;
}

// The map's collision section at grid cell (x, y), moved inside the grid if needed.
CollideSection* getCollideSection(Borg9Data* map, s16 x, s16 y) {
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x >= map->shortA) x = map->shortA - 1;
    if (y >= map->shortB) y = map->shortB - 1;
    return &map->collideSections[y * map->shortA + x];
}
