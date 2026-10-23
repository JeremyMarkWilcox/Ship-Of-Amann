// =============================================================================
// Engine: vector and matrix math
//
// Small helpers for 2D, 3D and 4D float vectors (length, add, subtract, dot
// and cross products, normalize, rotate, scale, copy) and for float matrices
// (multiply, invert, rotation matrices, transforming points).
// Many of the matrix helpers ("Ofunc_...") are never called by the game.
//
// Used by: almost everything that moves or draws (camera, collision, combat,
// particles, weather, the player...).
//
// Matrices: MtxF_t is float[4][4]; m[3][0..2] is the translation. A few
// functions work on a 3x3 matrix stored as 9 floats in a row (m3[0..8]).
//
// All 65 functions match. Matching notes: matrix entries are written in
// their natural order ([0][0], [1][0], [2][0], [0][1]...); the ROM's store
// order comes from the scheduler. Constants that the ROM keeps as floats are
// written as floats ((float)dtor, (float)TAU).
//
// ROM: 0xA1B70-0xA4A40 (Rev 1); yaml name "math"
// =============================================================================
// BUILD: math a1b70

#include "engine/mathN64.h"
#include "lib/stringN64.h"

// Length of a 2D vector.
float Vec2Length(vec2f* v) {
    return _sqrtf(v->x * v->x + v->y * v->y);
}

// Length of a 3D vector.
float Vec3Length(vec3f* v) {
    return _sqrtf(v->x * v->x + v->y * v->y + v->z * v->z);
}

// res = a - b (2D).
void Vec2Sub(vec2f* res, vec2f* a, vec2f* b) {
    res->x = a->x - b->x;
    res->y = a->y - b->y;
}

// res = a - b (3D).
void Vec3Sub(vec3f* res, vec3f* a, vec3f* b) {
    res->x = a->x - b->x;
    res->y = a->y - b->y;
    res->z = a->z - b->z;
}

// res = a - b (4D).
void Vec4Sub(vec4f* res, vec4f* a, vec4f* b) {
    res->x = a->x - b->x;
    res->y = a->y - b->y;
    res->z = a->z - b->z;
    res->w = a->w - b->w;
}

// res = a + b (2D).
void Vec2Sum(vec2f* res, vec2f* a, vec2f* b) {
    res->x = a->x + b->x;
    res->y = a->y + b->y;
}

// res = a + b (3D).
void Vec3Sum(vec3f* res, vec3f* a, vec3f* b) {
    res->x = a->x + b->x;
    res->y = a->y + b->y;
    res->z = a->z + b->z;
}

// Distance between two 2D points.
float Vec2Dist(vec2f* a, vec2f* b) {
    vec2f diff;
    STACK_PAD(diff);
    Vec2Sub(&diff, a, b);
    return Vec2Length(&diff);
}

// Distance between two 3D points.
float Vec3Dist(vec3f* a, vec3f* b) {
    vec3f diff;
    STACK_PAD(diff);
    Vec3Sub(&diff, a, b);
    return Vec3Length(&diff);
}

// Dot product (2D).
float Vec2Dot(vec2f* a, vec2f* b) {
    return a->x * b->x + a->y * b->y;
}

// Dot product (3D).
float Vec3Dot(vec3f* a, vec3f* b) {
    return a->x * b->x + a->y * b->y + a->z * b->z;
}

// res = a x b (cross product).
void Vec3Cross(vec3f* res, vec3f* a, vec3f* b) {
    res->x = a->y * b->z - a->z * b->y;
    res->y = a->z * b->x - a->x * b->z;
    res->z = a->x * b->y - a->y * b->x;
}

// Make a 2D vector 1 long; returns its old length (at least NORMALIZE_MIN).
float Vec2Normalize(vec2f* v) {
    float len = _sqrtf(v->x * v->x + v->y * v->y);
    if (len < NORMALIZE_MIN) len = NORMALIZE_MIN;
    v->x /= len;
    v->y /= len;
    return len;
}

// Make a 3D vector 1 long; returns its old length (at least NORMALIZE_MIN).
float Vec3Normalize(vec3f* v) {
    float len = _sqrtf(v->x * v->x + v->y * v->y + v->z * v->z);
    if (len < NORMALIZE_MIN) len = NORMALIZE_MIN;
    v->x /= len;
    v->y /= len;
    v->z /= len;
    return len;
}

// Make a 4D vector 1 long; returns its old length (at least NORMALIZE_MIN).
float Vec4Normalize(vec4f* v) {
    float len = _sqrtf(v->x * v->x + v->y * v->y + v->z * v->z + v->w * v->w);
    if (len < NORMALIZE_MIN) len = NORMALIZE_MIN;
    v->x /= len;
    v->y /= len;
    v->z /= len;
    v->w /= len;
    return len;
}

// The unit normal of the triangle a, b, c (stored in norm); returns the
// length before normalizing.
float NormalizeTri(vec3f* norm, vec3f* a, vec3f* b, vec3f* c) {
    vec3f edge1;
    STACK_PAD(edge1);
    vec3f edge2;
    STACK_PAD(edge2);
    Vec3Sub(&edge1, a, b);
    Vec3Sub(&edge2, a, c);
    Vec3Cross(norm, &edge1, &edge2);
    return Vec3Normalize(norm);
}

