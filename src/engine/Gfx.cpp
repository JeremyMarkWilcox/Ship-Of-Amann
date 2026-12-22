// =============================================================================
// Engine: graphics (display lists, frame buffers, video modes)
//
// gGfxManager owns the two display lists and frame buffers (one is drawn while
// the other is shown), the RSP task sent to the scheduler each frame, the
// video mode (320x240 or, with the Expansion Pak, 512x240 / 32-bit colour)
// and a small debug font. This file:
//   - sets up graphics and video modes (initGfx, SetGfxMode, video_settings)
//   - starts and ends each frame's display list and builds its RSP task
//   - copies the last frame (pause background, save game picture)
//   - draws debug rectangles and text, and the debug system monitor bars
//
// Used by: the app loop (appProc), menus, the save screen.
//
// ROM: 0x60C0-0x90B0 (Rev 1; splat name gfx, the first part of it)
// BUILD: gfx 60c0
// =============================================================================

#include "port/mouse_menu.h"   // PORT (U45)
#include "include_rom.h"
#include "globals.h"
#include "engine/graphics.h"
#include "engine/memcheck.h"
#include "engine/crash.h"
#include "engine/heapN64.h"
#include "port/sched.h" // PORT: was <PR/sched.h>
#include "port/ucode.h" // PORT: was <PR/ucode.h>
#include "port/gfx_readback.h" // PORT: the last frame comes from Fast3D (A5 G6)
#include "port/rom_records.h"  // PORT: Port_Swap16Array, Port_Swap32
#include "port/port_log.h"     // PORT: Port_Log
#include "port/tex_cache.h"    // PORT: the pictures written here change texture memory
#include <cstring>
#include <vector>
#include "port/picture.h"   // PORT (stage H): the picture's shape
#include "port/draw_distance.h"   // PORT (N1): the display list's size
#include "port/held_frame.h"   // PORT (U39): where StartDisplay ends

#define FILENAME "./src/gfx.cpp"

gfxManager gGfxManager;   // in the data block (not split yet)  // PORT: was extern (N64 data block). zero in the ROM too (0xD8AC8)

// PORT: gDPScisFillRectangle (a fill rectangle clamped to the screen's top-left) is libultraship's
// (the game's own copy, the same encoding, is gone)

// A 32-bit fill colour from r, g, b, a.
#define gDPSetFillColorRGBA32(pkt, r, g, b, a) \
    gDPSetFillColor(pkt, ((r) << 24) | ((g) << 16) | ((b) << 8) | (a))
#define PORT_FILL_RGBA5551 true   // PORT (A5 G7): fill colours are always packed RGBA5551 (see SomeOtherInit)

// Set up graphics: buffers, display lists, the video mode and the debug font.
void Graphics::initGfx(OSSched *sched) {
    u32 listSize = 0x3200 * sizeof(Gfx);
    if (gMemCheckStruct.RamSize > 0x400000) listSize = 0x6400 * sizeof(Gfx); // Expansion Pak: twice as big
    listSize = kPortGfxListCommands * sizeof(Gfx);   // PORT (N1): bigger on PC (DRAW DISTANCE draws more); App.cpp checks the same
    CLEAR(&gGfxManager);
    gGfxManager.sched = sched;
    gGfxManager.DepthBuffer = gMemCheckStruct.DepthBuffer;
    gGfxManager.FrameBuffers[0] = gMemCheckStruct.frameBuffers[0];
    gGfxManager.FrameBuffers[1] = gMemCheckStruct.frameBuffers[1];
    gGfxManager.GfxLists[0] = (Gfx *)HALLOC(listSize, 220);
    gGfxManager.GfxLists[1] = (Gfx *)HALLOC(listSize, 221);
    ALLOCS(gGfxManager.outputBuff, 0x400, 222);
    ALLOCS(gGfxManager.ouputbuffSize, 0xC00, 223);
    ALLOCS(gGfxManager.yieldData, 0x1000, 224);
    ALLOCS(gGfxManager.textfont, 4 * 8 * ASCIIRange, 228);
    ALLOCS(gGfxManager.whiteBlock, 8 * 8, 229);

    // the custom (high resolution) video mode starts as the TV's normal one
    if (osTvType == OS_TV_NTSC) COPY(&gGfxManager.osvimodeCustom, &osViModeTable[OS_VI_NTSC_LAN1]);
    else if (osTvType == OS_TV_MPAL) COPY(&gGfxManager.osvimodeCustom, &osViModeTable[OS_VI_MPAL_LAN1]);
    else if (osTvType == OS_TV_PAL) {
        COPY(&gGfxManager.osvimodeBuffer, &osViModeTable[OS_VI_PAL_LAN1]);
        gGfxManager.osvimodeBuffer.fldRegs[0].vStart = 0x280270;
        gGfxManager.osvimodeBuffer.fldRegs[0].yScale = 0x346;
        COPY(&gGfxManager.osvimodeCustom, &gGfxManager.osvimodeBuffer);
    }
    else CRASH("gfx.cpp, InitGfx()", "TV Type not supported");
    gGfxManager.osvimodeCustom.comRegs.width = 512;
    gGfxManager.osvimodeCustom.comRegs.xScale = 0x333;
    gGfxManager.osvimodeCustom.fldRegs[0].origin = 0x400;
    gGfxManager.dListSize = listSize;
    gGfxManager.taskMsgs[0].state = OS_SC_DONE_MSG;
    gGfxManager.taskMsgs[1].state = OS_SC_DONE_MSG;
    gGfxManager.ram_size = gMemCheckStruct.RamSize;
    gGfxManager.FramebufferSize[0] = gMemCheckStruct.frameBufferSize1;
    gGfxManager.FramebufferSize[1] = gMemCheckStruct.frameBufferSize0;

    // the debug font: 1 bit per pixel in the crash font, 4 bits here
    u32 pos = 0;
    for (u8 c = 0; c < ASCIIRange; c++) {
        u32 i = c * 8;   // the font byte of this character's row (one running index, as in the ROM)
        for (u8 row = 0; row < 8; i++, row++) {
            for (u8 x = 0; x < 8; x++) {
                u8 pixel = 0;
                if ((((u8*)gCrashFont)[i] >> (8 - x)) & 1) pixel = 0xF;
                if (x & 1) ((u8 *)gGfxManager.textfont)[pos++] |= pixel;
                else ((u8 *)gGfxManager.textfont)[pos] = pixel << 4;
            }
        }
    }
    N64memset(gGfxManager.whiteBlock, 0xFF, 8 * 8); // a white block
    SetGfxMode(res_colormode[0].Hres, res_colormode[0].Vres, res_colormode[0].colorDepth);
    gGlobals.scene.ResolutionSelect = 0;
    video_settings();
}

