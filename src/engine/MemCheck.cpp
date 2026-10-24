// =============================================================================
// Engine: memory check at start-up
//
// The N64 has 4 MB of RAM, or 8 MB with the Expansion Pak. At start-up the
// game measures the RAM and decides the memory layout from it:
//   - frame buffers: 32-bit colour (4 bytes per pixel) with the Expansion Pak,
//     16-bit colour (2 bytes per pixel) without it
//   - the depth buffer starts just after the game's code and data (aligned
//     to 64 bytes)
//   - the two frame buffers sit at the very top of RAM
//   - the heap (free memory for the game) is everything in between
//
// Used by: the boot code (romMain / app start).
//
// ROM: 0x5FE0-0x60C0 (same in v1.0 and Rev 1)
// =============================================================================
// BUILD: memCheck 5fe0   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "engine/memcheck.h"
#include "engine/crash.h"
#include "lib/stringN64.h"
#include "port/game_heap.h"   // PORT: the buffers and the heap are real memory on PC

#define SCREEN_PIXELS (320 * 240)

// Measure the RAM and lay out depth buffer, frame buffers and heap.
//   ramstart: where the game's code and data start
//   size:     how big the game's code and data are
void MemoryCheck(uintptr_t ramstart, uintptr_t size) {
    u32 mem = osGetMemSize();
    gMemCheckStruct.RamSize = mem;
    gMemCheckStruct.ramVal0 = size;

    if (mem > 0x400000) {           // more than 4 MB: the Expansion Pak is in
        gMemCheckStruct.frameBufferSize0 = SCREEN_PIXELS * 4;
        gMemCheckStruct.frameBufferSize1 = SCREEN_PIXELS * 4;
        gExpPakFlag = true;
    } else {
        gMemCheckStruct.frameBufferSize0 = SCREEN_PIXELS * 2;
        gMemCheckStruct.frameBufferSize1 = SCREEN_PIXELS * 2;
        gExpPakFlag = false;
    }

    gMemCheckStruct.ramstartVal = (u32)ramstart;   // PORT: kept as a number only (unused)
    // PORT: on the N64 the depth buffer came right after the game (64-byte aligned), the heap after it, and
    // the two frame buffers (one after the other) at the top of RAM: addresses worked out from the RAM size.
    // On PC they are real memory: one block holding the depth buffer and then the two frame buffers, in the
    // same sizes (the game clears both frame buffers with one memset), and the heap is the game arena
    // (port/game_heap.h). Fast3D draws into its own buffers (A5); these are what the game itself reads and
    // writes (the lens-flare depth test, the load menu's screenshot, clearing the screen).
    u32 blockSize = gMemCheckStruct.frameBufferSize0 + gMemCheckStruct.frameBufferSize1 * 2;
    static u8* sBlock = NULL;
    if (!sBlock) sBlock = (u8*)Port_AllocAligned(blockSize, 64);
    if (!sBlock || !Port_AllocGameArena()) CRASH("MemCheck.cpp", "not enough memory for the game");
    N64memset(sBlock, 0, blockSize);
    gMemCheckStruct.DepthBuffer = (u16*)sBlock;
    gMemCheckStruct.frameBuffers[0] = sBlock + gMemCheckStruct.frameBufferSize0;
    gMemCheckStruct.frameBuffers[1] =
        (void*)((uintptr_t)gMemCheckStruct.frameBuffers[0] + gMemCheckStruct.frameBufferSize1);
    gMemCheckStruct.heapStart = Port_GameHeapStart();
    gMemCheckStruct.mem_free_allocated = (u32)Port_GameHeapSize();
}
