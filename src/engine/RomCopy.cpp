// =============================================================================
// Engine: copying data from the cartridge (ROM) to RAM
//
// A small thread does the DMA copies. RomCopy::Copy puts a request (where
// from, where to, how much) in one of 8 slots and wakes the thread. With
// type 1 it waits until the copy is done and frees the slot; with type 0 it
// returns at once, and the caller later waits with RomCopy::Cancel.
//
// Used by: everything that loads data from the ROM (Borg files, databases).
//
// ROM: 0x938A0-0x93D70 (Rev 1; splat name romcopy)
// =============================================================================
// BUILD: romcopy 938a0   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "engine/romcopy.h"
#include "engine/heapN64.h"
#include "port/rom.h"   // PORT: copies come from the ROM image

#define FILENAME "./src/romcopy.cpp"
#define ROMCOPY_STACK 584
#define ROMCOPY_SLOTS 8

// The game's compiler gave every local array or struct a 64-byte stack slot.
// GCC 2.95.2 doesn't, so each one is followed by padding up to 64 bytes.
// PORT: a matching aid (reserved the rest of the 64-byte stack slot the game's compiler gave a
// local); a no-op on PC, like STACK_PAD. (With 8-byte pointers the size went negative.)
#define SLOT_PAD(var)

RomcopyManageStruct romcopyManage;   // in the data block (not split yet)  // PORT: was extern (N64 data block). zero in the ROM too (0xE5170)

// Start the copy thread.
// PORT: on PC there is no thread: Copy reads the ROM image at once (see below). Init still reserves the
// thread's stack, so the game's memory use stays the same; nothing runs on it.
void RomCopy::Init(u8 pri, u8 id) {
    romcopyManage.stack = HALLOC(ROMCOPY_STACK, 121);
    // (N64: osCreateThread(&romcopyManage.Thread, id, proc, NULL, (u8 *)romcopyManage.stack + ROMCOPY_STACK, pri);
    //       osStartThread(&romcopyManage.Thread);)
}

// The copy thread: do each request's DMA, then tell the requester.
void RomCopy::proc(void *arg) {
    OSMesgQueue dmaDone;
    SLOT_PAD(dmaDone);
    OSIoMesg io;
    SLOT_PAD(io);
    OSMesg dmaDoneMsg;
    u32 index;
    OSMesg rawMsg;   // PORT: received here (an OSMesg is 8 bytes, index 4), then index = its .ptr
    InitQueue();
    osCreateMesgQueue(&dmaDone, &dmaDoneMsg, 1);
    while (true) {
        osRecvMesg(&romcopyManage.mesgQ0x1c0, &rawMsg, OS_MESG_BLOCK);   // PORT: OSMesg through .ptr (libultraship's OSMesg is a union)
        index = (u32)(uintptr_t)rawMsg.ptr;
        romcopy_struct *entry = &romcopyManage.dmaStructs[(u8)index];
        osInvalDCache(entry->VAddr, entry->bytes);
        osPiStartDma(&io, OS_MESG_PRI_NORMAL, OS_READ, entry->devAddr, entry->VAddr, entry->bytes, &dmaDone);
        osRecvMesg(&dmaDone, NULL, OS_MESG_BLOCK);
        osSendMesg(&entry->msgQ, MesgPtr(NULL), OS_MESG_BLOCK);   // PORT: OSMesg through .ptr (libultraship's OSMesg is a union)
    }
}

// Set up the request queue and the 8 request slots.
void RomCopy::InitQueue() {
    romcopyManage.mesgPointer = (OSMesg *)HALLOC(ROMCOPY_SLOTS * sizeof(OSMesg), 176);
    osCreateMesgQueue(&romcopyManage.mesgQ0x1c0, romcopyManage.mesgPointer, ROMCOPY_SLOTS);
    osCreateMesgQueue(&romcopyManage.mesgQ0x1dc, &romcopyManage.mesg0x1d8, 1);
    ALLOCS(romcopyManage.dmaStructs, ROMCOPY_SLOTS * sizeof(romcopy_struct), 182);
    ALLOCS(romcopyManage.dmaIndicies, ROMCOPY_SLOTS, 184);
    for (u32 i = 0; i < ROMCOPY_SLOTS; i++) {
        osCreateMesgQueue(&romcopyManage.dmaStructs[i].msgQ, &romcopyManage.dmaStructs[i].msg, 1);
        romcopyManage.dmaIndicies[i] = i;   // the list of free slots
    }
    romcopyManage.flag = 0;   // slots in use
}

// Copy <len> bytes from ROM address <source> to <dest> (dest aligned to 8,
// source and len to 2). type 1: wait for it; type 0: return the slot number
// at once (wait later with Cancel). cpp/line are for the debug build's errors.
u8 RomCopy::Copy(void *dest, void *source, u32 len, u32 type, const char* cpp, u32 line) {
    // PORT: on PC the copy happens here and now, from the ROM image, whatever the type: there is no DMA to
    // wait for. `source` is a ROM offset (port/rom_offsets.h); a cartridge address (0xB0000000 + offset, as
    // the N64 used) is accepted too. Type 0 returns slot 0, and Cancel then finds the copy done.
    // `dest` may be anywhere (the N64's DMA wanted a multiple of 8, and a buffer on the stack is only that when the
    // compiler happens to put it there: a game built by another compiler stopped here at its start).
    if (((uintptr_t)source & 1) || (len & 1)) {
        CRASH("u32 RomCopy( u32 pDest,u32 pSrc,u32 len,u32 type)", "not aligned");
    }
    else if (type > 1) {
        CRASH("u32 RomCopy( u32 pDest,u32 pSrc,u32 len,u32 type)", "type unrecognized");
    }
    uintptr_t offset = (uintptr_t)source;
    if (offset >= 0x10000000) offset &= 0x0FFFFFFF;
    if (!Rom::Read(dest, offset, len)) {
        static char message[160];
        snprintf(message, sizeof message, "ROM read out of range: offset 0x%X, %u bytes\n%s line %u", (u32)offset,
                 len, cpp ? cpp : "", line);
        CRASH("RomCopy", message);
    }
    return 0;
}

// Finish a type-0 copy in slot <index> and free the slot. wait 1: wait for
// the copy; otherwise return false if it isn't done yet.
u8 RomCopy::Cancel(u8 index, u32 wait) {
    return true;   // PORT: every copy is already done on PC (see Copy)
}
