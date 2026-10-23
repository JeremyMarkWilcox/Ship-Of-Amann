// The mini map.
// Code: src/world/MiniMap.cpp

#pragma once

#include "engine/mathN64.h"
#include "ui/widgets/WidgetBorg8.h"



struct MinimapSec_dat {
    u16 mapshort1;
    u16 mapshort2;
    u16 flagIndex;
    u16 checked;
    u16 borg8;
    u16 x;
    u16 y;
};

extern MinimapSec_dat minimaps_Gwernia[];
extern MinimapSec_dat MinimapSec_dat_ARRAY_800edf0c[];
extern MinimapSec_dat MinimapSec_erromon[];
extern MinimapSec_dat MinimapSec_ehud[];
extern MinimapSec_dat minimap_sec_mageschool[];
extern MinimapSec_dat MinimapSec_dat_ARRAY_800ee508[];
extern MinimapSec_dat MinimapSec_dat_ARRAY_800ee55c[];
extern MinimapSec_dat minimap_sec_Barrows[];

// The small map in the screen corner (or the bigger one, toggled with B).
// It shows the "sections" (Borg8 images) of the current floor that the
// player has visited. Most position values move smoothly: each has a
// current value, a target and a step per frame.
class MiniMap {
    public:
    u32 active;               // 0x00 a map is loaded
    u32 ShowMinimap;          // 0x04
    u8 B_buttonToggle;        // 0x08 big map instead of the corner map
    u8 showAllVar;            // 0x09 show every section, not only visited ones
    vec3f savedPlayerPos;     // 0x0c
    BaseWidget *sections;     // 0x18 sections of the current floor (siblingR list)
    BaseWidget *oldSections;  // 0x1c sections of the floor before, fading out
    BaseWidget *current;      // 0x20 the section the player is in
    WidgetBorg8 *border;      // 0x24 dark box under the map
    WidgetBorg8 *frame;       // 0x28 frame drawn over the map
    BaseWidget *spare2c;      // 0x2c (never set; freed with the others)
    BaseWidget *spare30;
    BaseWidget *spare34;
    BaseWidget *spare38;
    u16 floor;                // 0x3c flagIndex of the sections shown
    u16 pad3e;
    MinimapSec_dat *mapdat;   // 0x40 the area's section table
    u32 specialFlag;          // 0x44 event flag of the special section shown
    float offsetX;            // 0x48 where the sections are drawn (moving)
    float offsetY;
    float offsetXTarget;      // 0x50
    float offsetYTarget;
    float offsetXStep;        // 0x58
    float offsetYStep;
    s16 mapshorts[2];         // 0x60 map cell (x, y) of the player
    float floatX;             // 0x64 x/y of the current section's image
    float floatY;
    float mapScale;           // 0x6c
    float mapScaleTarget;
    float mapScaleStep;
    float mapX;               // 0x78 left edge of the map box
    float mapXTarget;
    float mapXStep;
    float mapY;               // 0x84 top edge
    float mapYTarget;
    float mapYStep;
    float mapRight;           // 0x90 right edge
    float mapRightTarget;
    float mapRightStep;       // 0x98
    float mapBottom;          // 0x9c bottom edge
    float mapBottomTarget;
    float mapBottomStep;
    s16 boxX;                 // 0xa8 map box position and size on screen
    s16 boxY;
    s16 boxW;                 // 0xac
    s16 boxH;
    void Init();
    void Free();
    bool Free2();
    bool FreeLinked();
    void LoadData(MinimapSec_dat *secDat);
    bool SpecialSections(float posX,float posY,float posZ);
    bool CaseBarrows(float x,float y,float z);
    void Update(float posx,float posy,float posz);
    Gfx * Render(Gfx *g);
    void UpdateSection(s32 x,s32 y);
    bool LoadSections();
    void ToggleShowAll();
    s32 ShowAll();
    void Toggle(u8 mode);

    //a few methods for special condition minimap sections

    bool ShowingSpecialSection(u16 index);
    bool EhudI09(u16 index);
    bool EhudC11(u16 index);
    bool GwernWalls(u16 index);
    bool GwernCourt(u16 index);
    bool GwernTower(u16 index);
    bool MageschoolStairs(u16 index);
    bool EhudO05(u16 index);
    bool RoogEntrance(u16 index);
    bool BarrowsFlags(u16 index);
};

void MiniMap_Save(u8* dat);
void MiniMap_Load(u8* dat);

#define MINIMAP gGlobals.minimap //shorthand for minimapobject