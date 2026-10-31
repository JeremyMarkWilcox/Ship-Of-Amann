// PORT: libultra's gu (graphics utility) maths and the C maths helpers the game calls.
// libultraship declares the gu functions (libultra/gu.h) but doesn't define them. These are our own
// implementations of the documented libultra behaviour: row vectors (v' = v * M), translation in
// mf[3][0..2], angles in degrees, and Mtx in the N64's 16.16 fixed-point layout (the integer halves of
// all 16 entries first, then the fraction halves), which is what libultraship's Fast3D reads.

#include <math.h>
#include <string.h>
#include "typedefs.h"
#include "engine/mathN64.h"

namespace {
const float kDegToRad = 3.1415926f / 180.0f;
}

// ---- matrix conversion and identity ----

void guMtxF2L(float mf[4][4], Mtx* m) {
#ifdef GBI_FLOATS   // PORT (N7a): Mtx is 16 floats
    memcpy(m->mf, mf, sizeof(m->mf));
}
#else
    s32* ai = &m->m[0][0];   // integer halves: 8 words
    s32* af = &m->m[2][0];   // fraction halves: 8 words
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 4; j += 2) {
            s32 e1 = (s32)(mf[i][j] * 65536.0f);
            s32 e2 = (s32)(mf[i][j + 1] * 65536.0f);
            *ai++ = (s32)(((u32)e1 & 0xFFFF0000u) | (((u32)e2 >> 16) & 0xFFFFu));
            *af++ = (s32)((((u32)e1 << 16) & 0xFFFF0000u) | ((u32)e2 & 0xFFFFu));
        }
    }
}
#endif

void guMtxL2F(float mf[4][4], Mtx* m) {
#ifdef GBI_FLOATS   // PORT (N7a)
    memcpy(mf, m->mf, sizeof(m->mf));
}
#else
    const u32* ai = (const u32*)&m->m[0][0];
    const u32* af = (const u32*)&m->m[2][0];
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 4; j += 2) {
            u32 e1 = (*ai & 0xFFFF0000u) | ((*af >> 16) & 0xFFFFu);
            u32 e2 = ((*ai++ << 16) & 0xFFFF0000u) | (*af++ & 0xFFFFu);
            mf[i][j] = (float)(s32)e1 / 65536.0f;
            mf[i][j + 1] = (float)(s32)e2 / 65536.0f;
        }
    }
}
#endif

void guMtxIdentF(float mf[4][4]) {
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++) mf[i][j] = (i == j) ? 1.0f : 0.0f;
}

void guMtxIdent(Mtx* m) {
    float mf[4][4];
    guMtxIdentF(mf);
    guMtxF2L(mf, m);
}

// ---- simple transforms ----

void guTranslateF(float mf[4][4], float x, float y, float z) {
    guMtxIdentF(mf);
    mf[3][0] = x;
    mf[3][1] = y;
    mf[3][2] = z;
}

void guTranslate(Mtx* m, float x, float y, float z) {
    float mf[4][4];
    guTranslateF(mf, x, y, z);
    guMtxF2L(mf, m);
}

void guScaleF(float mf[4][4], float x, float y, float z) {
    guMtxIdentF(mf);
    mf[0][0] = x;
    mf[1][1] = y;
    mf[2][2] = z;
}

void guScale(Mtx* m, float x, float y, float z) {
    float mf[4][4];
    guScaleF(mf, x, y, z);
    guMtxF2L(mf, m);
}

// r = m * n (r may be m or n).
void guMtxCatF(float m[4][4], float n[4][4], float r[4][4]) {
    float t[4][4];
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            t[i][j] = m[i][0] * n[0][j] + m[i][1] * n[1][j] + m[i][2] * n[2][j] + m[i][3] * n[3][j];
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++) r[i][j] = t[i][j];
}

