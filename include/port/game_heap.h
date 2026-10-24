// PORT: the game's own heap (engine/Heap.cpp) on PC: one big arena from the system, set up with the game's
// HeapInit. The N64 had 4 or 8 MB in all; PC structs are bigger (8-byte pointers, 16-byte display-list
// commands), so the arena is generous.

#pragma once

#include <cstddef>

constexpr size_t kGameHeapBytes = 256u * 1024 * 1024;

// Allocate the arena (once) and run HeapInit on it. False if the system can't provide it.
bool Port_InitGameHeap(size_t bytes = kGameHeapBytes);
void* Port_GameHeapStart();
size_t Port_GameHeapSize();
