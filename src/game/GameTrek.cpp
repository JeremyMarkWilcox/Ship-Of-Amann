// =============================================================================
// Game flow: the trek (walking around the map)
//
// "Trek" is the game state for exploring: the player walks over the map, the
// world, sky and HUD are drawn, game time passes, and the trek's own sub-state
// (gameStateB) decides when to leave for combat, the pause menu, a dialogue,
// a cinematic, the credits or the title screen. This file runs that state
// each frame, reads the controller for the player and the open menus, takes
// the "snapshot" picture used behind the pause menu, and moves the fly-by
// camera across map cells.
//
// Used by: the game state machine (Trek_GameState), the pause menu and shops
// (GetSnapshot_), the title fly-by (Flycam_UpdateCamera), widgets and
// dialogue (isPaused), the journal (SetNewJounalEntry).
//
// ROM: 0x20A20-0x21A70 (Rev 1); yaml name "gametrek"
// All 17 functions match.
// =============================================================================
// BUILD: gametrek 20a20

#include "globals.h"
#include "game/game.h"
#include "world/compass.h"
#include "ui/portraits.h"
#include "ui/sundial.h"
#include "world/skyObjects.h"
#include "world/vobjects.h"
#include "engine/memaker.h"
#include "world/MiniMap.h"
#include "save/QuestData.h"
#include "world/ZoneEngine.h"
#include "world/wander.h"
#include "world/world.h"
#include "world/sky.h"
#include "dialogue/dialoug.h"
#include "game/eventFlag.h"
#include "game/Flagindecies.h"
#include "borg/Borgindecies.h"
#include "borg/allocQueue.h"
#include "borg/freeQueue.h"
#include "port/image2d.h"   // PORT (stage F)
#include "port/shop_switch.h"   // PORT (U114)
#include "port/enhance.h"   // PORT (L7): battle fades
#include "port/dialog_skip.h"   // PORT (L9)
#include "port/port_log.h"
u8 Port_MapTalkDelta(u8 delta);   // PORT (O4), below
#include "port/autosave.h"      // PORT (O2): the "Autosaving" indicator
#include "port/sprint.h"   // PORT (U84): the sprint note
#include "port/record_steps.h"  // PORT (M20, from Eternal Chaos): the "Recording" note
#include "port/guide.h"         // PORT (V1): the quest guide's line
#include "port/picture.h"       // PORT (O3b): the sundial and the compass at the window's edges when wide
#include "port/hunt.h"   // PORT (U34, Q37)
#include "port/gfx_readback.h"   // PORT (U38): the snapshot at the render resolution

// Is a change of trek state waiting for the screen fade?
bool check_some_toggle() {
    return gTrekStateAfterFade != -1;
}

// Fade the screen out, then switch the trek to state `state`.
void FadeToTrekState(u16 state) {
    if (gTrekStateAfterFade == -1) {
        gTrekStateAfterFade = state;
        gGlobals.screenFadeMode = ScreenFade_Out;
        gGlobals.screenFadeSpeed = 1.0f / 30;
        if (state == GameStateB_2) {   // PORT (L7): into a battle (BATTLE FADES: x3)
            gGlobals.screenFadeSpeed = Port_EnhanceBattleFadeSpeed(gGlobals.screenFadeSpeed);
            Port_BattleTimeMark("encounter");
        }
    }
}

// Count the waiting controller inputs as frames (1 to 6) and run one trek frame.
Gfx* Ofunc_TickTrekFrame(Gfx* g) {
    s16 delta = 0;
    controller_aidyn* input = NULL;
    while (Controller::GetInput(&input, 0)) delta++;
    if (delta < 1) delta = 1;
    if (delta > 6) delta = 6;
    gGlobals.delta = delta;
    return tick_trek_features(g, delta);
}

