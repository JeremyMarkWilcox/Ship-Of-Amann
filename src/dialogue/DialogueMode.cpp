// =============================================================================
// Dialogue mode: the game state that runs a conversation or a cutscene
//
// dialoug_func starts a conversation (a Borg13 file). The game then switches
// to the dialogue game state (Dialog_GameState): it reads the controller,
// lets the dialogue widgets work, renders either the map or a plain
// background, and when the conversation ends it frees everything and says
// which game state comes next (back to the map, a shop, a battle, training,
// a cinematic, ...).
// What happens at each step depends on the conversation's "start function"
// (start_func, 0-4): 0 = talking to someone on the map, 1 = a prescripted
// scene on a map, 3 = a short one-liner, 2 and 4 = scenes on a background.
// The steps for each kind (start, every frame, menu, ..., leave) are function
// tables, funcs0..funcs5,
// set up by get_dialougemode_funcs.
// (The original file name was ./src/dialogmode.cpp.)
//
// Used by: the map (talk to someone, step on a dialogue trigger), the game
// state machine, the dialogue commands (DialogueActors.cpp).
//
// ROM: 0x50AB0-0x52C20 (Rev 1)
// =============================================================================
// BUILD: dialogueMode 50ab0

#include "globals.h"
#include "port/shop_switch.h"   // PORT (U114)
#include "dialogue/dialoug.h"
#include "game/game.h"
#include "engine/camera/Camera.h"
#include "dialogue/cinematics.h"
#include "world/borgMaps.h"
#include "world/ZoneEngine.h"
#include "world/vobjects.h"
#include "world/voxelChart.h"
#include "data/shopdb.h"
#include "world/wander.h"
#include "world/world.h"
#include "gameclasses/entity.h"
#include "game/eventFlag.h"
#include "gameclasses/itemID.h"
#include "engine/heapN64.h"
#include "borg/freeQueue.h"
#include "lib/stringN64.h"
#include "debug/N64Print.h"
#include "borg/allocQueue.h"
#include "ui/widgets/PauseWidget.h"
#include "gameclasses/GenericInventory.h"
#include "port/enhance.h"   // PORT (L8): CUTSCENE SPEED
#include "port/dialog_skip.h"   // PORT (L9): the hold bar
#include "port/port_log.h"   // PORT (N2)

// PORT: declared before use (defined below)
bool dialougmode_struct_init(u32 BorgID, u16 RefPointID, s16 MapDatA, s16 MapShortA, s16 MapShortB, u16 voxIndex);

#define FILENAME "./src/dialogmode.cpp"

// Start a conversation: load it, put the hero's name into its texts and run
// its first step. Also notes which encounter or death scene it belongs to.
void dialoug_func(u32 BorgID, u16 RefPointID, s16 MapDatA, s16 MapShortA, s16 MapShortB, u16 voxIndex) {
    // conversations that start a scripted fight: {conversation, encounter}
    u16 fights[] = {BORG13_GoblinAmbush, FLAG_GoblinAmbush, BORG13_LugashIntro, FLAG_LugashFight, 0xFFFF, 0xFFFF};
    STACK_PAD(fights);
    if (dialougemode_pointer) return;
    Port_Log("dialogue %u starts (on map %d cell (%d, %d), reference point %u, object %u)", BorgID, MapDatA, MapShortA, MapShortB, RefPointID, voxIndex);   // PORT (N2): which scene ran
    LoadDialougBorg(BorgID);
    if (borg_13_pointer && borg_13_pointer->dat) Port_Log("dialogue %u is data ID %u (the \"dialogue <ID> line\" lines below)", BorgID, borg_13_pointer->dat->ID);   // PORT (the dialogue tour)
    for (int i = 0; fights[i] != 0xFFFF; i += 2) {
        if (BorgID == fights[i]) {
            gGlobals.encounterDat.EncounterID = fights[i + 1];
            break;
        }
    }
    if (!dialougmode_struct_init(BorgID, RefPointID, MapDatA, MapShortA, MapShortB, voxIndex)) {
        passto_borg13_free(borg_13_pointer);
        borg_13_pointer = NULL;
        return;
    }
    u16 i;
    for (i = 0; i < borg_13_pointer->dat->CmdCount; i++) {
        DialougInsertPlayerName(get_borg_13_text(borg_13_pointer->dat, i));
        some_string_func(get_borg_13_text(borg_13_pointer->dat, i));
    }
    dialougemode_pointer->funcs0[dialougemode_pointer->func_index]();
    // what follows this scene (load_one_of_two_cinematics): 1 the ending and the credits, 2 the title (Alaron died),
    // 3 the dragon's true name
    // PORT FIX: the list's own fields. The original read it as 32-bit numbers, which on PC gave the padding (0): the
    // ending never came, and after the death scene the player was back on the map
    whoDied_short = 0;
    for (i = 0; borg_short_list[i].borg_13 != (u32)-1; i++) {
        if (BorgID == borg_short_list[i].borg_13) {
            whoDied_short = borg_short_list[i].some_num;
            break;
        }
    }
}

