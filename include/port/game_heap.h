// PORT: the game's own heap (engine/Heap.cpp) on PC: one big arena from the system, set up with the game's
// HeapInit. The N64 had 4 or 8 MB in all; PC structs are bigger (8-byte pointers, 16-byte display-list
// commands), so the arena is generous.

#pragma once

#include <cstddef>

constexpr size_t kGameHeapBytes = 256u * 1024 * 1024;

// Allocate the arena (once). False if the system can't provide it. MemoryCheck uses it at boot (InitProc
// then runs HeapInit on it, as on the N64).
bool Port_AllocGameArena(size_t bytes = kGameHeapBytes);
// Allocate the arena (once) and run HeapInit on it (the check mode, which doesn't boot the game).
bool Port_InitGameHeap(size_t bytes = kGameHeapBytes);
// Zeroed memory aligned to `alignment` (a power of 2) that lives as long as the program (the frame buffers).
void* Port_AllocAligned(size_t bytes, size_t alignment);
void* Port_GameHeapStart();
size_t Port_GameHeapSize();
// The test audit (B83): poisoned frees. While on, every block the game frees (N64HeapFree) is filled with 0xA5, so code
// that reads freed memory reads garbage at once (a pointer from it crashes) instead of the old contents, which usually
// still look right: a read after free shows up every run, not only when the heap happens to reuse the block. The
// script line `heap-poison on|off`; AMANN_HEAP_POISON=1 (any value) turns it on from the start.
void Port_SetHeapPoison(bool on);
bool Port_HeapPoison();
