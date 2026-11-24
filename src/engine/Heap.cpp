// =============================================================================
// Engine: the heap (the game's own malloc/free)
//
// All memory the game allocates while running comes from one big region (set
// up by HeapInit after MemoryCheck). Every block in it starts and ends with a
// 4-byte tag: the block's size, with bit 0 set while the block is in use.
// Free blocks also keep a "previous" and "next" pointer after the start tag,
// forming a list of free blocks (the free list).
//   - N64HeapAlloc picks the free block that fits best and splits off the rest.
//   - N64HeapFree merges a freed block with free neighbours.
// gMemMonitor keeps the totals (bytes used/free, block counts).
// new and delete use this heap too.
//
// Used by: everything (HALLOC/HFREE macros, new, delete).
//
// ROM: 0x8F160-0x8FB20 (Rev 1; splat name heap)
// =============================================================================
// BUILD: heap 8f160   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "engine/heapN64.h"
#include "port/tex_cache.h"   // PORT: frees reported to the texture cache (A5 G5)
#include "port/game_heap.h"   // PORT: poisoned frees (the test audit, B83)
#include <cstring>
#include "engine/crash.h"

#define FILENAME "./src/heap.cpp"

// A free block: its size tag, then its neighbours in the free list.
struct HeapFreeBlock {
    u32 size;
    HeapFreeBlock *prev;
    HeapFreeBlock *next;
};

// Smallest block that can exist on its own: start tag, prev, next, end tag.
// PORT: 32 on PC (16 on the N64). A free block holds HeapFreeBlock (a 4-byte tag, then two pointers, which are
// 8 bytes each here and start at offset 8) and a 4-byte end tag: 28 bytes, rounded to 8. With 16, a small free
// block's pointers would be written over the next block.
#define HEAP_MIN_BLOCK 32
#define HEAP_USED 1   // bit 0 of a size tag: the block is in use

// The retail game only prints the source line (the debug build printed details).
#define HEAP_CRASH(line) { sprintf(gMemMonitor.text, "%d\n", line); CRASH("heap.cpp", gMemMonitor.text); }
// PORT: N64HeapFree's checks also say what was wrong and who freed it (A4 M5): the game heap and the system's
// (new/delete) are separate on PC, so a pointer freed with the wrong one shows up here as "not a heap pointer".
#define HEAP_FREE_CRASH(line, why)                                                                       \
    {                                                                                                     \
        snprintf(gMemMonitor.text, sizeof(gMemMonitor.text), "%d: %s (HFREE at %s line %u)", line, why, \
                 file ? file : "?", (unsigned)line_);                                                     \
        CRASH("heap.cpp", gMemMonitor.text);                                                              \
    }

void Heap_SetSizeAndTag(void *block, u32 tag);
void Heap_AddToFreeList(void *block);
void Heap_RemoveFromFreeList(void *block);
void Heap_SetSize(void *block, u32 tag);
void Heap_SetEndTag(void *block, u32 tag);
u32 get_heap_size(HeapBlock *block);
u32 Heap_GetEndTag(HeapBlock *block);
void Heap_SetPrev(void *block, void *prev);
void Heap_SetNext(void *block, void *next);
HeapFreeBlock *Heap_GetPrev(void *block);
HeapFreeBlock *Heap_GetNext(void *block);
void free_update_mem_mon(HeapBlock *block);