// The trek state: one frame. Returns the next game state.
static u8 sPortWorldFrames = 0;   // PORT (Q62): the world-only frames drawn before a menu's picture
u8 Trek_GameState(Gfx** gg) {
    controller_aidyn* input;
    player_char_struct* pc = &gGlobals.playerCharStruct;
    u8 nextState = GameStateA_1;
    Gfx* g = *gg;
    if (gTrekUninitted) {
        // (re)start the trek: free the pause picture, reload the memory maker
        gTrekFrames = 0;
        if (gGlobals.pause.screenshot) {
            Port_GfxDropFrame(gGlobals.pause.screenshot->dat.offset);   // PORT (U38): its HD copy first
            FREEQBP(gGlobals.pause.screenshot->dat.offset);
            FREEQBP(gGlobals.pause.screenshot);
        }
        if (gMemMakerFlag) {
            gMemMakerFlag = false;
            MemoryMaker::Unload();
            MemoryMaker::Reload();
        }
        initGameTrek();
        gTrekUninitted = false;
        gTrekStateAfterFade = -1;
        QuestData::SetWeather();
    }
    if (pc->gameStateB == GameStateB_3 && !check_some_toggle() && gGlobals.screenFadeMode == ScreenFade_None &&
        ShouldFreeZoneEngine()) {
        pc->gameStateB = GameStateB_15;
    }
    if (gGlobals.gameStateA == GameStateA_9) {
        // coming back to the map: fade in first
        if (gTrekFadeInPending) {
            gGlobals.brightness = 0.0;
            gTrekFadeInPending = false;
            gGlobals.screenFadeMode = ScreenFade_In;
            gGlobals.screenFadeSpeed = 1.0f / 30;
            Sky::SetBackgroundType(gGlobals.pause.BackgroundTypeCopy, gGlobals.gameVars.weather.skyBgdat,
                                   gGlobals.brightness);
        }
        if (gGlobals.screenFadeMode != ScreenFade_None) {
            nextState = GameStateA_9;
            pc->gameStateB = GameStateB_3;
        } else {
            pc->gameStateB = GameStateB_8;
            gTrekFadeInPending = true;
        }
    }
    switch (pc->gameStateB) {
        case GameStateB_3:
            if (Port_HuntRestDue()) break;   // PORT (U34, Q37): back from a hunt won: the camp's rest
            // walking: the controller goes to the player and the menus
            gDelta = 0;
            if (gGlobals.gameStateA != GameStateA_9) {
                while (Controller::GetInput(&input, 0)) {
                    small_debug_menu_check(input);
                    gDelta++;
                }
            } else {
                while (Controller::GetInput(&input, 0)) gDelta++;
            }
            if (gDelta < 1) gDelta = 1;
            if (gDelta > 6) gDelta = 6;
            gDelta = Port_MapTalkDelta(gDelta);   // PORT (O4): CUTSCENE SPEED for a talk on the map
            gGlobals.delta = gDelta;
            g = tick_trek_features(g, gDelta);
            break;
        case GameStateB_17:
            checking_camping_safety();
            break;
        case GameStateB_14:
            gGlobals.playerCharStruct.gameStateB = GameStateB_3;
            break;
        case GameStateB_18:
            dialoug_func(BORG13_HelpMenu, 0, 0, 0, 0, 0x7fff);
            break;
        case GameStateB_0:
            gLeavingTrek = true;
            nextState = GameStateA_0;
            break;
        case GameStateB_2:
            gLeavingTrek = true;
            nextState = GameStateA_Combat;
            break;
        case GameStateB_19:
            // one more frame of the map, then the shop
            gDelta = 0;
            while (Controller::GetInput(&input, 0)) gDelta++;
            if (gDelta < 1) gDelta = 1;
            if (gDelta > 6) gDelta = 6;
            gGlobals.delta = gDelta;
            g = tick_trek_features(g, gDelta);
            pc->gameStateB = GameStateB_7;
            break;
        case GameStateB_5:
        case GameStateB_6:
        case GameStateB_7:
        case GameStateB_8:
            // PORT (Q62, the art audit): two frames of the world alone first (no HUD, no widgets, no NEXT line or
            // popup): the picture is read from two frames back (port/gfx_readback.h), so the menu sits on the scene
            // itself, not on the sundial, portraits and compass around it. The menu opens two frames later (B132: or as
            // soon as one of them has been drawn, when Windows skips them).
            if (sPortWorldFrames < 2 || (!Port_GfxWorldFrameDrawn(sPortWorldFrames) && sPortWorldFrames < kPortWorldFramesMax)) {
                sPortWorldFrames++;
                Port_GfxWorldFrame();
                if (getenv("AMANN_SNAPSHOT_LOG")) Port_Log("snapshot log: world-only frame %d, ticker %u, buffer %d", sPortWorldFrames, gGlobals.ticker, Graphics::GetBufferChoice());
                g = Graphics::StartDisplay(g, FULL_SCREENSPACE);
                handleZoneEngineFrame(&g, 1, gPlayer);
                fadeFloatMirror = gGlobals.brightness;
                g = Lensflare::Render(g);
                break;
            }
            // pause, trainer, battle results or shop: take the picture and go
            if (gZoneMemoryFreed == 0) {
                // PORT (U92, Jeremy's report 2026-12-02-142843: "When the map is open it unrenders the world in front of
                // Alaron still"): the N64 freed the cells around Alaron's and the actors for the menu's memory, and loaded
                // them again after, a cell at a time; a menu opened again soon after (his log: 30-130 retraces between)
                // pictured the world with only his own cell, and walking on, the land came back in pieces. With the
                // Expansion Pak's memory (the PC always) they stay, as the game already does for a battle (GameCombat.cpp)
                if (!gExpPakFlag) FreeZoneEngineMemory();
                gZoneMemoryFreed = 1;
            }
            if (gGlobals.QueueA.items) break;
            GetSnapshot_();
            gGlobals.pause.BackgroundTypeCopy = gGlobals.sky.Type;
            Port_ShopSwitchTrek();   // PORT (U114): from a shop to the same person's lessons, or back: their data now
            switch (pc->gameStateB) {
                case GameStateB_5:
                    nextState = GameStateA_5;
                    break;
                case GameStateB_6:
                    nextState = GameStateA_6;
                    break;
                case GameStateB_7:
                    nextState = GameStateA_7;
                    break;
                default:
                    nextState = GameStateA_8;
            }
            gTrekFrames = 0;
            gZoneMemoryFreed = 0;
            Port_Log("snapshot: %s (a menu opens from the map), after %d frame(s)",
                     Port_GfxWorldFrameDrawn(kPortWorldFramesMax) ? "the world alone" : "NOT the world alone", sPortWorldFrames);
            sPortWorldFrames = 0;   // PORT (Q62)
            break;
        case GameStateB_15:
            // load another map
            pc->trekStarted = 0;
            pc->mapLoadBool = 1;
            gLeavingTrek = true;
            gMemMakerFlag = true;
            break;
        case GameStateB_4:
            gLeavingTrek = true;
            break;
        case GameStateB_9:
            gLeavingTrek = true;
            nextState = GameStateA_GSM;
            break;
        case GameStateB_10:
            gLeavingTrek = true;
            nextState = GameStateA_11;
            break;
        case GameStateB_11:
            gLeavingTrek = true;
            nextState = GameStateA_Dialog;
            break;
        case GameStateB_13:
            gLeavingTrek = true;
            nextState = GameStateA_13;
            break;
        case GameStateB_12:
            nextState = GameStateA_13;
            break;
        case GameStateB_16:
            gLeavingTrek = true;
            nextState = GameStateA_ContPak;
            break;
        case GameStateB_22:
            if (!GetDelta_TickTrek(&g)) pc->gameStateB = GameStateB_23;
            break;
        case GameStateB_23:
            gLeavingTrek = true;
            nextState = GameStateA_Cinematic;
            break;
        case GameStateB_25:
            nextState = GameStateA_Credits;
            break;
    }
    if (gTrekStateAfterFade != -1 && gGlobals.screenFadeMode == ScreenFade_None) {
        // the fade is done: switch to the waiting state
        pc->gameStateB = gTrekStateAfterFade;
        gTrekStateAfterFade = -1;
    }
    if (gLeavingTrek) {
        // leaving the trek
        Process_queue_B(&gGlobals.QueueB, 1);
        clear_HUD_elements(0);
        gTrekUninitted = true;
        gLeavingTrek = false;
    }
    gTrekFrames++;
    *gg = g;
    return nextState;
}

