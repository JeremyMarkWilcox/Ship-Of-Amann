// PORT: the game heap's arena (see port/game_heap.h).

#include <cstdlib>
#include "engine/heapN64.h"
#include "port/game_heap.h"

namespace {
void* gArena = nullptr;
size_t gArenaSize = 0;
} // namespace

bool Port_InitGameHeap(size_t bytes) {
    if (!gArena) {
        gArena = calloc(1, bytes);   // calloc: 16-byte aligned, and zeroed like N64 RAM at boot
        if (!gArena) return false;
        gArenaSize = bytes;
    }
    HeapInit(gArena, gArenaSize);
    return true;
}

void* Port_GameHeapStart() {
    return gArena;
}
size_t Port_GameHeapSize() {
    return gArenaSize;
}