// Turn direction `dir` toward direction `target` by at most `angle` radians.
// Both vectors keep their lengths. Returns true if `dir` reached `target`.
int some_trig_func_2(vec2f* dir, vec2f* target, float angle) {
    float dirLen = Vec2Normalize(dir);
    float targetLen = Vec2Normalize(target);
    float gap = Vec2Dist(dir, target);
    float sinA = __sinf(angle);
    if (gap <= sinA) {   // close enough: point straight at the target
        Vec2Copy(target, dir);
        Vec2Scale(dir, dirLen);
        Vec2Scale(target, targetLen);
        return true;
    }
    // Try turning both ways and keep the one that ends up closer.
    float back = (float)TAU - angle;
    float sinB = __sinf(back);
    float cosA = __cosf(angle);
    float cosB = __cosf(back);
    vec2f turnA;
    STACK_PAD(turnA);
    vec2f turnB;
    STACK_PAD(turnB);
    turnA.x = cosA * dir->x + sinA * dir->y;
    turnA.y = cosA * dir->y - sinA * dir->x;
    turnB.x = cosB * dir->x + sinB * dir->y;
    turnB.y = cosB * dir->y - sinB * dir->x;
    float distA = Vec2Dist(&turnA, target);
    if (distA < Vec2Dist(&turnB, target)) {
        dir->x = turnA.x * dirLen;
        dir->y = turnA.y * dirLen;
    }
    else {
        dir->x = turnB.x * dirLen;
        dir->y = turnB.y * dirLen;
    }
    Vec2Scale(target, targetLen);
    return false;
}

// some_trig_func_2 on the ground plane: turn a's x/z direction toward b's
// by at most `angle` radians.
void Vec3TurnTowardXZ(vec3f* a, vec3f* b, float angle) {
    // (each vector is built in a cleared temporary and then copied)
    vec2f dir;
    STACK_PAD(dir);
    vec2f temp1;
    STACK_PAD(temp1);
    vec2f target;
    STACK_PAD(target);
    vec2f temp2;
    STACK_PAD(temp2);
    CLEAR(&temp1);
    temp1.x = a->x;
    temp1.y = a->z;
    dir = temp1;
    CLEAR(&temp2);
    temp2.x = b->x;
    temp2.y = b->z;
    target = temp2;
    some_trig_func_2(&dir, &target, angle);
    a->x = dir.x;
    a->z = dir.y;
}

// Rotate a 2D vector by `degrees`.
void Vec2Rot(vec2f* v, float degrees) {
    float radians = degrees * (float)dtor;
    float s = __sinf(radians);
    float c = __cosf(radians);
    vec2f turned;
    STACK_PAD(turned);
    turned.x = c * v->x + s * v->y;
    turned.y = c * v->y - s * v->x;
    v->x = turned.x;
    v->y = turned.y;
}

// Rotate a 2D vector by the angle whose sine and cosine are given.
void some_vec2Math(vec2f* v, float sinA, float cosA) {
    vec2f turned;
    STACK_PAD(turned);
    turned.x = cosA * v->x + sinA * v->y;
    turned.y = cosA * v->y - sinA * v->x;
    v->x = turned.x;
    v->y = turned.y;
}

// Rotate a 3D vector around the up (y) axis by `degrees`.
void Vec3RotateY(vec3f* v, float degrees) {
    // (built in a cleared temporary and then copied)
    vec2f flat;
    STACK_PAD(flat);
    vec2f temp;
    STACK_PAD(temp);
    CLEAR(&temp);
    temp.x = v->x;
    temp.y = v->z;
    flat = temp;
    Vec2Rot(&flat, degrees);
    Vec3Set(v, flat.x, v->y, flat.y);
}

// Copy `from` to `to` (2D).
void Vec2Copy(vec2f* from, vec2f* to) {
    to->x = from->x;
    to->y = from->y;
}

// Copy `from` to `to` (3D).
void Vec3Copy(vec3f* from, vec3f* to) {
    to->x = from->x;
    to->y = from->y;
    to->z = from->z;
}

// Copy `from` to `to` (4D).
void Vec4Copy(vec4f* from, vec4f* to) {
    to->x = from->x;
    to->y = from->y;
    to->z = from->z;
    to->w = from->w;
}

// Flip the sign of every part of a 4D vector.
void Vec4Neg(vec4f* v) {
    v->x = -v->x;
    v->y = -v->y;
    v->z = -v->z;
    v->w = -v->w;
}

// Multiply a 2D vector by `scale`.
void Vec2Scale(vec2f* v, float scale) {
    v->x *= scale;
    v->y *= scale;
}

// Multiply a 3D vector by `scale`.
void Vec3Scale(vec3f* v, float scale) {
    v->x *= scale;
    v->y *= scale;
    v->z *= scale;
}

// Multiply a 4D vector by `scale`.
void Vec4Scale(vec4f* v, float scale) {
    v->x *= scale;
    v->y *= scale;
    v->z *= scale;
    v->w *= scale;
}

// Set a 2D vector.
void Vec2Set(vec2f* v, float x, float y) {
    v->x = x;
    v->y = y;
}

// Set a 3D vector.
void Vec3Set(vec3f* v, float x, float y, float z) {
    v->x = x;
    v->y = y;
    v->z = z;
}

// Set a 4D vector.
void Vec4Set(vec4f* v, float x, float y, float z, float w) {
    v->x = x;
    v->y = y;
    v->z = z;
    v->w = w;
}