// Set up the heap in the memory region start..start+size.
void HeapInit(void *start, size_t size) {
    {
        size_t n IN_REG("$2") = size;   // register pin: the ROM keeps the size in $v0 here
        u32 misalign IN_REG("$4") = (u32)((uintptr_t)start & 7);   // register pin: the ROM keeps it in $a0   (PORT: the low bits through uintptr_t)
        if (misalign != 0) {   // move the start up to a multiple of 8
            start = (u8 *)start - misalign + 8;
            n -= 8;
            n += misalign;
        }
        if (n & 7) n -= n & 7;
        size = n;
    }

    gMemMonitor.memRegionStart = start;
    gMemMonitor.memFreeMax = size;
    gMemMonitor.memUsed = 0;
    gMemMonitor.memFree = size;
    gMemMonitor.obj_count = 0;
    gMemMonitor.obj_count_2 = 0;
    gMemMonitor.obj_free = 0;
    gMemMonitor.memRegionNext = NULL;

    // A 4-byte "used" block at each end, so blocks never merge past the edges.
    Heap_SetSize(start, 4 | HEAP_USED);
    gMemMonitor.obj_count++;
    gMemMonitor.obj_count_2++;
    gMemMonitor.memUsed += 4;
    gMemMonitor.memFree -= 4;
    Heap_SetSize((u8 *)gMemMonitor.memRegionStart + gMemMonitor.memFreeMax - 4, 4 | HEAP_USED);
    void *firstFree = (u8 *)gMemMonitor.memRegionStart + 4;
    gMemMonitor.obj_count++;
    gMemMonitor.obj_count_2++;
    gMemMonitor.memFree -= 4;
    gMemMonitor.memUsed += 4;

    // Everything in between is one big free block.
    Heap_SetSizeAndTag(firstFree, gMemMonitor.memFree);
    Heap_AddToFreeList(firstFree);
    gMemMonitor.obj_count++;
    gMemMonitor.obj_free++;
    gMemMonitor.memFree_2 = 0;
    gMemMonitor.flag = 0;
}

// Allocate <size> bytes (file and line are for the debug build's messages).
void *N64HeapAlloc(size_t size, const char *file, u32 line) {
    if (size == 0) return NULL;

    // the whole block: start tag + data + end tag, rounded up to 8 bytes
    size = (size + sizeof(HeapBlock) + 11) & ~7;
    // PORT: never smaller than a free block can be (32 on PC; on the N64 the smallest allocation, 16, already
    // equalled HEAP_MIN_BLOCK). A smaller block would become an impossible free block when freed.
    if (size < HEAP_MIN_BLOCK) size = HEAP_MIN_BLOCK;
    HeapBlock *best = NULL;
    u32 bestSize = 0xFFFFFFFF;
    bool exact = false;
    u32 splitSize = size + HEAP_MIN_BLOCK;   // big enough to split off a free block
    HeapBlock *block = (HeapBlock *)gMemMonitor.memRegionNext;
    if (block) {
        do {
            u32 blockSize = get_heap_size(block) & ~HEAP_USED;
            if (blockSize == size) {
                best = block;
                bestSize = size;
                exact = true;
            }
            else {
                // big enough to split off a free block of its own, and a better fit
                if (blockSize >= splitSize && blockSize - size < bestSize) {
                    best = block;
                    bestSize = blockSize;
                }
                block = (HeapBlock *)Heap_GetNext(block);
            }
        } while (!exact && block);
    }

    if (best != NULL) {
        malloc_update_mem_mon(best, size);
        best++;   // the data starts after the start tag
    }
    else HEAP_CRASH(386)   // no free block is big enough
    gMemMonitor.flag = true;
    return best;
}

// Free memory from N64HeapAlloc (file and line are for the debug build's messages).
void N64HeapFree(void *X, const char *file, u32 line) {
    if (X == NULL) return;
    u32 line_ = line;   // PORT: for HEAP_FREE_CRASH (its own argument is heap.cpp's line)

    HeapBlock *block = (HeapBlock *)X;
    if (((uintptr_t)block & 7) != 0 || (void *)block < gMemMonitor.memRegionStart ||   // PORT: uintptr_t (was u32)
        (u8 *)gMemMonitor.memRegionStart + gMemMonitor.memFreeMax < (u8 *)block)
        HEAP_FREE_CRASH(441, "not a game-heap pointer")
    block--;   // the start tag is just before the data
    u32 tag = get_heap_size(block);
    u32 size = tag & ~HEAP_USED;
    if ((tag & 6) != 0 || size < HEAP_MIN_BLOCK || gMemMonitor.memFreeMax < size)
        HEAP_FREE_CRASH(468, "bad start tag")
    if ((Heap_GetEndTag(block) & ~HEAP_USED) != size)
        HEAP_FREE_CRASH(485, "bad end tag")
    if ((get_heap_size(block) & HEAP_USED) == 0)
        HEAP_FREE_CRASH(502, "already freed")
    if (Port_HeapPoison()) memset(X, 0xA5, size - 8);   // PORT: the data between the tags (port/game_heap.h, B83)
    Port_TexMemFreed(X, size);   // PORT: Fast3D drops textures it cached from this memory (port/tex_cache.h)
    free_update_mem_mon(block);
    gMemMonitor.flag = true;
}

