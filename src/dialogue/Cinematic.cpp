// =============================================================================
// Cinematics: the animated story scenes
//
// A cinematic (the opening, Shadow, Roog, the ending) is a list of Borg6
// animated scenes with music, captions and fades between them (tables in the
// game's data: gCinematicPointers, sCFadePs). Cinematic::Load starts one;
// the game state then calls Cinematic::Tick every frame: it plays the scenes
// one after the other (Start or B skips), and at the end sets the
// cinematic's event flag and picks the next game state (the world map's
// opening dialogue, the credits, ...). The fade functions draw a coloured
// rectangle over the screen that fades in or out at set times.
//
// Used by: the game state machine (title screen, dialogue mode, endings).
//
// ROM: 0x543B0-0x55010 (Rev 1)
// =============================================================================
// BUILD: cinematic 543b0

#include "globals.h"
#include "dialogue/cinematics.h"
#include "world/sky.h"
#include "engine/memaker.h"
#include "borg/SceneData.h"
#include "world/ZoneEngine.h"
#include "borg/freeQueue.h"
#include "game/eventFlag.h"
#include "gameclasses/entity.h"
#include "borg/borg8.h"
#include "borg/borg9.h"
#include "borg/borg12.h"
#include "lib/stringN64.h"
#include "debug/N64Print.h"

// Start cinematic `id`; afterwards do `cswitch` (enum_cinematic_switch).
void Cinematic::Load(u16 id, u16 cswitch, s32 nextGameState) {
    CinematicStruct *cine = &gGlobals.scene.cinematic;
    CinematicPointers *data = &gCinematicPointers[id];
    CLEAR(cine);
    cine->borg6enums = data->borg6;
    cine->SeqenceFlags = data->flags;
    cine->borg12enums = data->borg12;
    cine->clippingPlanes = data->planes;
    cine->scene_switch = 1;
    cine->CSwitch = cswitch;
    cine->nextGameState = nextGameState;
    clear_sfx_entries(&gGlobals.SFXStruct, 1);
    InitFade(id);
}

// One frame of the cinematic game state. Returns the next game state.
u16 Cinematic::Tick(Gfx **GG) {
    u16 state = gGlobals.gameStateA;
    CinematicStruct *cine = &gGlobals.scene.cinematic;
    Gfx *g = *GG;
    if (cinematic_init_flag) {
        noop_8005cfac();
        if (gGlobals.QueueA.items) return state;  // wait for the free queue
        cinematic_init_flag = false;
        GetName();
    }
    u16 delta = Control();
    switch (cine->Bstart) {
        case 1:
            if (cine->scene_switch) {
                cine->scene_switch = 0;
                delta = 1;
                LoadNextScene();
            }
            if (cine->Borg6 && cine->sceneDat) {
                if (cine->sceneDat->aniTime + delta >= cine->Borg6->dat->aniLength - 1) {
                    // the scene has ended: load the next one
                    FreeScene();
                    cine->scene_switch = 1;
                } else {
                    g = Render(g, delta);
                    g = Fade(g, delta);
                }
            }
            break;
        case 0:
            // skipped
            FreeScene();
            cine->Bstart = 2;
            break;
        case 2:
            cinematic_skip_flag = true;
            break;
    }
    if (cinematic_skip_flag) {
        cinematic_init_flag = true;
        cinematic_skip_flag = false;
        state = EndCase();
    }
    *GG = N64Print::Draw(g, delta);
    return state;
}

// Free the current scene, its animation and its music.
void Cinematic::FreeScene(void) {
    CinematicStruct *cine = &gGlobals.scene.cinematic;
    if (cine->Borg6) {
        unlinkBorg6(cine->Borg6);
        FREEQB6(cine->Borg6);
    }
    if (cine->sceneDat) FREEQSCENE(cine->sceneDat);
    if (cine->BGM) {
        DCM::Remove(cine->BGIndex, cine->BGId);
        FREEQB12(cine->BGM);
    }
}

// Set up for playing: stop the map music, free the map's memory and start
// the captions (with the hero's name).
u16 Cinematic::GetName(void) {
    char name[256];
    CinematicStruct *cine = &gGlobals.scene.cinematic;
    cine->Bstart = 1;
    Sky::SetBackgroundType(SkyType2, 0, 0.0f);
    if (gGlobals.gameVars.BGM) {
        // stop the map music; it starts again afterwards
        s16 next = gGlobals.gameVars.Borg12Next2;
        clear_music_values(1);
        gGlobals.gameVars.Borg12Next = next;
    }
    N64memset(name, 0, sizeof(name));
    if (PARTY && PARTY->Members[0]) N64strcpy(name, PARTY->Members[0]->name);
    MemoryMaker::Unload();
    CinematicText::Init(name);
    return Controller::GetDelay(0);
}