// Cosine of the angle at `corner` between the directions to a and to b.
float three_vec2_proximities(vec2f* corner, vec2f* a, vec2f* b) {
    vec2f toA;
    STACK_PAD(toA);
    vec2f toB;
    STACK_PAD(toB);
    Vec2Sub(&toA, a, corner);
    Vec2Normalize(&toA);
    Vec2Sub(&toB, b, corner);
    Vec2Normalize(&toB);
    // for unit vectors, |toA - toB|^2 = 2 - 2 cos
    float dx = toA.x - toB.x;
    float dy = toA.y - toB.y;
    return (2.0f - (dx * dx + dy * dy)) * 0.5f;
}

// Sine (always positive) of the angle at `corner` between the directions to
// a and to b.
float Vec3SinAngleAt(vec2f* corner, vec2f* a, vec2f* b) {
    float cosA = three_vec2_proximities(corner, a, b);
    float sinSq = 1.0f - cosA * cosA;
    sinSq = (sinSq > 0.0f) ? sinSq : -sinSq;
    return _sqrtf(sinSq);
}

// Sine of the angle at `corner` between the directions to a and to b, with
// a sign: positive when b is on one side of a, negative on the other.
float big_vec2_math_func(vec2f* corner, vec2f* a, vec2f* b) {
    vec2f toA;
    STACK_PAD(toA);
    vec2f toB;
    STACK_PAD(toB);
    vec2f turnPlus;
    STACK_PAD(turnPlus);
    vec2f turnMinus;
    STACK_PAD(turnMinus);
    Vec2Sub(&toA, a, corner);
    Vec2Normalize(&toA);
    Vec2Sub(&toB, b, corner);
    Vec2Normalize(&toB);
    float gap = Vec2Dist(&toA, &toB);
    float cosA = (2.0f - gap * gap) * 0.5f;
    float sinSq = 1.0f - cosA * cosA;
    sinSq = (sinSq > 0.0f) ? sinSq : -sinSq;
    float sinA = _sqrtf(sinSq);
    // turn toA both ways by the angle and see which one lands on toB
    Vec2Scale(&toA, 100.0f);
    Vec2Scale(&toB, 100.0f);
    Vec2Copy(&toA, &turnPlus);
    Vec2Copy(&toA, &turnMinus);
    some_vec2Math(&turnPlus, sinA, cosA);
    some_vec2Math(&turnMinus, -sinA, cosA);
    if (Vec2Dist(&turnPlus, &toB) < Vec2Dist(&turnMinus, &toB)) return sinA;
    return -sinA;
}

// Determinant of the 3x3 matrix with rows a, b, c.
float Mtx3Determinant(vec3f* a, vec3f* b, vec3f* c) {
    return a->x * b->y * c->z + a->y * b->z * c->x + a->z * b->x * c->y -
           a->z * b->y * c->x - a->y * b->x * c->z - a->x * b->z * c->y;
}

// Inverse of a matrix made only of rotation, scale and translation.
void MtxInverseRST(MtxF_t* in, MtxF_t* out) {
    MtxF_t& a = *in;
    MtxF_t& b = *out;
    // 1 / (squared length) of each axis
    float sx = a[0][0] * a[0][0] + a[0][1] * a[0][1] + a[0][2] * a[0][2];
    float sy = a[1][0] * a[1][0] + a[1][1] * a[1][1] + a[1][2] * a[1][2];
    float sz = a[2][0] * a[2][0] + a[2][1] * a[2][1] + a[2][2] * a[2][2];
    sx = 1.0 / sx;
    sy = 1.0 / sy;
    sz = 1.0 / sz;
    // the 3x3 part: transposed, divided by the squared lengths
    b[0][0] = a[0][0] * sx;
    b[1][0] = a[0][1] * sx;
    b[2][0] = a[0][2] * sx;
    b[0][1] = a[1][0] * sy;
    b[1][1] = a[1][1] * sy;
    b[2][1] = a[1][2] * sy;
    b[0][2] = a[2][0] * sz;
    b[1][2] = a[2][1] * sz;
    b[2][2] = a[2][2] * sz;
    // the translation, turned back
    b[3][0] = -b[0][0] * a[3][0] - b[1][0] * a[3][1] - b[2][0] * a[3][2];
    b[3][1] = -b[0][1] * a[3][0] - b[1][1] * a[3][1] - b[2][1] * a[3][2];
    b[3][2] = -b[0][2] * a[3][0] - b[1][2] * a[3][1] - b[2][2] * a[3][2];
    b[0][3] = 0.0f;
    b[1][3] = 0.0f;
    b[2][3] = 0.0f;
    b[3][3] = 1.0f;
}

// Cofactor (row, col) of a 3x3 matrix stored as 9 floats. (A bad row or
// column falls through to the next case, as in the original.)
float ofunc_sub_800aba2c(float* m3, int row, int col) {
    switch (row) {
    case 0:
        switch (col) {
        case 0: return m3[4] * m3[8] - m3[5] * m3[7];
        case 1: return m3[5] * m3[6] - m3[3] * m3[8];
        case 2: return m3[3] * m3[7] - m3[4] * m3[6];
        }
    case 1:
        switch (col) {
        case 0: return -m3[1] * m3[8] + m3[2] * m3[7];
        case 1: return -m3[2] * m3[6] + m3[0] * m3[8];
        case 2: return -m3[0] * m3[7] + m3[1] * m3[6];
        }
    case 2:
    default:
        switch (col) {
        case 0: return m3[1] * m3[5] - m3[2] * m3[4];
        case 1: return m3[2] * m3[3] - m3[0] * m3[5];
        case 2:
        default: return m3[0] * m3[4] - m3[1] * m3[3];
        }
    }
}

