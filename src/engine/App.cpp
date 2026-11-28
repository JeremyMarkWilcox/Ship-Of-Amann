// =============================================================================
// Engine: the app thread (the game's main loop)
//
// appInit starts the app thread. It waits for messages from the scheduler:
//   - "retrace" (a new frame is due): build the frame's display list (the
//     current app state draws into it), check it fits, send it to the RSP
//   - "done" (the RSP finished a frame): count it, and test whether the sun
//     for the lens flare is visible (nothing drawn in front of it)
//   - "pre-NMI" (the reset button): stop sound and video
// The app states (title, game, Controller Pak menus, region check) each
// return the state to run next frame.
//
// Used by: the boot code (appInit); everything runs from here.
//
// ROM: 0x1B290-0x1BBB0 (Rev 1; splat name app)
// BUILD: app 1b290
// =============================================================================
// Not built into the ROM yet: 5 of 6 functions match (appProc differs in
// register choice).

#include "include_rom.h"
#include "port/gfx_readback.h"   // PORT: the lens flare reads Fast3D's depth (A5 G6)
#include "globals.h"
#include "world/skyObjects.h"
#include "engine/memaker.h"
// PORT: these declare the app states and check_for_controller (used here)
#include "game/game.h"
#include "game/title/titlesplash.h"
#include "save/contpak/ContPakInit.h"
#include "port/threads.h"   // PORT: the app thread as a step (A4 M1)
#include "port/draw_distance.h"   // PORT (N1): the display list's size
#include "port/font_slim.h"   // PORT (U68): the narrow face from a redrawn main one

#define FILENAME "./src/app.cpp"
#define APP_MESGS 180   // size of the app thread's message queue

// The app thread and its connection to the scheduler.
struct App_manager {
    OSSched *sched;
    OSMesgQueue *MesgQ;    // the scheduler's command queue (frames go here)
    OSMesg *Mesg;          // buffer for MesgQ2
    s32 *stack;
    OSThread thread;
    OSMesgQueue MesgQ2;    // messages from the scheduler come here
    OSScClient client;
};

// Defined in the data block (not split yet).
App_manager appManager;  // PORT: was extern (N64 data block). zero in the ROM too (0xDB8F0)
extern u16 version_flag;               // "version" cheat: show map and position
Borg8Header *sRegionWarningImage;  // PORT: was extern (N64 data block). zero in the ROM too (0xDB8E8)
u8 sRegionWarningFlag;   // the warning image is still to be loaded  // PORT: was extern (N64 data block). initial values from ROM 0xDB8EC, filled at start-up (port/data_image.h)

void appProc(void *arg);
static bool appProc_Step();   // PORT: one pass of appProc's loop (include/port/threads.h)
void appProc_init();
Gfx *appProc_caseSwitch(Gfx *g);
void clear_audio_video();
int appState_RegionControllerCheck(Gfx **gg);

// Start the app thread (scheduler <sched>, thread priority <pri>, thread id <id>).
void appInit(OSSched *sched, u8 pri, u8 id) {
    appManager.sched = sched;
    s32 *stack = (s32 *)HALLOC(sizeof(s32) * APPSTACKSIZE, 231);
    appManager.stack = stack;
    appStack_mirror = stack;
    // fill the stack with a mark (a debug check looked for it being overwritten)
    for (u32 i = 0; i < APPSTACKSIZE - 1; i++) stack[i] = APPSTACKMASK;
    osCreateThread(&appManager.thread, id, appProc, NULL, appManager.stack + APPSTACKSIZE, pri);
    osStartThread(&appManager.thread);
}

// PORT: appProc's local, now kept between steps.
static u16 sFramesInFlight = 0;   // display lists sent to the RSP and not done yet

// The app thread: handle the scheduler's messages forever.
// PORT: on PC this is the part before the loop; the loop is appProc_Step, run by the scheduler (A4 M1).
void appProc(void *arg) {
    sFramesInFlight = 0;
    ALLOCS(appManager.Mesg, sizeof(OSMesg) * APP_MESGS, 279);
    osCreateMesgQueue(&appManager.MesgQ2, appManager.Mesg, APP_MESGS);
    appManager.MesgQ = osScGetCmdQ(appManager.sched);
    appProc_init();
    osScAddClient(appManager.sched, &appManager.client, &appManager.MesgQ2);
    Port_SetThreadStep(appProc_Step);
}

