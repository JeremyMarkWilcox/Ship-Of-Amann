// Character portraits.
// Code: src/ui/Portraits.cpp

#pragma once

#include "borg/n64Borg.h"
// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct Portraits {
    static u16 screen_bottom; // set to SCREEN_HEIGHT when constructed (the old compiler has no default values here)
    static void InitBorder();
    static u8 CheckPos(bool up); // bool: the ROM never masks it to a byte
    static Gfx* Draw(Gfx* g, int up);
    static void BlendColors(Color32* colA, Color32* colB, float fade);
    static Gfx* DrawParty(Gfx* g, int up, Color32* colors);
    static void FreeBorder();
};