// Run the current conversation kind's "end" step.
void run_dialougemode_funcs3(void) {
    freeWidgetFunc = NULL;
    if (dialougemode_pointer) dialougemode_pointer->funcs3[dialougemode_pointer->func_index]();
}

// Replace the running conversation with another one.
void CreateNewDialouge_(u32 id) {
    FREEQB13(borg_13_pointer);
    borg_13_pointer = loadBorg13(id);
    Borg13Data *dat = borg_13_pointer->dat;
    dialougemode_pointer->borg13_dat = dat;
    SetDialogueScript(gGlobals.scene.diaClass, dat);
    NextDialogStep(&dialougemode_pointer->inst, dialougemode_pointer->borg13_dat, 0);
}

// Render the closing frames of a scene until the screen has faded out.
Gfx *RenderDialogFadeOut(Gfx *g, u16 delta) {
    switch (dialougemode_pointer->borg13_dat->start_func) {
        case 1:
            g = Graphics::StartDisplay(g, FULL_SCREENSPACE);
            handleZoneEngineFrame(&g, delta, NULL);
            if (gGlobals.screenFadeMode == 0) dialougemode_pointer->state = 3;
            break;
        case 2:
            Sky::ResetColors();
            g = Graphics::StartDisplay(g, FULL_SCREENSPACE);
            g = Graphics::SomeOtherInit(g, FULL_SCREENSPACE, 0, 0, 0, 0);
            g = DialogDrawWidgets(g, delta, true);
            if (gGlobals.screenFadeMode == 0) dialougemode_pointer->state = 3;
            break;
        default:
            dialougemode_pointer->state = 3;
    }
    return g;
}

// The dialogue game state: start, run, fade out and leave a conversation.
int Dialog_GameState(Gfx **GG) {
    Gfx *g = *GG;
    u8 delta = 0;
    switch (dialougemode_pointer->state) {
        case 0:
            dialoug_active = true;
            dialougemode_pointer->state = 1;
            run_dialougemode_funcs4();
            return GameStateA_Dialog;
        case 1:
            run_dialougemode_funcs1();
            g = Graphics::StartDisplay(g, FULL_SCREENSPACE);
            delta = cutScene_control_func();
            // PORT (L8): CUTSCENE SPEED: while the menu is hidden (a script camera, a gesture's timer, actors moving:
            // the moments A can't skip) a frame counts for 1.5 / 2 of the game's frames; reading time as shipped
            delta = (u8)Port_EnhanceCutsceneDelta(delta, dialougemode_pointer->controlLock || dialougemode_pointer->timerFlag ||
                                                             gGlobals.scene.scriptcamera.counter1);
            gGlobals.delta = delta;
            DialogWorldFrame(&g, delta);
            g = DialogDrawWidgets(g, delta, false);
            g = Port_DialogSkipDraw(g);   // PORT (L9): holding Start to skip
            *GG = g;
            break;
        case 2: {
            controller_aidyn *cont = NULL;
            ContDelta(cont, delta);
            gGlobals.delta = delta;
            g = RenderDialogFadeOut(g, delta);
            *GG = g;
            break;
        }
        case 3:
            dialoug_next_gamestate = dialougemode_pointer->nextGameState;
            run_dialougemode_funcs5();
            dialoug_active = false;
            if (dialoug_next_gamestate == GameStateA_7) {
                dialoug_ended_to_state7 = true;
                dialoug_next_gamestate = GameStateA_1;
            }
            return dialoug_next_gamestate;
        default:
            break;
    }
    return GameStateA_Dialog;
}

// Run the current conversation kind's "every frame" step.
void run_dialougemode_funcs1(void) {
    if (borg_13_pointer && dialougemode_pointer) {
        dialougemode_pointer->funcs1[dialougemode_pointer->func_index]();
        dialougemode_pointer->stimulusThisFrame = 0;
    }
}

// Run the current conversation kind's "widget chosen" step.
void run_dialougemode_funcs2(BaseWidget *w) {
    if (dialougemode_pointer) dialougemode_pointer->funcs2[dialougemode_pointer->func_index](w);
}