// The point (x, y, z, 1) times mf.
void guMtxXFMF(float mf[4][4], float x, float y, float z, float* ox, float* oy, float* oz) {
    *ox = x * mf[0][0] + y * mf[1][0] + z * mf[2][0] + mf[3][0];
    *oy = x * mf[0][1] + y * mf[1][1] + z * mf[2][1] + mf[3][1];
    *oz = x * mf[0][2] + y * mf[1][2] + z * mf[2][2] + mf[3][2];
}

void guNormalize(float* x, float* y, float* z) {
    float len = 1.0f / sqrtf(*x * *x + *y * *y + *z * *z);
    *x *= len;
    *y *= len;
    *z *= len;
}

// ---- rotations ----

// Roll r about x, pitch p about y, heading h about z (degrees).
void guRotateRPYF(float mf[4][4], float r, float p, float h) {
    r *= kDegToRad;
    p *= kDegToRad;
    h *= kDegToRad;
    float sr = sinf(r), cr = cosf(r);
    float sp = sinf(p), cp = cosf(p);
    float sh = sinf(h), ch = cosf(h);
    guMtxIdentF(mf);
    mf[0][0] = cp * ch;
    mf[0][1] = cp * sh;
    mf[0][2] = -sp;
    mf[1][0] = sr * sp * ch - cr * sh;
    mf[1][1] = sr * sp * sh + cr * ch;
    mf[1][2] = sr * cp;
    mf[2][0] = cr * sp * ch + sr * sh;
    mf[2][1] = cr * sp * sh - sr * ch;
    mf[2][2] = cr * cp;
}

void guRotateRPY(Mtx* m, float r, float p, float h) {
    float mf[4][4];
    guRotateRPYF(mf, r, p, h);
    guMtxF2L(mf, m);
}

// Point the -z axis along (x, y, z) and spin by a degrees about it. When the direction is straight up or
// down (no horizontal part), libultra leaves the identity; so does this.
void guAlignF(float mf[4][4], float a, float x, float y, float z) {
    guNormalize(&x, &y, &z);
    a *= kDegToRad;
    float s = sinf(a), c = cosf(a);
    float h = sqrtf(x * x + z * z);
    guMtxIdentF(mf);
    if (h != 0.0f) {
        float hinv = 1.0f / h;
        mf[0][0] = (-z * c - s * y * x) * hinv;
        mf[1][0] = (z * s - c * y * x) * hinv;
        mf[2][0] = -x;
        mf[0][1] = s * h;
        mf[1][1] = c * h;
        mf[2][1] = -y;
        mf[0][2] = (c * x - s * y * z) * hinv;
        mf[1][2] = (-s * x - c * y * z) * hinv;
        mf[2][2] = -z;
    }
}

void guAlign(Mtx* m, float a, float x, float y, float z) {
    float mf[4][4];
    guAlignF(mf, a, x, y, z);
    guMtxF2L(mf, m);
}

// ---- projection and camera ----

void guPerspectiveF(float mf[4][4], u16* perspNorm, float fovy, float aspect, float near, float far, float scale) {
    guMtxIdentF(mf);
    fovy *= kDegToRad;
    float cot = cosf(fovy / 2) / sinf(fovy / 2);
    mf[0][0] = cot / aspect;
    mf[1][1] = cot;
    mf[2][2] = (near + far) / (near - far);
    mf[2][3] = -1;
    mf[3][2] = (2 * near * far) / (near - far);
    mf[3][3] = 0;
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++) mf[i][j] *= scale;
    if (perspNorm != NULL) {
        if (near + far <= 2.0f) {
            *perspNorm = 0xFFFF;
        } else {
            *perspNorm = (u16)((2.0 * 65536.0) / (near + far));
            if (*perspNorm == 0) *perspNorm = 1;
        }
    }
}

void guPerspective(Mtx* m, u16* perspNorm, float fovy, float aspect, float near, float far, float scale) {
    float mf[4][4];
    guPerspectiveF(mf, perspNorm, fovy, aspect, near, far, scale);
    guMtxF2L(mf, m);
}