// Stop drawing: back to 320x240, black screen.
void Graphics::initGfx_2() {
    osSpTaskYield();
    SetGfxMode(SCREEN_WIDTH, SCREEN_HEIGHT, 16);
    video_settings();
    osViBlack(true);
    gGfxManager.taskTicks = 0xFF;
}

// Choose the video mode (used from the next frame on). Crashes on one the
// memory can't hold.
// (Three separate branches: GCC merges the 320x240 Expansion Pak stores into the
// 4 MB ones, as in the ROM.)
void Graphics::SetGfxMode(u16 hres, u16 vres, u8 depth) {
    if (gGfxManager.ram_size > 0x400000) { // Expansion Pak: 320x240 16/32-bit, or 512x240 16-bit
        if (hres == SCREEN_WIDTH && vres == SCREEN_HEIGHT && (depth == 16 || depth == 32)) {
            gGfxManager.Hres[0] = hres;
            gGfxManager.Vres[0] = vres;
            gGfxManager.colordepth[0] = depth;
        }
        else if (hres == SCREEN_WIDTH_HI && vres == SCREEN_HEIGHT && depth == 16) {
            gGfxManager.Hres[0] = hres;
            gGfxManager.Vres[0] = vres;
            gGfxManager.colordepth[0] = depth;
        }
        else CRASH("gfx.cpp, SetGfxMode()", "Expansion pak resolution not supported!");
    }
    else { // 4 MB: only 320x240 16-bit
        if (hres == SCREEN_WIDTH && vres == SCREEN_HEIGHT && depth == 16) {
            gGfxManager.Hres[0] = hres;
            gGfxManager.Vres[0] = vres;
            gGfxManager.colordepth[0] = depth;
        }
        else CRASH("gfx.cpp, SetGfxMode()", "Non expansion pak resolution not supported!");
    }
}

// Switch the TV to the chosen video mode, and set the viewport for it.
void Graphics::video_settings() {
    N64memset(gGfxManager.FrameBuffers[0], 0, gGfxManager.FramebufferSize[0] * 2);
    osViSwapBuffer(gGfxManager.FrameBuffers[0]);
    if (gGfxManager.Hres[0] == SCREEN_WIDTH) {
        if (gGfxManager.colordepth[0] == 16) {
            if (osTvType == OS_TV_NTSC) osViSetMode(&osViModeTable[OS_VI_NTSC_LAN1]);
            else if (osTvType == OS_TV_MPAL) osViSetMode(&osViModeTable[OS_VI_MPAL_LAN1]);
            else if (osTvType == OS_TV_PAL) osViSetMode(&gGfxManager.osvimodeBuffer);
        }
        else {
            if (osTvType == OS_TV_NTSC) osViSetMode(&osViModeTable[OS_VI_NTSC_LAN2]);
            else if (osTvType == OS_TV_MPAL) osViSetMode(&osViModeTable[OS_VI_MPAL_LAN2]);
            else if (osTvType == OS_TV_PAL) osViSetMode(&osViModeTable[OS_VI_PAL_LAN2]);
        }
    }
    else osViSetMode(&gGfxManager.osvimodeCustom);
    osViSetSpecialFeatures(OS_VI_GAMMA_OFF | OS_VI_DIVOT_OFF | OS_VI_DITHER_FILTER_ON);
    gGfxManager.viewport.vp.vscale[0] = gGfxManager.Hres[0] * 2;
    gGfxManager.viewport.vp.vscale[1] = gGfxManager.Vres[0] * 2;
    gGfxManager.viewport.vp.vscale[2] = G_MAXZ / 2;
    gGfxManager.viewport.vp.vscale[3] = 0;
    gGfxManager.viewport.vp.vtrans[0] = gGfxManager.Hres[0] * 2;
    gGfxManager.viewport.vp.vtrans[1] = gGfxManager.Vres[0] * 2;
    gGfxManager.viewport.vp.vtrans[2] = G_MAXZ / 2;
    gGfxManager.viewport.vp.vtrans[3] = 0;
    gGfxManager.Hres[1] = gGfxManager.Hres[0];
    gGfxManager.Vres[1] = gGfxManager.Vres[0];
    gGfxManager.colordepth[1] = gGfxManager.colordepth[0];
}