// Run one trek frame for the end of a cinematic. Returns false (and restarts
// the count) for the first 10 frames.
bool GetDelta_TickTrek(Gfx** gg) {
    u32 delta = 0;
    controller_aidyn* input = NULL;
    gCinematicStartFrames++;
    while (Controller::GetInput(&input, 0)) delta++;
    if (delta == 0) delta = 1;
    if (delta > 6) delta = 6;
    gGlobals.delta = delta;
    *gg = tick_trek_features(*gg, delta);
    if (gCinematicStartFrames < 10) {
        gCinematicStartFrames = 0;
        return false;
    }
    return true;
}

// Is the game paused by a menu, dialogue or text window?
bool isPaused() {
    player_char_struct* pc = &gGlobals.playerCharStruct;
    if (pc->smallerDebugWindow || pc->debugMenuTP || pc->debugMenuActor || pc->debugMenuUnused0 ||
        pc->debugMenuEnemy || pc->debugMenuArena || pc->debugMenuUnused1 || gGlobals.scene.diaClass->menu ||
        pc->text_window || gPopupWidget || freeWidgetFunc)
        return true;
    return false;
}

// Move the player, and open the pause menu (Start) or use an object (A).
void player_control_func(controller_aidyn* input) {
    if (gGlobals.playerCharStruct.gameStateB != GameStateB_3) return;
    if (gGlobals.screenFadeMode != ScreenFade_None) return;
    Actor::Move(gPlayer, input);
    N64Print::Toggle(&gGlobals.DebugQueue, input);
    if ((input->pressed & START_BUTTON) && gGlobals.playerCharStruct.smallerDebugWindow == NULL) {
        if (gPlayer) gPlayer->ani_type = 0;
        if (gTrekFrames < 2) return;
        gGlobals.playerCharStruct.gameStateB = GameStateB_8;
        return;
    }
    if (input->pressed & A_BUTTON) obj_ref_func();
}

