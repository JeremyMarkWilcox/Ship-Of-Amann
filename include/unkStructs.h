// Structs whose real header is not known yet.
// Code: none (only types).

#pragma once

#include "engine/randClass.h"
#include "engine/collision/collide.h"
//a weird struct used for trigger map objects, particles, and font.
struct struct_unk {
    collideCallback check_trigger_func;
    u8 unk0x4[12]; // unused?
    Random particleRngSeed; //used for particle random funcs.
    u16 vertsNeedSet;
    u8 unk_0x16[10]; // unused?
    u8 textIndexies[108]; //position of sprite in font sheet. 0x2b=invalid?
};

extern struct_unk struct_unk_;   // the data waits in src/pending_globals/unkStructs.cpp
