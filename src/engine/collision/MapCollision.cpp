// =============================================================================
// Engine: collision against a map (Borg9) and its grid of sections
//
// A map's collision shapes are sorted into a grid of sections. These functions
// find the grid cells a position (or a moving sphere) touches, test a line or
// a sphere against the shapes in those cells, and move collision spheres each
// tick (gravity, acceleration, damping, then bumping into the walls).
//
// Used by: the zone engine, actors and wanderers, combat (line of sight),
// lights, the camera.
//
// ROM: 0xA4A40-0xA56B0 (Rev 1; splat name unk_a4a40, right before collide2)
// BUILD: unk_a4a40 a4a40
// =============================================================================

#include "globals.h"
#include "engine/collision/collide.h"

// The grid cells (xMin, zMin)..(xMax, zMax) that something at <position>
// moving by <dist> with <radius> can touch.
void GetMoveCellRange(Borg9Data *map, vec3f *position, vec3f *dist, float radius, s16 *xMin, s16 *zMin, s16 *xMax,
                  s16 *zMax) {
    vec2f flat;
    STACK_PAD(flat);
    flat.x = dist->x;
    flat.y = dist->z;
    float reach = Vec2Length(&flat) + radius + 1.0f;
    float cellX = map->floatsB.x;
    *xMin = ((position->x - map->floatsA.x) - reach) / cellX;
    float cellZ = map->floatsB.y;
    *zMin = ((position->z - map->floatsA.z) - reach) / cellZ;
    *xMax = ((position->x - map->floatsA.x) + reach) / cellX;
    *zMax = ((position->z - map->floatsA.z) + reach) / cellZ;
    if (*xMin < 0) *xMin = 0;
    if (*zMin < 0) *zMin = 0;
    if (*xMax >= map->shortA) *xMax = map->shortA - 1;
    if (*zMax >= map->shortB) *zMax = map->shortB - 1;
}

// The grid cells a collision sphere can touch this tick.
void GetSphereCells(Borg9Data *map, collisionSphere *sphere, s16 *xMin, s16 *zMin, s16 *xMax, s16 *zMax) {
    vec2f flat;
    STACK_PAD(flat);
    flat.x = sphere->vel.x;
    flat.y = sphere->vel.z;
    float reach = Vec2Length(&flat) + sphere->radius + 1.0f;
    float cellX = map->floatsB.x;
    *xMin = ((sphere->pos.x - map->floatsA.x) - reach) / cellX;
    float cellZ = map->floatsB.y;
    *zMin = ((sphere->pos.z - map->floatsA.z) - reach) / cellZ;
    *xMax = ((sphere->pos.x - map->floatsA.x) + reach) / cellX;
    *zMax = ((sphere->pos.z - map->floatsA.z) + reach) / cellZ;
    if (*xMin < 0) *xMin = 0;
    if (*zMin < 0) *zMin = 0;
    if (*xMax >= map->shortA) *xMax = map->shortA - 1;
    if (*zMax >= map->shortB) *zMax = map->shortB - 1;
}

// The grid cell (x, z) of <position>; (0, 0) when it's outside the map.
void getZonePositionShorts(Borg9Data *map, vec3f *position, s16 *x, s16 *z) {
    *x = (position->x - map->floatsA.x) / map->floatsB.x;
    *z = (position->z - map->floatsA.z) / map->floatsB.y;
    if (*x >= 0 && *x < map->shortA && *z >= 0 && *z < map->shortB) return;
    *z = 0;
    *x = 0;
}

// The grid cell (x, z) of <pos>; false when it's outside the map.
bool GetPosCell(Borg9Data *map, vec3f *pos, s16 *x, s16 *z) {
    *x = (pos->x - map->floatsA.x) / map->floatsB.x;
    *z = (pos->z - map->floatsA.z) / map->floatsB.y;
    if (*x < 0 || *x >= map->shortA || *z < 0 || *z >= map->shortB) return false;
    return true;
}

// Unused: move sphere <s> to <v> through the map; <v> becomes where it ended.
// True when it was stopped on the way.
bool MoveSphereTo(Borg9Data *map, collisionSphere *s, vec3f *v) {
    s->vel.x = v->x - s->pos.x;
    s->vel.y = v->y - s->pos.y;
    s->vel.z = v->z - s->pos.z;
    vec3f target;
    STACK_PAD(target);
    target.x = v->x;
    target.y = v->y;
    target.z = v->z;
    ProcessCollisionSphere(map, s, 1);
    v->x = s->pos.x;
    v->y = s->pos.y;
    v->z = s->pos.z;
    s->vel.x = 0.0f;
    s->vel.y = 0.0f;
    s->vel.z = 0.0f;
    return Vec3Dist(v, &target) > NORMALIZE_MIN;
}