// Send a controller input to the open menu, or to the player when none is open.
void small_debug_menu_check(controller_aidyn* input) {
    if (gGlobals.screenFadeMode == ScreenFade_None && !check_some_toggle()) {
        bool wasPaused = isPaused();
        player_char_struct* pc = &gGlobals.playerCharStruct;
        BaseWidget* w = WHANDLE->Control((ControllerFull*)input);
        if (!isPaused() && !wasPaused) player_control_func(input);
        else if (w == NULL) {
            if (gGlobals.scene.diaClass->menu == NULL) pc->playerDat->ani_type = 0;
        } else if (freeWidgetFunc) freeWidgetFunc(w);
        else if (gGlobals.scene.diaClass->menu) run_dialougemode_funcs2(w);
    }
}

// Call `func(arg)` in 3 frames.
void Ofunc_CallLater(void (*func)(u32), u32 arg) {
    OrphanedFuncArg = arg;
    orphanedfuncPointer = func;
    orphanedByte = 3;
}

// Copy the last frame into the pause picture (made if needed). False when memory is short.
bool gPortSnapshotVictory = false;   // PORT (Q64): game.h
bool GetSnapshot_() {
    gPortSnapshotVictory = false;   // PORT (Q64): a new picture (the victory's sets it again after)
    if (gGlobals.pause.screenshot == NULL) {
        if (get_memFree_2() < 40) return false;
        ALLOC(gGlobals.pause.screenshot, 972);
        if (get_memFree_2() > SCREEN_WIDTH * SCREEN_HEIGHT * 2 + 0x10) {
            gGlobals.pause.screenshot->dat.Height = SCREEN_HEIGHT;
            gGlobals.pause.screenshot->dat.Width = SCREEN_WIDTH;
            gGlobals.pause.screenshot->dat.palette = NULL;
            gGlobals.pause.screenshot->dat.unk06 = 0;
            gGlobals.pause.screenshot->dat.format = BORG8_RGBA16;
            gGlobals.pause.screenshot->dat.offset = HALLOC(SCREEN_WIDTH * SCREEN_HEIGHT * 2, 986);
        } else {
            FREE(gGlobals.pause.screenshot, 990);
            return false;
        }
    }
    static const bool snapLog = getenv("AMANN_SNAPSHOT_LOG") != nullptr;   // PORT (Q62): which frame is read
    if (snapLog) Port_Log("snapshot log: the picture read from buffer %d, ticker %u", Graphics::GetBufferChoice(), gGlobals.ticker);
    Graphics::passto_GetGfxLastFrame(gGlobals.pause.screenshot->dat.offset, SCREEN_WIDTH, SCREEN_HEIGHT, 16);
    // PORT (U38): the same frame kept on the GPU at the resolution it was drawn at, shown in this picture's place
    Port_GfxKeepFrame(gGlobals.pause.screenshot->dat.offset);
    QuestData::TakeSnapshot();
    N64PRINT("GetSnapShot()\n");
    return true;
}

