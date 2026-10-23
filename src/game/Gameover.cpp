// =============================================================================
// Game: game over
//
// When Alaron dies, the game doesn't simply end: he wakes up in a dream (the
// "Dreamscape" map) and a death scene plays. Gameover_func heals him back to
// full health and starts that scene's dialogue, taken from the dream map's
// dialogue objects.
//
// Used by: combat (when Alaron falls) and the other places where he can die.
//
// ROM: 0x20390-0x204E0 (Rev 1). The yaml piece "gameover" ran to 0x20A20; the rest
// (0x204E0-0x20A20) is the game state funnel / event flags (debug yaml: gamestatefunnel).
// =============================================================================
// BUILD: gameover 20390   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "game/gameover.h"
#include "dialogue/dialoug.h"
#include "gameclasses/entity.h"
#include "borg/Borgindecies.h"

// Heal Alaron and start the death scene in the Dreamscape.
void Gameover_func(void) {
    // The death scenes (dialogue Borg13 files). Only the first one is used.
    u32 deathScenes[3] = {BORG13_AlaronDies1, BORG13_AlaronDies2, BORG13_AlaronDies3};
    // (The padding copies the game's compiler, which gives every local array its
    // own 64-byte stack slot. GCC 2.95.2 only aligns them to 8 bytes, so the
    // 12-byte array takes 16 and the padding the other 48.)
    char slotPadding[64 - 16];
    u32 scene = 0;
    Borg9Header* dream;
    dialoug_dat* dialog;

    dream = loadBorg9(BORG9_Dreamscape);
    dialog = NULL;   // (set after the load: the ROM's order)
    Borg9Data* map = &dream->dat;
    for (s16 i = 0; i < map->voxelObjCount; i++) {
        voxelObject* vox = &map->voxelObjs[i];
        if (vox->header.type == VOXEL_Dialouge && vox->dialoug.borg_13 == deathScenes[scene]) {
            dialog = &vox->dialoug;
            break;
        }
    }
    CharSheet* alaron = PARTY->Members[0];
#if DEBUGVER
    if (alaron == NULL) CRASH("NO ALARON! EVIL!!!!", "./src/gameover.cpp");
#endif
    Entity::addHP(alaron, Entity::getHPMax(alaron) - Entity::getHPCurrent(alaron));
#if DEBUGVER
    if (dialog == NULL) CRASH("./src/gameover.cpp", "No matching death dailogue!");
#endif
    if (gGlobals.gameStateA == GameStateA_Combat) gGlobals.combatBytes[0] = CombatState_21;
    dialoug_func(dialog->borg_13, dialog->RefPointID, dialog->MapDatA, dialog->MapShortA,
                 dialog->MapShortB, 0x7FFF);
    remove_borg_9(dream);
}
