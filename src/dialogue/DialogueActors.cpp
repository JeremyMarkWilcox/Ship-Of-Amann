// =============================================================================
// Dialogue commands: actors, cameras and what a conversation does to the game
//
// A conversation (a Borg13 file) is a list of nodes with commands. The
// dialogue engine calls three callbacks set up here:
//   - DialoguePreCallback: actor and camera commands (create an actor, turn
//     it, move the camera to an actor or a reference point)
//   - DialogEvalCallback: questions for branches (is X in the party, event
//     flag, best skill, gold, ...)
//   - DialogCallbackC: actions (set flags, gold, items, start a shop, a
//     battle or training, add a member, heal at camp, ...)
// Plus text helpers: put the hero's name in place of "####################"
// and turn "\xNN" and "\n" escapes into characters.
// (The original file name was ./src/dialogue.cpp.)
//
// Used by: the dialogue engine (dialogmode, DialougeClass), the game setup.
//
// ROM: 0x4FB10-0x509E0 (Rev 1)
// =============================================================================
// BUILD: dialogueActors 4fb10

#include "globals.h"
#include "port/shop_switch.h"   // PORT (U114)
#include "include_rom.h"
#include "dialogue/dialoug.h"
#include "engine/camera/Camera.h"
#include "engine/crash.h"
#include "gameclasses/entity.h"
#include "game/eventFlag.h"
#include "gameclasses/itemID.h"
#include "world/voxelChart.h"
#include "world/ZoneEngine.h"
#include "borg/freeQueue.h"

// Give the camera to a script camera that looks at a player (or a reference
// point), and moves there in `time` frames.
void DialougCreateScriptCamera(s16 time, u16 id, playerData *player, u16 flags, float height) {
    ScriptCam *cam = AllocScriptCamera(&gGlobals.scene.scriptcamera, time);
    cam->aim = &player->positionMirror;
    cam->voxel.camera.refpoint_ID = id;
    cam->flag = 2;
    cam->voxel.camera.CameraFlags |= flags;
    cam->height = height;
    if (id == 0) cam->voxel.camera.refpoint_ID = 0;
    gGlobals.scene.scriptcamera.counter1++;
    gGlobals.scene.scriptcamera.counter0++;
    if (player == NULL) CRASH("NULL Player pointer in CreateScriptCamera()!", "./src/dialogue.cpp");
    GiveCameraToPlayer(player);
}

// Find a conversation's actor by its entity id.
ActorAndID *DialougGetActorAndID(dialougeInstance *inst, Borg13Data *dat, ItemID id) {
    for (u8 i = 0; i < dat->ActorCount; i++) {
        if (inst->actors[i].id == id) return &inst->actors[i];
    }
    return NULL;
}

// Find a party member by entity id.
CharSheet *DialougGetPartyMemberName(ItemID id) {
    // (an empty slot never moves on to the next one: the original loops
    // forever there, but the party fills its slots from the front)
    Party *party = PARTY;
    u16 i = 0;
    while (i < 4) {
        CharSheet *member = party->Members[i];
        if (member == NULL) continue;
        if (member->ID == id) return member;
        i++;
    }
    return NULL;
}

// Free the conversation's actors.
void DialougFreeActors(dialougeInstance *inst, Borg13Data *dat) {
    for (u16 i = 0; i < dat->ActorCount; i++) {
        if (inst->actors[i].pPlayer) {
            Actor::FreePlayer(inst->actors[i].pPlayer);
            inst->actors[i].pPlayer = NULL;
        }
    }
    if (dat->start_func != 0 && dat->start_func != 3) gPlayer = NULL;
}

