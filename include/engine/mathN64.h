// Vectors (vec2f, vec3f, vec4f) and math helpers.
// Code: src/engine/Math.cpp, src/combat/CombatMath.cpp

#pragma once

#include "typedefs.h"
// Vectors. In the original each one was a union of an anonymous struct
// {x,y,z} with float f[]. GCC 2.95 can't see the members of an anonymous
// struct inside a union, so here each component is its own anonymous union:
// the layout is the same, and (like in the original) a store to a component
// counts as a union access, which may change any other memory. The ROM shows
// this: after a vector store, the game's code reloads pointers it had read.
//used in 2d math
struct vec2f{
    union { float x; };
    union { float y; };
};
//used in 3d math
struct vec3f{
    union { float x; };
    union { float y; };
    union { float z; };
};
//mostly used for color (x,y,z,w = red, green, blue, alpha)
struct vec4f{
    union { float x; float r; };
    union { float y; float g; };
    union { float z; float b; };
    union { float w; float a; };
};

// PORT: the game's 4x4 float matrix (was its own typedef "MtxF", float[4][4]) is libultraship's
// MtxF_t, the same type: libultraship's "MtxF" is a union around it.

#define NORMALIZE_MIN 1.0E-6f
#define TAU 6.2831855
#define dtor 0.017453
#define RadInDeg_f 57.29578f
#define SQ(x) (x*x)

// PORT: C linkage (defined in src/port/ultra_gu.cpp); on Linux the C library's math.h declares functions with
// these names too, so they must agree.
extern "C" float _sqrtf(float x);
extern "C" float __sinf(float x);
extern "C" float __cosf(float x);

float Vec2Length(vec2f *X);
float Vec3Length(vec3f *X);
void Vec2Sub(vec2f *A,vec2f *B,vec2f *C);
void Vec3Sub(vec3f *res,vec3f *a,vec3f *b);
void Vec4Sub(vec4f *res,vec4f *a,vec4f *b);
void Vec2Sum(vec2f *res,vec2f *a,vec2f *b);
void Vec3Sum(vec3f *res,vec3f *a,vec3f *b);
float Vec2Dist(vec2f *A,vec2f *B);
float Vec3Dist(vec3f *A,vec3f *B);
float Vec2Dot(vec2f *A,vec2f *B);
float Vec3Dot(vec3f *A,vec3f *B);
void Vec3Cross(vec3f *res,vec3f *A,vec3f *B);
float Vec2Normalize(vec2f *X);
float Vec3Normalize(vec3f *X);
float Vec4Normalize(vec4f *X);
float NormalizeTri(vec3f *norm,vec3f *X,vec3f *y,vec3f *z);
int some_trig_func_2(vec2f *A,vec2f *B,float C);
void Vec3TurnTowardXZ(vec3f *A,vec3f *B,float rad);
void Vec2Rot(vec2f *v,float a);
void some_vec2Math(vec2f *v2,float x,float y);
void Vec3RotateY(vec3f *X,float Y);
void Vec2Copy(vec2f *from,vec2f *to);
void Vec3Copy(vec3f *from,vec3f *to);
void Vec4Copy(vec4f *from,vec4f *to);
void Vec4Neg(vec4f *x);
void Vec2Scale(vec2f *v,float x);
void Vec3Scale(vec3f *v,float x);
void Vec4Scale(vec4f *v,float x);
void Vec2Set(vec2f *v,float x,float y);
void Vec3Set(vec3f *v,float x,float y,float z);
void Vec4Set(vec4f *v,float x,float y,float z, float w);
float three_vec2_proximities(vec2f *X,vec2f *Y,vec2f *Z);
float Vec3SinAngleAt(vec2f *A,vec2f *B,vec2f *C);
float big_vec2_math_func(vec2f *A,vec2f *B,vec2f *C);
float Mtx3Determinant(vec3f *A,vec3f *B,vec3f *C);
void MtxInverseRST(MtxF_t *A,MtxF_t *B);
float ofunc_sub_800aba2c(float *m3,int row,int col);
float ofunc_sub_800abbbc(float *m3);
void Mtx3Inverse(float *m3,float *out);
void ofunc_sub_800abd94(MtxF_t *res,MtxF_t *A,MtxF_t *B);
void some_matrix_func_1(MtxF_t *res,MtxF_t *A,MtxF_t *B);
void MtxMulRotation(MtxF_t *res,MtxF_t *A,MtxF_t *B);
void some_other_matrix_math(MtxF_t *res,MtxF_t *A,MtxF_t *B);
void Mtx3TransposeMul(float *res,MtxF_t *A,float *B);
void MtxTransformPoint(vec3f *res,MtxF_t *A,vec3f *B);
void MtxXFMF(vec3f *A,MtxF_t *B,vec3f *C);
void NOOP_800acb94(void);
void NOOP_800ACB9C(void);
void MtxFixedToFloat(MtxF_t *out, Mtx_t *in);
void ofunc_sub_800acc40(MtxF_t *res,vec3f *v,float a);
void MtxRotateAxis(MtxF_t *A,vec3f *B);
void ofunc_sub_800ace10(MtxF_t *res,float x,float y,float z);
void MtxRotateXYZ(MtxF_t *A,float X,float Y,float Z);
void matrix_scale(MtxF_t *m,float x,float Y,float Z);
void MtxRemoveScale(MtxF_t *X);
void MtxShadow(MtxF_t *X,vec3f *A,vec3f *B,vec3f *C);
void ofunc_sub_800ad30c(float *res, float *a, float *b);
void Mtx3MulVec(vec3f *res,float *m3,vec3f *B);
float Vec3SplitAlong(vec3f *A,vec3f *B,vec3f *C,vec3f *D);
void Vec3RemoveAlong(vec3f *A,vec3f *B);
void Mtx3ScaleAxes(MtxF_t *A,float *B,float *C,float *D,float *E);
void MtxPointYUp(MtxF_t *A,vec3f *B);
u8 FloatToByteBits(float X);
void MtxCurvePowers(MtxF_t *X,float A);
void MtxMulVec4(vec4f *X,MtxF_t *Y,vec4f *Z);

extern u64 udivdi3(u64 a, u64 b); // u64: 64-bit division (callers take the low half from $v1)

u16 sub_square_add_(u8 A,u8 B,u8 C,u8 D);
u16 sub_square_add_sqrt(u8 A,u8 B,u8 C,u8 D);
u32 warrior_dividing(u8 x,u8 divis,bool roundup,u8 min,u8 max);