// Start this frame's display list: frame and depth buffers, scissor, viewport.
Gfx *Graphics::StartGfxList() {
    Gfx *g = gGfxManager.GfxLists[gGfxManager.bufferChoice];
    gGfxManager.dListStartTime = TIME_USEC;
    gGfxManager.unkTime1 = TIME_USEC;
    gSPSegment(g++, 0, 0);
    if (gGfxManager.colordepth[1] == 16) {
        gDPSetColorImage(g++, G_IM_FMT_RGBA, G_IM_SIZ_16b, gGfxManager.Hres[1],
                         gGfxManager.FrameBuffers[gGfxManager.bufferChoice]);
    }
    else {
        gDPSetColorImage(g++, G_IM_FMT_RGBA, G_IM_SIZ_32b, gGfxManager.Hres[1],
                         gGfxManager.FrameBuffers[gGfxManager.bufferChoice]);
    }
    gDPSetDepthImage(g++, gGfxManager.DepthBuffer);
    gDPSetScissor(g++, G_SC_NON_INTERLACE, 0, 0, gGfxManager.Hres[1], gGfxManager.Vres[1]);
    gSPClipRatio(g++, FRUSTRATIO_3);
    gSPViewport(g++, &gGfxManager.viewport);
    return g;
}

// Fill a rectangle (in 320x240 screen units) with a colour.
Gfx *Graphics::SomeOtherInit(Gfx *gfx, u16 x0, u16 y0, u16 x1, u16 y1, u8 r, u8 g, u8 b, u8 a) {
    float scaleX = gGfxManager.Hres[1] / 320.0f;
    float scaleY = gGfxManager.Vres[1] / 240.0f;
    s16 left = x0 * scaleX;
    s16 top = y0 * scaleY;
    s16 right = x1 * scaleX;
    s16 bottom = y1 * scaleY;
    gDPPipeSync(gfx++);
    gDPSetCycleType(gfx++, G_CYC_FILL);
    gDPSetRenderMode(gfx++, 0, 0);
    // PORT (A5 G7): Fast3D reads a fill colour as RGBA5551 whatever the frame's depth, so the 32-bit screen's
    // RGBA8888 colour (gDPSetFillColorRGBA32) would come out wrong (black as blue): pack it as for 16 bits.
    if (gGfxManager.colordepth[1] == 16 || PORT_FILL_RGBA5551) {
        gDPSetFillColor(gfx++, GPACK_RGBA5551(r, g, b, a) << 16 | GPACK_RGBA5551(r, g, b, a));
    }
    else {
        gDPSetFillColorRGBA32(gfx++, r, g, b, a);
    }
    // PORT (stage H2): a fill spanning the screen's width spans a wide window (port/picture.h)
    float extra = (x0 == 0 && x1 >= SCREEN_WIDTH) ? Port_PictureWideExtra() * scaleX : 0.0f;
    if (extra > 0.0f) {
        gDPFillWideRectangle(gfx++, (s32)(left - extra), top, (s32)(right + extra) - 1, bottom - 1);
        return gfx;
    }
    gDPScisFillRectangle(gfx++, left, top, right - 1, bottom - 1);
    return gfx;
}

// Fill a rectangle (in 320x240 screen units) with a 32-bit colour. Unused.
Gfx *Ofunc_rspcode(Gfx *gfx, u16 x0, u16 y0, u16 x1, u16 y1, u32 color) {
    float scaleX = gGfxManager.Hres[1] / 320.0f;
    float scaleY = gGfxManager.Vres[1] / 240.0f;
    s16 left = x0 * scaleX;
    s16 top = y0 * scaleY;
    s16 right = x1 * scaleX;
    s16 bottom = y1 * scaleY;
    gDPPipeSync(gfx++);
    gDPSetCycleType(gfx++, G_CYC_FILL);
    gDPSetRenderMode(gfx++, 0, 0);
    gDPSetFillColor(gfx++, color);
    gDPScisFillRectangle(gfx++, left, top, right - 1, bottom - 1);
    return gfx;
}

// Set the RDP up for fill rectangles.
Gfx *Graphics::SetToFill(Gfx *gfx) {
    gDPPipeSync(gfx++);
    gDPSetCycleType(gfx++, G_CYC_FILL);
    gDPSetRenderMode(gfx++, 0, 0);
    return gfx;
}

// Fill a rectangle (in 320x240 screen units) with a colour, after SetToFill.
Gfx *Graphics::DebugDrawRect(Gfx *gfx, u16 x0, u16 y0, u16 x1, u16 y1, u8 r, u8 g, u8 b, u8 a) {
    float scaleX = gGfxManager.Hres[1] / 320.0f;
    float scaleY = gGfxManager.Vres[1] / 240.0f;
    s16 left = x0 * scaleX;
    s16 top = y0 * scaleY;
    s16 right = x1 * scaleX;
    s16 bottom = y1 * scaleY;
    gDPPipeSync(gfx++);
    // PORT (A5 G7): Fast3D reads a fill colour as RGBA5551 whatever the frame's depth, so the 32-bit screen's
    // RGBA8888 colour (gDPSetFillColorRGBA32) would come out wrong (black as blue): pack it as for 16 bits.
    if (gGfxManager.colordepth[1] == 16 || PORT_FILL_RGBA5551) {
        gDPSetFillColor(gfx++, GPACK_RGBA5551(r, g, b, a) << 16 | GPACK_RGBA5551(r, g, b, a));
    }
    else {
        gDPSetFillColorRGBA32(gfx++, r, g, b, a);
    }
    gDPScisFillRectangle(gfx++, left, top, right - 1, bottom - 1);
    return gfx;
}