// The party's best level in a skill, for skill-check branches. Kept in the
// voxel chart so walking away and back doesn't give a new roll.
u8 dialougSkillCheck(u8 skill) {
    if (dialougemode_pointer->partySkillLvls[skill] == 0xFF) {
        dialougemode_pointer->partySkillLvls[skill] = PARTY->SkillCheck(skill);
        if (skill == SKILL_Troubador) return dialougemode_pointer->partySkillLvls[SKILL_Troubador];
        if (dialougemode_pointer->voxIndex != 0x7FFF) {
            VoxelChartEntry *chart = some_ref_obj_lookup_func(
                dialougemode_pointer->voxIndex, dialougemode_pointer->mapDatA, dialougemode_pointer->mapShort1,
                dialougemode_pointer->mapShort2, 0x11, skill + 0x49);
            if (chart) {
                dialougemode_pointer->partySkillLvls[skill] = chart->savedInt;
                chart->framesLeft = 10;
            } else {
                chart = passto_WriteTo_VoxelChart(
                    dialougemode_pointer->voxIndex, dialougemode_pointer->mapDatA, dialougemode_pointer->mapShort1,
                    dialougemode_pointer->mapShort2, 0x11, skill + 0x49, 10);
                chart->savedInt = dialougemode_pointer->partySkillLvls[skill];
            }
        }
    }
    return dialougemode_pointer->partySkillLvls[skill];
}

// Give control back to the dialogue menu once actors and cameras are done.
void DialogReturnControl(void) {
    if (dialougemode_pointer && dialougemode_pointer->controlLock && !dialougemode_pointer->timerFlag &&
        gGlobals.scene.scriptcamera.counter1 == 0) {
        dialougemode_pointer->controlLock = 0;
        gGlobals.scene.diaClass->ResumeAfterPause();
    }
}

// Hide the dialogue menu while actors move.
void DialogHideMenuWhileMoving(void) {
    if (!dialougemode_pointer->controlLock) {
        dialougemode_pointer->controlLock = true;
        WHANDLE->FreeWidget(gGlobals.scene.diaClass->menu);
        gGlobals.scene.diaClass->menuShown = 0;
        gGlobals.scene.diaClass->SetUnk20();
    }
}

// Hide the dialogue menu for `time` frames.
void DialogHideMenu(u32 time) {
    dialougemode_pointer->timerFlag = true;
    dialougemode_pointer->timer9c = time;
    DialogHideMenuWhileMoving();
}

// Set the game state that follows the conversation.
void Dialog_NextGameState(u32 state) {
    dialougemode_pointer->nextGameState = state;
}

// Set up the encounter for a battle started by the conversation.
void encounterDat_func(void) {
    u8 *combat = gGlobals.combatBytes;
    EncounterDat *enc = &gGlobals.encounterDat;
    dialougeInstance *inst = &dialougemode_pointer->inst;
    N64memset(enc, 0, 0x18);
    for (u8 i = 0; i < 12; i++) enc->enemy_entities[i] = inst->encounterEnemies[i];
    enc->battlefield = inst->battlefeild;
    enc->collisionByte = inst->collisionByte;
    enc->aniByte = inst->aniByte;
    if (enc->battlefield > 27) enc->battlefield = 0;
    // battles from prescripted scenes (kind 1) can't be fled
    enc->canFlee = dialougemode_pointer->func_index != 1;
    combat[2] = true;
}

// Talking to a wanderer: stop it and turn it and the hero to face each other.
void monsterparty_wanderstruct(Wanderer *wanderer) {
    vec3f dir;
    STACK_PAD(dir);
    dialougemode_pointer->Wanderers = wanderer;
    WanderSubstruct_setFlag1(wanderer);
    playerData *other = wanderer->playerDat;
    Actor::SetFlag(other, ACTOR_800 | ACTOR_40);
    playerData *hero = gPlayer;
    other->ani_type = 0;
    hero->ani_type = 0;
    Vec3Sub(&dir, &other->collision.pos, &hero->collision.pos);
    Vec3Normalize(&dir);
    Actor::SetFacing(other, dir.x, dir.z);
    Actor::SetFacing(hero, -dir.x, -dir.z);
}

// Add someone to the party. Returns false if the party is full.
bool DialougeAddPartyMember(ItemID id) {
    if (!PARTY->AddMember(id)) return false;
    if (dialougemode_pointer->borg13_dat->start_func == 0) dialougemode_pointer->finished = 1;
    return true;
}

// Play an animation ("stimulus") on the conversation's actor.
void DialogStimulus(u16 stimulus) {
    if (dialougemode_pointer->borg13_dat->start_func == 0) ApplyStimulus(GetTalkPartner(), stimulus);
    else ApplyStimulus(GetSceneSpeaker(), stimulus);
}

// (debug builds only)
void some_debug_func_3(void) {
#if DEBUGVER
    if (dialougemode_pointer->borg13_dat->start_func == 1) debug_sub_3();
#endif
}

// Who runs the shop or the training: the person talked to.
ItemID set_shopkeep(void) {
    ItemID keep = dialougemode_pointer->inst.Entid;
    if (dialougemode_pointer->func_index == 0 && dialougemode_pointer->Wanderers &&
        dialougemode_pointer->Wanderers->playerDat)
        keep = dialougemode_pointer->Wanderers->playerDat->ent_ID;
    gGlobals.playerCharStruct.current_shopkeep = keep;
    return keep;
}

