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

    gMemCheckStruct.ramstartVal = ramstart;
    // Depth buffer: right after the game, on a 64-byte boundary.
    gMemCheckStruct.DepthBuffer =
        (u16*)(((ramstart + gMemCheckStruct.ramVal0) & ~0x3F) + 0x40);
    // Two frame buffers at the top of RAM. 0x80000000 is where RAM starts in the
    // CPU's address space; subtracting it is the same as adding it (the number wraps).
    u32 bothFrameBuffers = gMemCheckStruct.frameBufferSize1 * 2 + 0x80000000;
    gMemCheckStruct.frameBuffers[0] = (void*)(uintptr_t)(gMemCheckStruct.RamSize - bothFrameBuffers);   // PORT TODO (A5): an N64 RAM address, not a PC one (the frame buffers come from the renderer)
    gMemCheckStruct.frameBuffers[1] =
        (void*)((uintptr_t)gMemCheckStruct.frameBuffers[0] + gMemCheckStruct.frameBufferSize1);
    // The heap starts after the depth buffer (frameBufferSize0 bytes: the depth
    // buffer is as big as one frame buffer).
    gMemCheckStruct.heapStart =
        (void*)((uintptr_t)gMemCheckStruct.DepthBuffer + gMemCheckStruct.frameBufferSize0);
    // Free memory for the heap: from heapStart up to the frame buffers.
    gMemCheckStruct.mem_free_allocated =
        (uintptr_t)gMemCheckStruct.frameBuffers[0] - (uintptr_t)gMemCheckStruct.heapStart;
}
