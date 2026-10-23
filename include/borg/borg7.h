// Borg 7 asset layout: an animated object (a model with its animations and particles; docs/formats/borg-animation.md).
// Code: none (a data layout only).

#pragma once

#include "borg/borg6.h"
#include "engine/mathN64.h"


struct Borg7AnimChache {
    struct Borg6Header *anis[3];
    u32 indecies[3];
};

struct Borg7Struct2{
    u8 ani;
    u8 weight;  // chance of taking this branch (a random 0..99 is counted down by it)
    u8 flag;
    s8 toSet;   // signed in the ROM (lb): index of the animation set to branch to
};

struct Borg7Struct1{
    u32 borg6;
    u16 flag;
    s16 subSubCount; // signed in the ROM (lh)
    Borg7Struct2* p;
};

struct Borg7Data {
    u32 transformIndex;
    int subCount;
    int firstSet; // the animation set to start with
    Borg7Struct1 sub[1]; //acually Borg7Struct1[subCount]
};

struct struct_1 {
    Borg7Struct1 *sub;
    Borg6Header *b6;
};

struct Borg7Header {
    borgHeader head;
    SceneData *sceneDat;
    s16 currentAni; // signed in the ROM (lh)
    s16 prevAni;
    s16 nextAni;
    u16 noMoveTicks;  // ticks after a branch in which `moved` stays zero (read signed)
    u32 unk14;
    struct_1* sets;     // the animation sets
    struct_1* current;  // the animation set playing now
    vec3f lastPos;      // the model's reference position after the last tick
    vec3f moved;        // how far it moved in the last tick (z moves playerData, from the 2d normal and scale)
    Borg7AnimChache aniChache;
    Borg7Data dat;
};