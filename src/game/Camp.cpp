// =============================================================================
// Game: making camp
//
// When the party camps, the game first checks for an ambush (the party may
// be attacked in its sleep). If there is none, a camp scene can play: either
// a story dialogue placed on the current map near the player (a few special
// campfire talks, found by their event flag), or the standard campfire scene
// from the Campsite map.
//
// Used by: the camp menu.
//
// ROM: 0x56C0-0x59A0 (Rev 1)
// Data: campfireScenes and dialoug_voxel_flagAs belong to this file's .data,
//   which build_rom.sh can't place yet; their definitions wait in
//   src/pending_globals/Camp.cpp.
// =============================================================================
// BUILD: Camp 56c0   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "world/vobjects.h"
#include "world/ZoneEngine.h"
#include "dialogue/dialoug.h"
#include "game/eventFlag.h"
#include "game/Flagindecies.h"
#include "borg/Borgindecies.h"
#include "port/hunt.h"   // PORT (U34, Q37)

extern s32 campfireScenes[];        // Borg13 dialogues that are campfire scenes, ends with -1
extern u16 dialoug_voxel_flagAs[];  // event flags of the camp dialogues, ends with 0xFFFF

// Make camp: an ambush starts a fight, otherwise look for a camp scene.
void checking_camping_safety(void) {
    if (Port_HuntTakeRest() || Port_HuntStart()) return;   // PORT (U34, Q37): a hunt's battle, or the rest after one won
    u8 ambush = PARTY->CampAmbushCheck();
    gGlobals.playerCharStruct.gameStateB = GameStateB_3;
    if (ambush) gGlobals.playerCharStruct.gameStateB = GameStateB_2;   // to combat
    else dialoug_ref_obj_func();
}

// Play a camp dialogue placed near the player, or else the standard campfire scene.
void dialoug_ref_obj_func(void) {
    setEventFlag(FLAG_CampCheck, true);
    Borg9Data* map = gGlobals.gameVars.borg9DatPointer;
    for (s16 i = 0; i < map->voxelObjCount; i++) {
        voxelObject* vox = &map->voxelObjs[i];
        if (vox->header.type == VOXEL_Dialouge && Camp_CheckDialougFlags(vox->header.flagA) &&
            dialouge_trigger_check(vox, &gPlayer->collision.pos, false)) {
            dialoug_dat* dialog = &vox->dialoug;
            dialoug_func(dialog->borg_13, dialog->RefPointID, dialog->MapDatA, dialog->MapShortA,
                         dialog->MapShortB, 0x7FFF);
            setEventFlag(FLAG_CampCheck, false);
            return;
        }
    }
    campfire_func();
    setEventFlag(FLAG_CampCheck, false);
}

// Set a widget's bounds (the same as BaseWidget::SetBounds).
void SetWidgetBounds(BaseWidget* w, u16 x0, u16 y0, u16 x1, u16 y1) {
    w->boundX0 = x0;
    w->boundY0 = y0;
    w->boundX1 = x1;
    w->boundY1 = y1;
}

// Is this dialogue (Borg13 file) a campfire scene?
u8 isCampfireScene(u32 b13ID) {
    for (u32 i = 0; campfireScenes[i] != -1; i++) {
        if (campfireScenes[i] == b13ID) return true;
    }
    return false;
}

// Is this event flag one of the camp dialogues' flags?
u8 Camp_CheckDialougFlags(u16 flag) {
    for (u32 i = 0; dialoug_voxel_flagAs[i] != 0xFFFF; i++) {
        if (dialoug_voxel_flagAs[i] == flag) return true;
    }
    return false;
}

// Play the standard campfire scene: the first dialogue object of the Campsite map.
void campfire_func(void) {
    Borg9Header* camp = loadBorg9(BORG9_Campsite);
    dialoug_dat* dialog = NULL;
    Borg9Data* map = &camp->dat;
    for (s16 i = 0; i < map->voxelObjCount; i++) {
        voxelObject* vox = &map->voxelObjs[i];
        if (vox->header.type == VOXEL_Dialouge) {
            dialog = &vox->dialoug;
            break;
        }
    }
    dialoug_func(dialog->borg_13, dialog->RefPointID, dialog->MapDatA, dialog->MapShortA,
                 dialog->MapShortB, 0x7FFF);
    remove_borg_9(camp);
}
