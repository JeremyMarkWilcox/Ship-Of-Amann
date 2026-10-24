// PORT: the game heap's arena (see port/game_heap.h).

#include <cstdint>
#include <cstdlib>
#include "typedefs.h"
#include "engine/heapN64.h"
#include "port/game_heap.h"

namespace {
void* gArena = nullptr;
size_t gArenaSize = 0;
} // namespace

bool Port_AllocGameArena(size_t bytes) {
    if (!gArena) {
        gArena = calloc(1, bytes);   // calloc: 16-byte aligned, and zeroed like N64 RAM at boot
        if (!gArena) return false;
        gArenaSize = bytes;
    }
    return true;
}

bool Port_InitGameHeap(size_t bytes) {
    if (!Port_AllocGameArena(bytes)) return false;
    HeapInit(gArena, gArenaSize);
    return true;
}

void* Port_AllocAligned(size_t bytes, size_t alignment) {
    // over-allocate and round up; the block is never freed (it lives as long as the game)
    u8* raw = (u8*)calloc(1, bytes + alignment);
    if (!raw) return nullptr;
    return (void*)(((uintptr_t)raw + alignment - 1) & ~(uintptr_t)(alignment - 1));
}

void* Port_GameHeapStart() {
    return gArena;
}
size_t Port_GameHeapSize() {
    return gArenaSize;
}