// Does a sphere of <radius> moving from <posA> to <posB> hit a wall? Then
// <outPos> is where and <outRot> the wall's normal. <skipFlag200>: ignore the
// shapes with flag 0x200.
u32 CheckCollision(Borg9Data *map, vec3f *posA, vec3f *posB, float radius, vec3f *outPos, vec3f *outRot,
                    s16 skipFlag200) {
    vec3f dist;
    STACK_PAD(dist);
    vec3f hit;
    STACK_PAD(hit);
    s16 cells[4];  // xMin, zMin, xMax, zMax
    float hitDist;
    s32 skip = skipFlag200;
    if (outPos) Vec3Set(outPos, 0.0, 0.0, 0.0);
    if (outRot) Vec3Set(outRot, 0.0, 0.0, 0.0);
    if (map == NULL) return false;
    Vec3Sub(&dist, posB, posA);
    GetMoveCellRange(map, posA, &dist, radius, &cells[0], &cells[1], &cells[2], &cells[3]);
    for (s16 x = cells[0]; x <= cells[2]; x++) {
        for (s16 z = cells[1]; z <= cells[3]; z++) {
            CollideSection *section = getCollideSection(map, x, z);
            for (s16 k = 0; k < section->collideCount; k++) {
                borg9_phys *shape = &map->phys_pointer[(u16)section->collideIndecies[k]];
                if (skip && (shape->flags & B9Phys_0200)) continue;
                if (Vec3Dot(&dist, &shape->normal) > 0.0f) continue;  // facing away
                if (SphereCrossesTriangle(posA, &dist, radius, shape, &hitDist, &hit)) {
                    if (outPos) Vec3Copy(&hit, outPos);
                    if (outRot) Vec3Copy(&shape->normal, outRot);
                    return true;
                }
            }
        }
    }
    return false;
}

// Does a sphere of <radius> moving from <from> to <to> hit the ground or a
// wall (ground types 1 and 2 don't count)? Like CheckCollision.
bool processPlayers_sub(Borg9Data *map, vec3f *from, vec3f *to, float radius, vec3f *outPos, vec3f *outNorm) {
    vec3f dist;
    STACK_PAD(dist);
    vec3f hit;
    STACK_PAD(hit);
    s16 xMin, zMin, xMax, zMax;
    float hitDist;
    if (outPos) Vec3Set(outPos, 0.0, 0.0, 0.0);
    if (outNorm) Vec3Set(outNorm, 0.0, 0.0, 0.0);
    Vec3Sub(&dist, to, from);
    GetMoveCellRange(map, from, &dist, radius, &xMin, &zMin, &xMax, &zMax);
    for (s16 x = xMin; x <= xMax; x++) {
        for (s16 z = zMin; z <= zMax; z++) {
            CollideSection *section = getCollideSection(map, x, z);
            for (s16 k = 0; k < section->collideCount; k++) {
                borg9_phys *shape = &map->phys_pointer[(u16)section->collideIndecies[k]];
                u32 ground = shape->GroundType & B9Ground_m001f;
                // (ground types 1 and 2 don't block)
                if (ground != 1) {
                    if (ground != 2) {
                        if (SphereCrossesTriangle(from, &dist, radius, shape, &hitDist, &hit)) {
                            if (outPos) Vec3Copy(&hit, outPos);
                            if (outNorm) Vec3Copy(&shape->normal, outNorm);
                            return true;
                        }
                    }
                }
            }
        }
    }
    return false;
}

