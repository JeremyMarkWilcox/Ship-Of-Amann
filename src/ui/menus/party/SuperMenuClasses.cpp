// =============================================================================
// UI menus: SuperMenuClasses, a cache of loaded menu images
//
// A small table of Borg8 images by index: Add loads an image the first time
// it's asked for and returns the same one afterwards; Free releases them all.
//
// Used by: the dialogue menus (DiaMenuSub, DialougeClass).
//
// ROM: 0x472A0-0x47450 (Rev 1); yaml name "supermenuclasses" (the debug
//   build's "menus/supermenuclasses")
// =============================================================================
// BUILD: supermenuclasses 472a0

#include "globals.h"
#include "engine/heapN64.h"
#include "dialogue/dialoug.h"
#include "engine/crash.h"

#define FILENAME "./menus/supermenuclasses.cpp"

// Make an empty table for `size` images (once).
void SuperMenuClasses::Init(s32 size) {
    if (supermenuclasses_pointer == NULL) {
        supermenuclasses_count = size;
        ALLOCS(supermenuclasses_pointer, size * sizeof(SuperMenuClass), 139);
        N64memset(supermenuclasses_pointer, 0, size * sizeof(SuperMenuClass));
    }
}

// Make the usual table (16 images).
void SuperMenuClasses::Set() {
    Init(16);
}

// Free every image and the table.
void SuperMenuClasses::Free() {
    if (supermenuclasses_pointer) {
        for (SuperMenuClass* entry = supermenuclasses_pointer; entry->img; entry++) FREEQB8(entry->img);
        HFREE(supermenuclasses_pointer, 163);
        supermenuclasses_pointer = NULL;
        supermenuclasses_count = 0;
    }
}

// The image with Borg8 index `index`, loaded the first time.
Borg8Header* SuperMenuClasses::Add(u32 index) {
    SuperMenuClass* entry = supermenuclasses_pointer;
    while (entry->img) {
        if (entry->index == index) return entry->img;
        entry++;
    }
    if (entry - supermenuclasses_pointer >= supermenuclasses_count)
        CRASH(FILENAME, "Lookup table has overflowed!");
    entry->index = index;
    Borg8Header* img = loadBorg8(index);
    entry->img = img;
    if (img) return img;
    return NULL;
}
