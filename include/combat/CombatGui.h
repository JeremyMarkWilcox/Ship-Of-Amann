// The combat screen: portraits, radar blips and the menus around them.
// Code: src/combat/ui/Gui.cpp

#pragma once

#include "ui/widgets/WidgetBorg8Combat.h"

// What a portrait is doing (CombatPortrait::state).
enum CombatPortraitState {
    PORTRAIT_WAITING,    // a party member or enemy not in the fight yet
    PORTRAIT_GONE,       // fell (crossbones over it)
    PORTRAIT_PARTY,      // fighting on the party's side
    PORTRAIT_ENEMY,      // fighting on the enemies' side
    PORTRAIT_ENEMY_GONE, // an enemy that fell or fled
    PORTRAIT_FREE        // an empty place kept for a summoned ally
};

// One portrait in the battle GUI (the party's, an enemy's, or a free place).
struct CombatPortrait {
    WidgetBorg8Combat *basePortait; /* same as dialouge's */
    WidgetBorg8Combat *Overlay; /* crossbones */
    ItemID Owner;
    u8 cEntIndex;    // its combat entity (0xFF: none yet)
    u8 state;        // CombatPortraitState
    u32 isParty;     // 1: party side (and summon places), 0: enemy
    u8 blipIndex;    // the radar blip it sits on (0xFF: none yet)
    u32 fled;        // gone before the end: fled, or dead from the start
};

// One place ("blip") on the radar where a portrait can sit.
struct CombatRadarBlip {
    WidgetBorg8Combat *widget; // the blip's frame image
    s16 x;           // where a portrait placed here goes
    s16 y;
    s16 width;
    s16 height;
    int isFree;      // no portrait sits here yet
    u32 side;        // 0 party (right), 1 enemies (left)
    int forSummon;   // kept free for a summoned ally
};
extern u32 gCombatGuiUnusedToggle;
void combat_gui_init();
void combatgui_free();
Gfx * combatgui_frame(Gfx *g,u8 delta);
void init_combatgui_struct(ItemID id,u8 entIndex,int isEnemy);
void pass_to_draw_crossbones(ItemID id,char entIndex);
void flee_draw_crossbones(ItemID id,char entIndex);
void draw_crossbones_2(ItemID id,char entIndex,u32 borgId,int fled);
void draw_dead_crossbones(ItemID id);
void combatgui_tick_animations(u8 delta);
Gfx * combatgui_render(Gfx *g,u8 delta);
void make_combat_portrait(CombatPortrait *portrait,ItemID id,u8 count,u32 isParty);
void combat_gui_init_2(BaseWidget *parent,u8 enemies,u8 partySize);
void draw_radar_blip(u16 index,BaseWidget *parent,u16 x,u16 y,u16 pad,u32 borg8,u16 w,u16 h,
                     u32 side,u16 xoff,u32 visible); // (u16: the ROM masks them)
WidgetBorg8Combat *
ConstructWidgetBorg8Combat(BaseWidget *parent,Borg8Header *img,u16 x,u16 y,u32 visible); // (u16: the ROM masks x and y)
u8 get_combat_gui_index_(int side);
void move_portrait_to_blip(u8 blipIndex,CombatPortrait *portrait);
void place_portraits_on_blips();
void reset_blip_colors();
void color_fled_blips();
void color_active_blips();
void three_combat_gui_funcs(u8 delta); // (delta unused; combatgui_render passes it)
Gfx * CombatDrawHealthbar(Gfx *g,u32 delta);
void draw_crossbone(CombatPortrait *portrait,u32 borgId);
