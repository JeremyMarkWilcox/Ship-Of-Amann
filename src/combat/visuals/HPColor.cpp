// =============================================================================
// Combat: health bar colour
//
// Picks the colour of a character's health bar from how much health is left:
// full health is green, and it fades through yellow-brown to red as the
// character gets hurt. Also holds a small unused helper that sets the four
// corner colours of a PlaneObj (the flat squares used for damage numbers and
// shadows).
//
// Used by: the combat screen (CombatGui) when it draws the party's health.
//
// ROM: 0x865B0-0x866B0 (Rev 1; splat name HpPercentOfunc)
// =============================================================================
// BUILD: HpPercentOfunc 865b0   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "gameclasses/entity.h"
#include "engine/PlaneObj.h"

// Colour for a health bar: green for health left, red for health lost.
Color32 getHPColor(CharSheet *ent) {
    u8 hpMax = Entity::getHPMax(ent);
    s32 green = (Entity::getHPCurrent(ent) * 255) / hpMax;
    if (green > 255) green = 255;

    Color32 col;
    col.G = green;
    col.R = ~green;
    col.B = 0;
    col.A = 200;
    // The game's compiler gave every local struct or array a 64-byte stack
    // slot (also seen in GameStateFile.cpp). GCC 2.95.2 gives col only 8, so
    // this fills the rest of the slot to build the same stack frame.
    char slotPadding[0x38];
    return col;
}

// Unused: give all four corners of a PlaneObj the same colour.
void SetPlaneColor(PlaneObj *plane, u8 r, u8 g, u8 b, u8 a) {
    for (u8 i = 0; i < 4; i++) {
        plane->vertCols[i].R = r;
        plane->vertCols[i].G = g;
        plane->vertCols[i].B = b;
        plane->vertCols[i].A = a;
    }
}
