// =============================================================================
// Engine: collision response ("triggers"; the original file was physics.cpp)
//
// What happens when a collision sphere (an actor or a particle emitter)
// touches the map: it is pushed out of walls and floors, its speed bounces
// off and is slowed by friction, and callbacks run (touching ground, leaving
// it, map triggers). Also: sphere-against-sphere pushes.
// The main function is CollideCollisionSphereWithVoxelPolys: it tests the
// sphere against every triangle of a map section (the face, then its edges,
// then its corners).
//
// Used by: ProcessCollisionSphere (collide), actors, particles, combat.
//
// ROM: 0xA6300-0xA7060 (Rev 1)
// BUILD: triggers a6300
// =============================================================================

#include "globals.h"
#include "unkStructs.h"

// The absolute value of x (the original tests 0 < x, else uses -x).
#define ABSF(x) ((0.0f < (x)) ? (x) : -(x))

// Set the function called when a sphere touches a trigger polygon.
void set_checktrigger_pointer(collideCallback callback) {
    struct_unk_.check_trigger_func = callback;
}

// Add accel to a sphere's velocity.
void collisiondat_add_velocity(collisionSphere* sphere, vec3f* accel) {
    sphere->vel.x += accel->x;
    sphere->vel.y += accel->y;
    sphere->vel.z += accel->z;
}

// Subtract accel from a sphere's velocity.
void collisiondat_sub_velocity(collisionSphere* sphere, vec3f* accel) {
    sphere->vel.x -= accel->x;
    sphere->vel.y -= accel->y;
    sphere->vel.z -= accel->z;
}

// Bounce a velocity off a surface with this normal (keeping its speed),
// unless it already moves away from the surface.
void collision_velocity_func(vec3f* vel, vec3f* normal) {
    float speed = Vec3Normalize(vel);
    float dot = vel->x * normal->x + vel->y * normal->y + vel->z * normal->z;
    if (0.0f < dot) {
        vel->x *= speed;
        vel->y *= speed;
        vel->z *= speed;
    } else {
        // mirror the direction on the surface
        vel->x -= normal->x * dot * 2.0f;
        vel->y -= normal->y * dot * 2.0f;
        vel->z -= normal->z * dot * 2.0f;
        Vec3Normalize(vel);
        vel->x *= speed;
        vel->y *= speed;
        vel->z *= speed;
    }
}

// A += B * c.
void vec3A_plusBMulC(vec3f* A, vec3f* B, float c) {
    A->x = A->x + B->x * c;
    A->y = A->y + B->y * c;
    A->z = A->z + B->z * c;
}

// Slow a sphere down after it touched a surface with this normal: friction
// (when it hits a new surface, or one at an angle of more than about 20
// degrees to the last one), then the bounciness of both materials.
// True when friction was applied.
bool SlowSphereOnSurface(collisionSphere* sphere, EnvProp* surface, vec3f* normal) {
    collisionTypeA* surfaceCol = surface->colA;
    bool slowed = false;
    float same = normal->x * sphere->polyNormal.x + normal->y * sphere->polyNormal.y +
                 normal->z * sphere->polyNormal.z;
    same = ABSF(same);
    if (sphere->hits == 0 || same < 0.9397) {
        float friction = 1.0f - surfaceCol->friction * sphere->envProps->colA->friction;
        sphere->vel.x *= 1.0f - ABSF(normal->x) * friction;
        sphere->vel.y *= 1.0f - ABSF(normal->y) * friction;
        sphere->vel.z *= 1.0f - ABSF(normal->z) * friction;
        slowed = true;
    }
    float bounce = surfaceCol->bounce * sphere->envProps->colA->bounce;
    sphere->vel.x *= bounce;
    sphere->vel.y *= bounce;
    sphere->vel.z *= bounce;
    return slowed;
}

// Run one of a sphere's collision callbacks: 1 = touched a surface, 2 = still
// touching, 4 = stopped touching, 8 = the map's trigger function.
void PerformCallback(u16 type, collisionSphere* sphere, borg9_phys* poly) {
    collideCallback callback;
    if (sphere->flags & CSPHERE_NoCallback) return;
    switch (type) {
        case 1:
            callback = sphere->envProps->colA->callbackA;
            break;
        case 2:
            callback = sphere->envProps->colA->callbackB;
            break;
        case 4:
            callback = sphere->envProps->colA->callbackC;
            break;
        case 8:
            callback = struct_unk_.check_trigger_func;
            break;
        default:
            goto unknown;
    }
    if (callback) callback(sphere, poly);
    return;
unknown:
    // PORT: built on PC too (the retail N64 build left these lines out; CRASH now shows the message)
    char message[72];
    sprintf(message, "Unknown callback: %d\n", type);
    CRASH("PerformCallback", message);
}