// Size of an allocation from N64HeapAlloc (whole block, tags included).
u32 GetAllocSize(void *X) {
    return get_heap_size((HeapBlock *)X - 1) & ~HEAP_USED;
}

// Getters for the totals in gMemMonitor.
u32 Ofunc_get_MemFreeMax() { return gMemMonitor.memFreeMax; }
u32 get_memUsed() { return gMemMonitor.memUsed; }
u32 get_MemFree() { return gMemMonitor.memFree; }
u32 Ofunc_get_objCount() { return gMemMonitor.obj_count; }
u32 Ofunc_get_obj_count_2() { return gMemMonitor.obj_count_2; }
u32 get_obj_free() { return gMemMonitor.obj_free; }

// Size of the biggest free block (recounted only after the heap changed).
u32 get_memFree_2() {
    if (gMemMonitor.flag) {
        u32 largest = 0;
        for (HeapBlock *block = (HeapBlock *)gMemMonitor.memRegionNext; block;
             block = (HeapBlock *)Heap_GetNext(block)) {
            u32 blockSize = get_heap_size(block) & ~HEAP_USED;
            if (largest < blockSize) largest = blockSize;
        }
        gMemMonitor.memFree_2 = largest;
        gMemMonitor.flag = false;
    }
    return gMemMonitor.memFree_2;
}

// Lists all blocks (debug build only; empty in the retail game).
void print_mem_allocated(memPrint *printFunc, u16 *buff) {}

// Mark free block <block> as used for <blockSize> bytes; the rest becomes a new free block.
void malloc_update_mem_mon(HeapBlock *block, u32 blockSize) {
    u32 size = blockSize;   // (a copy: needed for the ROM's register choice)
    u32 leftover = (get_heap_size(block) & ~HEAP_USED) - size;
    void *rest = (u8 *)block + size;
    if (leftover != 0) {
        Heap_SetSizeAndTag(block, size | HEAP_USED);
        Heap_RemoveFromFreeList(block);
        gMemMonitor.obj_count_2++;
        gMemMonitor.obj_free--;
        Heap_SetSizeAndTag(rest, leftover);
        Heap_AddToFreeList(rest);
        gMemMonitor.obj_count++;
        gMemMonitor.obj_free++;
    }
    else {
        Heap_SetSizeAndTag(block, size | HEAP_USED);
        Heap_RemoveFromFreeList(block);
        gMemMonitor.obj_count_2++;
        gMemMonitor.obj_free--;
    }
    gMemMonitor.memUsed += size;
    gMemMonitor.memFree -= size;
}

// Mark used block <block> as free, merged with the free blocks next to it.
void free_update_mem_mon(HeapBlock *block) {
    u32 size = get_heap_size(block) & ~HEAP_USED;
    u32 mergedSize = size;
    // first: the end tag of the block before (register pin: the ROM keeps prev in $s1)
    HeapBlock *prev IN_REG("$17") = (HeapBlock *)((u8 *)block - 4);
    u32 prevUsed = get_heap_size(prev) & HEAP_USED;
    u32 prevSize = get_heap_size(prev) & ~HEAP_USED;
    HeapBlock *next = (HeapBlock *)((u8 *)block + size);
    u32 nextUsed = get_heap_size(next) & HEAP_USED;
    u32 nextSize = get_heap_size(next) & ~HEAP_USED;
    prev = (HeapBlock *)((u8 *)block - prevSize);

    if (!prevUsed) {
        Heap_RemoveFromFreeList(prev);
        block = prev;
        mergedSize = size + prevSize;
        gMemMonitor.obj_count--;
        gMemMonitor.obj_free--;
    }
    if (!nextUsed) {
        Heap_RemoveFromFreeList(next);
        mergedSize += nextSize;
        gMemMonitor.obj_count--;
        gMemMonitor.obj_free--;
    }
    Heap_SetSizeAndTag(block, mergedSize);
    Heap_AddToFreeList(block);
    gMemMonitor.obj_count_2--;
    gMemMonitor.obj_free++;
    gMemMonitor.memUsed -= size;
    gMemMonitor.memFree += size;
}