// Determinant of a 3x3 matrix stored as 9 floats.
float ofunc_sub_800abbbc(float* m3) {
    return m3[0] * m3[4] * m3[8] - m3[0] * m3[5] * m3[7] + m3[1] * m3[5] * m3[6] -
           m3[1] * m3[3] * m3[8] + m3[2] * m3[3] * m3[7] - m3[2] * m3[4] * m3[6];
}

// Inverse of a 3x3 matrix (9 floats) into `out`; does nothing if it has none.
void Mtx3Inverse(float* m3, float* out) {
    float det = ofunc_sub_800abbbc(m3);
    float size = det;
    if (det < 0.0f) size = -det;
    if (size < 1.0e-15) return;
    float inv = 1.0 / det;
    out[0] = ofunc_sub_800aba2c(m3, 0, 0) * inv;
    out[1] = ofunc_sub_800aba2c(m3, 1, 0) * inv;
    out[2] = ofunc_sub_800aba2c(m3, 2, 0) * inv;
    out[3] = ofunc_sub_800aba2c(m3, 0, 1) * inv;
    out[4] = ofunc_sub_800aba2c(m3, 1, 1) * inv;
    out[5] = ofunc_sub_800aba2c(m3, 2, 1) * inv;
    out[6] = ofunc_sub_800aba2c(m3, 0, 2) * inv;
    out[7] = ofunc_sub_800aba2c(m3, 1, 2) * inv;
    out[8] = ofunc_sub_800aba2c(m3, 2, 2) * inv;
}

// res = a * b for matrices whose last column is (0,0,0,1).
void ofunc_sub_800abd94(MtxF_t* res, MtxF_t* a, MtxF_t* b) {
    MtxF_t& r = *res;
    MtxF_t& A = *a;
    MtxF_t& B = *b;
    r[0][0] = A[0][0] * B[0][0] + A[1][0] * B[0][1] + A[2][0] * B[0][2];
    r[1][0] = A[0][0] * B[1][0] + A[1][0] * B[1][1] + A[2][0] * B[1][2];
    r[2][0] = A[0][0] * B[2][0] + A[1][0] * B[2][1] + A[2][0] * B[2][2];
    r[3][0] = A[0][0] * B[3][0] + A[1][0] * B[3][1] + A[2][0] * B[3][2] + A[3][0];
    r[0][1] = A[0][1] * B[0][0] + A[1][1] * B[0][1] + A[2][1] * B[0][2];
    r[1][1] = A[0][1] * B[1][0] + A[1][1] * B[1][1] + A[2][1] * B[1][2];
    r[2][1] = A[0][1] * B[2][0] + A[1][1] * B[2][1] + A[2][1] * B[2][2];
    r[3][1] = A[0][1] * B[3][0] + A[1][1] * B[3][1] + A[2][1] * B[3][2] + A[3][1];
    r[0][2] = A[0][2] * B[0][0] + A[1][2] * B[0][1] + A[2][2] * B[0][2];
    r[1][2] = A[0][2] * B[1][0] + A[1][2] * B[1][1] + A[2][2] * B[1][2];
    r[2][2] = A[0][2] * B[2][0] + A[1][2] * B[2][1] + A[2][2] * B[2][2];
    r[3][2] = A[0][2] * B[3][0] + A[1][2] * B[3][1] + A[2][2] * B[3][2] + A[3][2];
    r[0][3] = 0.0f;
    r[1][3] = 0.0f;
    r[2][3] = 0.0f;
    r[3][3] = 1.0f;
}

// res = a * b, where a's last column holds a scale for each axis.
void some_matrix_func_1(MtxF_t* res, MtxF_t* a, MtxF_t* b) {
    MtxF_t& r = *res;
    MtxF_t& A = *a;
    MtxF_t& B = *b;
    r[0][0] = A[0][0] * B[0][0] + A[1][0] * B[0][1] + A[2][0] * B[0][2];
    r[1][0] = A[0][0] * B[1][0] + A[1][0] * B[1][1] + A[2][0] * B[1][2];
    r[2][0] = A[0][0] * B[2][0] + A[1][0] * B[2][1] + A[2][0] * B[2][2];
    r[3][0] = A[0][0] * B[3][0] * A[0][3] + A[1][0] * B[3][1] * A[1][3] +
              A[2][0] * B[3][2] * A[2][3] + A[3][0];
    r[0][1] = A[0][1] * B[0][0] + A[1][1] * B[0][1] + A[2][1] * B[0][2];
    r[1][1] = A[0][1] * B[1][0] + A[1][1] * B[1][1] + A[2][1] * B[1][2];
    r[2][1] = A[0][1] * B[2][0] + A[1][1] * B[2][1] + A[2][1] * B[2][2];
    r[3][1] = A[0][1] * B[3][0] * A[0][3] + A[1][1] * B[3][1] * A[1][3] +
              A[2][1] * B[3][2] * A[2][3] + A[3][1];
    r[0][2] = A[0][2] * B[0][0] + A[1][2] * B[0][1] + A[2][2] * B[0][2];
    r[1][2] = A[0][2] * B[1][0] + A[1][2] * B[1][1] + A[2][2] * B[1][2];
    r[2][2] = A[0][2] * B[2][0] + A[1][2] * B[2][1] + A[2][2] * B[2][2];
    r[3][2] = A[0][2] * B[3][0] * A[0][3] + A[1][2] * B[3][1] * A[1][3] +
              A[2][2] * B[3][2] * A[2][3] + A[3][2];
    r[0][3] = A[0][3] * B[0][3];
    r[1][3] = A[1][3] * B[1][3];
    r[2][3] = A[2][3] * B[2][3];
    r[3][3] = 1.0f;
}

