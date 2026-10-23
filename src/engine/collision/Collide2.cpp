// =============================================================================
// Engine: collision tests against triangles, lines and points ("unk_a56b0")
//
// The basic tests the collision system is built from: is a point inside a
// triangle, does a moving sphere hit a triangle (two variants), does it hit a
// line segment, and how far is it from a point (in 3D, or flat on the ground).
// Each test writes the distance and the contact point it found.
// (The original file name was collide2.cpp; the function names come from the
// debug build.)
//
// Used by: the collision code (ProcessCollisionSphere, CheckCollision) in
// "collide" and the zone engine.
//
// ROM: 0xA56B0-0xA6150 (Rev 1)
// BUILD: unk_a56b0 a56b0
// All 6 functions match.
// =============================================================================

#include "globals.h"

// The absolute value of x (the original tests 0 < x, else uses -x).
#define ABSF(x) ((0.0f < (x)) ? (x) : -(x))

// Is point p inside triangle tri? The triangle is seen along the axis its
// normal points most along, and p must be on the same side of all three edges.
bool PointInTriangle(vec3f* p, borg9_phys* tri) {
    float corner[3][2];  // the corners in 2D, then relative to the point
    STACK_PAD(corner);
    float point[2];
    STACK_PAD(point);
    int i;
    if (ABSF(tri->normal.x) > ABSF(tri->normal.y)) {
        if (ABSF(tri->normal.x) > ABSF(tri->normal.z)) {
            // facing along x: use (z, y)
            for (i = 0; i < 3; i++) {
                corner[i][0] = tri->verts[i]->z;
                corner[i][1] = tri->verts[i]->y;
            }
            point[0] = p->z;
            point[1] = p->y;
        } else {
            // facing along z: use (x, y)
            for (i = 0; i < 3; i++) {
                corner[i][0] = tri->verts[i]->x;
                corner[i][1] = tri->verts[i]->y;
            }
            point[0] = p->x;
            point[1] = p->y;
        }
    } else {
        if (ABSF(tri->normal.y) > ABSF(tri->normal.z)) {
            // facing along y: use (x, z)
            for (i = 0; i < 3; i++) {
                corner[i][0] = tri->verts[i]->x;
                corner[i][1] = tri->verts[i]->z;
            }
            point[0] = p->x;
            point[1] = p->z;
        } else {
            // facing along z: use (x, y)
            for (i = 0; i < 3; i++) {
                corner[i][0] = tri->verts[i]->x;
                corner[i][1] = tri->verts[i]->y;
            }
            point[0] = p->x;
            point[1] = p->y;
        }
    }
    for (i = 0; i < 3; i++) {
        corner[i][0] -= point[0];
        corner[i][1] -= point[1];
    }
    // +1 or -1 for each edge, depending on the side the point is on
    int side = 0;
    if (corner[0][0] * corner[1][1] - corner[1][0] * corner[0][1] < 0.0f) side--;
    else side++;
    if (corner[1][0] * corner[2][1] - corner[2][0] * corner[1][1] < 0.0f) side--;
    else side++;
    if (corner[2][0] * corner[0][1] - corner[0][0] * corner[2][1] < 0.0f) side--;
    else side++;
    if (side < 0) side = -side;
    return side == 3;
}

// Does a sphere (radius `radius`) at pos, moving by vel, hit triangle tri?
// Writes the end point's distance above the triangle and the contact point.
bool SphereHitsTriangle(vec3f* pos, vec3f* vel, float radius, borg9_phys* tri, float* outDist, vec3f* hit) {
    vec3f start;
    STACK_PAD(start);
    vec3f end;
    STACK_PAD(end);
    vec3f fromCorner;
    STACK_PAD(fromCorner);
    vec3f endFromCorner;
    STACK_PAD(endFromCorner);
    // the sphere's lowest point (toward the triangle), before and after moving
    start.x = pos->x - tri->normal.x * radius;
    start.y = pos->y - tri->normal.y * radius;
    start.z = pos->z - tri->normal.z * radius;
    end.x = start.x + vel->x;
    end.y = start.y + vel->y;
    end.z = start.z + vel->z;
    Vec3Sub(&fromCorner, pos, tri->verts[0]);
    Vec3Sub(&endFromCorner, &end, tri->verts[0]);
    float before = Vec3Dot(&fromCorner, &tri->normal);
    float after = Vec3Dot(&endFromCorner, &tri->normal);
    *outDist = after;
    if (before < 0.0f) {
        // behind the triangle: only a hit when less than the radius behind it
        if (radius < ((0.0f < before) ? before : -before)) return false;
    }
    if (0.0f < after) return false;
    float t = before + after;
    if (t != 0.0f) t = before / t;
    hit->x = pos->x + vel->x * t;
    hit->y = pos->y + vel->y * t;
    hit->z = pos->z + vel->z * t;
    return PointInTriangle(hit, tri);
}