// Move the fly-by camera to `pos`, aiming at `aim`. Positions are kept inside
// the current map cell; when the cell changes, the map is moved too.
void Flycam_UpdateCamera(flycamStruct* fly, Camera_struct* cam, vec3f* pos, vec3f* aim) {
    GlobalsSub* vars = &gGlobals.gameVars;
    s16 oldCellX = fly->shortA;
    s16 oldCellZ = fly->shortB;
    Vec3Copy(pos, &fly->posTarget);
    Vec3Copy(aim, &fly->aimTarget);
    s16 cellX = fly->aimTarget.x / vars->mapCellSize.x;
    float cellXf = cellX;
    float offsetX = cellXf * vars->mapCellSize.x;
    float targetY = fly->aimTarget.y;
    s16 cellZ = fly->aimTarget.z / vars->mapCellSize.y;
    fly->aim.y = targetY;
    fly->aim.x = fly->aimTarget.x - offsetX;
    float cellZf = cellZ;
    fly->aim.z = fly->aimTarget.z - cellZf * vars->mapCellSize.y;
    float dx = cellXf * vars->mapCellSize.x;
    fly->pos.y = fly->posTarget.y;
    fly->pos.x = fly->posTarget.x - dx;
    // written this way to match the original: an empty asm (no code) that makes the cell
    // sums wait for the pos stores, and dz worked out before them
    float dz = cellZf * vars->mapCellSize.y;
    fly->shortA = cellX + fly->shortC;
    fly->shortB = cellZ + fly->ShortD;
    fly->pos.z = fly->posTarget.z - dz;
    if (fly->shortA != oldCellX || fly->shortB != oldCellZ) {
        // moved to another cell: move the map objects by whole cells
        // written this way to match the original: `move = shift` copied as three words through a
        // union view of the vectors (a word copy, no float loads)
        union { vec3f v; u32 w[3]; } move;
        STACK_PAD(move);
        union { vec3f v; u32 w[3]; } shift;
        STACK_PAD(shift);
        CLEAR(&shift.v);
        shift.v.x = (oldCellX - fly->shortA) * vars->mapCellSize.x;
        shift.v.z = (oldCellZ - fly->shortB) * vars->mapCellSize.y;
        // Last resort (register pin): the original keeps y's word in $v1, which leaves $v0 for x
        // and $a3 for z (13 differing lines without it).
        u32 y = shift.w[1];
        u32 x = shift.w[0];
        u32 z = shift.w[2];
        move.w[0] = x;
        move.w[1] = y;
        move.w[2] = z;
        set_teleport_obj_A(vars->mapDatA, fly->shortA, fly->shortB, &move.v);
    }
    if (cam) {
        Camera::SetAim(cam, &fly->aim);
        Camera::SetPos(cam, &fly->pos);
        Vec3Sub(&cam->rotation, &fly->aim, &fly->pos);
        Vec2Set(&cam->rotationXZ, cam->rotation.x, cam->rotation.z);
        Vec3Normalize(&cam->rotation);
        Vec2Normalize(&cam->rotationXZ);
    }
}

// Draw the sundial, portraits and the minimap (or the compass outdoors). (`delta` is unused.)
Gfx* draw_hud_elements(Gfx* g, u8 delta) {
    Port_Image2DScope port2d(PORT_2D_HUD);   // PORT (stage F): the 2D filter's kind
    if (gGlobals.scene.diaClass->menu == NULL) {
        player_char_struct* pc = &gGlobals.playerCharStruct;
        {
            Port_PictureSideScope portSide(Port_PictureEdgeSide(-1));   // PORT (O3b): the sundial at the left edge when wide
            g = Sundial::Draw(g);
        }
        g = Portraits::Draw(g, pc->show_portaits);
        GlobalsSub* vars = &gGlobals.gameVars;
        if (gGlobals.minimap.active) {
            gGlobals.minimap.Update(gPlayer->collision.pos.x, gPlayer->collision.pos.y, gPlayer->collision.pos.z);
            if (gGlobals.minimap.ShowMinimap) {
                // PORT (O3c): at the right edge when wide, as the compass (both of the map's sizes are anchored on
                // the right: the big one only reaches further left and up)
                Port_PictureSideScope portSide(Port_PictureEdgeSide(1));
                g = gGlobals.minimap.Render(g);
                return Port_GuideMinimapDraw(g);   // PORT (V2b): the quest guide's dot on the corner map
            }
        }
        if (gGlobals.sky.Type == SkyTypeOutdoor) {
            Port_PictureSideScope portSide(Port_PictureEdgeSide(1));   // PORT (O3b): the compass at the right edge when wide
            g = Compass::Draw(g, &vars->camera.rotationXZ);
            g = Port_GuideCompassDraw(g, &vars->camera.rotationXZ);   // PORT (V2): the quest guide's marks
        }
    }
    return g;
}