// res = a * b, only the 3x3 rotation parts.
void MtxMulRotation(MtxF_t* res, MtxF_t* a, MtxF_t* b) {
    MtxF_t& r = *res;
    MtxF_t& A = *a;
    MtxF_t& B = *b;
    r[0][0] = A[0][0] * B[0][0] + A[1][0] * B[0][1] + A[2][0] * B[0][2];
    r[1][0] = A[0][0] * B[1][0] + A[1][0] * B[1][1] + A[2][0] * B[1][2];
    r[2][0] = A[0][0] * B[2][0] + A[1][0] * B[2][1] + A[2][0] * B[2][2];
    r[0][1] = A[0][1] * B[0][0] + A[1][1] * B[0][1] + A[2][1] * B[0][2];
    r[1][1] = A[0][1] * B[1][0] + A[1][1] * B[1][1] + A[2][1] * B[1][2];
    r[2][1] = A[0][1] * B[2][0] + A[1][1] * B[2][1] + A[2][1] * B[2][2];
    r[0][2] = A[0][2] * B[0][0] + A[1][2] * B[0][1] + A[2][2] * B[0][2];
    r[1][2] = A[0][2] * B[1][0] + A[1][2] * B[1][1] + A[2][2] * B[1][2];
    r[2][2] = A[0][2] * B[2][0] + A[1][2] * B[2][1] + A[2][2] * B[2][2];
}

// res = a * b, full 4x4 matrices.
void some_other_matrix_math(MtxF_t* res, MtxF_t* a, MtxF_t* b) {
    MtxF_t& r = *res;
    MtxF_t& A = *a;
    MtxF_t& B = *b;
    r[0][0] = A[0][0] * B[0][0] + A[1][0] * B[0][1] + A[2][0] * B[0][2] + A[3][0] * B[0][3];
    r[1][0] = A[0][0] * B[1][0] + A[1][0] * B[1][1] + A[2][0] * B[1][2] + A[3][0] * B[1][3];
    r[2][0] = A[0][0] * B[2][0] + A[1][0] * B[2][1] + A[2][0] * B[2][2] + A[3][0] * B[2][3];
    r[3][0] = A[0][0] * B[3][0] + A[1][0] * B[3][1] + A[2][0] * B[3][2] + A[3][0] * B[3][3];
    r[0][1] = A[0][1] * B[0][0] + A[1][1] * B[0][1] + A[2][1] * B[0][2] + A[3][1] * B[0][3];
    r[1][1] = A[0][1] * B[1][0] + A[1][1] * B[1][1] + A[2][1] * B[1][2] + A[3][1] * B[1][3];
    r[2][1] = A[0][1] * B[2][0] + A[1][1] * B[2][1] + A[2][1] * B[2][2] + A[3][1] * B[2][3];
    r[3][1] = A[0][1] * B[3][0] + A[1][1] * B[3][1] + A[2][1] * B[3][2] + A[3][1] * B[3][3];
    r[0][2] = A[0][2] * B[0][0] + A[1][2] * B[0][1] + A[2][2] * B[0][2] + A[3][2] * B[0][3];
    r[1][2] = A[0][2] * B[1][0] + A[1][2] * B[1][1] + A[2][2] * B[1][2] + A[3][2] * B[1][3];
    r[2][2] = A[0][2] * B[2][0] + A[1][2] * B[2][1] + A[2][2] * B[2][2] + A[3][2] * B[2][3];
    r[3][2] = A[0][2] * B[3][0] + A[1][2] * B[3][1] + A[2][2] * B[3][2] + A[3][2] * B[3][3];
    r[0][3] = A[0][3] * B[0][0] + A[1][3] * B[0][1] + A[2][3] * B[0][2] + A[3][3] * B[0][3];
    r[1][3] = A[0][3] * B[1][0] + A[1][3] * B[1][1] + A[2][3] * B[1][2] + A[3][3] * B[1][3];
    r[2][3] = A[0][3] * B[2][0] + A[1][3] * B[2][1] + A[2][3] * B[2][2] + A[3][3] * B[2][3];
    r[3][3] = A[0][3] * B[3][0] + A[1][3] * B[3][1] + A[2][3] * B[3][2] + A[3][3] * B[3][3];
}

// res (3x3, 9 floats) = the 3x3 part of `mtx`, turned on its side,
// times b (3x3, 9 floats).
void Mtx3TransposeMul(float* res, MtxF_t* mtx, float* b) {
    MtxF_t& m = *mtx;
    res[0] = m[0][0] * b[0] + m[1][0] * b[3] + m[2][0] * b[6];
    res[1] = m[0][0] * b[1] + m[1][0] * b[4] + m[2][0] * b[7];
    res[2] = m[0][0] * b[2] + m[1][0] * b[5] + m[2][0] * b[8];
    res[3] = m[0][1] * b[0] + m[1][1] * b[3] + m[2][1] * b[6];
    res[4] = m[0][1] * b[1] + m[1][1] * b[4] + m[2][1] * b[7];
    res[5] = m[0][1] * b[2] + m[1][1] * b[5] + m[2][1] * b[8];
    res[6] = m[0][2] * b[0] + m[1][2] * b[3] + m[2][2] * b[6];
    res[7] = m[0][2] * b[1] + m[1][2] * b[4] + m[2][2] * b[7];
    res[8] = m[0][2] * b[2] + m[1][2] * b[5] + m[2][2] * b[8];
}