// Like SphereHitsTriangle, but the sphere's lowest point must start in front of the
// triangle and end behind it.
bool SphereCrossesTriangle(vec3f* pos, vec3f* vel, float radius, borg9_phys* tri, float* outDist, vec3f* hit) {
    vec3f start;
    STACK_PAD(start);
    vec3f end;
    STACK_PAD(end);
    vec3f fromCorner;
    STACK_PAD(fromCorner);
    vec3f endFromCorner;
    STACK_PAD(endFromCorner);
    start.x = pos->x - tri->normal.x * radius;
    start.y = pos->y - tri->normal.y * radius;
    start.z = pos->z - tri->normal.z * radius;
    end.x = start.x + vel->x;
    end.y = start.y + vel->y;
    end.z = start.z + vel->z;
    Vec3Sub(&fromCorner, &start, tri->verts[0]);
    Vec3Sub(&endFromCorner, &end, tri->verts[0]);
    float before = Vec3Dot(&fromCorner, &tri->normal);
    float after = Vec3Dot(&endFromCorner, &tri->normal);
    *outDist = after;
    if (before < 0.0f || 0.0f < after) return false;
    float total = (after < 0.0f) ? before - after : before + after;
    float t = total;
    if (0.0f < total) t = ((before < 0.0f) ? -before : before) / total;
    hit->x = start.x + vel->x * t;
    hit->y = start.y + vel->y * t;
    hit->z = start.z + vel->z * t;
    return PointInTriangle(hit, tri);
}

// Does a sphere moving along its velocity (as far as `radius` ahead) come
// within `radius` of the line segment a-b? Writes the distance and the
// direction to the closest point. (`contact` is never used, but the caller
// passes it, so it is in the original's argument list.)
bool SphereNearEdge(collisionSphere* sphere, float radius, vec3f* a, vec3f* b, float* outDist, vec3f* outDir,
                    vec3f* contact) {
    vec3f ahead;
    STACK_PAD(ahead);
    vec3f toA;
    STACK_PAD(toA);
    vec3f move;
    STACK_PAD(move);
    vec3f segment;
    STACK_PAD(segment);
    vec3f closest;
    STACK_PAD(closest);
    Vec3Copy(&sphere->vel, &ahead);
    Vec3Normalize(&ahead);
    Vec3Scale(&ahead, radius);
    Vec3Sum(&ahead, &ahead, &sphere->pos);
    Vec3Sub(&toA, a, &sphere->pos);
    Vec3Sub(&move, &ahead, &sphere->pos);
    Vec3Sub(&segment, b, a);
    // closest points of the two lines (the movement and the segment)
    float moveSeg = Vec3Dot(&move, &segment);
    float moveMove = Vec3Dot(&move, &move);
    float segSeg = Vec3Dot(&segment, &segment);
    float det = segSeg * moveMove - moveSeg * moveSeg;
    // (nearly) parallel: no answer
    // (written this way to match the original: one condition for both signs, so both tests
    // share one branch)
    if ((det < 0.0f) ? -det < NORMALIZE_MIN : det < NORMALIZE_MIN) return false;
    float aMove = Vec3Dot(&toA, &move);
    float aSeg = Vec3Dot(&toA, &segment);
    float t = (aMove * moveSeg - aSeg * moveMove) / det;
    float s = (aMove + moveSeg * t) / moveMove;
    if (t < 0.0f || 1.0f < t || s < 0.0f || 1.0f < s) return false;
    closest.x = a->x + s * segment.x;
    closest.y = a->y + s * segment.y;
    closest.z = a->z + s * segment.z;
    Vec3Sub(outDir, &closest, &sphere->pos);
    float dist = Vec3Normalize(outDir);
    *outDist = dist;
    // (written this way to match the original: two returns, not `return dist < radius;`, so the
    // result is set straight in the return register)
    if (dist < radius) return true;
    return false;
}

// Is the sphere within maxDist of a ball of radius `radius` around point?
// Writes the distance, the direction, and the contact point.
bool SphereNearBall(collisionSphere* sphere, float maxDist, vec3f* point, float radius, float* length, vec3f* dist,
                  vec3f* outVel) {
    Vec3Sub(dist, point, &sphere->pos);
    float len = Vec3Normalize(dist) - radius;
    *length = len;
    if (len > maxDist) return false;
    outVel->x = sphere->pos.x + dist->x * len;
    outVel->y = sphere->pos.y + dist->y * len;
    outVel->z = sphere->pos.z + dist->z * len;
    return true;
}

// Like SphereNearBall, but measured flat (heights ignored), e.g. for a pillar.
bool SphereNearPillar(collisionSphere* sphere, float maxDist, vec3f* pos, float radius, float* length, vec3f* dist,
                  vec3f* outVel) {
    Vec3Sub(dist, pos, &sphere->pos);
    dist->y = 0.0;
    float len = Vec3Normalize(dist) - radius;
    *length = len;
    if (len > maxDist) return false;
    outVel->x = sphere->pos.x + dist->x * len;
    outVel->y = sphere->pos.y + dist->y * len;
    outVel->z = sphere->pos.z + dist->z * len;
    return true;
}