// Set a sphere's "touched a surface" callback (unused).
void SetTouchCallback(collisionSphere* sphere, collideCallback callback) {
    // (stored as an EnvProp pointer: to the compiler the store may then change sphere->envProps,
    // so it reads it again for the next line, as the ROM does)
    *(EnvProp**)&sphere->envProps->colA->callbackA = (EnvProp*)callback;
    sphere->envProps->colA->flag |= 1;
}

// Set a sphere's "still touching" callback (unused).
void SetStillTouchingCallback(collisionSphere* sphere, collideCallback callback) {
    // (stored as an EnvProp pointer: to the compiler the store may then change sphere->envProps,
    // so it reads it again for the next line, as the ROM does)
    *(EnvProp**)&sphere->envProps->colA->callbackB = (EnvProp*)callback;
    sphere->envProps->colA->flag |= 2;
}

// Set a sphere's "stopped touching" callback (unused).
void SetStopTouchingCallback(collisionSphere* sphere, collideCallback callback) {
    // (stored as an EnvProp pointer: to the compiler the store may then change sphere->envProps,
    // so it reads it again for the next line, as the ROM does)
    *(EnvProp**)&sphere->envProps->colA->callbackC = (EnvProp*)callback;
    sphere->envProps->colA->flag |= 4;
}

// Collide a moving sphere with the triangles of one map section: push it out,
// bounce and slow it, and run the callbacks. Returns 1 when it touches anything.
s16 CollideCollisionSphereWithVoxelPolys(collisionSphere* sphere, CollideSection* section, borg9_phys* polys) {
    vec3f dir;  // direction to the edge or corner that was hit
    STACK_PAD(dir);
    vec3f contact;
    STACK_PAD(contact);
    float dist;
    s16 j;   // (one counter for the edge and the corner loops, as in the original)
    s32 edgeOn = 0;
    s32 cornerOn = 0;
    s16 touched = 0;
    u16 flag200 = sphere->flags & CSPHERE_0200;
    bool skipFlagged = flag200 != 0;
    for (s16 i = 0; i < section->collideCount; i++) {
        borg9_phys* poly = &polys[section->collideIndecies[i]];
        if (skipFlagged && (poly->flags & B9Phys_0200)) continue;
        bool hit = false;
        u16 flag1 = poly->flags & B9Phys_0001;
        bool solid = flag1 == 0;
        if (poly->flags & B9Phys_NormalizeTri)
            NormalizeTri(&poly->normal, poly->verts[0], poly->verts[1], poly->verts[2]);
        float radius = sphere->radius;
        float extra = sphere->envProps->colA->skin + poly->envProperty->colA->skin;
        if (poly->flags & B9Phys_NegateColA) extra = 0.0f;
        // (written with &sphere->pos / &sphere->vel each time, without pointer locals, to match the original)
        bool faceHit = SphereHitsTriangle(&sphere->pos, &sphere->vel, radius + extra, poly, &dist, &contact);
        if (faceHit) {
            if (0.0f < extra && -dist < extra) {
                CRASH("physics.cpp", "Floater");
            } else {
                if (solid) {
                    // push the sphere out along the face's normal
                    vec3f* normal = &poly->normal;
                    dist += extra;
                    collision_velocity_func(&sphere->vel, normal);
                    vec3A_plusBMulC(&sphere->pos, normal, -dist);
                    bool slowed = SlowSphereOnSurface(sphere, poly->envProperty, normal);
                    sphere->contact = contact;
                    sphere->polyNormal = poly->normal;
                    if (slowed && (sphere->envProps->colA->flag & 1)) PerformCallback(1, sphere, poly);
                    touched = 1;
                    hit = true;   // (set in both branches, as in the original)
                } else {
                    if (touched && (sphere->envProps->colA->flag & 1)) PerformCallback(1, sphere, poly);
                    hit = true;
                }
            }
        } else if (solid) {
            // resting on the face counts as touching
            if (ABSF(dist - radius) < 0.005) {
                if (sphere->hits) touched = 1;
            }
            if (poly->flags & B9Phys_EdgeMask) {
                radius = sphere->radius;
                for (j = 0; j < 3; j++) {
                    switch (j) {
                        case 0:
                            edgeOn = poly->flags & B9Phys_EdgeA;
                            break;
                        case 1:
                            edgeOn = poly->flags & B9Phys_EdgeC;
                            break;
                        case 2:
                            edgeOn = poly->flags & B9Phys_EdgeB;
                            break;
                        default:
                            CRASH("CollideCollisionSphereWithVoxelPolys", "Unknown Edge");
                    }
                    if (edgeOn) {
                        if (SphereNearEdge(sphere, radius, poly->verts[j], poly->verts[(j + 1) % 3], &dist, &dir, &contact)) {
                            collision_velocity_func(&sphere->vel, &dir);
                            vec3A_plusBMulC(&sphere->pos, &dir, dist - sphere->radius);
                            bool slowed = SlowSphereOnSurface(sphere, poly->envProperty, &dir);
                            sphere->contact = contact;
                            sphere->polyNormal = dir;
                            if (slowed && (sphere->envProps->colA->flag & 1)) PerformCallback(1, sphere, poly);
                            touched = 1;
                            hit = true;
                            break;
                        }
                        if (ABSF(dist - radius) < 0.005 && sphere->hits) touched = 1;
                    }
                }
            }
            if (!hit && (poly->flags & B9Phys_VertMask)) {
                radius = sphere->radius;
                for (j = 0; j < 3; j++) {
                    switch (j) {
                        case 0:
                            cornerOn = poly->flags & B9Phys_VertA;
                            break;
                        case 1:
                            cornerOn = poly->flags & B9Phys_VertB;
                            break;
                        case 2:
                            cornerOn = poly->flags & B9Phys_VertC;
                            break;
                        default:
                            CRASH("CollideCollisionSphereWithVoxelPolys", "Unknown Vertex");
                    }
                    if (cornerOn) {
                        if (SphereNearBall(sphere, radius, poly->verts[j], 0.0f, &dist, &dir, &contact)) {
                            collision_velocity_func(&sphere->vel, &dir);
                            vec3A_plusBMulC(&sphere->pos, &dir, dist - radius);
                            bool slowed = SlowSphereOnSurface(sphere, poly->envProperty, &dir);
                            sphere->contact = contact;
                            sphere->polyNormal = poly->normal;
                            if (slowed && (sphere->envProps->colA->flag & 1)) PerformCallback(1, sphere, poly);
                            touched = 1;
                            hit = true;
                            break;
                        }
                        if (ABSF(dist - radius) < 0.005 && sphere->hits) touched = 1;
                    }
                }
            }
        } else {
            continue;   // a face it can pass through, and not touched
        }
        if (hit) {
            if (poly->flags & B9Phys_SpeedProperty) sphere->envProps->Speed = poly->envProperty->Speed;
            if (poly->flags & B9Phys_DefaultCallback) PerformCallback(8, sphere, poly);
        }
    }
    if (touched) {
        if (sphere->hits && (sphere->envProps->colA->flag & 2)) PerformCallback(2, sphere, NULL);
    }
    if (!touched) {
        if (sphere->hits && (sphere->envProps->colA->flag & 4)) PerformCallback(4, sphere, NULL);
    }
    sphere->hits += touched;
    return touched;
}