// PORT: one pass of appProc's loop: handle one message, or return false if there is none.
static bool appProc_Step() {
    GtaskMsg *msg;
    GtaskMsg **msgPtr = &msg;
    OSMesg rawMsg;   // PORT: received here, then *msgPtr = its .ptr
    u16 &framesInFlight = sFramesInFlight;
    {   // (the loop's body, as it was)
        if (osRecvMesg(&appManager.MesgQ2, &rawMsg, OS_MESG_NOBLOCK) == -1) return false;   // PORT: OSMesg through .ptr (libultraship's OSMesg is a union); waiting
        *msgPtr = (GtaskMsg *)rawMsg.ptr;
        if (msg->state == OS_SC_RETRACE_MSG && (doubleGlobalTickerFlag == 0 || framesInFlight == 0)) {
            if (Graphics::ResolutionCheck()) {
                sprintf(gGlobals.text, "StartGfxList()");
                Gfx *g = Graphics::StartGfxList();
                sprintf(gGlobals.text, "HandleAppFrame()");
                Gfx *start = g;
                gGlobals.ticker++;
                if (doubleGlobalTickerFlag == 1) gGlobals.ticker++;
                g = appProc_caseSwitch(g);
                // the "version" cheat prints the map and the player's position
                if (version_flag) {
                    GlobalsSub* vars = &gGlobals.gameVars;
                    if (gPlayer) {
                        sprintf(gGlobals.text, "%c%02d-(%2.1f,%2.1f)\n",
                                vars->mapShort1 + ('A' - 1), vars->mapShort2,
                                gPlayer->collision.pos.x, gPlayer->collision.pos.z);   // x, z
                        g = Graphics::DrawText(g, gGlobals.text, 18, SCREEN_HEIGHT - 28, 0x20, 0x20, 200, 0xFF);
                    }
                }
                NOOP_800a2448();
                g = ret_A0(g);
                g = Graphics::EndList(g);

                // the display list must fit in its buffer (bigger with the Expansion Pak)
                u32 maxCommands = 0x3200;
                u32 size = (u32)((uintptr_t)g - (uintptr_t)start);   // in bytes, then in commands (PORT: the difference of the full pointers)
                if (gExpPakFlag) maxCommands = 0x6400;
                maxCommands = kPortGfxListCommands;   // PORT (N1): the list Graphics::initGfx made
                Port_DrawDistanceNoteList(size / sizeof(Gfx));   // PORT (N1)
                if (maxCommands * sizeof(Gfx) < size) {
                    size /= sizeof(Gfx);
                    sprintf(gGlobals.text, "GLIST OVERWRITE!!\nCurrent: %u\nAllocated: %u\nOverwrite: %u",
                            size, maxCommands, size - maxCommands);
                    CRASH("app.cpp::AppProc", gGlobals.text);
                }
                if (doubleGlobalTickerFlag) doubleGlobalTickerFlag--;
                else {
                    osSendMesg(appManager.MesgQ, MesgPtr(Graphics::CreateTask(g, &appManager.MesgQ2)), OS_MESG_BLOCK);   // PORT: OSMesg through .ptr (libultraship's OSMesg is a union)
                    framesInFlight++;
                }
            }
        }
        else if (msg->state == OS_SC_PRE_NMI_MSG) {
            clear_audio_video();
        }
        else if (msg->state == OS_SC_DONE_MSG) {
            framesInFlight--;
            Graphics::getTaskTime(msg);
            gGlobals.ticker++;
            // The lens flare shows only if the sun's pixel has nothing drawn in
            // front of it (the depth buffer there still has its clear value).
            if (0.0f < gLensFlarePos.x && gLensFlarePos.x < SCREEN_WIDTH &&
                0.0f < gLensFlarePos.y && gLensFlarePos.y < SCREEN_HEIGHT) {
                float x = gLensFlarePos.x * (u16)(Graphics::GetHRes() / SCREEN_WIDTH);
                float y = gLensFlarePos.y * (u16)(Graphics::GetVRes() / SCREEN_HEIGHT);
                // PORT: the depth Fast3D drew at the sun's pixel (port/gfx_readback.h). The game read its own depth
                // buffer here (Graphics::GetDepthBuffer()[(u16)y * Graphics::GetHRes() + (u16)x]), which on PC is
                // never drawn into. 0xFFFC is the cleared value: nothing in front.
                u16 depth = Port_GfxPixelDepth((u16)x, (u16)y);
                if (depth != 0xFFFC)
                    gGlobals.lensFlareBool = false;
                else gGlobals.lensFlareBool = true;
            }
            else gGlobals.lensFlareBool = false;
        }
    }
    return true;
}

