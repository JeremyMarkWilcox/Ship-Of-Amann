// The compass.
// Code: src/world/Compass.cpp

#pragma once

#include "borg/n64Borg.h"

typedef struct Compass_s{
  Borg8Header* ring;
  u32 pad; //an unused pointer?
  Borg8Header* N;
  Borg8Header* S; // (S before E: Compass::Init stores South at 0xC, East at 0x10)
  Borg8Header* E;
  Borg8Header* W;
};
extern Compass_s* gCompass;

// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct Compass {
    static void Init();
    static Gfx* Draw(Gfx* g, vec2f* dir);
    static void Free();
};