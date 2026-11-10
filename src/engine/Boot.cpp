// =============================================================================
// Engine: boot
//
// bootproc is the ROM's entry thread: it starts libultra and the init thread.
// InitProc (the init thread) clears the game globals, installs the crash
// handler, measures the RAM, sets up the heap, the PI manager and the
// scheduler for the TV type, starts graphics, sound, the controllers and the
// ROM copier, seeds the random generator from the clock and starts the app
// thread; then it idles forever.
//
// Used by: the ROM entry point (romMain) only.
//
// ROM: 0x1B030-0x1B290 (Rev 1; splat name seed)
// =============================================================================
// BUILD: seed 1b030

#include "globals.h"
#include "engine/crash.h"
#include "engine/memcheck.h"
#include "engine/heapN64.h"
#include "engine/graphics.h"
#include "engine/Controller.h"
#include "engine/romcopy.h"
#include "audio/SFX.h"
#include "borg/borgHead.h"
#include "port/rom_offsets.h"   // PORT: ROM positions as offsets
#include "ui/widgets/PauseWidget.h"   // PORT: the pause menu for Port_GetGameStatus (A5 G8)
#include "ui/widgets/optionsMenu.h"
#include "ui/widgets/handler.h"
#include "gameclasses/PlayerData.h"
#include "world/wander.h"
#include "port/boot.h"          // PORT: started from main.cpp (A4 M2)
#include "port/image2d.h"
#include "port/picture.h"

// The boot thread's data. One block: the original addresses the scheduler and
// the PI queue relative to the first field (written this way to match the
// original: base + offset adds).
struct BootData {
    OSMesg *piMessages;        // the PI manager's 8 messages
    void *schedStack;          // the scheduler thread's stack (0x2000 bytes)
    u64 initThreadStack[105];  // the init thread's stack; it ends at initThread
    OSThread initThread;
    OSSched sched;
    OSMesgQueue piQueue;
};
BootData gBoot;   // in the data block (D_800DA540; Sched and InitThread are its fields)  // PORT: was extern (N64 data block). zero in the ROM too (0xDB140)

// The Borg file table and the Borg files themselves, in the ROM (not declared in a header yet).
static u8* const borg_listings = ROM_PTR(u8, borg_listings_OFFSET);  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC
static u8* const borg_files = ROM_PTR(u8, borg_files_OFFSET);  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC

void InitProc(void *arg);
static bool sBooted = false;   // PORT: the init thread has finished (port/boot.h)

// The entry thread: start the OS and the init thread.
void bootproc(void) {
    osInitialize();
    osUnmapTLBAll();
    osCreateThread(&gBoot.initThread, 1, InitProc, NULL, &gBoot.initThreadStack[105], 1);
    osStartThread(&gBoot.initThread);
}

// The init thread: set up every system, start the app thread, then idle.
void InitProc(void *arg) {
    CLEAR(&gGlobals);
    Crash::InitProc(crash_handler, NULL, 50, 6);
    MemoryCheck((uintptr_t)&romMain, (uintptr_t)crash_framebuffer - (uintptr_t)&romMain);
    HeapInit(gMemCheckStruct.heapStart, gMemCheckStruct.mem_free_allocated);
    ALLOCS(gBoot.piMessages, sizeof(OSMesg) * 8, 173);
    osCreatePiManager(OS_PRIORITY_PIMGR, &gBoot.piQueue, gBoot.piMessages, 8);
    ALLOCS(gBoot.schedStack, 0x2000, 177);
    switch (osTvType) {
    case OS_TV_NTSC:
        osCreateScheduler(&gBoot.sched, (u8 *)gBoot.schedStack + 0x2000, 12, OS_VI_NTSC_LAN1, 1);
        break;
    case OS_TV_MPAL:
        osCreateScheduler(&gBoot.sched, (u8 *)gBoot.schedStack + 0x2000, 12, OS_VI_MPAL_LAN1, 1);
        break;
    case OS_TV_PAL:
        osCreateScheduler(&gBoot.sched, (u8 *)gBoot.schedStack + 0x2000, 12, OS_VI_PAL_LAN1, 1);
        break;
    }
    Graphics::initGfx(&gBoot.sched);
    DCM::StartThread(&gBoot.sched, 44100, 11, 5);
    DCM::Init();
    Controller::Init(&gBoot.sched, 1, 10, 4);
    RomCopy::Init(9, 3);
    SetBorgListing(borg_listings, borg_files);
    RAND.SetSeed(TIME_USEC);   // the app re-seeds it later with a fixed value
    appInit(&gBoot.sched, 8, 2);
    osSetThreadPri(&gBoot.initThread, OS_PRIORITY_IDLE);
    // PORT: the N64 idled here forever (the lowest-priority thread, run when nothing else could). On PC the
    // init thread just ends: main.cpp's loop drives the game from here on (port/boot.h).
    sBooted = true;
}