// Actor and camera commands, run before a node's text.
void DialoguePreCallback(dialougeInstance *inst, Borg13Data *dat, u16 cmd, u16 refpointID) {
    ActorAndID *actor = NULL;
    playerData *player = NULL;
    voxelObject *refpoint = NULL;
    float camHeight = 0.0f;
    u16 time = inst->cameraTime;

    // commands that need the actors' animations stopped first
    u8 stopCommands[] = {B13Com_CreateActor, B13Com_CutToPOV, B13Com_CameraSineToPOV,
                         B13Com_CameraCutTo, B13Com_CameraSineTo, 0xFF};
    STACK_PAD(stopCommands);
    for (u16 i = 0; stopCommands[i] != 0xFF; i++) {
        if (stopCommands[i] == cmd) ShowAllActors();
    }

    // "POV" commands put the camera at an actor's eyes
    bool pov = false;
    u8 povCommands[] = {B13Com_CameraOnPOV, B13Com_CameraAngleToPOV, B13Com_CameraPanToPOV,
                        B13Com_CutToPOV, B13Com_CameraSineToPOV, 0xFF};
    STACK_PAD(povCommands);
    for (u16 i = 0; povCommands[i] != 0xFF; i++) {
        if (povCommands[i] == cmd) {
            actor = DialougGetActorAndID(inst, dat, refpointID);
            if (actor) player = actor->pPlayer;
            camHeight = gEntityDB->GetHeightMinPoint2(actor->id);
            camHeight -= player->scaleRad;
            vec2f back = player->facing;
            STACK_PAD(back);
            Vec2Scale(&back, -0.15f);
            Vec3Set(&player->positionMirror, back.x + player->collision.pos.x,
                    player->collision.pos.y, back.y + player->collision.pos.z);
            if (povCommands[i] == B13Com_CutToPOV) Actor::SetFlag(player, ACTOR_2000);
            pov = true;
            break;
        }
    }
    if (!pov) {
        actor = DialougGetActorAndID(inst, dat, inst->Entid);
        if (actor) player = actor->pPlayer;
        if (player) Vec3Copy(&player->collision.pos, &player->positionMirror);
    }
    if (refpointID) refpoint = get_map_referencepoint(gGlobals.gameVars.borg9DatPointer, refpointID);

    switch (cmd) {
        default:
            CRASH("", "");
            break;
        case B13Com_SetActorFacing: {
            vec2f from;
            STACK_PAD(from);
            vec2f to;
            STACK_PAD(to);
            vec2f dir;
            STACK_PAD(dir);
            if (!player || !refpoint) break;   // PORT FIX: a point the map doesn't have: he keeps facing as he does
            Vec2Set(&from, player->collision.pos.x, player->collision.pos.z);
            Vec2Set(&to, refpoint->header.pos.x, refpoint->header.pos.z);
            Vec2Sub(&dir, &from, &to);
            Vec2Normalize(&dir);
            Actor::SetFacing(player, dir.x, dir.y);
            break;
        }
        case B13Com_CreateActor: {
            u16 borg7 = gEntityDB->GetBorg7(actor->id);
            // PORT FIX: a point the map doesn't have: beside the hero
            const vec3f place = refpoint ? refpoint->header.pos : gPlayer ? gPlayer->collision.pos : vec3f{};
            player = Actor::AllocPlayer(gEntityDB->GetCollideRadius(actor->id), place.x, place.y, place.z, borg7);
            actor->pPlayer = player;
            Actor::CheckCollision(player, 0.0f, 0, 0);
            float scale = gEntityDB->GetScale(actor->id);
            float radius = player->collision.radius;
            player->scale = scale;
            player->flags |= ACTOR_1000 | ACTOR_400;
            player->scaleRad = scale * radius;
            break;
        }
        case B13Com_CameraOn:
            DialougCreateScriptCamera(1, refpointID, player, CamOBJ_CopyAim | CamOBJ_MoveCut, camHeight);
            break;
        case B13Com_CameraAngleTo:
            DialougCreateScriptCamera(time, refpointID, player, CamOBJ_CopyAim | CamOBJ_MovePan, camHeight);
            break;
        case B13Com_CameraPanTo:
            DialougCreateScriptCamera(time, refpointID, player, CamOBJ_CopyAim | CamOBJ_MoveSine, camHeight);
            break;
        case B13Com_CameraTrackOn:
            DialougCreateScriptCamera(time, 0, player, CamOBJ_TrackOn, camHeight);
            break;
        case B13Com_CameraOnPOV:
            DialougCreateScriptCamera(1, 0, player, CamOBJ_CopyAim | CamOBJ_MoveCut, camHeight);
            break;
        case B13Com_CameraAngleToPOV:
            DialougCreateScriptCamera(time, 0, player, CamOBJ_CopyAim | CamOBJ_MoveSine, camHeight);
            break;
        case B13Com_CameraPanToPOV:
            DialougCreateScriptCamera(time, 0, player, CamOBJ_CopyAim | CamOBJ_MovePan, camHeight);
            break;
        case B13Com_CameraCutTo:
            DialougCreateScriptCamera(1, refpointID, player, CamOBJ_CopyPos | CamOBJ_MoveCut, camHeight);
            break;
        case B13Com_CameraSineTo:
            DialougCreateScriptCamera(time, refpointID, player, CamOBJ_CopyPos | CamOBJ_MoveSine, camHeight);
            break;
        case B13Com_CutToPOV:
            DialougCreateScriptCamera(1, 0, player, CamOBJ_CopyPos | CamOBJ_MoveCut, camHeight);
            break;
        case B13Com_CameraSineToPOV:
            DialougCreateScriptCamera(time, 0, player, CamOBJ_CopyPos | CamOBJ_MoveSine, camHeight);
            break;
    }
}