// Set the RDP up for 1-cycle drawing. Unused.
Gfx *Gfx_SetOneCycleMode(Gfx *gfx) {
    gDPPipeSync(gfx++);
    gDPSetCycleType(gfx++, G_CYC_1CYCLE);
    gDPSetRenderMode(gfx++, 0, 0x552078);
    return gfx;
}

// Clear the depth buffer in a rectangle (in 320x240 screen units).
Gfx *Graphics::StartDisplay(Gfx *g, u16 x0, u16 y0, u16 x1, u16 y1) {
    float scaleX = gGfxManager.Hres[1] / 320.0f;
    float scaleY = gGfxManager.Vres[1] / 240.0f;
    s16 left = x0 * scaleX;
    s16 top = y0 * scaleY;
    s16 right = x1 * scaleX;
    s16 bottom = y1 * scaleY;
    gDPPipeSync(g++);
    gDPSetCycleType(g++, G_CYC_FILL);
    gDPSetRenderMode(g++, 0, 0);
    gDPSetColorImage(g++, G_IM_FMT_RGBA, G_IM_SIZ_16b, gGfxManager.Hres[1], gGfxManager.DepthBuffer);
    gDPSetFillColor(g++, GPACK_ZDZ(G_MAXFBZ, 0) << 16 | GPACK_ZDZ(G_MAXFBZ, 0));
    gDPScisFillRectangle(g++, left, top, right - 1, bottom - 1);
    gDPPipeSync(g++);
    if (gGfxManager.colordepth[1] == 16) {
        gDPSetColorImage(g++, G_IM_FMT_RGBA, G_IM_SIZ_16b, gGfxManager.Hres[1],
                         gGfxManager.FrameBuffers[gGfxManager.bufferChoice]);
    }
    else {
        gDPSetColorImage(g++, G_IM_FMT_RGBA, G_IM_SIZ_32b, gGfxManager.Hres[1],
                         gGfxManager.FrameBuffers[gGfxManager.bufferChoice]);
    }
    gPortStartDisplayEnd = g;   // PORT (U39): a frame that draws nothing after this keeps the last picture
    return g;
}

// End this frame's display list: black borders over the TV's overscan.
Gfx *Graphics::EndList(Gfx *gfx) {
    gfx = borg8DlistInit(gfx, 5, gGfxManager.Hres[1], gGfxManager.Vres[1]);
    if (!Port_PictureIsWide()) {   // PORT (stage H): the N64's overscan borders only in 4:3 (bars in the middle of a wide window)
        gfx = DrawRectangle(gfx, 0, 0, 18, SCREEN_HEIGHT, COLOR_BLACK);
        gfx = DrawRectangle(gfx, 0, 0, SCREEN_WIDTH, 12, COLOR_BLACK);
        gfx = DrawRectangle(gfx, SCREEN_WIDTH - 18, 0, SCREEN_WIDTH, SCREEN_HEIGHT, COLOR_BLACK);
        gfx = DrawRectangle(gfx, 0, SCREEN_HEIGHT - 12, SCREEN_WIDTH, SCREEN_HEIGHT, COLOR_BLACK);
    }
    gDPFullSync(gfx++);
    gSPEndDisplayList(gfx++);
    Port_MouseFrameDone();   // PORT (U45, Q48): the frame's lists are drawn: the mouse's hover and click
    gGfxManager.unk0x19c = 0;
    osWritebackDCacheAll();
    return gfx;
}

// Can a frame be drawn now? Applies a new video mode once no task is running.
u8 Graphics::ResolutionCheck() {
    if (gGfxManager.Hres[0] != gGfxManager.Hres[1] || gGfxManager.Vres[0] != gGfxManager.Vres[1] ||
        gGfxManager.colordepth[0] != gGfxManager.colordepth[1]) {
        if (gGfxManager.taskTicks == 0) {
            video_settings();
            return true;
        }
        return false;
    }
    return gGfxManager.taskTicks < 2;
}

