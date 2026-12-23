// =============================================================================
// Borg asset system: type 13, dialogue script
//
// A Borg 13 file is one conversation: a list of script commands, the actors
// taking part, and the text. Loading it also makes a table with one entry
// per actor (header->actorTable), filled in later by the dialogue code.
// (The original file name was ./src/n64BorgDialog.cpp.)
//
// Used by: the dialogue system, the Borg loader.
//
// ROM: 0x9E280-0x9E430 (Rev 1)
//
// All 5 functions match.
// =============================================================================
// BUILD: n64Borg/Dialog 9e280

#include "port/dialogue_patch.h"
#include "borg/n64Borg.h"
#include "engine/heapN64.h"

#define FILENAME "./src/n64BorgDialog.cpp"

// Attach the dialogue data to its header and make the (empty) actor table.
u8 borg13_func_b(Borg13Header* header, Borg13Data* dialog) {
    header->dat = dialog;
    if (dialog->ActorCount) {
        ALLOCS(header->actorTable, dialog->ActorCount * sizeof(u32), 91);
        N64memset(header->actorTable, 0, header->dat->ActorCount * sizeof(u32));
    } else {
        header->actorTable = NULL;
    }
    return 0;
}

// Set up freshly loaded dialogue data: its pointers are stored as offsets.
void borg13_func_a(Borg13Data* dialog) {
    // written this way to match the original: one temporary for all the fix-ups,
    // so each one is finished (load, add, store) before the next
    uintptr_t t = (uintptr_t)dialog->commands_pointer;
    t += (uintptr_t)dialog;
    dialog->commands_pointer = (borg13command*)t;
    t = (uintptr_t)dialog->actors;
    t += (uintptr_t)dialog;
    dialog->actors = (u16(*)[4])t;
    t = (uintptr_t)dialog->text;
    t += (uintptr_t)dialog;
    dialog->text = (char*)t;
}

// Free a dialogue file (and its actor table), and update the Borg memory counters.
void borg13_free(Borg13Header* header) {
    s32 memBefore = get_memUsed();
    u8 actors = header->dat->ActorCount;   // PORT FIX: read before the data is freed (the original: after)
    if (header->head.index == -1) {
        HFREE(header->dat, 149);
    } else {
        dec_borg_count(header->head.index);
    }
    if (actors) {
        HFREE(header->actorTable, 158);
    }
    HFREE(header, 161);
    borg_mem[13] -= memBefore - get_memUsed();
    borg_count[13]--;
}

// Load dialogue file number `index` from the ROM.
Borg13Header* loadBorg13(u32 index) {
    clearBorgFlag();
    Borg13Header* header = (Borg13Header*)getBorgItem(index);
    if (header) Port_PatchDialogue(index, header->dat);   // PORT (K11f): fixes to the game's dialogue data
    return header;
}

// Free a dialogue file.
void passto_borg13_free(Borg13Header* header) {
    borg13_free(header);
}
