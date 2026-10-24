// =============================================================================
// Engine: making room in memory without the Expansion Pak
//
// Without the Expansion Pak (4 MB of RAM) there isn't room for everything at
// once. Before big scenes (combat, cinematics) the game saves the party and
// the quest state into a buffer (gMemoryMaker), then frees the databases,
// the dialogue system and the common strings. Afterwards Reload brings them
// back. With the Expansion Pak none of this happens.
//
// Used by: the app start-up, combat and cinematics.
//
// ROM: 0x27720-0x278D0 (Rev 1; splat name memaker, split off memorymaker)
// =============================================================================
// BUILD: memaker 27720   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "engine/memaker.h"
#include "save/SaveEntity.h"
#include "save/QuestData.h"
#include "game/game.h"
#include "gameclasses/party.h"
#include "engine/heapN64.h"

#define FILENAME "./src/memorymaker.cpp"

// The game's compiler gave every local array or struct a 64-byte stack slot.
// GCC 2.95.2 doesn't, so each one is followed by padding up to 64 bytes.
// PORT: a matching aid (reserved the rest of the 64-byte stack slot the game's compiler gave a
// local); a no-op on PC, like STACK_PAD. (With 8-byte pointers the size went negative.)
#define SLOT_PAD(var)

MemoryMakerStruct *gMemoryMaker;   // in the data block (not split yet)  // PORT: was extern (N64 data block). TODO(A3): initial values from ROM 0xDE790

// Make the save buffer (only without the Expansion Pak).
void MemoryMaker::Init() {
    if (!gExpPakFlag) ALLOC(gMemoryMaker, 90);
}

// Free the save buffer.
void MemoryMaker::Free() {
    if (!gExpPakFlag) { FREE(gMemoryMaker, 112); }
}

// Save the party and quest state, then free the databases, the dialogue
// system and the common strings.
void MemoryMaker::Unload() {
    SaveDatPointers save;
    SLOT_PAD(save);
    if (!gExpPakFlag) {
        SaveEntity::BenchParty(PARTY);
        CLEAR(gMemoryMaker);
        QuestData::SetPointers(gMemoryMaker, &save);
        QuestData::SaveToFile(&save, false);
        clear_DBs();
        delete gGlobals.scene.diaClass;
        gGlobals.scene.diaClass = NULL;
        CommonStrings::Free();
    }
}

// Bring back what Unload freed, and the saved quest state.
void MemoryMaker::Reload() {
    SaveDatPointers save;
    SLOT_PAD(save);
    if (!gExpPakFlag) {
        CommonStrings::Init();
        gGlobals.scene.diaClass = new DialougeClass(WHANDLE);
        init_DBs();
        QuestData::SetPointers(gMemoryMaker, &save);
        QuestData::LoadFile(&save, false);
        CLEAR(gMemoryMaker);
    }
}

// Unused, empty.
void MemoryMaker::NoopA() {}
void MemoryMaker::NoopB() {}