// Open the training menu with the trainer's skills and spells.
void init_skill_trainer(void) {
    ItemID trainer = set_shopkeep();
    if (trainer == 0) return;
    Port_InitTrainerFor(trainer);
}

// PORT (U114): the trainer's data for `trainer` (init_skill_trainer's body; also when leaving his shop for his lessons,
// with no conversation running: port/shop_switch.h)
void Port_InitTrainerFor(ItemID trainer) {
    gGlobals.playerCharStruct.current_shopkeep = trainer;
    u8 index = GETINDEX(trainer);
    SpellBook *spells = NULL;
    u16 i = 0;
    u16 spellCount = 0;   // written this way to match the original: set here and again below
    EntityRAM *ent = &gEntityDB->entities[index];
    CharSkills *skills;
    ALLOC(skills, 663);
    skills->Init(trainer);
    spellCount = 0;
    for (i = 0; i < 5; i++) {
        if ((s16)ent->spells[i] != -1) spellCount++;
    }
    if (spellCount) {
        ALLOC(spells, 674);
        spells->Reset(spellCount);
        spells->count = spellCount;
        u16 slot = 0;
        for (i = 0; i < 5; i++) {
            if ((s16)ent->spells[i] != -1) {
                SpellInstance *spell;
                ALLOC(spell, 682);
                spells->spells[slot] = spell;
                TempSpell::Init(spell, ent->spells[i], ent->Spell_levels[i]);
                slot++;
            }
        }
    }
    set_shopkeep_skills(skills, spells);
}

// Open the shop with the shopkeeper's stock and prices.
void InitShop(void) {
    ItemID keep = set_shopkeep();
    if (keep == 0) return;
    Port_InitShopFor(keep);
}

// PORT (U114): the shop's data for `keep` (InitShop's body; also when leaving his lessons for his shop)
void Port_InitShopFor(ItemID keep) {
    gGlobals.playerCharStruct.current_shopkeep = keep;
    GenericInventory *inv = new GenericInventory();
    shop_ram *shop = NULL;
    u8 i;
    for (i = 0; i < gShopDBP->total; i++) {
        if (gShopDBP->shops[i].shopkeep == keep) {
            shop = &gShopDBP->shops[i];
            break;
        }
    }
    // the first 20 slots have a count and a price multiplier
    for (i = 0; i < 20; i++) {
        ItemID item = shop->stock[i];
        u8 count = shop->multi[2][i];
        if (item && count) {
            inv->AddItem(item, count);
            Inventory_item *entry = inv->GetItemEntry(inv->GetItemIndex(item));
            f32 price_multis[] = {0.5f, 0.75f, 1.0f, 1.25f, 1.5f, 2.0f, 3.0f, 5.0f};
            STACK_PAD(price_multis);
            // PORT (U13, sweep 3 C-03): held at 65,535, the most the price field keeps (the ROM wrapped it: Boots
            // of Speed x5 = 125,000 became 59,464, then less with the barter)
            f32 marked = (f32)entry->base.price * price_multis[shop->multi[1][i]];
            entry->base.price = marked > 65535.0f ? 65535 : (u16)marked;
        }
    }
    for (; i < 23; i++) {
        ItemID item = shop->stock[i];
        if (item) inv->AddItem(item, 1);
    }
    build_loot_menu(inv, 0, keep);
}

// Hide the dialogue menu until the script cameras are done.
void set_some_borg13_flag(void) {
    if (borg13_flag == 0) {
        borg13_flag = 1;
        DialogHideMenuWhileMoving();
    }
}

// After a stimulus: hide the menu for the length of the animation.
void HideMenuForStimulus(void) {
    if (dialougemode_pointer->stimulusPending) {
        dialougemode_pointer->stimulusPending = 0;
        playerData *actor = dialougemode_pointer->playerDat;
        if (actor && actor->borg7P) DialogHideMenu(actor->borg7P->current->b6->dat->aniLength);
    }
}

// Count down the menu's hide timer.
void TickMenuHideTimer(u16 delta) {
    if (dialougemode_pointer->timerFlag) {
        if (delta < dialougemode_pointer->timer9c) dialougemode_pointer->timer9c -= delta;
        else {
            dialougemode_pointer->timer9c = 0;
            dialougemode_pointer->timerFlag = false;
            dialougemode_pointer->controlLock = 0;
            gGlobals.scene.diaClass->ResumeAfterPause();
        }
    }
}

