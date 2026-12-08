// =============================================================================
// Menus: the trap menu
//
// Opening a trapped chest or door shows "There's a <slightly / moderately /
// very> dangerous trap!" with two choices, Disarm and Exit. Disarming uses the
// party's best disarm skill:
//   - success: "Trap sucessfully disarmed", the trap is gone
//   - failure: the trap explodes and hurts every living party member
//     (trap level x 1d4 damage each, at least 1, but never below 1 endurance);
//     an exploding chest also bursts open
// The trap's state is kept in the map object: lv[0] is set to 0xFF and the
// level lv[1] to 0 once the trap is gone.
//
// Used by: the map object code (containers and teleporters/doors with traps).
//
// ROM: 0x56B90-0x57240 (Rev 1)
// Data: gCurrentTrapVoxel belongs to this file's .bss, which build_rom.sh
//   can't place yet; its definition waits in src/pending_globals/trapmenu.cpp.
// =============================================================================
// BUILD: menus/trapmenu 56b90   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "ui/menus/trapMenu.h"
#include "ui/widgets/textPopup.h"
#include "ui/widgets/WidgetText.h"
#include "ui/widgets/handler.h"
#include "gameclasses/party.h"
#include "gameclasses/entity.h"
#include "gameclasses/CharStats.h"
#include "ui/font.h"
#include "lib/stringN64.h"
#include "port/battle_info.h"   // PORT (U103): who would disarm it, and the cost

extern voxelObject* gCurrentTrapVoxel;   // the trapped object the menu is about

// Fill in a colour. (The ROM shows the original used an inline helper like this:
// the colour's address stays in a register for the four byte stores.)
static inline void SetColor(Color32* c, u8 r, u8 g, u8 b, u8 a) {
    c->R = r;
    c->G = g;
    c->B = b;
    c->A = a;
}

// Open the trap menu for a map object.
u8 TrapMenu::InitMenu(voxelObject* v) {
    gCurrentTrapVoxel = v;
    u16* lv = GetTrapLV(v);
    char* format = Cstring(TrapMenuLevel);   // "There's a %s dangerous trap!"
    if (lv[1] < 3) Gsprintf(format, Cstring(TrapMenuLevel0));
    else if (lv[1] < 6) Gsprintf(format, Cstring(TrapMenuLevel1));
    else Gsprintf(format, Cstring(TrapMenuLevel2));

    // (The padding copies the game's compiler, which gives every local struct its
    // own 64-byte stack slot; GCC 2.95.2 packs them.)
    Color32 color;
    SetColor(&color, 0xE1, 0xFF, 0xE1, 0xFF);   // light green
    WidgetChoiceDia* menu = new WidgetChoiceDia(2, gGlobals.text, 180, &color, &color, 1, 10, 0);
    char* disarmText = Cstring(TrapMenuDisarm);
    // PORT (U103, U104): STAMINA COSTS SHOWN: "Disarm  Brenna 3 ST"; "too tired" / "no Mechanic" when nobody can try
    // (as shipped the trap then goes off, as for a failed try)
    char portDisarm[64];
    if (Port_StaminaCostsOn()) {
        Port_BattleInfoDisarmLine(portDisarm, sizeof portDisarm);
        disarmText = portDisarm;
    }
    BaseWidget* disarm = WTextSafe(disarmText);
    disarm->AButtonFunc = AttemptDisarm;
    menu->AppendScrollMenu(disarm);
    char* exitText = Cstring(TrapMenuExit);
    menu->AppendScrollMenu(WTextSafe(exitText));
    menu->Update();
    return WHANDLE->AddWidget(menu);
}

// "Disarm": roll the party's disarm skill against the trap.
BaseWidget* TrapMenu::AttemptDisarm(BaseWidget* a, BaseWidget* b) {
    if (gCurrentTrapVoxel == NULL) return NULL;
    u16* lv = GetTrapLV(gCurrentTrapVoxel);
    gPortStaminaPaid = 0;   // PORT (U104): what the disarm cost, for the success message
    if (!PARTY->DisarmSkill(lv[1])) TrapExploded();
    else TrapDisarmed();
    return NULL;
}

// Close the message after disarming or exploding, and carry on using the object.
BaseWidget* TrapMenu::CloseMenu(BaseWidget* a, BaseWidget* b) {
    b->SetState(WidgetS_Closing);
    gGlobals.playerCharStruct.text_window = NULL;
    if (gCurrentTrapVoxel == NULL) return NULL;
    if (gCurrentTrapVoxel->header.type == VOXEL_Teleporter)
        setEventFlag(gCurrentTrapVoxel->teleport.trapDisarmFlag, true);
    run_voxelFuncs0(gCurrentTrapVoxel, 0x7FFF, 0);
    gCurrentTrapVoxel = NULL;
    return NULL;
}