// Set up the game once the thread runs: graphics, queues, fonts, widgets,
// common strings, the dialogue system, volumes.
void appProc_init() {
    Graphics::SetGfxMode(SCREEN_WIDTH, SCREEN_HEIGHT, 16);
    Sky::Reset();
    InitFreeQueueHead(&gGlobals.QueueA);
    memset_QueueStructB(&gGlobals.QueueB);
    RAND.SetSeed(0x3DBB6CD);
    s32 faces = 0;
    gGlobals.appstate = 5;   // start with the region check
    gGlobals.ticker = 0;
    gGlobals.delta = 0.0f;
    while (font_face[faces].borg8) faces++;
    ALLOC(gGlobals.scene.font, 436);
    Font::Init(gGlobals.scene.font, faces);
    for (s32 j = 0; j < faces; j++) {
        FontFace *face = &font_face[j];
        Font::LoadFace(gGlobals.scene.font, face->borg8, face->rows, face->cols);
    }
    Port_FontSlimFromMain(gGlobals.scene.font);   // PORT (U68): the narrow face from a redrawn main one
    NormalFont;
    ALLOC(WHANDLE, 447);
    WHANDLE->Init(gGlobals.scene.font);
    queue_struct_pointer = &gGlobals.QueueA;
    MemoryMaker::Init();
    CommonStrings::Init();
    gGlobals.scene.diaClass = new DialougeClass(WHANDLE);
    HresMirror = Graphics::GetHRes();
    VresMirror = Graphics::GetVRes();
    gGlobals.appstateBool = true;
    gGlobals.VolSFX = 1.0f;
    gGlobals.VolBGM = 0.65f;
}

// One frame of the app: run the free and load queues, then the current app
// state, which draws into <g> and picks the next state.
Gfx *appProc_caseSwitch(Gfx *g) {
    ProcessFreeQueue(&gGlobals.QueueA);
    Process_queue_B(&gGlobals.QueueB, 0);
    if (gGlobals.appstateBool) {
        switch (gGlobals.appstate) {
        case 0: gGlobals.appstate = appState_0(&g); break;
        case 1: gGlobals.appstate = appState_1(&g); break;
        case 2: gGlobals.appstate = ContPak_GameState(&g); break;
        case 4: gGlobals.appstate = appState_4(&g); break;  // (the ROM has case 4's block first)
        case 3: gGlobals.appstate = appState_ContPakCheck(&g); break;
        case 5: gGlobals.appstate = appState_RegionControllerCheck(&g); break;
        default: CRASH("app.cpp", "gGlobals.appState is not valid");
        }
    }
    return g;
}

// Reset button: stop sound, let the RSP finish, wait for the reset, clear video.
void clear_audio_video() {
    DCM::ClosePlayer();
    osSpTaskYield();
    while (osAfterPreNMI()) {}
    Graphics::initGfx_2();
}

// App state 5: on a PAL console show "not designed for this system" (stay in
// state 5); otherwise go on to the Controller Pak check (3), or to state 4 if
// no controller is plugged in.
int appState_RegionControllerCheck(Gfx **gg) {
    int next;
    if (osTvType == OS_TV_PAL) {
        if (sRegionWarningFlag) {
            sRegionWarningImage = loadBorg8(BORG8_ErrorRegion);
            sRegionWarningFlag = false;
        }
        Gfx *g = *gg;
        // centre the image on the screen
        float x = ((s32)Graphics::GetHRes() * 0.5f) - (sRegionWarningImage->dat.Width * 0.5f);
        float y = ((s32)Graphics::GetVRes() * 0.5f) - (sRegionWarningImage->dat.Height * 0.5f);
        RSPFUNC6(g);
        g = Borg8_DrawSimple(g, sRegionWarningImage, x, y, 1.0f, 1.0f, COLOR_WHITE);
        next = 5;
        *gg = g;
    }
    else {
        bool controller = check_for_controller();
        next = 3;
        if (!controller) next = 4;
    }
    return next;
}

// PORT: fills this file's data-block globals at start-up (generated; see port/data_image.h).
#include "port/data/engine_App.inc"
