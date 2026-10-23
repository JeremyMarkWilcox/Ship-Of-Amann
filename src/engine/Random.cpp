// =============================================================================
// Engine: random numbers
//
// A Random object is a simple random number generator (a "linear
// congruential generator"): each step multiplies the seed by 0x19660D and
// adds 0x3C6EF35F. From that it makes whole numbers in a range, floats in a
// range, and random directions (vectors of a given length).
// (Two more random functions live in globals.cpp.)
//
// Used by: audio (randAudio), combat, particles, weather, wandering NPCs...
//
// ROM: 0x93D70-0x94320 (Rev 1); yaml name "random"
// =============================================================================
// BUILD: random 93d70   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "engine/randClass.h"

#define RAND_MULTIPLIER 0x19660D
#define RAND_INCREMENT  0x3C6EF35F

// Set the seed.
void Random::SetSeed(u32 num) {
    if (seed == 0) seed = 1;   // (overwritten right away)
    seed = num;
}

// One step of the generator; returns the new seed.
u32 Random::ShiftSeed() {
    seed = seed * RAND_MULTIPLIER + RAND_INCREMENT;
    return seed;
}

// A random number from 0 to range-1.
u32 Random::MultiByB(s32 range) {
    if (range == 0) return 0;
    return ((u64)(u32)range * ShiftSeed()) / 0x100000000ULL;
}

// A random number from a to b (both included; either order).
u32 Random::func(u32 a, u32 b) {
    if (a == b) return a;
    if (b < a) {
        u32 swap = a;
        a = b;
        b = swap;
    }
    return MultiByB(b - a + 1) + a;
}

// Unused: one step of the generator (the same as ShiftSeed).
u32 Random::ofunc_shiftSeed() {
    seed = seed * RAND_MULTIPLIER + RAND_INCREMENT;
    return seed;
}

// A random number between 0 and range (range may be negative); used for
// audio variations.
u32 Random::randAudio(s32 range) {
    if (range == 0) return 0;
    if (range < 0) {
        u32 r = ShiftSeed();
        s32 size = range < 0 ? -range : range;
        return -(((u64)size * r) / 0x100000000ULL);
    } else {
        u32 r = ShiftSeed();
        s32 size = range < 0 ? -range : range;
        return ((u64)size * r) / 0x100000000ULL;
    }
}

// A random number from a to b (both included; either order), signed.
s32 Random::Range(s32 a, s32 b) {
    if (a == b) return a;
    if (b < a) {
        s32 swap = a;
        a = b;
        b = swap;
    }
    return MultiByB(b - a + 1) + a;
}

// A random float from 0.0 to 1.0.
float Random::GetFloat0To1() {
    u32 next = seed * RAND_MULTIPLIER + RAND_INCREMENT;
    seed = next;
    return (float)next * (1.0f / 4294967296.0f);
}

// A random float from 0.0 to f.
float Random::GetFloat0ToX(float f) {
    if (f == 0.0f) return f;
    return GetFloat0To1() * f;
}

// A random float from a to b (either order).
float Random::GetFloatRange(float a, float b) {
    if (a == b) return a;
    if (b < a) {
        float swap = a;
        a = b;
        b = swap;
    }
    return GetFloat0To1() * (b - a) + a;
}

// A random 2D direction with length `length`.
void Random::GetVec2(vec2f* v, float length) {
    v->x = GetFloatRange(-1.0f, 1.0f);
    v->y = GetFloatRange(-1.0f, 1.0f);
    if (v->x == 0.0f) v->x = NORMALIZE_MIN;   // never the zero vector
    Vec2Normalize(v);
    Vec2Scale(v, length);
}

// A random 3D direction with length `length`.
void Random::GetVec3(vec3f* v, float length) {
    v->x = GetFloatRange(-1.0f, 1.0f);
    v->y = GetFloatRange(-1.0f, 1.0f);
    v->z = GetFloatRange(-1.0f, 1.0f);
    if (v->x == 0.0f) v->x = NORMALIZE_MIN;
    Vec3Normalize(v);
    Vec3Scale(v, length);
}

// A random 4D vector with length `length`.
void Random::GetVec4(vec4f* v, float length) {
    v->x = GetFloatRange(-1.0f, 1.0f);
    v->y = GetFloatRange(-1.0f, 1.0f);
    v->z = GetFloatRange(-1.0f, 1.0f);
    v->w = GetFloatRange(-1.0f, 1.0f);
    if (v->x == 0.0f) v->x = NORMALIZE_MIN;
    Vec4Normalize(v);
    Vec4Scale(v, length);
}
