// Collision and physics: spheres, map triangles and movement.
// Code: src/engine/collision/Physics.cpp, src/engine/collision/MapCollision.cpp, src/engine/collision/Collide2.cpp, src/engine/collision/Collide.cpp

#pragma once

#include "borg/n64Borg.h"

// Forward declarations: these types are used below before their definitions.
struct collisionSphere;
struct borg9_phys;


struct SpeedProperty {
    vec3f gravity;
    vec3f Accel;
    float velScale;
};

typedef void (*collideCallback)(collisionSphere*,borg9_phys*);

struct collisionTypeA {
    float friction; // how much a touch slows the sphere (both sides multiplied)
    float bounce;   // velocity kept after a touch (both sides multiplied)
    float skin;     // extra thickness added to the radius in collision tests
    float unusedC;  // set to 0, never read
    float unused10; // set to 0, never read
    u16 flag; /* set when callback added */
    u32 unused18;
    collideCallback callbackA;/* never seem to be set outside orphaned code */
    collideCallback callbackB;/* never seem to be set outside orphaned code */
    collideCallback callbackC;/* never seem to be set outside orphaned code */
};

struct EnvProp {
    SpeedProperty *Speed;
    collisionTypeA *colA;
    u32 unk;//unused
};
//flags confirmed set/read for collision sphere
enum CollideSphereFlags{
    CSPHERE_0001=1, //inactive?
    CSPHERE_0200=0x200,
    CSPHERE_NoTriggers=0x400, //intangible to triggers?
    CSPHERE_NoCallback=0x1000, //no collsion callback?
    CSPHERE_NoVoxels=0x4000, //intangible to voxels?
    CSPHERE_Intangible=0x8000, //intangible to world?
};
//Hitbox for actors and particle emmiters
struct collisionSphere {
    float radius;
    vec3f pos;
    vec3f vel;
    u16 flags; //uses CollideSphereFlags
    u16 hits; //non-zero if contacting physics poly (u16: the ROM loads it with lhu)
    vec3f polyNormal;
    vec3f contact; // where the sphere last touched a triangle (set, never read)
    EnvProp *envProps;
    void *link; /* a guess of PlayerData* . */
};

//collide.cpp

void GetMoveCellRange(Borg9Data* map, vec3f* position, vec3f* dist, float radius, s16* xMin, s16 *zMin, s16 *xMax, s16 *zMax);
void GetSphereCells(Borg9Data* map, collisionSphere* sphere, s16* xMin, s16* zMin, s16* xMax, s16* zMax);
void getZonePositionShorts(Borg9Data *map, vec3f *position, s16 *x, s16 *z);
bool GetPosCell(Borg9Data* map, vec3f* pos, s16* x, s16* z);
u32 CheckCollision(Borg9Data *borgDat,vec3f *posA,vec3f *posB,float radius,vec3f *outPos,vec3f *outRot,s16 skipFlag200);
float Port_CollisionNearest(Borg9Data *map, vec3f *posA, vec3f *posB);   // PORT (U35f): the nearest wall, 0-1 (1: none)
float Port_CollisionNearestTall(Borg9Data *map, vec3f *posA, vec3f *posB, float minTop);   // PORT (U84): upright shapes topping below minTop left out
bool processPlayers_sub(Borg9Data *map, vec3f *from, vec3f *to, float radius, vec3f *outPos, vec3f *outNorm);
void ProcessCollisionSphere(Borg9Data *map, collisionSphere *sphere, s16 delta);

//collide2.cpp

bool PointInTriangle(vec3f *p, borg9_phys *tri);
bool SphereHitsTriangle(vec3f *pos, vec3f *vel, float spd, borg9_phys *tri, float *outDist, vec3f *hit);
bool SphereCrossesTriangle(vec3f *pos, vec3f *vel, float radius, borg9_phys *tri, float *outDist, vec3f *hit);
bool SphereNearEdge(collisionSphere *sphere, float radius, vec3f *a, vec3f *b, float *outDist, vec3f *outDir, vec3f *contact);   // contact: unused
bool SphereNearBall(collisionSphere *sphere, float maxDist, vec3f *point, float radius, float *length, vec3f *dist, vec3f *outVel);
bool SphereNearPillar(collisionSphere *sphere, float maxDist, vec3f *pos, float radius, float *length, vec3f *dist, vec3f *outVel);

//collide3.cpp

void init_collisionTypeA(collisionTypeA *col);
void set_CollisionTypeB(SpeedProperty *speed);
void set_collisionSphere(collisionSphere *dat,float r,float px,float py,float pz,float vx,float vy,float vz);
s16 GetVoxelOffset(Borg9Data *map, s16 x, s16 y);
CollideSection * getCollideSection(Borg9Data *map, s16 x, s16 y);

//physics.cpp

void set_checktrigger_pointer(collideCallback callback);
void collisiondat_add_velocity(collisionSphere *sphere, vec3f *accel);
void collisiondat_sub_velocity(collisionSphere *sphere, vec3f *accel);
void collision_velocity_func(vec3f *vel, vec3f *normal);
void vec3A_plusBMulC(vec3f *A,vec3f *B,float c);
bool SlowSphereOnSurface(collisionSphere *sphere, EnvProp *surface, vec3f *normal);
void PerformCallback(u16 type, collisionSphere *sphere, borg9_phys *poly); // u16: the ROM masks it with 0xFFFF
void SetTouchCallback(collisionSphere *collide,collideCallback callback);
void SetStillTouchingCallback(collisionSphere *collide,collideCallback callback);
void SetStopTouchingCallback(collisionSphere *collide,collideCallback callback);
s16 CollideCollisionSphereWithVoxelPolys(collisionSphere *collider, CollideSection *section, borg9_phys *polys);
bool PushSpheresApart(collisionSphere *a, collisionSphere *b);
bool SpheresTouchFlat(collisionSphere *a, float scaleA, collisionSphere *b, float scaleB, float *outDist);
