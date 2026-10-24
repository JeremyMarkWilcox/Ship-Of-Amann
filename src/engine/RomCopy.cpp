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

#define FILENAME "./src/romcopy.cpp"
#define ROMCOPY_STACK 584
#define ROMCOPY_SLOTS 8

// The game's compiler gave every local array or struct a 64-byte stack slot.
// GCC 2.95.2 doesn't, so each one is followed by padding up to 64 bytes.
// PORT: a matching aid (reserved the rest of the 64-byte stack slot the game's compiler gave a
// local); a no-op on PC, like STACK_PAD. (With 8-byte pointers the size went negative.)
#define SLOT_PAD(var)

RomcopyManageStruct romcopyManage;   // in the data block (not split yet)  // PORT: was extern (N64 data block). TODO(A3): initial values from ROM 0xE5170

// Start the copy thread.
void RomCopy::Init(u8 pri, u8 id) {
    romcopyManage.stack = HALLOC(ROMCOPY_STACK, 121);
    osCreateThread(&romcopyManage.Thread, id, proc, NULL, (u8 *)romcopyManage.stack + ROMCOPY_STACK, pri);
    osStartThread(&romcopyManage.Thread);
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
    osSendMesg(&romcopyManage.mesgQ0x1dc, MesgPtr(NULL), OS_MESG_BLOCK);   // PORT: OSMesg through .ptr (libultraship's OSMesg is a union)
    if (((uintptr_t)dest & 7) || ((uintptr_t)source & 1) || (len & 1)) {   // PORT: uintptr_t (was a 32-bit cast of a pointer)
        CRASH("u32 RomCopy( u32 pDest,u32 pSrc,u32 len,u32 type)", "not aligned");
    }
    else if (type > 1) {
        CRASH("u32 RomCopy( u32 pDest,u32 pSrc,u32 len,u32 type)", "type unrecognized");
    }

    u8 slot = romcopyManage.dmaIndicies[romcopyManage.flag];
    romcopyManage.flag++;
    romcopy_struct *entry = &romcopyManage.dmaStructs[slot];
    entry->VAddr = dest;
    entry->devAddr = (uintptr_t)source;   // PORT: uintptr_t, like osPiStartDma's devAddr (was u32)
    entry->bytes = len;
    if (osSendMesg(&romcopyManage.mesgQ0x1c0, MesgInt(slot), OS_MESG_NOBLOCK))   // PORT: OSMesg through .ptr (was (OSMesg)(u32)slot)
        CRASH("u32 RomCopy( u32 pDest_,u32 pSrc_, u32 len_, u32 type_)", "Request Queue is full!");
    osRecvMesg(&romcopyManage.mesgQ0x1dc, NULL, OS_MESG_BLOCK);
    if (type == 1) {
        osRecvMesg(&entry->msgQ, NULL, OS_MESG_BLOCK);
        osSendMesg(&romcopyManage.mesgQ0x1dc, MesgPtr(NULL), OS_MESG_BLOCK);   // PORT: OSMesg through .ptr (libultraship's OSMesg is a union)
        romcopyManage.flag--;
        romcopyManage.dmaIndicies[romcopyManage.flag] = slot;   // free the slot
        osRecvMesg(&romcopyManage.mesgQ0x1dc, NULL, OS_MESG_BLOCK);
    }
    return slot;
}

// Finish a type-0 copy in slot <index> and free the slot. wait 1: wait for
// the copy; otherwise return false if it isn't done yet.
u8 RomCopy::Cancel(u8 index, u32 wait) {
    if (wait == 1) {
        osRecvMesg(&romcopyManage.dmaStructs[index].msgQ, NULL, OS_MESG_BLOCK);
        osSendMesg(&romcopyManage.mesgQ0x1dc, MesgPtr(NULL), OS_MESG_BLOCK);   // PORT: OSMesg through .ptr (libultraship's OSMesg is a union)
        romcopyManage.flag--;
        romcopyManage.dmaIndicies[romcopyManage.flag] = index;   // free the slot
        osRecvMesg(&romcopyManage.mesgQ0x1dc, NULL, OS_MESG_BLOCK);
        return true;
    }
    if (osRecvMesg(&romcopyManage.dmaStructs[index].msgQ, NULL, OS_MESG_NOBLOCK) == 0) {
        osSendMesg(&romcopyManage.mesgQ0x1dc, MesgPtr(NULL), OS_MESG_BLOCK);   // PORT: OSMesg through .ptr (libultraship's OSMesg is a union)
        romcopyManage.flag--;
        romcopyManage.dmaIndicies[romcopyManage.flag] = index;
        osRecvMesg(&romcopyManage.mesgQ0x1dc, NULL, OS_MESG_BLOCK);
        return true;
    }
    return false;
}