// Push sphere a out of sphere b (unless either is inactive). True when they touch.
bool PushSpheresApart(collisionSphere* a, collisionSphere* b) {
    vec3f dir;
    STACK_PAD(dir);
    vec3f contact;
    STACK_PAD(contact);
    float dist;
    if (SphereNearBall(a, a->radius, &b->pos, b->radius, &dist, &dir, &contact)) {
        if (a->flags & CSPHERE_0001) return true;
        if (b->flags & CSPHERE_0001) return true;
        collision_velocity_func(&a->vel, &dir);
        vec3A_plusBMulC(&a->pos, &dir, dist - a->radius);
        SlowSphereOnSurface(a, b->envProps, &dir);
        return true;
    }
    return false;
}

// Like PushSpheresApart but measured flat and with scaled radii; writes the
// distance between the two centres. True when they touch.
bool SpheresTouchFlat(collisionSphere* a, float scaleA, collisionSphere* b, float scaleB, float* outDist) {
    vec3f dir;
    STACK_PAD(dir);
    vec3f contact;
    STACK_PAD(contact);
    float dist;
    if (SphereNearPillar(a, a->radius * scaleA, &b->pos, b->radius * scaleB, &dist, &dir, &contact)) {
        if (a->flags & CSPHERE_0001) return true;
        if (b->flags & CSPHERE_0001) return true;
        collision_velocity_func(&a->vel, &dir);
        vec3A_plusBMulC(&a->pos, &dir, dist - a->radius * scaleA);
        SlowSphereOnSurface(a, b->envProps, &dir);
        *outDist = dist + b->radius * scaleB;
        return true;
    }
    *outDist = dist + b->radius * scaleA;  // (scaleA here, as in the original)
    return false;
}
