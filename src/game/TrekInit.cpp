// =============================================================================
// Game flow: starting and ending the "trek" (walking around on a map)
//
// initGameTrek sets up everything the map view needs when the player arrives
// on a map: the HUD (minimap, compass, sundial, portrait border), the
// wandering monsters, the zone engine, the player's actor and the camera.
// clear_HUD_elements frees it all again when the player leaves.
//
// Used by: the game state machine (gametrek.cpp starts and ends the trek).
//
// ROM: 0x21A70-0x21DA0 (Rev 1); yaml name "gametrekInit"
// Both functions match.
// =============================================================================
// BUILD: gametrekInit 21a70

#include "globals.h"
#include "game/game.h"
#include "world/compass.h"
#include "ui/portraits.h"
#include "world/ZoneEngine.h"
#include "world/wander.h"
#include "world/sky.h"
#include "audio/SFX.h"
#include "dialogue/dialoug.h"
#include "port/enhance.h"   // PORT (L7): battle fades
#include "port/pad.h"   // PORT (U35): the room cameras

// Clear the debug window only on the first trek (its data is still in the ROM's data block).
u32 gametrek_flag1;  // PORT: was extern (N64 data block). initial values from ROM 0xDBCC4, filled at start-up (port/data_image.h)

// Set up the map view: HUD, wanderers, zone engine, player and camera.
void initGameTrek() {
    player_char_struct* pc = &gGlobals.playerCharStruct;
    GlobalsSub* vars = &gGlobals.gameVars;
    // (the player is read through pc, and in a few places through gPlayer, as in the ROM)
    gInTrek = true;
    if (gExpPakFlag) set_AnimCache(3);
    else set_AnimCache(1);
    pc->show_portaits = 1;
    MINIMAP.Toggle(1);
    Compass::Init();
    Sundial::Init();
    Portraits::InitBorder();
    Gsprintf("GameTrekInit WanderHead\n");
    WanderHead(&gGlobals.wander, 39);
    InitZoneEngine(GameMode_Trek, pc->mapLoadBool);
    pc->gameStateB = GameStateB_3;
    if (dialoug_ended_to_state7) {
        pc->gameStateB = GameStateB_7;
        dialoug_ended_to_state7 = 0;
    }
    pc->playerDat = Actor::AllocPlayer(pc->collisionRadius, vars->playerPos2d.x, 10.0,
                                 vars->playerPos2d.y, pc->player_form);
    pc->playerDat->combatAlly = true;
    if (pc->mapLoadBool) {
        // coming from another map (or a saved game): use the stored place and camera
        pc->playerDat->facing = vars->MapFloatDatEntry.playerVec2;
        pc->playerDat->facingMirror = vars->MapFloatDatEntry.playerVec2;
        pc->playerDat->collision.pos = vars->MapFloatDatEntry.playerVec3;
        Camera::SetPos(&gCamera, &vars->MapFloatDatEntry.cameraVec3);
        Camera::SetAim(&gCamera, &pc->playerDat->collision.pos);
    } else {
        // a new map: put the camera on the player
        Camera::SetPos(PHANDLE.camera, &gPlayer->collision.pos);
        Actor::CheckCollision(pc->playerDat, 0.0, 0, 0);
        Vec3Copy(&gPlayer->collision.pos, &gCamera.aimTarget);
        Vec3Copy(&gPlayer->collision.pos, &gCamera.aim);
        gCamera.snapCount = 1;
    }
    GiveCameraToPlayer(pc->playerDat);
    gCamera.snapCount = 1;
    SaveEngineZone(pc->playerDat, &vars->MapFloatDatEntry);
    mapFloatDat_copy(&vars->MapFloatDatEntry);
    pc->debugMenuUnused1 = NULL;
    pc->debugMenuTP = NULL;
    pc->debugMenuActor = NULL;
    pc->debugMenuUnused0 = NULL;
    pc->debugMenuEnemy = NULL;
    pc->debugMenuArena = NULL;
    if (gametrek_flag1) {
        pc->smallerDebugWindow = NULL;
        gametrek_flag1 = false;
    }
    pc->text_window = NULL;
    pc->mapLoadBool = 1;
    if (pc->trekStarted) gGlobals.brightness = 0.0;
    pc->trekStarted = 1;
    gGlobals.screenFadeMode = ScreenFade_In;
    gGlobals.screenFadeSpeed = 1.0f / 30;
    if (Port_EnhanceTakeBattleReturn()) {   // PORT (L7): back on the map after a battle (BATTLE FADES: x3)
        gGlobals.screenFadeSpeed = Port_EnhanceBattleFadeSpeed(gGlobals.screenFadeSpeed);
        Port_BattleTimeMark("back on the map");
    }
    Port_PadRoomCameraArrival();   // PORT (U35): the room places the camera first
    N64PRINT("InitGameTrek() completed.\n");
}

// Leave the map view: free the HUD, the player, the zone engine and the wanderers.
// (`keepMusic`: don't stop the map music, even after a game over.)
void clear_HUD_elements(u16 keepMusic) {
    Process_queue_B(&gGlobals.QueueB, 1);
    // (through a pointer: the ROM reaches the player from the queue's address, not
    // from a base for all of gGlobals)
    playerData** player = &gPlayer;
    SaveEngineZone(*player, &gGlobals.gameVars.MapFloatDatEntry);
    Compass::Free();
    Sundial::Free();
    Portraits::FreeBorder();
    Actor::FreePlayer(*player);
    *player = NULL;
    bool stopMusic = gGlobals.playerCharStruct.gameStateB == GameStateB_11;
    if (keepMusic) stopMusic = false;
    FreeZoneEngine(stopMusic);
    clear_sfx_entries(&gGlobals.SFXStruct, true);
    FreeAllWanderers(&gGlobals.wander);
    FreeWanderHead(&gGlobals.wander);
    Sky::SetBackgroundType(SkyType2, 0, 0.0);
    gPlayer = NULL;
    gInTrek = false;
}

// PORT: fills this file's data-block globals at start-up (generated; see port/data_image.h).
#include "port/data/game_TrekInit.inc"