// Let game time pass: the world clock, the party's spell effects, rituals and moves.
void TickGameTime(u8 delta) {
    if (!isPaused()) {
        World::IncGameTime(TerrainPointer, delta);
        Party* party = PARTY;
        for (u16 i = 0; i < MAXPARTY; i++) {
            CharSheet* member = party->Members[i];
            if (member) Entity::IncEffects(member, NULL, delta);
        }
        party->DecRitualTimers(1, delta);
        party->TickMoveCounters(delta);
    }
}

// Count down the waiting call (Ofunc_CallLater) and make it at zero.
void TickCallLater(u8 delta) {
    if (orphanedByte && --orphanedByte == 0) {
        orphanedfuncPointer(OrphanedFuncArg);
        orphanedfuncPointer = NULL;
    }
}

// PORT (O4): CUTSCENE SPEED for a talk on the map. A conversation started on the map (talking to someone, a
// thought) runs inside the walking frame, its box a widget over the map; its locked moments (the camera's pans, a
// gesture's wait, people walking: the box hidden, A can't skip) run on this frame's delta, as a scene's run on the
// dialogue state's (L8). Scaled the same way, never past the game's own most (6). Each talk logs its frames.
static int sMapTalkFrames = 0, sMapTalkLocked = 0;
u8 Port_MapTalkDelta(u8 delta) {
    if (!dialougemode_pointer) {
        if (sMapTalkFrames) {
            Port_Log("cutscene speed: map talk: %d frames, %d of them locked", sMapTalkFrames, sMapTalkLocked);
            sMapTalkFrames = sMapTalkLocked = 0;
        }
        return delta;
    }
    bool locked = dialougemode_pointer->controlLock || dialougemode_pointer->timerFlag ||
                  gGlobals.scene.scriptcamera.counter1;
    sMapTalkFrames++;
    if (locked) sMapTalkLocked++;
    int d = Port_EnhanceCutsceneDelta(delta, locked);
    return (u8)(d > 6 ? 6 : d);
}

// Draw and run one frame of the map: world, lens flare, HUD, widgets, time.
Gfx* tick_trek_features(Gfx* g, u8 delta) {
    if (gGlobals.playerCharStruct.gameStateB != GameStateB_5 && gGlobals.playerCharStruct.gameStateB != GameStateB_7 &&
        gGlobals.playerCharStruct.gameStateB != GameStateB_2) {
        g = Graphics::StartDisplay(g, FULL_SCREENSPACE);
        handleZoneEngineFrame(&g, delta, gPlayer);
        fadeFloatMirror = gGlobals.brightness;
        g = Lensflare::Render(g);
        g = draw_hud_elements(g, delta);
        g = N64Print::Draw(g, delta);
        g = tick_and_render_widgets(g);
        g = Port_DialogSkipDraw(g);   // PORT (L9): holding Start to skip a conversation on the map
        g = Port_AutosaveDraw(g);     // PORT (O2): "Autosaving", bottom-right, after an autosave
        g = Port_SprintDraw(g);       // PORT (U84): "Sprint on" / "off" under it, when the key turns it
        g = Port_RecordStepsDraw(g);  // PORT (M20): "Recording", under it, while a story step is recorded
        g = Port_GuideDraw(g);        // PORT (V1): the quest guide's "NEXT:" line (a new step, D-pad Up)
        if (!isPaused()) WanderTick(&gGlobals.wander, delta);
        run_dialougemode_funcs1();
        TickGameTime(delta);
        TickCallLater(delta);
        NewJournalEntryPopup();
    }
    return g;
}

// Remember the newest journal entry.
void SetNewJounalEntry(s16 entry) {
    newestJournal = entry;
}

// Tell the player when a new journal entry was added.
void NewJournalEntryPopup() {
    if (gGlobals.screenFadeMode == ScreenFade_None && gTrekStateAfterFade == -1 && !isPaused() &&
        gGlobals.playerCharStruct.gameStateB == GameStateB_3 && getEventFlag(FLAG_NewJournalEntry)) {
        setEventFlag(FLAG_NewJournalEntry, false);
        TrekTextPopup("A new journal entry has been added.");
    }
}
