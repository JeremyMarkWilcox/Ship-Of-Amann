// The game loop and the game states (gametrek, combat, menus...).
// Code: src/game/GameTrek.cpp, src/game/Game.cpp, src/game/TrekInit.cpp

#pragma once

#include "globals.h"

//game.cpp

void init_DBs();
void clear_DBs();
void some_init_func();
void passto_clear_dbs();
u32 appState_1(Gfx **GG);
u8 Credits_GameState(Gfx **GG);


//gametrek.cpp

bool check_some_toggle();
void FadeToTrekState(u16 state);
Gfx * Ofunc_TickTrekFrame(Gfx *g);
u8 Trek_GameState(Gfx **gg);
bool GetDelta_TickTrek(Gfx **gg);
bool isPaused();
void player_control_func(controller_aidyn *input);
void small_debug_menu_check(controller_aidyn *input);
void Ofunc_CallLater(void (*func)(u32),u32 arg);
bool GetSnapshot_();
// PORT (Q64, 2026-11-25): the snapshot is the battlefield at a victory (taken before the fade: the after-battle pages
// draw it at the sides only, the middle black as the N64's); GetSnapshot_ clears it
extern bool gPortSnapshotVictory;
void Flycam_UpdateCamera(flycamStruct *fly, Camera_struct *cam, vec3f *pos, vec3f *aim);
Gfx * draw_hud_elements(Gfx *g, u8 delta);
Gfx * zoneEngine_debug(Gfx *,u8);
void TickGameTime(u8 delta);
void TickCallLater(u8 delta);
Gfx * tick_trek_features(Gfx *g, u8 delta);
void SetNewJounalEntry(s16 entry);
void NewJournalEntryPopup();

void initGameTrek();
void clear_HUD_elements(u16 keepMusic);

Gfx* tick_and_render_widgets(Gfx* g);

extern u32 gInTrek; // true between InitGameTrek and FreeGameTrek

extern u8 orphanedByte;
extern void (*orphanedfuncPointer)(u32);
extern u32 OrphanedFuncArg;
extern s16 newestJournal;
extern u32 gTrekFrames; // frames since the trek started or a menu was opened
extern s16 gTrekStateAfterFade; // the gameStateB to switch to when the fade ends (-1 = none)
extern u8 gTrekUninitted;
extern u8 gLeavingTrek;
extern u8 gMemMakerFlag;
extern s16 gDelta;
extern u32 gTrekFadeInPending;
extern u32 gZoneMemoryFreed;
extern u16 gCinematicStartFrames;