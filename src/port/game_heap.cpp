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
    // Research knob (N7a): AMANN_HEAP_SHIFT=<bytes> takes that much off the heap's start, so every later block moves:
    // a behaviour that changes with it reads memory it shouldn't (a layout-dependent bug).
    if (const char* shift = getenv("AMANN_HEAP_SHIFT")) {
        long bytes = strtol(shift, nullptr, 10);
        if (bytes > 0) N64HeapAlloc((size_t)bytes, "AMANN_HEAP_SHIFT", 0);
    }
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

namespace {
int gPoison = -1;   // -1: AMANN_HEAP_POISON not read yet
} // namespace

void Port_SetHeapPoison(bool on) {
    gPoison = on ? 1 : 0;
}
bool Port_HeapPoison() {
    if (gPoison < 0) gPoison = getenv("AMANN_HEAP_POISON") ? 1 : 0;
    return gPoison == 1;
}