// Write both size tags of a block.
void Heap_SetSizeAndTag(void *block, u32 tag) {
    Heap_SetSize(block, tag);
    Heap_SetEndTag(block, tag);
}

// Put a free block at the front of the free list.
void Heap_AddToFreeList(void *block) {
    HeapFreeBlock *first = (HeapFreeBlock *)gMemMonitor.memRegionNext;
    Heap_SetPrev(block, NULL);
    Heap_SetNext(block, first);
    if (first) Heap_SetPrev(first, block);
    else gMemMonitor.memRegionMaxCurr = block;
    gMemMonitor.memRegionNext = block;
}

// Take a block out of the free list.
void Heap_RemoveFromFreeList(void *block) {
    HeapFreeBlock *prev = Heap_GetPrev(block);
    HeapFreeBlock *next = Heap_GetNext(block);
    if (prev) Heap_SetNext(prev, next);
    else gMemMonitor.memRegionNext = next;
    if (next) Heap_SetPrev(next, prev);
    else gMemMonitor.memRegionMaxCurr = prev;
}

// Write the start tag.
void Heap_SetSize(void *block, u32 tag) { ((HeapFreeBlock *)block)->size = tag; }

// Write the end tag (the last 4 bytes of the block).
void Heap_SetEndTag(void *block, u32 tag) {
    *(u32 *)((tag & ~HEAP_USED) + (uintptr_t)block - 4) = tag;   // PORT: uintptr_t (was a 32-bit cast of a pointer)
}

// Read the start tag.
u32 get_heap_size(HeapBlock *block) { return block->size; }

// Read the end tag.
u32 Heap_GetEndTag(HeapBlock *block) {
    block = (HeapBlock *)((u8 *)block + ((block->size & ~HEAP_USED) - 4));
    return block->size;
}

// Free-list links.
void Heap_SetPrev(void *block, void *prev) { ((HeapFreeBlock *)block)->prev = (HeapFreeBlock *)prev; }
void Heap_SetNext(void *block, void *next) { ((HeapFreeBlock *)block)->next = (HeapFreeBlock *)next; }
HeapFreeBlock *Heap_GetPrev(void *block) { return ((HeapFreeBlock *)block)->prev; }
HeapFreeBlock *Heap_GetNext(void *block) { return ((HeapFreeBlock *)block)->next; }

// Size of the biggest free block (always recounted).
u32 Heap_LargestFree() {
    u32 largest = 0;
    for (HeapFreeBlock *block = (HeapFreeBlock *)gMemMonitor.memRegionNext; block;
         block = Heap_GetNext(block)) {
        u32 blockSize = get_heap_size((HeapBlock *)block) & ~HEAP_USED;
        if (largest < blockSize) largest = blockSize;
    }
    return largest;
}

// Called if SN's own library ever tries to free memory (it shouldn't).
void ofunc_LISBN_called_free() { CRASH("heap.cpp", "LIBSN called free?"); }

// new and delete use the heap.
// PORT: not on PC. These replaced the global operator new/delete for the whole program. On the N64 the game
// was the whole program; on PC that would also capture the C++ runtime's and libultraship's allocations,
// including those made before main(), when this heap doesn't exist yet (the first build crashed at start-up).
// Game objects made with `new` now come from the system allocator; HALLOC/HFREE still use this heap.
// TODO(A4): decide whether HALLOC/HFREE also move to the system allocator, and check that nothing frees with
// HFREE what `new` allocated (or the reverse), which the shared heap allowed on the N64.
#if 0
void *operator new(size_t size) { return HALLOC(size, 1139); }
void operator delete(void *X) { HFREE(X, 1150); }
#endif