// The world part of a dialogue frame (map scenes only).
void DialogWorldFrame(Gfx **gg, u16 delta) {
    switch (dialougemode_pointer->borg13_dat->start_func) {
        case 0:  // talking to someone on the map
            break;
        case 1:  // a scene on the map: the world keeps running
            handleZoneEngineFrame(gg, delta, NULL);
            ProcessAudioBubbles(&gGlobals.SFXStruct, &gCamera.pos, delta);
            break;
        case 2:
        case 3:
        case 4:  // no map: just keep the script camera still
            gGlobals.scene.scriptcamera.counter1 = 0;
            gGlobals.scene.scriptcamera.counter0 = 0;
            return;
    }
    HideMenuForStimulus();
    TickMenuHideTimer(delta);
}

// Start an animation on an actor and remember it.
void ApplyStimulus(playerData *actor, u16 stimulus) {
    if (actor) {
        actor->ani_type = stimulus;
        dialougemode_pointer->stimulusThisFrame = 1;
        dialougemode_pointer->stimulusPending = 1;
        dialougemode_pointer->playerDat = actor;
    }
}

// Fill the step tables for the five kinds of conversation.
void get_dialougemode_funcs(void) {
    dialougemode_struct *dm = dialougemode_pointer;
    dm->funcs0[0] = MapTalkStart;
    dm->funcs0[1] = MapSceneStart;
    dm->funcs0[2] = SetUnkState11;
    dm->funcs0[3] = OneLinerStart;
    dm->funcs0[4] = SetUnkState11;
    dm->funcs1[0] = MapTalkTick;
    dm->funcs1[1] = MapSceneTick;
    dm->funcs1[2] = NOOP_80059D08;
    dm->funcs1[3] = NOOP_80059d7c;
    dm->funcs1[4] = NOOP_80059D08;
    dm->funcs2[0] = MapTalkChoice;
    dm->funcs2[1] = MapSceneChoice;
    dm->funcs2[2] = BGSceneChoice;
    dm->funcs2[3] = OneLinerChoice;
    dm->funcs2[4] = BGSceneChoice;
    dm->funcs3[0] = MapTalkStop;
    dm->funcs3[1] = SceneEnd;
    dm->funcs3[2] = SceneEnd;
    dm->funcs3[3] = OneLinerEnd;
    dm->funcs3[4] = SceneEnd;
    dm->funcs4[0] = DialogueModeInitPrescripted;
    dm->funcs4[1] = DialogueModeInitPrescripted;
    dm->funcs4[2] = BGSceneStart;
    dm->funcs4[3] = DialogueModeInitPrescripted;
    dm->funcs4[4] = BGSceneStart;
    dm->funcs5[0] = load_one_of_two_cinematics;
    dm->funcs5[1] = load_one_of_two_cinematics;
    dm->funcs5[2] = BGSceneLeave;
    dm->funcs5[3] = load_one_of_two_cinematics;
    dm->funcs5[4] = BGSceneLeave;
}

// (does nothing)
void NOOP_80058dc8(void) {}

// Load a conversation. Without one there is no encounter either.
void LoadDialougBorg(u32 id) {
    borg_13_pointer = loadBorg13(id);
    if (borg_13_pointer == NULL) gGlobals.encounterDat.EncounterID = 0;
}

// Allocate and fill the dialogue mode state.
bool dialougmode_struct_init(u32 BorgID, u16 RefPointID, s16 MapDatA, s16 MapShortA, s16 MapShortB, u16 voxIndex) {
    ALLOC(dialougemode_pointer, 931);
    CLEAR(dialougemode_pointer);
    dialougemode_pointer->borg13 = BorgID;
    dialougemode_pointer->mapDatA = MapDatA;
    dialougemode_pointer->mapShort1 = MapShortA;
    dialougemode_pointer->mapShort2 = MapShortB;
    dialougemode_pointer->RefPointID = RefPointID;
    dialougemode_pointer->nextGameState = GameStateA_1;
    dialougemode_pointer->borg13_dat = borg_13_pointer->dat;
    dialougemode_pointer->state = 0;
    dialougemode_pointer->voxIndex = voxIndex;
    ALLOCS(dialougemode_pointer->partySkillLvls, 12, 946);
    N64memset(dialougemode_pointer->partySkillLvls, 0xFFFF, 12);
    ResetDialogAtRefPoint(&dialougemode_pointer->inst, dialougemode_pointer->borg13_dat, dialougemode_pointer->RefPointID);
    dialougemode_pointer->func_index = dialougemode_pointer->borg13_dat->start_func;
    get_dialougemode_funcs();
    return true;
}

// Free the conversation file.
void clear_borg13_pointer(void) {
    if (borg_13_pointer) {
        FREEQB13(borg_13_pointer);
        borg_13_pointer = NULL;
    }
}

// Free the dialogue mode state (8 hours pass after a camp scene).
void dialougmode_free(void) {
    if (dialougemode_pointer) {
        if (dialougemode_pointer->camp_flag) World::Lapse8Hours(TerrainPointer);
        FREE(dialougemode_pointer->partySkillLvls, 973);
        FREE(dialougemode_pointer, 976);
        NOOP_80058dc8();
    }
}

