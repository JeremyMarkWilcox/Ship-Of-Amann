// =============================================================================
// Engine: the crash screen
//
// When the game crashes (a CPU exception, or a deliberate "manual crash"),
// the crash thread (see Crash::InitProc) calls crash_handler. It stops the
// graphics chip, sets up its own small 400x300 16-bit screen and writes what
// went wrong on it with a built-in 8x8 font:
//   - the game's version ("CRASH - 02.16a-LOT-CHECK RELEASE")
//   - which thread crashed, where (pc), where it was called from (ra) and why
//     (the CPU's cause register, shown as a number in the retail game)
//   - the last text the game printed (gGlobals.text)
// Then it stops forever. The debug build had more pages (heap walk, stack
// dump) that were left out of the retail game.
//
// Used by: the crash thread (Crash::InitProc / CrashProc).
//
// ROM: 0x59A0-0x5FE0 (Rev 1)
// Data: the cause table (CauseStrings) lives in the game's .data, which
//   build_rom.sh can't place for our files yet. It is only declared here; its
//   definition waits in src/pending_globals/crashInfo.cpp.
// =============================================================================
// BUILD: crash 59a0   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "engine/crash.h"
#include "globals.h"
#include "include_rom.h"
#include "lib/stringN64.h"
#include "port/os_internal.h" // PORT: was the SDK's PR/os_internal.h

#define CRASH_WIDTH  400
#define CRASH_HEIGHT 300

// One line of the cause table: if (cause & mask) == value, the cause is "name".
struct CauseString {
    u32 mask;
    u32 value;
    char* name;
};
extern CauseString CauseStrings[];   // ends with mask 0

// Fill the whole crash screen with one colour.
void Crash_SetFrame(CrashBuff* screen, u16 color) {
    u16* pixels = (*screen)[0];
    for (u16 y = 0; y < CRASH_HEIGHT; y++) {
        for (u16 x = 0; x < CRASH_WIDTH; x++) {
            pixels[y * CRASH_WIDTH + x] = color;
        }
    }
}

// X position that centres a text on the screen (8 pixels per letter).
u16 crash_strlen(char* text) {
    int length = strlen(text);
    return (CRASH_WIDTH / 2 - (length / 2) * 8) & ~7;
}

// Write the crash report: version, thread, pc, ra, cause and the last game text.
void crash_text(CrashSub* crash, CrashBuff* screen) {
    char line[128];
    u16 pos;   // first the x of a centred title, later the y of the last two lines

    OSThread* thread = __osGetCurrFaultedThread();
    Crash_SetFrame(screen, 0x843);   // dark blue
    sprintf(line, "CRASH - 02.16a-LOT-CHECK RELEASE");
    pos = crash_strlen(line);
    crash_print(screen, line, pos, 20, 0xFF, 0xFF, 0);
    if (crash->IsManualCrash) {
        sprintf(line, "Manual Crash");
        crash_print(screen, line, crash_strlen(line), 29, 0xFF, 0xFF, 0);
        pos = 47;
    } else {
        crash_print(screen, "Thread:", 20, 38, 0xFF, 0xFF, 0);
        sprintf(line, "%ld", thread->id);
        crash_print(screen, line, 30, 47, 0, 0xFF, 0);
        crash_print(screen, "Position:", 20, 65, 0xFF, 0xFF, 0);
        sprintf(line, "%08x", thread->context.pc);
        crash_print(screen, line, 30, 74, 0, 0xFF, 0);
        crash_print(screen, "Return:", 20, 92, 0xFF, 0xFF, 0);
        sprintf(line, "%08x", (u32)thread->context.ra);
        crash_print(screen, line, 30, 101, 0, 0xFF, 0);
        crash_print(screen, "Cause:", 20, 119, 0xFF, 0xFF, 0);
        for (CauseString* cause = CauseStrings; cause->mask != 0; cause++) {
            if ((thread->context.cause & cause->mask) == cause->value)
                sprintf(line, "%s", cause->name);
        }
        crash_print(screen, line, 30, 128, 0, 0xFF, 0);
        pos = 146;
    }
    crash_print(screen, "Last gGlobals.text:", 20, pos, 0xFF, 0xFF, 0);
    crash_print(screen, gGlobals.text, 30, pos + 9, 0, 0xFF, 0);
}