// res = point v moved by matrix m (rotation and translation).
void MtxTransformPoint(vec3f* res, MtxF_t* mtx, vec3f* v) {
    MtxF_t& m = *mtx;
    res->x = m[0][0] * v->x + m[1][0] * v->y + m[2][0] * v->z + m[3][0];
    res->y = m[0][1] * v->x + m[1][1] * v->y + m[2][1] * v->z + m[3][1];
    res->z = m[0][2] * v->x + m[1][2] * v->y + m[2][2] * v->z + m[3][2];
}

// res = direction v turned by matrix m (no translation).
void MtxXFMF(vec3f* res, MtxF_t* mtx, vec3f* v) {
    MtxF_t& m = *mtx;
    res->x = m[0][0] * v->x + m[1][0] * v->y + m[2][0] * v->z;
    res->y = m[0][1] * v->x + m[1][1] * v->y + m[2][1] * v->z;
    res->z = m[0][2] * v->x + m[1][2] * v->y + m[2][2] * v->z;
}

// Does nothing (unused).
void NOOP_800acb94(void) {}

// Does nothing (unused).
void NOOP_800ACB9C(void) {}

// Convert an N64 fixed-point matrix (16.16: all the whole-number halves
// first, then all the fraction halves) to a float matrix, like libultra's
// guMtxL2F. Unused, and buggy: each step writes two floats 2 apart but only
// moves on by 2, so most results land in the wrong place.
void MtxFixedToFloat(MtxF_t* out, Mtx_t* in) {
    u32* whole = (u32*)in;
    u32* frac = whole + 8;
    float* first = (float*)out;
    float* second = (float*)out + 2;
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 2; j++) {
            u32 hi = (*whole & 0xFFFF0000) | ((*frac >> 16) & 0xFFFF);
            u32 lo = ((*whole++ << 16) & 0xFFFF0000) | (*frac++ & 0xFFFF);
            *first = (s32)hi * (1.0f / 65536.0f);
            first += 2;
            *second = (s32)lo * (1.0f / 65536.0f);
            second += 2;
        }
    }
}

// Rotation matrix (3x3 part of res) for turning `angle` radians around the
// unit vector `axis` (built from a quaternion).
void ofunc_sub_800acc40(MtxF_t* res, vec3f* axis, float angle) {
    MtxF_t& r = *res;
    float half = angle * 0.5f;
    float w = __cosf(half);
    float s = __sinf(half);
    // quaternion (w, x, y, z)
    float x = s * axis->x;
    float y = s * axis->y;
    float z = s * axis->z;
    float wx = x * 2.0 * w;
    float wy = y * 2.0 * w;
    float wz = z * 2.0 * w;
    float xy = x * 2.0 * y;
    float yz = y * 2.0 * z;
    float zx = z * 2.0 * x;
    float ww = w * w;
    float xx = x * x;
    float yy = y * y;
    float zz = z * z;
    r[0][0] = ww + xx - yy - zz;
    r[1][0] = xy - wz;
    r[2][0] = zx + wy;
    r[0][1] = xy + wz;
    r[1][1] = ww - xx + yy - zz;
    r[2][1] = yz - wx;
    r[0][2] = zx - wy;
    r[1][2] = yz + wx;
    r[2][2] = ww - xx - yy + zz;
}

// Rotation matrix around `axis`, turning by the axis' length in radians.
void MtxRotateAxis(MtxF_t* res, vec3f* axis) {
    MtxF_t& r = *res;
    vec3f unit = *axis;
    STACK_PAD(unit);
    ofunc_sub_800acc40(res, &unit, Vec3Normalize(&unit));
    r[3][0] = 0.0f;
    r[3][1] = 0.0f;
    r[3][2] = 0.0f;
    r[0][3] = 0.0f;
    r[1][3] = 0.0f;
    r[2][3] = 0.0f;
    r[3][3] = 1.0f;
}

// Rotation matrix (3x3 part) from three angles in degrees.
void ofunc_sub_800ace10(MtxF_t* res, float x, float y, float z) {
    MtxF_t& r = *res;
    float radX = x * (float)dtor;
    float radY = y * (float)dtor;
    float radZ = z * (float)dtor;
    float cosX = __cosf(radX);
    float cosY = __cosf(radY);
    float cosZ = __cosf(radZ);
    float sinX = __sinf(radX);
    float sinY = __sinf(radY);
    float sinZ = __sinf(radZ);
    r[0][0] = cosX * cosZ + sinX * sinY * sinZ;
    r[1][0] = -cosX * sinZ + sinX * sinY * cosZ;
    r[2][0] = sinX * cosY;
    r[0][1] = cosY * sinZ;
    r[1][1] = cosY * cosZ;
    r[2][1] = -sinY;
    r[0][2] = -sinX * cosZ + cosX * sinY * sinZ;
    r[1][2] = sinX * sinZ + cosX * sinY * cosZ;
    r[2][2] = cosX * cosY;
}