// Move collision sphere <sphere> for <delta> ticks: gravity, acceleration and
// damping from its environment, then bump it into the map's walls. A sphere
// that almost didn't move while touching a wall is stopped.
void ProcessCollisionSphere(Borg9Data *map, collisionSphere *sphere, s16 delta) {
    if (sphere->envProps->Speed == NULL) {
        CRASH("ProcessCollisionSphere", "No Environment Properties Found on Sphere");
        return;
    }
    if (sphere->flags & CSPHERE_Intangible) return;
    // far outside the world: switch it off
    if (sphere->pos.x >= 1000.0f || sphere->pos.x <= -1000.0f || sphere->pos.y >= 1000.0f ||
        sphere->pos.y <= -1000.0f || sphere->pos.z >= 1000.0f || sphere->pos.z <= -1000.0f) {
        sphere->flags |= CSPHERE_Intangible;
        return;
    }
    vec3f start;
    STACK_PAD(start);
    start.x = sphere->pos.x;
    start.y = sphere->pos.y;
    start.z = sphere->pos.z;
    for (s16 i = 0; i < delta; i++) {
        collisiondat_add_velocity(sphere, &sphere->envProps->Speed->gravity);
        collisiondat_add_velocity(sphere, &sphere->envProps->Speed->Accel);
        float scale = sphere->envProps->Speed->velScale;
        sphere->vel.x *= scale;
        sphere->vel.y *= scale;
        sphere->vel.z *= scale;
        sphere->pos.x += sphere->vel.x;
        sphere->pos.y += sphere->vel.y;
        sphere->pos.z += sphere->vel.z;
    }
    if (sphere->flags & CSPHERE_NoVoxels) return;
    s16 xMin, zMin, xMax, zMax;
    GetSphereCells(map, sphere, &xMin, &zMin, &xMax, &zMax);
    sphere->hits = 0;
    for (s16 x = xMin; x <= xMax; x++)
        for (s16 z = zMin; z <= zMax; z++)
            CollideCollisionSphereWithVoxelPolys(sphere, getCollideSection(map, x, z), map->phys_pointer);
    if (sphere->hits) {
        if (Vec3Length(&sphere->vel) < (float)delta * 0.006 && Vec3Dist(&start, &sphere->pos) < (float)delta * 0.006) {
            sphere->vel.x = 0.0f;
            sphere->vel.y = 0.0f;
            sphere->vel.z = 0.0f;
            sphere->pos.x = start.x;
            sphere->pos.y = start.y;
            sphere->pos.z = start.z;
        }
    }
}

// PORT (U35f, B89): like CheckCollision (radius 0, every shape), but the nearest wall the line from <posA> to <posB>
// crosses, not the first one found: how far along the line it is, 0 to 1 (1: none). The indoor view (Camera.cpp).
float Port_CollisionNearest(Borg9Data *map, vec3f *posA, vec3f *posB) {
    return Port_CollisionNearestTall(map, posA, posB, -1.0e9f);
}

// PORT (U84): the same, but an upright shape (|normal y| under 0.6) whose top is below <minTop> doesn't count: crates,
// tables, barrels, low walls (Jeremy 2026-12-01: the camera goes through the objects that aren't walls)
float Port_CollisionNearestTall(Borg9Data *map, vec3f *posA, vec3f *posB, float minTop) {
    vec3f dist, hit;
    s16 cells[4];
    float hitDist, best = 1.0f;
    if (map == NULL) return best;
    Vec3Sub(&dist, posB, posA);
    float len2 = Vec3Dot(&dist, &dist);
    if (len2 <= 0.0f) return best;
    GetMoveCellRange(map, posA, &dist, 0.0f, &cells[0], &cells[1], &cells[2], &cells[3]);
    for (s16 x = cells[0]; x <= cells[2]; x++) {
        for (s16 z = cells[1]; z <= cells[3]; z++) {
            CollideSection *section = getCollideSection(map, x, z);
            for (s16 k = 0; k < section->collideCount; k++) {
                borg9_phys *shape = &map->phys_pointer[(u16)section->collideIndecies[k]];
                if (Vec3Dot(&dist, &shape->normal) > 0.0f) continue;  // facing away
                if (shape->normal.y < 0.6f && shape->normal.y > -0.6f) {   // (upright: low ones don't count, U84)
                    float top = shape->verts[0]->y;
                    if (shape->verts[1]->y > top) top = shape->verts[1]->y;
                    if (shape->verts[2]->y > top) top = shape->verts[2]->y;
                    if (top < minTop) continue;
                }
                if (SphereCrossesTriangle(posA, &dist, 0.0f, shape, &hitDist, &hit)) {
                    vec3f d;
                    Vec3Sub(&d, &hit, posA);
                    float t = Vec3Dot(&d, &dist) / len2;
                    if (t < best) best = t < 0.0f ? 0.0f : t;
                }
            }
        }
    }
    return best;
}