// Make the RSP task for this frame's display list (ending at <end>; <queue> hears
// when it's done), then switch buffers.
OSScTask *Graphics::CreateTask(Gfx *end, OSMesgQueue *queue) {
    OSScTask *task = &gGfxManager.tasks[gGfxManager.bufferChoice];
    gGfxManager.taskMsgs[gGfxManager.bufferChoice].task = task;
    task->list.t.type = M_GFXTASK;
    task->list.t.flags = 0;
    task->list.t.data_ptr = (u64 *)gGfxManager.GfxLists[gGfxManager.bufferChoice];
    task->list.t.data_size = (u8 *)end - (u8 *)gGfxManager.GfxLists[gGfxManager.bufferChoice];
    task->list.t.ucode_boot = (u64 *)rspbootTextStart;
    task->list.t.ucode_boot_size = (u8 *)rspbootTextEnd - (u8 *)rspbootTextStart;
    task->list.t.ucode = (u64 *)gspF3DEX2_fifoTextStart;
    task->list.t.ucode_size = SP_UCODE_SIZE;
    task->list.t.ucode_data = (u64 *)gspF3DEX2_fifoDataStart;
    task->list.t.ucode_data_size = SP_UCODE_DATA_SIZE;
    task->list.t.dram_stack = (u64 *)gGfxManager.outputBuff;
    task->list.t.dram_stack_size = SP_DRAM_STACK_SIZE8;
    task->flags = OS_SC_NEEDS_RDP | OS_SC_NEEDS_RSP | OS_SC_LAST_TASK | OS_SC_SWAPBUFFER;
    task->next = NULL;
    task->state = 0;
    task->msgQ = queue;
    task->list.t.output_buff = (u64 *)gGfxManager.yieldData;
    task->list.t.output_buff_size = (u64 *)((u8 *)gGfxManager.yieldData + 0x1000);
    task->list.t.yield_data_ptr = (u64 *)gGfxManager.ouputbuffSize;
    task->list.t.yield_data_size = 0xC00;
    task->msg = MesgPtr(&gGfxManager.taskMsgs[gGfxManager.bufferChoice]);   // PORT: OSMesg through .ptr (libultraship's OSMesg is a union)
    task->framebuffer = gGfxManager.FrameBuffers[gGfxManager.bufferChoice];
    Port_GfxTaskBuilt(gGfxManager.bufferChoice);   // PORT (Q62): whether this frame is of the world alone
    task->startTime = 0;
    task->totalTime = 0;
    gGfxManager.taskTicks++;
    gGfxManager.bufferChoice ^= 1;
    return task;
}

// A task is done: note how long it took.
void Graphics::getTaskTime(GtaskMsg *msg) {
gGfxManager.taskTime = OS_CYCLES_TO_USEC(msg->task->totalTime);
    gGfxManager.taskTicks--;
}

// Which buffer is being drawn (0 or 1).
u8 Graphics::GetBufferChoice() { return gGfxManager.bufferChoice; }

// a for buffer 0, b for buffer 1.
void *Graphics::pickBuffer(void *a, void *b) {
    if (gGfxManager.bufferChoice != 0) return b;
    return a;
}

// b for buffer 0, a for buffer 1.
void *Graphics::pickOtherBuffer(void *a, void *b) {
    if (gGfxManager.bufferChoice != 0) return a;
    return b;
}

// Frame buffer <i>.
void *Graphics::GetFrameBuffer(u8 i) { return gGfxManager.FrameBuffers[i]; }

// The depth buffer.
u16 *Graphics::GetDepthBuffer() { return gGfxManager.DepthBuffer; }

// Frame buffer sizes.
u32 Graphics::FramebufferSize0() { return gGfxManager.FramebufferSize[0]; }
u32 Graphics::FramebufferSize1() { return gGfxManager.FramebufferSize[1]; }

// The current video mode.
u16 Graphics::GetHRes() { return gGfxManager.Hres[1]; }
u16 Graphics::GetVRes() { return gGfxManager.Vres[1]; }
u32 Graphics::GetColorDepth() { return gGfxManager.colordepth[1]; }

// Copy the part (x, y)-(x2, y2) of the last frame into <dest>, scaled to
// width x height pixels of <depth> bits (32/16 colour, 8/4 grey). Used for the
// pause background and the save game picture. Grey pictures take 2 passes:
// the first finds the darkest and brightest grey, the second stretches the
// greys to the full range.
// PORT (A5 G6): on PC Fast3D draws into the GPU, not into the game's frame buffer, so the last frame drawn is read
// into that buffer first (PortReadLastFrame), in the game's pixel format, and the copy below runs as it was. The 32-
// and 16-bit pictures are then written in N64 byte order (the pause background and the load menu's picture are drawn
// as textures, which Fast3D reads big-endian; the save picture is stored on the pak as it is, A4 M7), and the texture
// cache is told their memory changed (port/tex_cache.h: the pause background is rewritten at each pause).
static void PortReadLastFrame(void* frame, u16 width, u16 height, u8 depth, u8 buffer) {
    std::vector<u16> pixels((size_t)width * height);
    // the frame buffer the game reads (A5 G8: the one it draws next, two frames back); black without a program that
    // draws (Linux, check mode)
    Port_GfxLastFrame(pixels.data(), width, height, buffer);
    size_t black = 0;
    for (u16 p : pixels) black += (p >> 1) == 0;
    Port_Log("read-back: frame buffer %d%s, %ux%u, %.1f%% black", Port_GfxLastRead(),   // (A5 G8: was always black)
             Port_GfxLastRead() == buffer ? "" : " (the other had an older frame)", width, height,   // (B132)
             pixels.empty() ? 0.0 : 100.0 * black / pixels.size());
    if (depth == 32) {
        u32* out = (u32*)frame;
        for (size_t i = 0; i < pixels.size(); i++) {   // RGBA5551 to the 32-bit frame buffer's RGBA8888
            u16 p = pixels[i];
            u32 r = (p >> 11) & 0x1F, g = (p >> 6) & 0x1F, b = (p >> 1) & 0x1F;
            out[i] = ((r << 3 | r >> 2) << 24) | ((g << 3 | g >> 2) << 16) | ((b << 3 | b >> 2) << 8) | 0xFF;
        }
    } else {
        memcpy(frame, pixels.data(), pixels.size() * sizeof(u16));
    }
}