// Answer a branch question about the party.
u32 DialogEvalCallback(dialougeInstance *inst, Borg13Data *dat, u16 cmd, u16 val) {
    u32 ret;
    Party *party = PARTY;
    switch (cmd) {
        default:
            return 0;
        case B13Com_CheckMemberInParty:
            ret = party->IsCharacterInParty(val);
            break;
        case B13Com_CheckEventFlag:
            ret = getEventFlag(val);
            break;
        case B13Com_CheckPartySkill:
            ret = dialougSkillCheck(val);
            if (getEventFlag(3717)) ret = (u16)rand_range(0, 21);
            break;
        case B13Com_CheckForItem:
            ret = party->hasItem(val);
            break;
        case B13Com_CheckBestStat:
            ret = party->BestStat(val);
            break;
        case B13Com_CheckWorstStat:
            ret = party->WorstStat(val);
            break;
        case B13Com_CheckMemberStat:
            ret = party->GetMemberStat(inst->Entid, val);
            break;
        case B13Com_CheckPartySize:
            ret = party->PartySize;
            break;
        case B13Com_CheckPartyGoldU16:
            // PORT (K11j, B22): the gold is capped at 65000 (a check's "no upper limit"), not cut to 16 bits: 65535 in
            // the low half read as 0xFFFF, the script's "no value" mark, and the check had no line to go on to (the
            // debug build's CRASH "Invalid node to evaluate", a freeze in the retail game); and 65536 gold read as none
            ret = party->Gold > 65000 ? 65000 : party->Gold;
            break;
    }
    return ret;
}

// Leave the conversation for another game state.
void dialougemode_0x90_funcs3(u32 state, dialougeInstance *inst, Borg13Data *dat) {
    Dialog_NextGameState(state);
    run_dialougemode_funcs3();
}