// Full rotation matrix from three angles in degrees.
void MtxRotateXYZ(MtxF_t* res, float x, float y, float z) {
    MtxF_t& r = *res;
    ofunc_sub_800ace10(res, x, y, z);
    r[3][0] = 0.0f;
    r[3][1] = 0.0f;
    r[3][2] = 0.0f;
    r[0][3] = 0.0f;
    r[1][3] = 0.0f;
    r[2][3] = 0.0f;
    r[3][3] = 1.0f;
}

// Scale the matrix' x, y and z axes.
void matrix_scale(MtxF_t* mtx, float x, float y, float z) {
    MtxF_t& m = *mtx;
    m[0][0] *= x;
    m[0][1] *= x;
    m[0][2] *= x;
    m[1][0] *= y;
    m[1][1] *= y;
    m[1][2] *= y;
    m[2][0] *= z;
    m[2][1] *= z;
    m[2][2] *= z;
}

// Remove the scale from a matrix: make its x, y and z axes 1 long.
void MtxRemoveScale(MtxF_t* mtx) {
    MtxF_t& m = *mtx;
    float sx = m[0][0] * m[0][0] + m[0][1] * m[0][1] + m[0][2] * m[0][2];
    float sy = m[1][0] * m[1][0] + m[1][1] * m[1][1] + m[1][2] * m[1][2];
    float sz = m[2][0] * m[2][0] + m[2][1] * m[2][1] + m[2][2] * m[2][2];
    sx = 1.0 / _sqrtf(sx);
    sy = 1.0 / _sqrtf(sy);
    sz = 1.0 / _sqrtf(sz);
    m[0][0] *= sx;
    m[0][1] *= sx;
    m[0][2] *= sx;
    m[1][0] *= sy;
    m[1][1] *= sy;
    m[1][2] *= sy;
    m[2][0] *= sz;
    m[2][1] *= sz;
    m[2][2] *= sz;
}

// Shadow matrix: flattens things onto the plane with normal `normal` through
// `onPlane`, as seen from the light at `light`.
void MtxShadow(MtxF_t* res, vec3f* normal, vec3f* onPlane, vec3f* light) {
    MtxF_t& r = *res;
    vec3f diff;
    STACK_PAD(diff);
    diff.x = onPlane->x - light->x;
    diff.y = onPlane->y - light->y;
    diff.z = onPlane->z - light->z;
    float d = Vec3Dot(&diff, normal);
    float lightDist = Vec3Dot(light, normal);
    float sum = d + lightDist;
    r[0][0] = -light->x * normal->x - d;
    r[1][0] = -light->x * normal->y;
    r[2][0] = -light->x * normal->z;
    r[3][0] = light->x * sum;
    r[0][1] = -light->y * normal->x;
    r[1][1] = -light->y * normal->y - d;
    r[2][1] = -light->y * normal->z;
    r[3][1] = light->y * sum;
    r[0][2] = -light->z * normal->x;
    r[1][2] = -light->z * normal->y;
    r[2][2] = -light->z * normal->z - d;
    r[3][2] = light->z * sum;
    r[0][3] = -normal->x;
    r[1][3] = -normal->y;
    r[2][3] = -normal->z;
    r[3][3] = lightDist;
}

// res = a * b for 3x3 matrices stored as 9 floats, written with pointers.
void ofunc_sub_800ad30c(float* res, float* a, float* b) {
    for (s16 row = 3; row != 0; row--) {
        float* col = b;
        for (s16 n = 3; n != 0; n--) {
            float sum = 0.0f;
            for (s16 k = 3; k != 0; k--) {
                sum += *a++ * *col;
                col += 3;   // next row of b, same column
            }
            *res++ = sum;
            a -= 3;     // back to the start of a's row
            col -= 8;   // b's next column
        }
        a += 3;         // a's next row
    }
}

// res = 3x3 matrix (9 floats) times v.
void Mtx3MulVec(vec3f* res, float* m3, vec3f* v) {
    res->x = m3[0] * v->x + m3[1] * v->y + m3[2] * v->z;
    res->y = m3[3] * v->x + m3[4] * v->y + m3[5] * v->z;
    res->z = m3[6] * v->x + m3[7] * v->y + m3[8] * v->z;
}

// Split v into the part along the unit vector `dir` (alongDir) and the rest
// (across); returns the length of the part along dir.
float Vec3SplitAlong(vec3f* v, vec3f* dir, vec3f* alongDir, vec3f* across) {
    float dot = v->x * dir->x + v->y * dir->y + v->z * dir->z;
    alongDir->x = dir->x * dot;
    alongDir->y = dir->y * dot;
    alongDir->z = dir->z * dot;
    across->x = v->x - alongDir->x;
    across->y = v->y - alongDir->y;
    across->z = v->z - alongDir->z;
    return dot;
}

// Remove from v its part along the unit vector `dir`.
void Vec3RemoveAlong(vec3f* dir, vec3f* v) {
    float dot = -Vec3Dot(dir, v);
    v->x += dir->x * dot;
    v->y += dir->y * dot;
    v->z += dir->z * dot;
}

// A matrix inside a struct, so a whole matrix can be copied with "=".
struct MtxFCopy {
    MtxF_t m;
};

