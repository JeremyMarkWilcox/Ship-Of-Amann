// Graphics: frame buffers, display lists, resolution and the graphics task.
// Code: src/engine/Gfx.cpp

#pragma once
#include "typedefs.h"

//struct sent to scheduler. used in appProc
struct GtaskMsg {
    u16 state;
    OSScTask *task;
};


#define SCREEN_WIDTH  320 //standard screen width
#define SCREEN_CENTERW (SCREEN_WIDTH/2) //half of standard screen width
#define SCREEN_WIDTH_HI  512 //"Hi-Resolution" screen width
#define SCREEN_HEIGHT 240 //Height resolution is never changed.
#define SCREEN_CENTERH (SCREEN_HEIGHT/2) //half of screen height
#define FBCOUNT 2 //for data with one for each framebuffer
//for render params that are the entire screenspace
#define FULL_SCREENSPACE 0,0,SCREEN_WIDTH,SCREEN_HEIGHT
struct gfxManager {
    OSSched *sched;
    Gfx *GfxLists[FBCOUNT];
    void* outputBuff;
    void* ouputbuffSize;
    void* yieldData;
    void *FrameBuffers[FBCOUNT];
    u16 *DepthBuffer;
    u8 (*textfont)[8][4]; /* for debug text */
    u8 (*whiteBlock)[8][8]; /* white 8x8 8-bit block: DrawBlock stretches it over a rectangle */
    OSViMode osvimodeCustom;
    #if VER_NA11||EUVER
    OSViMode osvimodeBuffer;
    #endif
    int unk0x7c; /* unused? */
    OSScTask tasks[FBCOUNT];
    GtaskMsg taskMsgs[FBCOUNT];
    Vp viewport;
    u32 ram_size;
    u32 FramebufferSize[FBCOUNT];
    u32 dListSize;
    u32 dListStartTime;
    u32 taskTime;
    u32 unkTime0;
    u32 unkTime1;
    u16 Hres[FBCOUNT];
    u16 Vres[FBCOUNT];
    u8 colordepth[FBCOUNT];
    u8 bufferChoice;
    u8 taskTicks; // tasks not finished yet (0xFF after initGfx_2; the ROM reads it with lbu)
    u8 unk0x19c; /* set to 0 after drawing letterbox */
};

// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct Graphics {
static void initGfx(OSSched *sched);
static void initGfx_2();
static void SetGfxMode(u16 hres, u16 vres, u8 depth);
static void video_settings();
static Gfx* StartGfxList();
static Gfx* SomeOtherInit(Gfx *gfx, u16 x0, u16 y0, u16 x1, u16 y1, u8 r, u8 g, u8 b, u8 a);
static Gfx* SetToFill(Gfx* gfx);
static Gfx* DebugDrawRect(Gfx *gfx, u16 x0, u16 y0, u16 x1, u16 y1, u8 r, u8 g, u8 b, u8 a);
static Gfx* StartDisplay(Gfx *g, u16 x0, u16 y0, u16 x1, u16 y1);
static Gfx* EndList(Gfx *gfx);
static u8 ResolutionCheck();
static OSScTask* CreateTask(Gfx *end, OSMesgQueue *queue);
static void getTaskTime(GtaskMsg *msg);
static u8 GetBufferChoice();
static void* pickBuffer(void *a, void *b);
static void* pickOtherBuffer(void *a, void *b);
static void* GetFrameBuffer(u8 i);
static u16* GetDepthBuffer();
static u32 FramebufferSize0();
static u32 FramebufferSize1();
static u16 GetHRes(); // screen width in pixels (callers in the ROM never mask it again)
static u16 GetVRes(); // screen height in pixels
static u32 GetColorDepth();
static void getGfxLastFrame(void *pDest,u16 H,u16 V,u8 depth,u16 x,u16 y,u16 Hres,u16 Vres);
static void passto_GetGfxLastFrame(void* dest, u16 width, u16 height, u8 depth);
static Gfx * DrawBlock(Gfx *gfx,u16 x0,u16 y0,u16 x1,u16 y1,u8 r,u8 g,u8 b,u8 a);
static Gfx* DrawText(Gfx *gfx, char *txt, u16 x, u16 y, u8 red, u8 green, u8 blue, u8 alpha);
static Gfx* DisplaySystemMonitor(Gfx *g);
};

struct ResolutionSettings {
    u16 Hres;
    u16 Vres;
    u8 pad;
    u8 colorDepth;
};

extern char* res_mode_string[3];
extern ResolutionSettings res_colormode[3];