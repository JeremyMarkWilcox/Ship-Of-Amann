// PORT: libultra functions and variables the game uses that libultraship's headers don't declare.
// Written from how the game calls them (threads, the TV type and VI modes, Controller Pak queries
// and files, the RSP). The definitions come in T7 (stubs) and later stages (A4: threads, VI and
// controllers; the Controller Pak with saves). C linkage, like libultraship's own libultra calls.

#pragma once

#include "libultraship/libultra/controller.h"
#include "libultraship/libultra/message.h"
#include "libultraship/libultra/pfs.h"
#include "libultraship/libultra/thread.h"
#include "libultraship/libultra/vi.h"

#ifdef __cplusplus
extern "C" {
#endif

// The console: its TV type (OS_TV_NTSC / OS_TV_PAL / OS_TV_MPAL), memory size, start-up.
extern s32 osTvType;
u32 osGetMemSize(void);
void osInitialize(void);
void osUnmapTLBAll(void);

// libultra's table of video modes, indexed by OS_VI_* (the game copies one and adjusts it).
extern OSViMode osViModeTable[];

// Threads.
void osCreateThread(OSThread* thread, OSId id, void (*entry)(void*), void* arg, void* sp, OSPri priority);
void osStartThread(OSThread* thread);
void osSetThreadPri(OSThread* thread, OSPri priority);

// The RSP: ask the running task to yield.
void osSpTaskYield(void);

// The address the RCP sees for a CPU address (libultraship defines it, src/libultraship/libultra/os_vm.cpp).
uintptr_t osVirtualToPhysical(void* addr);

// Controllers: how many to read, and asking which are plugged in.
s32 osContSetCh(u8 count);
s32 osContStartQuery(OSMesgQueue* mq);
void osContGetQuery(OSContStatus* status);

// The Controller Pak's file system.
s32 osPfsInitPak(OSMesgQueue* mq, OSPfs* pfs, int channel);
s32 osPfsIsPlug(OSMesgQueue* mq, u8* pattern);
s32 osPfsRepairId(OSPfs* pfs);
s32 osPfsFreeBlocks(OSPfs* pfs, s32* bytesNotUsed);
s32 osPfsFileState(OSPfs* pfs, s32 fileNo, OSPfsState* state);
s32 osPfsFindFile(OSPfs* pfs, u16 companyCode, u32 gameCode, u8* gameName, u8* extName, s32* fileNo);
s32 osPfsAllocateFile(OSPfs* pfs, u16 companyCode, u32 gameCode, u8* gameName, u8* extName, int length,
                      s32* fileNo);
s32 osPfsDeleteFile(OSPfs* pfs, u16 companyCode, u32 gameCode, u8* gameName, u8* extName);
s32 osPfsReadWriteFile(OSPfs* pfs, s32 fileNo, u8 flag, int offset, int size, u8* data);

#ifdef __cplusplus
}

// Messages. libultraship's OSMesg is a union (data8/data16/data32/ptr); on the N64 it was a void*,
// and the game sends pointers and small integers stored in that pointer. So every message goes
// through .ptr: MesgPtr(p) for pointers (and NULL), MesgInt(n) for integers (through uintptr_t,
// never u32); receivers read (T*)msg.ptr or (uintptr_t)msg.ptr. (libultraship's OS_MESG_PTR uses a
// C99 compound literal, which MSVC rejects in C++.)
inline OSMesg MesgPtr(const void* p) {
    OSMesg m{};
    m.ptr = (void*)p;
    return m;
}
inline OSMesg MesgInt(uintptr_t n) {
    return MesgPtr((const void*)n);
}
#endif