// Read the controller for a dialogue frame and let the widgets use it.
// Returns the frame's length (1-6 ticks).
u8 cutScene_control_func(void) {
    controller_aidyn *cont = NULL;
    u8 delta = 0;
    while (Controller::GetInput(&cont, 0)) {
        delta++;
        if (gGlobals.screenFadeMode != ScreenFade_None) continue;
        if (cont->pressed & B_BUTTON) unusedDialougToggle ^= 1;
        N64Print::Toggle(&gGlobals.DebugQueue, cont);
        if (dialougemode_pointer->controlLock || dialougemode_pointer->timerFlag ||
            gGlobals.scene.scriptcamera.counter1)
            continue;
        BaseWidget *w = WHANDLE->Control((ControllerFull *)cont);
        if (w == NULL || freeWidgetFunc == NULL) continue;
        freeWidgetFunc(w);
        if (dialougemode_pointer->state == 2) break;
    }
    DeltaCap(delta);
    return delta;
}

// Draw the widgets (unless the screen is fading, or `always`).
Gfx *DialogDrawWidgets(Gfx *g, u8 delta, bool always) {
    if (gGlobals.screenFadeMode && !always) return g;
    return tick_and_render_widgets(N64Print::Draw(g, delta));
}

// The actor the hero is talking to (the hero for Alaron's own lines).
playerData *GetTalkPartner(void) {
    ItemID speaker = dialougemode_pointer->inst.diags[0].ent_ID;
    if (ITEMIDTYPE(speaker) != DB_ENTITY) return NULL;
    if (GETINDEX(speaker) == EntInd_Alaron) return gPlayer;
    if (dialougemode_pointer->Wanderers) return dialougemode_pointer->Wanderers->playerDat;
    return NULL;
}

// Run the current conversation kind's "start" step.
void run_dialougemode_funcs4(void) {
    if (dialougemode_pointer) dialougemode_pointer->funcs4[dialougemode_pointer->func_index]();
}

// Run the current conversation kind's "leave" step.
void run_dialougemode_funcs5(void) {
    if (dialougemode_pointer) dialougemode_pointer->funcs5[dialougemode_pointer->func_index]();
}

// Start a prescripted scene: load its map and start the conversation.
void DialogueModeInitPrescripted(void) {
    vec3f v;
    STACK_PAD(v);
    freeWidgetFunc = run_dialougemode_funcs2;
    WanderHead(&gGlobals.wander, 8);
    InitZoneEngine(GameMode_Trek, 0);
    DialogueModeInitPrescripted_set_map(dialougemode_pointer->mapDatA, dialougemode_pointer->mapShort1,
                                        dialougemode_pointer->mapShort2);
    vec3f *pos = &v;
    CLEAR(pos);
    Camera::SetPos(PHANDLE.camera, pos);
    v.x += 100.0f;
    Camera::SetAim(PHANDLE.camera, pos);
    gGlobals.scene.diaClass->StartDialoug(dialougemode_pointer->borg13_dat, &dialougemode_pointer->inst,
                                    dialougemode_pointer->func_index,
                                    dialougemode_pointer->borg13_dat->libraryType);
    gGlobals.screenFadeMode = ScreenFade_In;
    gGlobals.brightness = 0.0f;
    gGlobals.screenFadeSpeed = 1.0f / 60;
}

// Leave a map scene: free it, then start the ending cinematic, a death
// scene, or a dialogue trigger the hero stands on, if any.
void load_one_of_two_cinematics(void) {
    DialougFreeActors(&dialougemode_pointer->inst, dialougemode_pointer->borg13_dat);
    Process_queue_B(&gGlobals.QueueB, 1);
    FreeZoneEngine(true);
    clear_sfx_entries(&gGlobals.SFXStruct, 1);
    FreeWanderHead(&gGlobals.wander);
    gGlobals.scene.diaClass->FreeWidgets();
    if (isCampfireScene(dialougemode_pointer->borg13)) World::Lapse8Hours(TerrainPointer);
    dialougmode_free();
    clear_borg13_pointer();
    switch (whoDied_short) {
        case 1:
            Cinematic::Load(Cinematic_End, CSwitch_Credits, GameStateA_0);
            dialoug_next_gamestate = 0xE;
            return;
        case 2:
            dialoug_next_gamestate = 0;
            return;
        case 3:
            if (getEventFlag(3442)) {
                Cinematic::Load(Cinematic_Roog, CSwitch_TrueName, GameStateA_1);
                dialoug_next_gamestate = 0xE;
                return;
            }
            break;
    }
    // back on the map: start a dialogue trigger the hero stands on
    if (dialoug_next_gamestate != 1) return;
    mapFloatDat *entry = &gGlobals.gameVars.MapFloatDatEntry;
    if (entry->mapDatB != -1) {
        Borg9Header *map = loadBorg9(BorgMaps::GetMapList(entry->mapDatA, entry->MapShort1, entry->MapShort2));
        Borg9Data *zone = &map->dat;
        for (s16 i = 0; i < zone->voxelObjCount; i++) {
            voxelObject *obj = &zone->voxelObjs[i];
            if (obj->header.type == VOXEL_Dialouge) {
                if (obj->header.Bitfeild & VOXEL_Tangible) {
                    if (dialouge_trigger_check(obj, &entry->playerVec3, true)) {
                        dialoug_dat *dia = &obj->dialoug;
                        dialoug_chained = 1;
                        dialoug_func(dia->borg_13, dia->RefPointID, dia->MapDatA, dia->MapShortA, dia->MapShortB, i);
                        dialoug_chained = 0;
                        dialoug_next_gamestate = 0xC;
                        break;
                    }
                }
            }
        }
        remove_borg_9(map);
    }
}

