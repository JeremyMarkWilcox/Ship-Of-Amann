// =============================================================================
// Library: quicksort
//
// Sorts an array of entries of any size with a compare function (Sorter:
// returns -1, 0 or 1). Entries are swapped through a temporary buffer
// (gQuicksortTempP) that Sort() allocates for the duration of the sort. The
// pivot is picked at random (gQuicksortSeed).
//
// Used by: the QSort() macro (quicksort.h): inventories, shop lists, menus...
//
// ROM: 0xB4320-0xB4820 (Rev 1); yaml name "quicksort"
// Status: all 6 functions match.
// =============================================================================
// BUILD: quicksort b4320

#define FILENAME "../src/quicksort.cpp"

#include "lib/quicksort.h"

// The address of entry `index` (entries are EntrySize bytes each).
#define ENTRY(index) ((u8*)ToSort + (index) * EntrySize)

// Partition entries low..hi around the entry at `low`: smaller entries end up
// at the front, bigger ones at the back. Returns where the two parts meet.
int Quicksort::Move(void* ToSort, int low, int hi, int EntrySize, Sorter SortFunc) {
    int i = low - 1;
    int j = hi + 1;
    void* pivot = ENTRY(low);
    while (true) {
        // the scans walk a pointer along with i and j
        u8* scanI = ENTRY(i);
        do {
            if (i == hi) break;
            i++;
            scanI += EntrySize;
        } while (SortFunc(scanI, pivot) == -1);
        u8* scanJ = ENTRY(j);
        do {
            if (j == 0) break;
            j--;
            scanJ -= EntrySize;
        } while (SortFunc(scanJ, pivot) == 1);
        if (i >= j) return j;
        void* a = ENTRY(i);
        void* b = ENTRY(j);
        SWAP(a, b);
    }
}

// Move a randomly picked entry to `low` (the pivot), then partition.
int Quicksort::Pick(void* ToSort, int low, int hi, int EntrySize, Sorter SortFunc) {
    void* picked = ENTRY(gQuicksortSeed.Range(low, hi));
    void* first = ENTRY(low);
    SWAP(picked, first);
    return Move(ToSort, low, hi, EntrySize, SortFunc);
}

// Sort entries low..hi (both included). Two or three entries are sorted
// directly; the last swap of the three-entry case is the two-entry swap.
void Quicksort::Run(void** ToSort, int low, int hi, int EntrySize, Sorter SortFunc) {
    void* a;
    void* b;
    if (low == hi - 2) {            // three entries
        a = ENTRY(low);
        b = (u8*)a + EntrySize;
        void* c = (u8*)b + EntrySize;
        if (SortFunc(a, b) == 1) { SWAP(a, b); }
        if (SortFunc(b, c) == 1) { SWAP(b, c); }
        if (SortFunc(a, b) != 1) return;
        goto swap;
    } else if (low == hi - 1) {     // two entries
        a = ENTRY(low);
        b = (u8*)a + EntrySize;
        if (SortFunc(a, b) == 1) {
        swap:
            SWAP(a, b);
        }
    } else if (low < hi) {          // more: split around a random pivot
        int middle = Pick(ToSort, low, hi, EntrySize, SortFunc);
        Run(ToSort, low, middle, EntrySize, SortFunc);
        Run(ToSort, middle + 1, hi, EntrySize, SortFunc);
    }
}

// Sort an array of ArraySize entries of EntrySize bytes.
void Quicksort::Sort(void** ToSort, u32 ArraySize, u32 EntrySize, Sorter SortFunc) {
    void* buffer;   // (one chained assignment: that is the ROM's instruction order)
    gQuicksortTempP = buffer = HALLOC(EntrySize, 262);
    if (ArraySize) Run(ToSort, 0, ArraySize - 1, EntrySize, SortFunc);
    HFREE(gQuicksortTempP, 267);
}

// Does nothing.
void NOOP_800bdb34(u8 x, u16 y) {}

// Calls NOOP_800bdb34 (no clue what for).
void passto_NOOP_800bdb34() {
    NOOP_800bdb34(1, 0xFFFF);
}