void Graphics::getGfxLastFrame(void *dest, u16 width, u16 height, u8 depth, u16 x, u16 y, u16 x2, u16 y2) {
    u32 brightest = 0;
    u32 darkest = 0;
    if (dest == NULL || (depth != 32 && depth != 16 && depth != 8 && depth != 4))
        CRASH("gfx.cpp, GetGfxLastFrame()",
              "pDest_ == NULL || depth_ != 32 || depth_ != 16 || depth_ != 8 || depth_ != 4");
    void *frame = gGfxManager.FrameBuffers[gGfxManager.bufferChoice];
    u16 frameWidth = gGfxManager.Hres[1];
    u8 frameDepth = gGfxManager.colordepth[1];
    PortReadLastFrame(frame, frameWidth, gGfxManager.Vres[1], frameDepth, gGfxManager.bufferChoice);   // PORT (see above)
    u32 passes;
    if (depth == 8 || depth == 4) {
        passes = 2;
        brightest = 0;
        darkest = 0xFF;
    }
    else passes = 1;
    for (u8 pass = 0; pass < passes; pass++) {
        float srcY = y;
        float stepY = ((float)y2 - (float)y) / height;
        for (u32 j = 0; j < height; j++) {
            float srcX = x;
            float stepX = ((float)x2 - (float)x) / width;
            for (u32 i = 0; i < width; i++) {
                u8 grey;
                u16 pixel16;
                if (frameDepth == 32) {
                    u32 pixel = ((u32 *)frame)[(u32)srcY * frameWidth + (u32)srcX];
                    if (depth == 32) ((u32 *)dest)[j * width + i] = pixel | 0xFF;
                    else if (depth == 16)
                        ((u16 *)dest)[j * width + i] = ((pixel >> 27) << 11) | ((pixel >> 13) & 0x7C0) | ((pixel >> 10) & 0x3E) | 1;
                    else if (depth == 8) {
                        grey = (pixel >> 24) + (pixel >> 16) + (pixel >> 8);
                        grey /= 3;
                        // written this way to match the original: each grey case is written out
                        // in full (GCC merges the shared code); with gotos to one copy, two
                        // registers swap and brightest/darkest rank too low for $s3/$s0
                        if (pass == 0) {
                            if (brightest < grey) brightest = grey;
                            if (grey < darkest) darkest = grey;
                        }
                        else {
                            u8 value = (float)(s32)(grey - darkest) / (float)(s32)(brightest - darkest) * 255.0f;
                            ((u8 *)dest)[j * width + i] = value;
                        }
                    }
                    else {
                        grey = (pixel >> 24) + (pixel >> 16) + (pixel >> 8);
                        grey /= 3;
                        if (pass == 0) {
                            if (brightest < grey) brightest = grey;
                            if (grey < darkest) darkest = grey;
                        }
                        else {
                            grey = (float)(s32)(grey - darkest) / (float)(s32)(brightest - darkest) * 255.0f;
                            grey >>= 4;
                            // (the same 4-bit stores as in the 16-bit case below; GCC merges the
                            // copies of the shared code again)
                            if (i & 1) ((u8 *)dest)[j * (width >> 1) + (i >> 1)] |= grey;
                            else ((u8 *)dest)[j * (width >> 1) + (i >> 1)] = grey << 4;
                        }
                    }
                }
                else {
                    pixel16 = ((u16 *)frame)[(u32)srcY * frameWidth + (u32)srcX];
                    if (depth == 32)
                        ((u32 *)dest)[j * width + i] = ((pixel16 >> 11) << 27) | (((pixel16 >> 6) & 0x1F) << 19) | ((pixel16 << 10) & 0xF800) | 0xFF;
                    else if (depth == 16) ((u16 *)dest)[j * width + i] = pixel16 | 1;
                    else if (depth == 8) {
                        grey = (pixel16 >> 11) + ((pixel16 >> 6) & 0x1F) + ((pixel16 >> 1) & 0x1F);
                        grey /= 3;
                        if (pass == 0) {
                            if (brightest < grey) brightest = grey;
                            if (grey < darkest) darkest = grey;
                        }
                        else {
                            u8 value = (float)(s32)(grey - darkest) / (float)(s32)(brightest - darkest) * 31.0f;
                            ((u8 *)dest)[j * width + i] = value << 3;
                        }
                    }
                    else {
                        grey = (pixel16 >> 11) + ((pixel16 >> 6) & 0x1F) + ((pixel16 >> 1) & 0x1F);
                        grey /= 3;
                        if (pass == 0) {
                            if (brightest < grey) brightest = grey;
                            if (grey < darkest) darkest = grey;
                        }
                        else {
                            grey = (float)(s32)(grey - darkest) / (float)(s32)(brightest - darkest) * 31.0f;
                            grey >>= 1;
                            if (i & 1) {
                                ((u8 *)dest)[j * (width >> 1) + (i >> 1)] |= grey; // (4-bit: two pixels per byte)
                            }
                            else {
                                ((u8 *)dest)[j * (width >> 1) + (i >> 1)] = grey << 4;
                            }
                        }
                    }
                }
                srcX += stepX;
            }
            srcY += stepY;
        }
    }
    // PORT (see above): N64 byte order, and the texture cache told
    size_t count = (size_t)width * height;
    if (depth == 32) {
        for (size_t i = 0; i < count; i++) ((u32 *)dest)[i] = Port_Swap32(((u32 *)dest)[i]);
    } else if (depth == 16) {
        Port_Swap16Array((u16 *)dest, count);
    }
    Port_TexMemChanged(dest, depth == 4 ? count / 2 : count * (depth / 8));
}