// Scale the 3x3 part of a matrix along three axes (not the x/y/z axes):
// axis i (axisX, axisY, axisZ, 3 floats each) is stretched by scales[i].
void Mtx3ScaleAxes(MtxF_t* mtx, float* scales, float* axisX, float* axisY, float* axisZ) {
    MtxF_t& m = *mtx;
    float scaled[9];   // the axes, each times its scale (one per row)
    STACK_PAD(scaled);
    float axes[9];     // the axes as columns
    STACK_PAD(axes);
    float k[9];        // axes * scaled: the stretch to apply
    STACK_PAD(k);
    MtxFCopy old;
    scaled[0] = scales[0] * axisX[0];
    scaled[1] = scales[0] * axisX[1];
    scaled[2] = scales[0] * axisX[2];
    scaled[3] = scales[1] * axisY[0];
    scaled[4] = scales[1] * axisY[1];
    scaled[5] = scales[1] * axisY[2];
    scaled[6] = scales[2] * axisZ[0];
    scaled[7] = scales[2] * axisZ[1];
    scaled[8] = scales[2] * axisZ[2];
    axes[0] = axisX[0];
    axes[3] = axisX[1];
    axes[6] = axisX[2];
    axes[1] = axisY[0];
    axes[4] = axisY[1];
    axes[7] = axisY[2];
    axes[2] = axisZ[0];
    axes[5] = axisZ[1];
    axes[8] = axisZ[2];
    ofunc_sub_800ad30c(k, axes, scaled);
    old = *(MtxFCopy*)mtx;
    m[0][0] = k[0] * old.m[0][0] + k[1] * old.m[0][1] + k[2] * old.m[0][2];
    m[1][0] = k[0] * old.m[1][0] + k[1] * old.m[1][1] + k[2] * old.m[1][2];
    m[2][0] = k[0] * old.m[2][0] + k[1] * old.m[2][1] + k[2] * old.m[2][2];
    m[0][1] = k[3] * old.m[0][0] + k[4] * old.m[0][1] + k[5] * old.m[0][2];
    m[1][1] = k[3] * old.m[1][0] + k[4] * old.m[1][1] + k[5] * old.m[1][2];
    m[2][1] = k[3] * old.m[2][0] + k[4] * old.m[2][1] + k[5] * old.m[2][2];
    m[0][2] = k[6] * old.m[0][0] + k[7] * old.m[0][1] + k[8] * old.m[0][2];
    m[1][2] = k[6] * old.m[1][0] + k[7] * old.m[1][1] + k[8] * old.m[1][2];
    m[2][2] = k[6] * old.m[2][0] + k[7] * old.m[2][1] + k[8] * old.m[2][2];
}

// Turn the matrix so its y axis points along `up`, keeping the z axis as
// close as possible to where it was.
void MtxPointYUp(MtxF_t* mtx, vec3f* up) {
    MtxF_t& m = *mtx;
    vec3f side;
    STACK_PAD(side);
    vec3f front;
    STACK_PAD(front);
    front.x = m[2][0];
    front.y = m[2][1];
    front.z = m[2][2];
    Vec3Cross(&side, up, &front);
    Vec3Normalize(&side);
    Vec3Cross(&front, &side, up);
    m[0][0] = side.x;
    m[0][1] = side.y;
    m[0][2] = side.z;
    m[1][0] = up->x;
    m[1][1] = up->y;
    m[1][2] = up->z;
    m[2][0] = front.x;
    m[2][1] = front.y;
    m[2][2] = front.z;
}

// Turn a float from 0.0 to 1.0 into a byte from 0 to 255, by reading the
// float's bits. (Unused. Buggy: 1.0 gives 255, but smaller numbers are
// shifted the wrong way and come out wrong.)
u8 FloatToByteBits(float x) {
    if (x > 1.0) x = 1.0f;
    if (x < 0.0) x = 0.0f;
    u32 bits = *(u32*)&x;
    s32 exponent = bits >> 23;   // the float's exponent
    exponent &= 0xFF;
    exponent -= 127;
    if (exponent == 0) return 255;
    bits &= 0x7FFFFF;            // the mantissa, with its hidden 1 bit
    bits |= 0x800000;
    bits >>= 16;                 // keep its top 8 bits
    if (exponent < -8) return 0;
    if (exponent < 0) bits >>= exponent;   // (should be -exponent)
    return bits;
}

// Fill a matrix with powers of t for a curve: rows (t^3, t^2, t, 1) and
// their derivatives.
void MtxCurvePowers(MtxF_t* mtx, float t) {
    MtxF_t& m = *mtx;
    float tt = t * t;
    m[0][0] = 0.0f;
    m[0][1] = 0.0f;
    m[0][2] = 0.0f;
    m[1][3] = 0.0f;
    m[2][2] = 0.0f;
    m[2][3] = 0.0f;
    m[3][1] = 0.0f;
    m[3][2] = 0.0f;
    m[3][3] = 0.0f;
    m[0][3] = 1.0f;
    float sixT3 = tt * t * 6.0f;
    m[1][2] = t;
    m[1][1] = tt;
    m[2][1] = tt + tt;
    m[1][0] = tt * t;
    m[2][0] = sixT3;
    m[3][0] = sixT3;
}

// res = matrix m times the 4D vector v.
void MtxMulVec4(vec4f* res, MtxF_t* mtx, vec4f* v) {
    MtxF_t& m = *mtx;
    res->x = m[0][0] * v->x + m[1][0] * v->y + m[2][0] * v->z + m[3][0] * v->w;
    res->y = m[0][1] * v->x + m[1][1] * v->y + m[2][1] * v->z + m[3][1] * v->w;
    res->z = m[0][2] * v->x + m[1][2] * v->y + m[2][2] * v->z + m[3][2] * v->w;
    res->w = m[0][3] * v->x + m[1][3] * v->y + m[2][3] * v->z + m[3][3] * v->w;
}