// The cinematic is over: set its event flag and pick the next game state.
u32 Cinematic::EndCase(void) {
    CinematicStruct *cine = &gGlobals.scene.cinematic;
    u16 i;
    CinematicText::Free();
    MemoryMaker::Reload();
    u32 *scenes = cine->borg6enums;
    for (i = 0; scenes[i] != 0; i++) {}  // the flag sits after the last scene
    setEventFlag(cine->SeqenceFlags[i], true);
    Sky::ResetColors();
    switch (cine->CSwitch) {
        case CSwitch_WorldMap:
            return LoadMap();
        case CSwitch_Credits:
            return LoadCredits();
        case CSwitch_TrueName:
            return TrueName();
        case CSwitch_ToMenu:
            return ToMenu();
        case CSwitch_CineDat:
            return GetSomeDat();
        default:
            return cine->nextGameState;
    }
}

// Read the controller: Start or B skips. Returns the frame's length.
u16 Cinematic::Control(void) {
    controller_aidyn *cont = NULL;
    u16 delta = 0;
    CinematicStruct *cine = &gGlobals.scene.cinematic;
    while (Controller::GetInput(&cont, 0)) {
        if (cont->pressed & (START_BUTTON | B_BUTTON)) cine->Bstart = 0;
        delta++;
    }
    if (delta == 0) delta = 1;
    return delta;
}

// Draw the sky, the scene and the captions.
Gfx *Cinematic::Render(Gfx *g, u16 delta) {
    CinematicStruct *cine = &gGlobals.scene.cinematic;
    g = Sky::RenderSky(g, delta);
    g = Graphics::StartDisplay(g, FULL_SCREENSPACE);
    Scene::SetSpeed(cine->sceneDat, delta);
    TickSceneAnimation(cine->sceneDat);
    g = gsAnimationDataMtx(g, cine->sceneDat);
    g = BorgAnimDrawScene(g, cine->sceneDat);
    CinematicText::IncRuntime(&g, delta);
    CinematicText::NextLine();
    CinematicText::Render(&g, delta);
    return g;
}

// Load the next scene with its captions, music and clipping planes.
void Cinematic::LoadNextScene(void) {
    CinematicStruct *cine = &gGlobals.scene.cinematic;
    if (cine->borg6enums[cine->tally] == 0) {
        cine->Bstart = 0;  // that was the last one
        return;
    }
    CinematicText::Sequence(cine->SeqenceFlags[cine->tally]);
    NextFadeTally();
    if (cine->borg12enums[cine->tally] != (u32)-1) {
        cine->BGM = loadBorg12(cine->borg12enums[cine->tally]);
        DCM::Add(&cine->BGIndex, &cine->BGId, &cine->BGM->dat->sub, 0xFF, 0x80, 1, -1, 0);
        // as loud as the louder of the music and sound volumes
        // (the music volume passes through two copies before it is kept: that gives the
        // ROM's registers)
        u8 index = cine->BGIndex;
        u32 conv = gGlobals.VolBGM * 255.0f;
        u32 vol = conv;
        u32 music = vol;
        vol = gGlobals.VolSFX * 255.0f;
        if ((u8)vol < (u8)music) vol = music;
        DCM::Start(index, cine->BGId, vol);
    }
    cine->Borg6 = loadBorg6(cine->borg6enums[cine->tally]);
    cine->sceneDat = BorgAnimLoadScene(cine->Borg6->dat->borg5);
    Scene_SetBorg6(cine->sceneDat, cine->Borg6);
    Scene::SetFlag10(cine->sceneDat);
    Scene::UnsetFlag80(cine->sceneDat);
    Scene::SetNearFarPlanes(cine->sceneDat, cine->clippingPlanes[cine->tally][0],
                            cine->clippingPlanes[cine->tally][1]);
    cine->tally++;
}

// After the opening: start the opening dialogue on the map chunk the hero
// starts on.
u16 Cinematic::LoadMap(void) {
    Borg9Header *map = loadBorg9(BORG9_Overworld_I08);
    Borg9Data *zone = &map->dat;
    dialoug_dat *dia = NULL;
    for (s16 i = 0; i < zone->voxelObjCount; i++) {
        if (zone->voxelObjs[i].header.type == VOXEL_Dialouge &&
            zone->voxelObjs[i].dialoug.borg_13 == BORG13_OpeningDialog)
            dia = &zone->voxelObjs[i].dialoug;
    }
    dialoug_func(dia->borg_13, dia->RefPointID, dia->MapDatA, dia->MapShortA, dia->MapShortB, 0x7FFF);
    remove_borg_9(map);
    return GameStateA_Dialog;
}