// Do an action command.
void DialogCallbackC(dialougeInstance *inst, Borg13Data *dat, u16 cmd, u16 val) {
    playerData *player = NULL;
    voxelObject *refpoint = NULL;
    ActorAndID *actor = DialougGetActorAndID(inst, dat, inst->Entid);
    if (actor) player = actor->pPlayer;
    // PORT (U26, the dialogue tour DL-03): the point is looked up only for the two commands that walk to one. A
    // background scene (a library book) runs after its map is freed: "Return this Book" sets a flag (503), and the
    // lookup of "reference point 503" read the freed map (the ROM got away with it; on PC a crash). bug-b83.txt
    if (val && (cmd == B13Com_ActorWalk || cmd == B13Com_ActorRun))
        refpoint = get_map_referencepoint(gGlobals.gameVars.borg9DatPointer, val);
    Party *party = PARTY;
    switch (cmd) {
        case B13Com_ShowItem: {
            s32 model = get_item_borg5(val);
            if (model != -1) AttachItemToPlayer(player, 0, model);
            break;
        }
        case B13Com_HideItem:
            FreeAttachmentFromPlayer(player, 0);
            break;
        case B13Com_CampHeal:
            party->CampHeal(false);
            dialougemode_pointer->camp_flag = 1;
            if (dat->start_func == 0) {
                gGlobals.screenFadeMode = ScreenFade_In;
                gGlobals.brightness = 0.0f;
                gGlobals.screenFadeSpeed = 1.0f / 60;
            }
            dialougemode_0x90_funcs3(GameStateA_1, inst, dat);
            break;
        case B13Com_SetFlag:
            setEventFlag(val, true);
            break;
        case B13Com_UnsetFlag:
            setEventFlag(val, false);
            break;
        case B13Com_AddGold:
            party->Gold += val;
            PlayAudioSound(&gGlobals.SFXStruct, BORG12_CoinJingle, 0, 1.0f, 300, 0);   // PORT: 1.0 (the effect carries the SFX volume itself; was VolSFX: scaled again)
            break;
        case B13Com_TakeGold:
            if (party->Gold < val) return;
            party->Gold -= val;
            PlayAudioSound(&gGlobals.SFXStruct, BORG12_CoinJingle2, 0, 1.0f, 300, 0);   // PORT: 1.0 (the effect carries the SFX volume itself; was VolSFX: scaled again)
            break;
        case B13Com_AddExp: {
            CharSheet *member = PARTY->GetMemberById(inst->Entid);
            if (member) {
                PlayAudioSound(&gGlobals.SFXStruct, BORG12_ChimeScale, 0, 1.0f, 300, 0);   // PORT: 1.0 (the effect carries the SFX volume itself; was VolSFX: scaled again)
                Entity::AddExp(member, val);
            }
            break;
        }
        case B13Com_AddItem:
            party->Inventory->AddItem(val, 1);
            break;
        case B13Com_TakeItem:
            party->TakeItem(val);
            break;
        case B13Com_AddMember:
            DialougeAddPartyMember(val);
            break;
        case B13Com_RemoveMember:
            party->removeAliveMemberByID(val);
            break;
        case B13Com_Fade35:
            gGlobals.screenFadeSpeed = 1.0f / 60;
            gGlobals.brightness2 = -1.0f;
            gGlobals.screenFadeMode = ScreenFade_3;
            return;
        case B13Com_ApplyStimulus:
            DialogStimulus(val);
            break;
        case B13Com_PlaySFX:
            PlayAudioSound(&gGlobals.SFXStruct, dialoug_SFX[val], 0, 1.0f, 300, 0);   // PORT: 1.0 (the effect carries the SFX volume itself; was VolSFX: scaled again)
            break;
        case B13Com_Shop:
            InitShop();
            Port_ShopSwitchNote(1, dat);   // PORT (U114): does this conversation train too?
            dialougemode_0x90_funcs3(GameStateA_7, inst, dat);
            break;
        case B13Com_Battle:
            encounterDat_func();
            dialougemode_0x90_funcs3(GameStateA_Combat, inst, dat);
            break;
        case B13Com_Train:
            init_skill_trainer();
            Port_ShopSwitchNote(2, dat);   // PORT (U114): does this conversation sell too?
            dialougemode_0x90_funcs3(GameStateA_5, inst, dat);
            break;
        case B13Com_EndDialoug:
            dialougemode_0x90_funcs3(GameStateA_1, inst, dat);
            break;
        case B13Com_RandDialog: {
            // a random line, kept the same while the player stays nearby
            Borg13Header *lines = loadBorg13(val);
            if (lines) {
                float roll = (f32)rand_range(0, 100) / 100.0f;
                if (dialougemode_pointer->voxIndex != 0x7FFF) {
                    VoxelChartEntry *chart = some_ref_obj_lookup_func(
                        dialougemode_pointer->voxIndex, dialougemode_pointer->mapDatA,
                        dialougemode_pointer->mapShort1, dialougemode_pointer->mapShort2, 0x11,
                        VOXEL_Dialouge);
                    if (chart) {
                        roll = chart->savedFloat;
                        chart->framesLeft = 10;
                    } else {
                        chart = passto_WriteTo_VoxelChart(
                            dialougemode_pointer->voxIndex, dialougemode_pointer->mapDatA,
                            dialougemode_pointer->mapShort1, dialougemode_pointer->mapShort2, 0x11,
                            VOXEL_Dialouge, 10);
                        chart->savedFloat = roll;
                    }
                }
                ShowDialogLineAt(inst, lines->dat, roll);
                Borg13Header *done = lines;
                FREEQB13(done);
            }
            break;
        }
        case B13Com_Unimplemented49:
            CRASH("Dialogue Command executed!\nThis command has not been implemented yet!",
                  "./src/dialogue.cpp");
            break;
        case B13Com_ActorWalk:
        case B13Com_ActorRun: {
            // PORT FIX: a point the map doesn't have: he is where he goes, so the talk goes on (the original read the
            // point's place at NULL)
            if (!player) break;
            const vec3f& to = refpoint ? refpoint->header.pos : player->collision.pos;
            Actor::SetAiDest(player, to.x, to.z, 1.0f, cmd == B13Com_ActorWalk);
            DialogHideMenuWhileMoving();
            break;
        }
        case B13Com_58:
            set_some_borg13_flag();
            break;
        case B13Com_57:
            DialogHideMenu(val);
            break;
        case B13Com_53:
        case B13Com_55:
            break;
    }
}