// PORT: for main.cpp (port/boot.h).
OSSched* Port_GameScheduler(void) { return &gBoot.sched; }
bool Port_GameBooted(void) { return sBooted; }
static bool sSkipSplash = false;
void Port_SetSkipSplash(bool skip) { sSkipSplash = skip; }
bool Port_SkipSplash() { return sSkipSplash; }

void Port_GetGameStatus(Port_GameStatus* status) {
    status->appState = gGlobals.appstate;
    status->gameState = gGlobals.gameStateA;
    status->titleMenu = -1;
    if (gGlobals.title.titleScreen && gGlobals.title.titleScreen->substruct)
        status->titleMenu = ((IntroMenuSub*)gGlobals.title.titleScreen->substruct)->menuState;
    // PORT (A5 G8): the pause menu's page and the options sub-page, for scripts; only while the menu is open (in the
    // widget handler's list: the pointer outlives the menu)
    status->pauseSection = -1;
    status->optionsPage = -1;
    status->widgets = 0;
    bool pauseOpen = false;
    for (BaseWidget* w = WHANDLE ? WHANDLE->head : NULL; w != NULL && status->widgets < 1000; w = w->siblingR) {
        status->widgets++;
        if (w == gGlobals.pause.BigAssMenu) pauseOpen = true;
    }
    if (pauseOpen && gGlobals.pause.BigAssMenu->substruct) {
        pause_Substruct* sub = PauseSub;
        status->pauseSection = sub->PauseMenuSection;
        if (sub->optionsMenu && sub->optionsMenu->substruct) {
            WidgetOptionsSubstruct* o = (WidgetOptionsSubstruct*)sub->optionsMenu->substruct;
            if (o->page == NULL) status->optionsPage = -1;
            else if ((void*)o->page == (void*)o->ScrollMenu) status->optionsPage = 0;
            else if ((void*)o->page == (void*)o->optionsConfig) status->optionsPage = 1;
            else if ((void*)o->page == (void*)o->theatreMenu) status->optionsPage = 2;
            else if ((void*)o->page == (void*)o->contPakWidget) status->optionsPage = 3;
        }
    }
    status->combatState = gGlobals.appstate == 1 && gGlobals.gameStateA == GameStateA_Combat ? gGlobals.combatBytes[0] : -1;
    // PORT (A5 G8): the player and the camera, for scripts that walk (walk-to)
    status->walking = false;
    status->playerX = status->playerZ = status->cameraX = status->cameraZ = 0.0f;
    status->map = status->cellX = status->cellY = -1;
    status->cellPosX = status->cellPosZ = 0.0f;
    if (gGlobals.appstate == 1 && gGlobals.gameStateA == GameStateA_1 && gPlayer) {
        playerData* player = gPlayer;
        vec3f whole;
        GetActorPosOnWholeMap(&player, &whole);
        Camera_struct* cam = &gGlobals.gameVars.camera;
        float fx = cam->aim.x - cam->pos.x, fz = cam->aim.z - cam->pos.z;
        float len = _sqrtf(fx * fx + fz * fz);
        if (len > 0.0001f) {
            status->walking = true;
            status->playerX = whole.x;
            status->playerZ = whole.z;
            status->map = gGlobals.gameVars.mapDatA;
            status->cellX = gGlobals.gameVars.mapShort1;
            status->cellY = gGlobals.gameVars.mapShort2;
            status->cellPosX = player->collision.pos.x;
            status->cellPosZ = player->collision.pos.z;
            status->cameraX = fx / len;
            status->cameraZ = fz / len;
        }
    }
    status->delta = gGlobals.delta;
    status->ticker = gGlobals.ticker;
    status->heapUsed = get_memUsed();
    status->heapFree = get_MemFree();
    extern u32 button_mirror[MAXCONTROLLERS];   // Controller.cpp: last read's buttons per port
    status->musicVolume = (int)(gGlobals.VolBGM * 100.0f + 0.5f);
    status->effectsVolume = (int)(gGlobals.VolSFX * 100.0f + 0.5f);
    status->filter2D = Port_Image2DGetSetting();
    status->picture = Port_PictureGetSetting();
    status->buttons = button_mirror[0];
    status->pauseTint = gGlobals.pause.screenshotTint.R;
    status->brightness = gGlobals.brightness;
    status->fadeMode = gGlobals.screenFadeMode;
    status->trekState = gGlobals.playerCharStruct.gameStateB;
    status->pauseMenuState = gGlobals.pause.pauseMenuState;
}