// Success: show the message and remove the trap.
void TrapMenu::TrapDisarmed(void) {
    // (The padding copies the game's compiler, which gives every local struct its
    // own 64-byte stack slot; GCC 2.95.2 packs them.)
    Color32 textColor;
    Color32 backColor;
    SetColor(&textColor, 0xE1, 0xE1, 0xE1, 0xFF);   // off-white
    SetColor(&backColor, 0, 0, 0, 0xFF);            // black
    // PORT (U104): STAMINA COSTS SHOWN: "... (-3 Stamina)."
    static char portText[128];
    snprintf(portText, sizeof portText, "%s", Cstring(TrapMenuSuccess));
    if (Port_StaminaCostsOn()) Port_StaminaPaidText(portText, sizeof portText);
    BaseWidget* box = TextBox_Centered(portText, 120, &textColor, &backColor, true);
    box->AButtonFunc = CloseMenu;
    box->BButtonFunc = CloseMenu;
    box->CDownButtonFunc = NULL;
    box->CUpButtonFunc = NULL;
    gGlobals.playerCharStruct.text_window = box;
    u16* lv = GetTrapLV(gCurrentTrapVoxel);
    lv[0] = 0xFF;
    lv[1] = 0;
}

// Failure: the trap goes off.
void TrapMenu::TrapExploded(void) {
    u16 type = gCurrentTrapVoxel->header.type;
    u16* lv = GetTrapLV(gCurrentTrapVoxel);
    u16 level = lv[1];
    voxelObject* vox = gCurrentTrapVoxel;
    lv[1] = 0;
    lv[0] = 0xFF;
    if (vox->header.type == VOXEL_Container)
        open_explosive_chest(vox, gGlobals.gameVars.borg9DatPointer);
    BaseWidget* box = TakeDamage(level, Cstring(TrapMenuBoom));
    if (box) {
        box->AButtonFunc = textbox_func_AB;
        box->BButtonFunc = textbox_func_AB;
        if (type == VOXEL_Teleporter) {   // a door: go on with the door afterwards
            box->BButtonFunc = CloseMenu;
            box->AButtonFunc = CloseMenu;
        } else {
            gCurrentTrapVoxel = NULL;
        }
    }
}

// Hurt the party (level x 1d4 each) and show who took how much damage, under
// the optional first line.
BaseWidget* TrapMenu::TakeDamage(s16 level, char* firstLine) {
    char text[512];
    char line[256];
    char combined[512];   // PORT: as big as `text` (the ROM's 256 could be passed by two lines joined)
    u32 width = 0;
    int started = false;
    int height = 0;
    int lines = 0;
    Party* party = PARTY;

    if (firstLine) {
        N64strcpy(text, firstLine);
        started = true;
        height = Font::GetHeight(gGlobals.scene.font, text, 0, SCREEN_WIDTH);
        width = Font::GetWidthScaled(gGlobals.scene.font, text, 1.0f);
        lines = 1;
    }
    for (u32 i = 0; i < MAXPARTY; i++) {
        CharSheet* member = party->Members[i];
        if (member == NULL) continue;
        if (Entity::isDead(member)) continue;
        // (RollD runs twice when the first roll gives more than 1: once to test, once for the value)
        s16 damage = (level * RollD(1, 4) > 1) ? level * RollD(1, 4) : 1;
        CharStats_s* stats = member->Stats;
        if (damage < CharStats::getModded(stats, STAT_END))
            CharStats::addModdedHealth(stats, STAT_END, -damage);
        else {   // never below 1 endurance
            // PORT (U13, sweep 3 C-05): the message says what was really taken (the ROM showed the roll)
            s16 taken = CharStats::getModded(stats, STAT_END) - 1;
            CharStats::addModdedHealth(stats, STAT_END, -taken);
            damage = taken;
        }
        sprintf(line, Cstring(TrapMenuDamage), member->name, damage);
        u32 lineWidth = Font::GetWidthScaled(gGlobals.scene.font, line, 1.0f);
        if (width < lineWidth) width = lineWidth;
        if (!started) {
            N64strcpy(text, line);
            started = true;
            height = Font::GetHeight(gGlobals.scene.font, text, 0, SCREEN_WIDTH);
        } else {
            snprintf(combined, sizeof combined, "%s\n%s", text, line);   // PORT: bounded (four lines never reach it)
            N64strcpy(text, combined);
        }
        lines++;
    }
    BaseWidget* box = TextPopup_New(text, width + 16, (height + 2) * lines, COLOR_WHITE,
                                    0x32, 0x32, 0x32, 0x96, true);
    gGlobals.playerCharStruct.text_window = box;
    box->CDownButtonFunc = NULL;
    box->CUpButtonFunc = NULL;
    return box;
}

// Where a trapped object keeps its trap: {state, level}.
u16* TrapMenu::GetTrapLV(voxelObject* v) {
    if (v->header.type == VOXEL_Container) return (u16*)&v->container.trap_lv;
    if (v->header.type == VOXEL_Teleporter) return (u16*)&v->teleport.trap_value;
#if DEBUGVER
    CRASH("Invalid Voxel Object for trap", "./menus/trapmenu.cpp");
#endif
    return NULL;
}