// Start a background scene's conversation.
void BGSceneStart(void) {
    freeWidgetFunc = run_dialougemode_funcs2;
    Borg13Data *dat = dialougemode_pointer->borg13_dat;
    gGlobals.scene.diaClass->StartDialoug(dat, &dialougemode_pointer->inst, dat->start_func, dat->libraryType);
}

// Leave a background scene.
void BGSceneLeave(void) {
    gGlobals.scene.diaClass->FreeWidgets();
    dialougmode_free();
    clear_borg13_pointer();
}

// Load the map of a prescripted scene.
void DialogueModeInitPrescripted_set_map(s16 mapDatA, s16 short1, s16 short2) {
    GlobalsSub *vars = &gGlobals.gameVars;
    set_playerdata_zoneDatByte(short1, short2);
    set_SFX_ZoneDatByte(&gGlobals.SFXStruct, short1, short2);
    vars->mapDatA = mapDatA;
    vars->mapShort1 = short1;
    vars->mapShort2 = short2;
    vars->mapDatB = -1;
    vars->mapDatC = -1;
    BorgMaps::LoadMap(mapDatA, -1, -1, false);
    no_TP_vec3 = 1;
    loadGameBorgScenes(short1, short2);
    BorgMaps::GetMapTerrain(short1, short2);
    vars->camera.snapCount = 5;
}

// The conversation ends in a battle with the wanderer talked to.
void DialogEndInBattle(void) {
    Wanderer *wanderer = dialougemode_pointer->Wanderers;
    if (wanderer && wanderer->playerDat) {
        Borg9Data *zone = GetCollisionZone(wanderer->playerDat->zoneDatByte);
        voxelObject *obj = &zone->voxelObjs[wanderer->VoxelIndex];
        gGlobals.playerCharStruct.gameStateB = GameStateB_2;
        gGlobals.encounterDat.collisionByte = 0;
        gGlobals.encounterDat.aniByte = 0;
        battle_setup_func(obj, obj->header.flagC, wanderer->VoxelIndex);
    }
}

// Set the map's next state from the conversation's next game state.
void SetMapStateFromDialog(void) {
    u16 state = 0xFFFF;
    switch (dialougemode_pointer->nextGameState) {
        case GameStateA_Combat:
            DialogEndInBattle();
            break;
        case GameStateA_5:
            state = GameStateB_5;
            break;
        case GameStateA_7:
            state = GameStateB_7;
            break;
    }
    if (state != 0xFFFF) gGlobals.playerCharStruct.gameStateB = state;
}

// Start talking on the map (kind 0).
void MapTalkStart(void) {
    playerData *hero = gPlayer;
    hero->ani_type = 0;
    Actor::SetFlag(hero, ACTOR_800);
    gGlobals.scene.diaClass->StartDialoug(dialougemode_pointer->borg13_dat, &dialougemode_pointer->inst, 0, 0);
    ClearPlayerCamFocus();
    Camera::SetRestPoint(PHANDLE.camera, &hero->collision.pos);
}

// Each frame while talking on the map: keep both still.
void MapTalkTick(void) {
    if (dialougemode_pointer->Wanderers) {
        WanderSubstruct_setFlag1(dialougemode_pointer->Wanderers);
        playerData *hero = gPlayer;
        playerData *other = dialougemode_pointer->Wanderers->playerDat;
        Actor::SetFlag(other, ACTOR_800 | ACTOR_40);
        Actor::SetFlag(hero, ACTOR_800);
        hero->ani_type = 0;
        other->ani_type = 0;
    }
}

// A dialogue choice on the map: the speaker gestures.
void MapTalkChoice(BaseWidget *w) {
    SceneVars *scene = &gGlobals.scene;
    playerData *actor = gPlayer;   // (written this way to match the original: one variable for the hero and then the speaker)
    if (dialougemode_pointer->Wanderers) dialougemode_pointer->Wanderers->playerDat->ani_type = 0;
    actor->ani_type = 0;
    scene->diaClass->ChooseAnswer(w);
    if (dialougemode_pointer && dialougemode_pointer->stimulusThisFrame == 0) {
        actor = GetTalkPartner();
        if (actor) actor->ani_type = AniType_4;
    }
}