// A float in -1..1 as a signed 8-bit fraction (the light directions in a LookAt).
static s8 FloatToFrac8(float f) {
    s32 v = (s32)(f * 128.0f);
    if (v > 127) v = 127;
    if (v < -128) v = -128;
    return (s8)v;
}

// A view matrix (eye looking at "at", "up" roughly up), plus the two reflection directions (right and up)
// that environment mapping uses, in l.
void guLookAtReflectF(float mf[4][4], LookAt* l, float xEye, float yEye, float zEye, float xAt, float yAt,
                      float zAt, float xUp, float yUp, float zUp) {
    guMtxIdentF(mf);
    float xLook = xAt - xEye, yLook = yAt - yEye, zLook = zAt - zEye;
    float len = -1.0f / sqrtf(xLook * xLook + yLook * yLook + zLook * zLook);   // +z points backwards
    xLook *= len;
    yLook *= len;
    zLook *= len;
    float xRight = yUp * zLook - zUp * yLook;   // right = up x look
    float yRight = zUp * xLook - xUp * zLook;
    float zRight = xUp * yLook - yUp * xLook;
    len = 1.0f / sqrtf(xRight * xRight + yRight * yRight + zRight * zRight);
    xRight *= len;
    yRight *= len;
    zRight *= len;
    xUp = yLook * zRight - zLook * yRight;      // up = look x right
    yUp = zLook * xRight - xLook * zRight;
    zUp = xLook * yRight - yLook * xRight;
    len = 1.0f / sqrtf(xUp * xUp + yUp * yUp + zUp * zUp);
    xUp *= len;
    yUp *= len;
    zUp *= len;

    l->l[0].l.dir[0] = FloatToFrac8(xRight);
    l->l[0].l.dir[1] = FloatToFrac8(yRight);
    l->l[0].l.dir[2] = FloatToFrac8(zRight);
    l->l[1].l.dir[0] = FloatToFrac8(xUp);
    l->l[1].l.dir[1] = FloatToFrac8(yUp);
    l->l[1].l.dir[2] = FloatToFrac8(zUp);
    for (int k = 0; k < 3; k++) {
        l->l[0].l.col[k] = 0x00;
        l->l[0].l.colc[k] = 0x00;
        l->l[1].l.col[k] = (k == 1) ? 0x80 : 0x00;
        l->l[1].l.colc[k] = (k == 1) ? 0x80 : 0x00;
    }
    l->l[0].l.pad1 = l->l[0].l.pad2 = l->l[1].l.pad1 = l->l[1].l.pad2 = 0;

    mf[0][0] = xRight;
    mf[1][0] = yRight;
    mf[2][0] = zRight;
    mf[3][0] = -(xEye * xRight + yEye * yRight + zEye * zRight);
    mf[0][1] = xUp;
    mf[1][1] = yUp;
    mf[2][1] = zUp;
    mf[3][1] = -(xEye * xUp + yEye * yUp + zEye * zUp);
    mf[0][2] = xLook;
    mf[1][2] = yLook;
    mf[2][2] = zLook;
    mf[3][2] = -(xEye * xLook + yEye * yLook + zEye * zLook);
    mf[0][3] = mf[1][3] = mf[2][3] = 0;
    mf[3][3] = 1;
}

void guLookAtReflect(Mtx* m, LookAt* l, float xEye, float yEye, float zEye, float xAt, float yAt, float zAt,
                     float xUp, float yUp, float zUp) {
    float mf[4][4];
    guLookAtReflectF(mf, l, xEye, yEye, zEye, xAt, yAt, zAt, xUp, yUp, zUp);
    guMtxF2L(mf, m);
}

// ---- libultra's own sin, cos, sqrt (engine/mathN64.h) ----
float __sinf(float x) { return sinf(x); }
float __cosf(float x) { return cosf(x); }
float _sqrtf(float x) { return sqrtf(x); }