// Copy the whole last frame into <dest> (see getGfxLastFrame).
void Graphics::passto_GetGfxLastFrame(void *dest, u16 width, u16 height, u8 depth) {
    getGfxLastFrame(dest, width, height, depth, 0, 0, gGfxManager.Hres[1], gGfxManager.Vres[1]);
}

// The RDP settings for drawing debug textures (DrawBlock, DrawText).
#define DEBUG_TEXTURE_MODE(gfx, filter, r, g, b, a)                 \
    gDPPipeSync(gfx++);                                             \
    gDPSetCycleType(gfx++, G_CYC_1CYCLE);                           \
    gDPPipelineMode(gfx++, G_PM_1PRIMITIVE);                        \
    gDPSetColorDither(gfx++, G_CD_MAGICSQ);                         \
    gDPSetTexturePersp(gfx++, G_TP_NONE);                           \
    gDPSetTextureLOD(gfx++, G_TL_TILE);                             \
    gDPSetTextureFilter(gfx++, filter);                             \
    gDPSetTextureConvert(gfx++, G_TC_FILT);                         \
    gDPSetTextureDetail(gfx++, G_TD_CLAMP);                         \
    gDPSetCombineKey(gfx++, G_CK_NONE);                             \
    gSPLoadGeometryMode(gfx++, 0);                                  \
    gSPTexture(gfx++, 0, 0, 0, G_TX_RENDERTILE, G_OFF);             \
    gDPSetRenderMode(gfx++, G_RM_XLU_SURF, G_RM_XLU_SURF2);         \
    gDPSetCombineMode(gfx++, G_CC_MODULATEIA_PRIM, G_CC_MODULATEIA_PRIM); \
    gDPSetPrimColor(gfx++, 0, 0, r, g, b, a);                       \
    gDPSetTextureLUT(gfx++, G_TT_NONE);

