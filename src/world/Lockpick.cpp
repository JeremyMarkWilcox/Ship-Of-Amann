// =============================================================================
// World: picking the lock of a chest or a door
//
// When the party uses a locked chest or door, lockpicking_check asks the
// party's best lockpicker to try (Party::Lockpicking writes the message).
// On success the message box's A/B buttons run lockpicking_widget_ABfunc,
// which opens the object; the lock level is cleared so it stays open.
//
// Used by: the voxel (map object) functions, when a locked object is used.
//
// ROM: 0x2AE40-0x2AF50 (Rev 1); yaml name "lockpick"
// BUILD: lockpick 2ae40
// =============================================================================

#include "globals.h"
#include "world/vobjects.h"
#include "game/eventFlag.h"
#include "ui/widgets/WidgetChoiceDia.h"   // PORT (U105): who tries, when the best Thief is too tired
#include "ui/widgets/WidgetText.h"
#include "ui/widgets/handler.h"
#include "gameclasses/party.h"
#include "gameclasses/CharStats.h"
#include "port/battle_info.h"
#include "port/port_log.h"
#include <cstdio>

// PORT (U105, Jeremy 2026-12-08: the best Thief tries; when they're too tired, the player picks another who can): the
// lock and the choice box's members.
static voxelObject* sPortPickVox = NULL;

// The lock opened: closing the message opens the object (the game's own success path).
static void Port_LockOpened(voxelObject* vox, u16* lockLevel) {
    BaseWidget* box = TrekTextPopup(gGlobals.text);
    box->BButtonFunc = lockpicking_widget_ABfunc;
    box->AButtonFunc = lockpicking_widget_ABfunc;
    box->substruct = vox;
    *lockLevel = 0;
}

static u16* Port_LockLevel(voxelObject* vox) {
    if (vox->header.type == VOXEL_Container) return &vox->container.LockLV;
    if (vox->header.type == VOXEL_Teleporter) return &vox->teleport.lock_lv;
    return NULL;
}

// A member picked in the box tries the lock (they can: the box lists only those who can).
static BaseWidget* Port_LockPickWith(BaseWidget* a, BaseWidget* b) {
    voxelObject* vox = sPortPickVox;
    sPortPickVox = NULL;
    u16* lockLevel = vox ? Port_LockLevel(vox) : NULL;
    if (!lockLevel) return NULL;
    Port_Log("lockpicking: %s picked to try lock %u", PARTY->Members[b->varU8]->name, *lockLevel);
    if (PARTY->Port_LockpickingWith(b->varU8, *lockLevel, gGlobals.text)) Port_LockOpened(vox, lockLevel);
    else TrekTextPopup(gGlobals.text);
    return NULL;
}

static BaseWidget* Port_LockPickCancel(BaseWidget* a, BaseWidget* b) {
    sPortPickVox = NULL;
    Port_Log("lockpicking: the choice cancelled");
    return NULL;
}

// The best Thief could open it but is too tired: a box of the others who can. True if the box is up.
static bool Port_LockPickOthers(voxelObject* vox, u16 lock) {
    u8 best = PARTY->GetMostSkilledMember(SKILL_Theif);
    if (best == 0xFF || lock >= 10 || !PARTY->Members[best]) return false;
    CharSheet* chara = PARTY->Members[best];
    int level = chara->Skills->getModdedSkill(SKILL_Theif);
    if (level > 10) level = 10;
    if (level - 1 < lock) return false;   // beyond the best: the game's message
    if (CharStats::getModded(chara->Stats, STAT_STAM) >= Port_StaminaPickCost(level)) return false;   // the best can
    u8 slots[MAXPARTY];
    int count = Port_StaminaOthers(SKILL_Theif, best, lock, slots);
    if (count == 0) return false;   // nobody else: the game's "too weak" message
    static char text[128];
    snprintf(text, sizeof text, "%s is too tired to pick the lock. Who should try?", chara->name);
    Color32 color = {0xE1, 0xFF, 0xE1, 0xFF};   // (the trap menu's light green)
    WidgetChoiceDia* menu = new WidgetChoiceDia((u16)(count + 1), text, 200, &color, &color, 1, 10, 0);
    for (int i = 0; i < count; i++) {
        CharSheet* m = PARTY->Members[slots[i]];
        int l = m->Skills->getModdedSkill(SKILL_Theif);
        char line[64];
        if (Port_StaminaCostsOn()) snprintf(line, sizeof line, "%s  Thief %d, %d ST", m->name, l, Port_StaminaPickCost(l));
        else snprintf(line, sizeof line, "%s  Thief %d", m->name, l);
        BaseWidget* entry = WTextSafe(line);
        entry->varU8 = slots[i];
        entry->AButtonFunc = Port_LockPickWith;
        menu->AppendScrollMenu(entry);
    }
    BaseWidget* cancel = WTextSafe("Cancel");
    cancel->AButtonFunc = Port_LockPickCancel;
    menu->AppendScrollMenu(cancel);
    menu->Update();
    WHANDLE->AddWidget(menu);
    sPortPickVox = vox;
    Port_Log("lockpicking: %s too tired for lock %u: %d other(s) offered", chara->name, lock, count);
    return true;
}

// Try to pick the lock of a chest or a door, and show how it went.
void lockpicking_check(voxelObject* vox) {
    u16 type = vox->header.type;
    u16* lockLevel = NULL;
    if (type == VOXEL_Container) lockLevel = &vox->container.LockLV;
    if (type == VOXEL_Teleporter) lockLevel = &vox->teleport.lock_lv;
    if (Port_LockPickOthers(vox, *lockLevel)) return;   // PORT (U105)
    if (PARTY->Lockpicking(*lockLevel, gGlobals.text)) {
        // it worked: closing the message opens the object
        BaseWidget* box = TrekTextPopup(gGlobals.text);
        box->BButtonFunc = lockpicking_widget_ABfunc;
        box->AButtonFunc = lockpicking_widget_ABfunc;
        box->substruct = vox;
        *lockLevel = 0;
    }
    else TrekTextPopup(gGlobals.text);   // "beyond your skill"
}

// The message after a picked lock is closed: open the chest or the door.
BaseWidget* lockpicking_widget_ABfunc(BaseWidget* handler, BaseWidget* box) {
    box->SetState(WidgetS_Closing);
    voxelObject* vox = (voxelObject*)box->substruct;
    gGlobals.playerCharStruct.text_window = NULL;
    if (vox == NULL) return NULL;
    if (vox->header.type == VOXEL_Teleporter) setEventFlag(vox->teleport.lockpick_flag_2, true);
    run_voxelFuncs0(vox, 0x7FFF, 0);
    return NULL;
}