// Stop talking on the map.
void MapTalkStop(void) {
    gGlobals.scene.diaClass->FreeWidgets();
    Wanderer *wanderer = dialougemode_pointer->Wanderers;
    SetMapStateFromDialog();
    playerData *hero = gPlayer;
    Camera_struct *cam;
    if (hero && (cam = PHANDLE.camera) != NULL) {
        Camera::SetRestPoint(cam, &hero->collision.pos);
        cam->snapCount = 5;
    }
    if (wanderer) {
        if (dialougemode_pointer->finished) FreeWanderer(&gGlobals.wander, dialougemode_pointer->Wanderers);
        else {
            Actor::UnsetFlag(dialougemode_pointer->Wanderers->playerDat, ACTOR_800 | ACTOR_40);
            WanderMoveToNode(dialougemode_pointer->Wanderers);
        }
    }
    if (hero) {
        Actor::UnsetFlag(hero, ACTOR_800);
        ClearPlayerCamFocus();
        GiveCameraToPlayer(hero);
    }
    dialougmode_free();
    clear_borg13_pointer();
}

// The actor of the current speaker in a scene.
playerData *GetSceneSpeaker(void) {
    ActorAndID *actor =
        DialougGetActorAndID(&dialougemode_pointer->inst, borg_13_pointer->dat, dialougemode_pointer->inst.Entid);
    if (actor == NULL) return NULL;
    return actor->pPlayer;
}

// Start a map scene (kind 1).
void MapSceneStart(void) {
    if (dialoug_chained == 0) FadeToTrekState(GameStateB_11);
}

// Each frame of a map scene: actors without a stimulus stand still.
void MapSceneTick(void) {
    for (u8 i = 0; i < dialougemode_pointer->borg13_dat->ActorCount; i++) {
        playerData *actor = dialougemode_pointer->inst.actors[i].pPlayer;
        if (actor) {
            if (dialougemode_pointer->stimulusThisFrame == 0) actor->ani_type = 0;
            else if (actor != dialougemode_pointer->playerDat) actor->ani_type = 0;
        }
    }
    if (gGlobals.scene.scriptcamera.counter1 == 0 && borg13_flag) {
        borg13_flag = 0;
        DialogReturnControl();
    }
}

// A dialogue choice in a map scene: the speaker gestures.
void MapSceneChoice(BaseWidget *w) {
    SceneVars *scene = &gGlobals.scene;
    if (scene->scriptcamera.counter1 == 0) {
        scene->diaClass->ChooseAnswer(w);
        if (dialougemode_pointer->state == 1) {
            playerData *speaker = GetSceneSpeaker();
            if (speaker && dialougemode_pointer->stimulusThisFrame == 0) speaker->ani_type = AniType_4;
        }
    }
}

// End a scene: set its event flag and fade out.
void SceneEnd(void) {
    setEventFlag(dialougemode_pointer->borg13_dat->flag, true);
    dialougemode_pointer->state = 2;
    dialougemode_pointer->finished = 1;
    gGlobals.screenFadeMode = ScreenFade_Out;
    gGlobals.screenFadeSpeed = 1.0f / 60;
    if (dialougemode_pointer->borg13_dat->start_func == 2) gGlobals.screenFadeSpeed = 1.0f / 30;
}

// Start a background scene (kinds 2 and 4).
void SetUnkState11(void) {
    gGlobals.playerCharStruct.gameStateB = GameStateB_11;
}

// (does nothing)
void NOOP_80059D08(void) {}

// A dialogue choice in a background scene.
void BGSceneChoice(BaseWidget *w) {
    gGlobals.scene.diaClass->ChooseAnswer(w);
}

// Start a one-liner (kind 3).
void OneLinerStart(void) {
    gPlayer->ani_type = 0;
    gGlobals.scene.diaClass->StartDialoug(dialougemode_pointer->borg13_dat, &dialougemode_pointer->inst, 3, 0);
}

// (does nothing)
void NOOP_80059d7c(void) {}

// A dialogue choice in a one-liner.
void OneLinerChoice(BaseWidget *w) {
    gGlobals.scene.diaClass->ChooseAnswer(w);
}

// End a one-liner.
void OneLinerEnd(void) {
    gGlobals.scene.diaClass->FreeWidgets();
    dialougmode_free();
    clear_borg13_pointer();
}

// Is a conversation running?
bool isDialougeMode(void) {
    if (gGlobals.gameStateA != GameStateA_Dialog) return dialougemode_pointer != NULL;
    return true;
}