// Draw a rectangle (in 320x240 screen units) in one colour, with a texture. Unused.
Gfx *Graphics::DrawBlock(Gfx *gfx, u16 x0, u16 y0, u16 x1, u16 y1, u8 r, u8 g, u8 b, u8 a) {
    s32 hres = gGfxManager.Hres[1];
    s32 vres = gGfxManager.Vres[1];
    DEBUG_TEXTURE_MODE(gfx, G_TF_POINT, r, g, b, a);
    // (tile corner 28, 28: the original passed 7 << 2 where the macro wants 7; written
    // this way to match it)
    gDPLoadTextureTile(gfx++, gGfxManager.whiteBlock, G_IM_FMT_IA, G_IM_SIZ_8b, 8, 8, 0, 0, 28, 28, 0, G_TX_CLAMP,
                       G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
    float scaleX = hres / 320.0f;
    float scaleY = vres / 240.0f;
    s16 left = x0 * scaleX;
    s16 top = y0 * scaleY;
    s16 right = x1 * scaleX;
    s16 bottom = y1 * scaleY;
    s16 stepX = 8.0f / (right - left) * 1024.0f; // texture steps that stretch the 8x8 block
    s16 stepY = 8.0f / (bottom - top) * 1024.0f;
    gSPScisTextureRectangle(gfx++, left << 2, top << 2, right << 2, bottom << 2, G_TX_RENDERTILE, 0, 0,
                            stepX, stepY);
    return gfx;
}

// Draw debug text (8x8 font, 10 pixels per line) at (x, y) in 320x240 units.
Gfx *Graphics::DrawText(Gfx *gfx, char *txt, u16 x, u16 y, u8 red, u8 green, u8 blue, u8 alpha) {
    DEBUG_TEXTURE_MODE(gfx, G_TF_BILERP, red, green, blue, alpha);
    float scaleX = gGfxManager.Hres[1] / 320.0f;
    float scaleY = gGfxManager.Vres[1] / 240.0f;
    x = x * scaleX;   // (x is the left edge of every line from here on)
    y = y * scaleY;
    u16 posX = x;
    u16 posY = y;
    char c;
    for (s32 i = 0; (c = txt[i]) != '\0'; i++) {
        if (c == '\n') {
            posY += 10;
            posX = x;
        }
        else {
            if (posX >= gGfxManager.Hres[1]) { // wrap
                posY += 10;
                posX = x;
            }
            c -= ' ';   // the font starts at the space
            gDPLoadTextureTile_4b(gfx++, gGfxManager.textfont[c], G_IM_FMT_IA, 8, 8, 0, 0, 28, 28, 0,
                                  G_TX_CLAMP, G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
            gSPScisTextureRectangle(gfx++, posX << 2, posY << 2, (posX + 8) << 2, (posY + 8) << 2,
                                    G_TX_RENDERTILE, 0, 0, 0x400, 0x400);
            posX += 8;
        }
    }
    return gfx;
}

// Debug: bars for memory use, display list use and frame times. Row 1:
// code, frame buffer, heap, used heap (red when past 4 MB), second frame
// buffer. Row 2: display list. Rows 3-5: CPU, RSP and display list times,
// with ticks at each sixth of a frame.
Gfx *Graphics::DisplaySystemMonitor(Gfx *g) {
    u32 ramSize = gMemCheckStruct.RamSize;
    u32 codeSize = gMemCheckStruct.ramVal0;
    u32 frameBuffer0 = gMemCheckStruct.frameBufferSize0;
    u32 heapSize = gMemCheckStruct.mem_free_allocated;
    u32 frameTime = 0;
    u32 used = get_memUsed();
    u32 frameBuffer1 = gMemCheckStruct.frameBufferSize1;
    u32 listUsed = (u8 *)g - (u8 *)gGfxManager.GfxLists[gGfxManager.bufferChoice];
    // everything in RAM: code, stack?, both frame buffers and the used heap
    // (added step by step: the ROM sums before the second get_memUsed call)
    u32 total = gMemCheckStruct.ramVal0 + 0x400;
    total += 0x25800;
    total += get_memUsed();
    total += 0x25800;
    gGfxManager.unkTime0 = TIME_USEC - gGfxManager.unkTime0;
    gGfxManager.dListStartTime = TIME_USEC - gGfxManager.dListStartTime;
    if (osTvType == OS_TV_NTSC) frameTime = 5000000 / 60;
    else if (osTvType == OS_TV_MPAL) frameTime = 5000000 / 60;
    else if (osTvType == OS_TV_PAL) frameTime = 5000000 / 50;
    else CRASH("gfx.cpp, DisplaySystemMonitor()", "Unknown osTvType");
    gGfxManager.taskTime = gGfxManager.taskTime < frameTime ? gGfxManager.taskTime : frameTime;
    gGfxManager.dListStartTime = gGfxManager.dListStartTime < frameTime ? gGfxManager.dListStartTime : frameTime;
    gGfxManager.unkTime0 = gGfxManager.unkTime0 < frameTime ? gGfxManager.unkTime0 : frameTime;
    g = SetToFill(g);

    // memory: each bar is its share of the RAM, 280 pixels in all
    // (y is a variable from here on: the ROM computes every row below from it, not from constants)
    u16 y = 20;
    u16 x = (u16)((float)(codeSize * 280) / (float)ramSize + 0.5f) + 20;
    g = DebugDrawRect(g, 20, y, x, y + 2, 0, 0, 0xFF, 0xFF);
    u16 width = (float)(frameBuffer0 * 280) / (float)ramSize + 0.5f;
    g = DebugDrawRect(g, x, y, x + width, y + 2, 0, 0, 0xFF, 0xFF);
    x += width;
    // written this way to match the original: the heap width goes through `width`, then is kept
    // in heapEnd, which becomes the heap bar's end
    width = (float)(heapSize * 280) / (float)ramSize + 0.5f;
    // written this way to match the original (last resort, outside helper's candidate): the heap
    // bar's first three arguments are set up before the width copy, so they are pinned to their
    // argument registers and used by an empty asm (emits nothing)
    Gfx *heapG = g;
    u32 heapX = x;
    u32 heapY = y;
    u16 heapEnd = width;
    g = DebugDrawRect(heapG, heapX, heapY, x + heapEnd, y + 2, 0, 0, 0, 0xFF);
    width = (float)(used * 280) / (float)ramSize + 0.5f;
    if (total < 0x400000) g = DebugDrawRect(g, x, y, x + width, y + 2, 0, 0xFF, 0, 0xFF);
    else g = DebugDrawRect(g, x, y, x + width, y + 2, 0xFF, 0, 0, 0xFF);
    heapEnd = x + heapEnd;
    width = (float)(frameBuffer1 * 280) / (float)ramSize + 0.5f;
    g = DebugDrawRect(g, heapEnd, y, heapEnd + width, y + 2, 0, 0, 0xFF, 0xFF);

    // the display list
    y += 4;
    u16 listEnd = (u16)((float)(listUsed * 280) / (float)gGfxManager.dListSize + 0.5f) + 20;
    g = DebugDrawRect(g, 20, y, listEnd, y + 2, 0, 0xFF, 0, 0xFF);
    g = DebugDrawRect(g, listEnd, y, 300, y + 2, 0, 0, 0, 0xFF);

    // times
    y += 4;
    // written this way to match the original: the CPU time is read before timesTop is set
    u32 cpuTime = gGfxManager.unkTime0;
    u16 timesTop = y;
    width = (float)(cpuTime * 280) / (float)frameTime + 0.5f;
    g = DebugDrawRect(g, 20, y, width + 20, y + 2, 0xFF, 0xFF, 0, 0xFF);
    y += 4;
    width = (float)(gGfxManager.taskTime * 280) / (float)frameTime + 0.5f;
    g = DebugDrawRect(g, 20, y, width + 20, y + 2, 0, 0xFF, 0xFF, 0xFF);
    y += 4;
    u16 timesBottom = y + 4;
    width = (float)(gGfxManager.dListStartTime * 280) / (float)frameTime + 0.5f;
    g = DebugDrawRect(g, 20, y, width + 20, y + 2, 0xFF, 0, 0xFF, 0xFF);
    u16 tickX = 20;
    for (u8 i = 0; i < 6; i++) {
        g = DebugDrawRect(g, tickX, timesTop, tickX + 2, timesBottom, i * 51, ~(i * 51), 0, 0xFF);
        tickX += 56;
    }
    gGfxManager.unkTime0 = TIME_USEC;
    return g;
}