// Width of a text in pixels (8 per letter).
u16 strlenX8(char* text) {
    return strlen(text) * 8;
}

// The crash thread's handler: set up a plain screen, show the report, stop.
void crash_handler(CrashSub* crash) {
    // (The padding copies the game's compiler, which gives every local struct or
    // array its own stack slot of a multiple of 64 bytes; GCC 2.95.2 packs them.)
    OSViMode mode;
    char slotPadding1[128 - sizeof(OSViMode)];
    OSContStatus status[MAXCONTROLLERS];
    char slotPadding2[64 - sizeof(OSContStatus) * MAXCONTROLLERS];
    OSMesgQueue queue;
    char slotPadding3[64 - sizeof(OSMesgQueue)];
    u8 controllers;
    OSMesg message;

    osSpTaskYield();
    while (osAfterPreNMI()) {}
    if (osTvType == OS_TV_MPAL) COPY(&mode, &osViModeTable[OS_VI_MPAL_LAN1]);
    else if (osTvType == OS_TV_PAL) COPY(&mode, &osViModeTable[OS_VI_PAL_LAN1]);
    else COPY(&mode, &osViModeTable[OS_VI_NTSC_LAN1]);
    // 400 pixels wide instead of 320
    mode.comRegs.width = CRASH_WIDTH;
    mode.comRegs.xScale = 0x280;
    mode.fldRegs[0].origin = CRASH_WIDTH * 2;
    mode.fldRegs[0].yScale = 0x50A;
    osCreateViManager(OS_PRIORITY_VIMGR);
    osViSetMode(&mode);
    osViSetSpecialFeatures(OS_VI_DITHER_FILTER_ON | OS_VI_GAMMA_OFF);
    osCreateMesgQueue(&queue, &message, 1);
    osSetEventMesg(OS_EVENT_SI, &queue, (OSMesg)1);
    osContSetCh(1);
    osContInit(&queue, &controllers, status);
    // The crash screen sits just after the game's memory, on a 64-byte boundary.
    CrashBuff* screen = (CrashBuff*)(((u32)crash_framebuffer & ~0x3F) + 0x40);
    crash_text(crash, screen);
    osWritebackDCacheAll();
    osViSwapBuffer(screen);
    while (true) {}
}

// Write a text at (x, y) in the colour (r, g, b). '\n' starts a new line, and
// long lines wrap at x = 370.
void crash_print(CrashBuff* screen, char* text, u16 x, u16 y, u8 r, u8 g, u8 b) {
    int pixel, font;   // (declared first: this gives the ROM's register choice)
    u16 posX = x;
    u16 posY = y;
    bool going = true;
    s32 count = 0;
    u8 row, bit;
    do {
        s8 c = text[count];   // signed: the ROM loads it with lb
        if (c == '\n') {
            posY += 10;
            posX = x;
            count++;
        } else if (c != '\0') {
            if (posX >= 370) {
                posY += 10;
                posX = x;
            }
            font = (s8)(c - ' ') * 8;
            pixel = posY * CRASH_WIDTH + posX;
            for (row = 0; row < 8; row++) {
                for (bit = 0; bit < 8; bit++) {
                    // (8 - bit: the font's left column is never drawn; a bug in the original)
                    if ((gCrashFont[0][font] >> (8 - bit)) & 1)
                        (*screen)[0][pixel + bit] = GPACK_RGBA5551(r, g, b, 1);
                }
                pixel += CRASH_WIDTH;
                font++;
            }
            posX += 8;
            count++;
        } else {
            going = false;
        }
    } while (going);
}