// After the ending: roll the credits.
u16 Cinematic::LoadCredits(void) {
    gGlobals.pause.creditsByte = 2;
    return GameStateA_Credits;
}

// After Roog's cinematic: Alaron learns his true name.
u16 Cinematic::TrueName(void) {
    CharSheet *alaron = PARTY->GetMemberById(gEntityDB->entities[EntInd_Alaron].ID);
    if (alaron == NULL) return GameStateA_1;
    alaron->EXP->flags |= CHAR_TrueName;
    return GameStateA_1;
}

// Go on to the given game state.
u32 Cinematic::ToMenu(void) {
    return gGlobals.scene.cinematic.nextGameState;
}

// (does nothing)
void noop_8005cfac(void) {}

// Go on to the given game state.
u32 Cinematic::GetSomeDat(void) {
    return gGlobals.scene.cinematic.nextGameState;
}

// Reset the fades for cinematic `id`.
void Cinematic::InitFade(u16 id) {
    sCFadeP = sCFadePs[id];
    sCFadeCol.R = 0;
    sCFadeCol.G = 0;
    sCFadeCol.B = 0;
    sCFadeCol.A = 0;
    sCFades16 = 0;
    sCFadeFloat = 0.0f;
    sCFadeSpeed = 0.0f;
    sCFadeRuntime = 0;
    sCFadeTally = 0;
}

// A new scene starts: count it and restart its clock.
void Cinematic::NextFadeTally(void) {
    sCFadeRuntime = 0;
    sCFadeTally++;
}

// The ROM has 8 unused zero bytes here in this file's constants (nothing refers to
// them; maybe an unused constant of the original). They keep Fade's constants at
// their ROM addresses.
__asm__(".section .rodata\n\t.align 3\n\t.word 0, 0\n\t.text");

// Start the scene's next fade when its time comes, and draw the fade.
Gfx *Cinematic::Fade(Gfx *g, u16 delta) {
    u16 old = sCFadeRuntime;
    CinematicFade *fade = sCFadeP;
    sCFadeRuntime += delta;
    if (fade->index == sCFadeTally) {
        s32 start = fade->runtime * 2;
        if (sCFadeRuntime >= start && start >= old) {
            u16 length = fade->fadeTime * 2 - 4;
            u16 total = fade->exitTime * 2 + 0x40;
            if (fade->fadeTime < 5) {
                length = fade->fadeTime * 2;
                total = fade->exitTime * 2;
            }
            delta += sCFadeRuntime - start;
            sCFades16 = total + length;
            sCFadeSpeed = 1.0 / (f32)length;
            switch (fade->fadeType) {
                case CFade_None:
                    sCFadeSpeed = -sCFadeSpeed;
                    sCFadeFloat = 1.0f;
                    break;
                case CFade_Black:
                    sCFadeCol.R = 0;
                    sCFadeCol.G = 0;
                    sCFadeCol.B = 0;
                    sCFadeFloat = 0.0f;
                    break;
                case CFade_White:
                    sCFadeCol.R = 0xFF;
                    sCFadeCol.G = 0xFF;
                    sCFadeCol.B = 0xFF;
                    sCFadeFloat = 0.0f;
                    break;
                case CFade_Red:
                    sCFadeCol.R = 0xFF;
                    sCFadeCol.G = 0;
                    sCFadeCol.B = 0;
                    sCFadeFloat = 0.0f;
                    break;
            }
            sCFadeP++;
        }
    }
    if (sCFades16) {
        sCFades16 -= delta;
        if (sCFades16 < 0) sCFades16 = 0;
        sCFadeFloat += sCFadeSpeed * (f32)delta;
        if (sCFadeFloat > 1.0f) sCFadeFloat = 1.0f;
        if (sCFadeFloat < 0.0f) sCFadeFloat = 0.0f;
        sCFadeCol.A = sCFadeFloat * 255.0f;
        if (sCFadeCol.A) {
            g = RSPFUNC6(g);
            g = DrawRectangle(g, FULL_SCREENSPACE, sCFadeCol.R, sCFadeCol.G, sCFadeCol.B, sCFadeCol.A);
        }
    }
    return g;
}
