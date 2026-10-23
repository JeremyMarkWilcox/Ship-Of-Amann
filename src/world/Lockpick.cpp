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

// Try to pick the lock of a chest or a door, and show how it went.
void lockpicking_check(voxelObject* vox) {
    u16 type = vox->header.type;
    u16* lockLevel = NULL;
    if (type == VOXEL_Container) lockLevel = (u16*)vox->container.LockLV;
    if (type == VOXEL_Teleporter) lockLevel = &vox->teleport.lock_lv;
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
