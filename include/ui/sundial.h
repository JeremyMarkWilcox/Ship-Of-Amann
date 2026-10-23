// The sundial (time of day display).
// Code: src/ui/Sundial.cpp

#pragma once

#include "borg/n64Borg.h"

struct sundail_struct {
    Borg8Header * Ring;
    Borg8Header * Cross;
    Borg8Header * MoonPhase0;
    Borg8Header * MoonPhase1;
    Borg8Header * MoonPhase2;
    Borg8Header * MoonPhase3;
    Borg8Header * MoonPhase4;
    Borg8Header * MoonPhase5;
    Borg8Header * SunBig;
    Borg8Header * SunSmall;
    u8 moon;
    u8 sun;
    u8 align[2];
};

extern struct sundail_struct * gSundail;

// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct Sundial {
    static void Init();
    static Gfx* Draw(Gfx* g);
    static void ToggleSun(u8 hide);
    static void ToggleMoon(u8 hide);
    static void Free();
};