// Find the 20 '#' placeholder for the hero's name.
char *DialougFindPlayerNameSpace(char *str) {
    s32 len = strlen(str);
    if (len < 20) return NULL;
    char *end = str + len - 20;
    while (str != end) {
        if (*str == '#') {
            int i = 19;
            while (i > 0 && str[i] == '#') i--;
            if (i == 0) return str;
        }
        str++;
    }
    return NULL;
}

// Put the hero's name into every placeholder of a text.
void DialougInsertPlayerName(char *str) {
    if (str == NULL || strlen(str) == 0) return;
    // (each placeholder is 20 characters long)
    for (; (str = DialougFindPlayerNameSpace(str)) != NULL; str += 20) {
        for (int i = 0; i < (int)strlen(PARTY->Members[0]->name); i++) str[i] = PARTY->Members[0]->name[i];
    }
}

// Turn "\xNN" (a hex character) and "\n" (new line) into the characters,
// filling the rest with '#' (which the text widgets skip).
void some_string_func(char *str) {
    if (str == NULL || strlen(str) == 0) return;
    // (written this way to match the original: str[1] is read again for each test,
    // not kept in a variable)
    while (*str) {
        if (*str == '\\') {
            if (str[1] != '\0') {
                if (str[1] == 'x' && str[2] && str[3]) {
                    u8 low = str[3];
                    u8 value = str[2];
                    if (value >= 'B') value -= 55;
                    else value -= '0';
                    value <<= 4;
                    if (low >= 'B') low -= 55;
                    else low -= '0';
                    *str = value + low;
                    str[1] = '#';
                    str[2] = '#';
                    str[3] = '#';
                    str += 4;
                    continue;
                }
            }
            if (*str == '\\') {
                if (str[1] != '\0') {
                    if (str[1] == 'n') {
                        *str = '\n';
                        str[1] = '#';
                        str += 2;
                        continue;
                    }
                }
            }
        }
        str++;
    }
}
