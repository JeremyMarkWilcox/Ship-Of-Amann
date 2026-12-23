// =============================================================================
// Map object behaviour: what chests, doors, triggers and NPCs do
//
// Each map object ("voxel object") has a type (chest, teleporter, monster
// party, trigger, ...). The tables gVoxelUseFuncs (use it), gVoxelProxFuncs
// (is the player close enough?) and gVoxelFuncs2 (should it be shown?) hold
// one function per type; this file has those functions: opening and looting
// chests, exploding chests, locked and secret doors, dialogue and event
// triggers, and the event flag tests they share.
// (The original file name is not known; the pseudocode calls it
// objectJumpTables.cpp.)
//
// Used by: the zone engine and voxObjects (through the three tables).
//
// ROM: 0x10990-0x12330 (Rev 1)
// BUILD: objectJumpTables 10990
// =============================================================================

#include "globals.h"
#include "world/vobjects.h"
#include "port/tools.h" // PORT (the cell tour): Port_ToolsNoBattles
#include "world/voxelChart.h"
#include "game/eventFlag.h"
#include "game/game.h"
#include "ui/menus/trapMenu.h"
#include "data/chestdb.h"
#include "gameclasses/GenericInventory.h"
#include "ui/widgets/textPopup.h"
#include "ui/widgets/PauseWidget.h"
#include "world/ZoneEngine.h"
#include "dialogue/dialoug.h"
#include "borg/freeQueue.h"
#include "port/no_return.h"   // PORT (N2)
#include "port/last_battle.h"   // PORT
#include "port/portal.h"   // PORT (U77)
#include "port/record_steps.h"   // PORT (M20, from Eternal Chaos)
#include "port/cart_travel.h"   // PORT (U33, Q36)
#include "port/enhance.h"   // PORT: RANGER HARVEST
#include "port/port_log.h"

// Event flag read after every flag change; its value is never used.
#define UnkVoxelFlagCheck getEventFlag(FLAG_VoxelCheckUNK)

// Fill in a colour (the original used a helper like this: the ROM fills the
// first colour through a pointer).
static inline void SetColor(Color32 *c, u8 r, u8 g, u8 b, u8 a) {
    c->R = r;
    c->G = g;
    c->B = b;
    c->A = a;
}

// Index of a map object in the current map's object list.
#define VoxelIndex(v) (u16)((v) - gGlobals.gameVars.borg9DatPointer->voxelObjs)

// Swap a container's model (in its linked scene object) for model "index":
// 1 = opened, 2 = blown up.
void replace_container_voxel(voxelObject *cont, u16 index, Borg9Data *map) {
    // written this way to match the original: the scene object reuses the parameter
    cont = GetVoxelFromObjectLink(map, cont, VOXEL_Scene);   // (the container's scene object)
    Scene_obj_dat *scene = &cont->scene;
    if (scene->borgArray[0].b7) {
        // free the old model (a Borg7 actor or a scene)
        if (scene->sceneflags & SceneObj_B7) {
            FREEQ(cont->scene.borgArray[0].b7, Borg7);
            scene->borgArray[0].b7 = NULL;
        } else {
            FREEQ(cont->scene.borgArray[0].sceneDat, Scene);
            scene->borgArray[0].b7 = NULL;
        }
    }
    scene->borgArray[0].borgIndex = scene->borgArray[index].borgIndex;
}

// Play the opening sound of a container and show it opened.
void play_countainer_sound(voxelObject *cont, Borg9Data *map) {
    // chest, bag, box, barrel, herb, spice, gem, misc
    u32 sounds[8] = {0x729, 0x72A, 0x72B, 0x72C, 0x729, 0x729, 0x729, 0x729};
    STACK_PAD(sounds);
    PLAYSFX(sounds[cont->container.LootType], 0, gGlobals.VolSFX, 180, 0);
    replace_container_voxel(cont, 1, map);
}

// A trapped chest blows up: flashes, smoke, broken model, loot gone.
void open_explosive_chest(voxelObject *cont, Borg9Data *map) {
    u32 sounds[4] = {0x724, 0x725, 0x727, 0x728};
    STACK_PAD(sounds);
    alloc_explosion_light(&cont->header.pos, 1.0f, 600, false);
    for (s16 i = 0; i < 3; i++) {
        alloc_explosion_light(&cont->header.pos, 0.35f, 60, true);
    }
    vec4f smoke;
    STACK_PAD(smoke);
    smoke.x = 0.35f;
    smoke.y = 0.3f;
    smoke.z = 0.25f;
    smoke.w = 1.0f;
    chest_explode_particles(cont, cont->header.pos.y, &smoke, 420, 2, 75, 0.04f, 0.06f,
                            -0.006f / 7, true);
    cont->container.Gold = 0;
    cont->container.LootCat = 0;
    replace_container_voxel(cont, 2, map);
    setEventFlag(cont->container.explodeFlag, true);
    UnkVoxelFlagCheck;
    PLAYSFX(sounds[RAND.Range(0, 3)], 0, gGlobals.VolSFX, 240, 0);
    SetVoxelActive(cont, false);
}

// Does nothing (called with the door before every teleport).
void NOOP_tp(voxelObject *v) {
}

// Use a map object (its type's "use" function).
void run_voxelFuncs0(voxelObject *v, u16 A, u32 B) {
    Port_RecordUse(v, A);   // PORT (M20): a story step being recorded keeps it (`use <object>` / `talk <entity>`)
    // (the original's table type took a 32-bit second argument: B isn't masked)
    ((void (*)(voxelObject *, u32, u16))gVoxelUseFuncs[v->header.type])(v, B, A);
}

// Should a map object be shown? (its type's test)
u8 run_voxelFuncs2(voxelObject *v, Borg9Data *map) {
    return gVoxelFuncs2[v->header.type](v, map);
}

// Is the player close enough to a map object? (its type's test)
u8 Voxel_CheckProc(voxelObject *v, playerData *p) {
    return gVoxelProxFuncs[v->header.type](v, p);
}

// "Use" function of objects that do nothing.
void Voxel_func_NOOP(voxelObject *v, u16 A, u16 B) {
}

// A trapped door: open the trap menu. Returns true if it did.
u8 teleport_trap(voxelObject *v) {
    teleport_dat *door = &v->teleport;
    if (!door->trapBool16) return false;
    if (teleport_trap_check(door->TrapFlag)) return false;
    if (door->trap_value == 0xFF) return false;
    if (!door->trapBool16) return false;
    TrapMenu::InitMenu(v);
    return true;
}

// Use a door/ladder/teleporter: secret door, trap and lock first.
void teleporter_func(voxelObject *v, u16 A, u16 B) {
    if (!vobject_pause_check()) return;
    if (Port_NoReturnHold(v)) return;   // PORT (N2, Q18): a one-way trip asks first (nothing as shipped)
    if (Port_LastBattleHold(v)) return;   // PORT: the guard room's door into the last battle: saved first
    teleport_dat *door = &v->teleport;
    if (v->header.Bitfeild & VOXEL_Tangible) {
        // touching it is enough
        teleportTimestamp = gGlobals.ticker;
        set_teleport_pointer(v);
        return;
    }
    if (door->secrect_door_flag && !getEventFlag(door->secrect_door_flag)) {
        secret_door_func(v);
        return;
    }
    if (teleport_trap(v)) return;
    if (door->lock_lv && !Teleport_lock_check(door->lock_flag)) {
        if (door->lock_lv) {
            lockpicking_check(v);
            return;
        }
        setEventFlag(door->lockpick_flag_2, true);
        UnkVoxelFlagCheck;
        UnkVoxelFlagCheck;
    }
    teleportTimestamp = gGlobals.ticker;
    NOOP_tp(v);
    set_teleport_pointer(v);
}

// Herb patches, spice plants and gem veins give reagents instead of loot
// (more with a better Ranger).
void get_loot_reagent(voxelObject *v, container_Dat *cont) {
    // PORT: the harvest is worked out as the cell loads; with RANGER HARVEST: SCALED (or switched off since: only then is
    // it above 1) it is worked out again here, so a switch in the pause menu counts from the next plant on
    if (Port_Enhanced(PORT_ENH_RANGER_HARVEST) || RangerIngredientFloat > 1.0f) set_ranger_float();
    u32 amount = cont->Gold * RangerIngredientFloat;
    if ((u8)amount == 0) amount = 1;  // always at least one
    u8 count = amount;
    // (Rev 1's table: Herb before Spice, as in the ROM's constants)
    u16 reagents[8] = {0, 0, 0, 0, ItemInd_Herb, ItemInd_Spice, ItemInd_Gemstone, 0};
    STACK_PAD(reagents);
    ref_obj_bitmask_flag(v->header.flagB, v->header.Bitfeild, VOXEL_Used);
    SetVoxelActive(v, false);
    voxelObject *scene = GetVoxelFromObjectLink(gGlobals.gameVars.borg9DatPointer, v, VOXEL_Scene);
    if (scene) SetVoxelActive(scene, false);
    if (exploding_container_check(v, gGlobals.gameVars.borg9DatPointer)) {
        passto_WriteTo_VoxelChart(VoxelIndex(v), gGlobals.gameVars.mapDatA, gGlobals.gameVars.mapShort1,
                                  gGlobals.gameVars.mapShort2, ZoneCenter, v->header.type, 10);
    }
    GenericInventory *loot = new GenericInventory();
    loot->AddItem(gItemDBp->Gear[reagents[cont->LootType]].ID, count);
    build_loot_menu(loot, 0, -1);
    gGlobals.playerCharStruct.gameStateB = GameStateB_7;
}

// (The switch with a case range and the order of the delay/sound lines give the ROM's layout.)
// Open a container: trap, lock, then gold and items.
void loot_func(voxelObject *v, u16 A, u16 B) {
    u16 items[7][2];
    STACK_PAD(items);
    container_Dat *cont = &v->container;
    bool used = some_ref_obj_lookup_func(VoxelIndex(v), gGlobals.gameVars.mapDatA, gGlobals.gameVars.mapShort1,
                                         gGlobals.gameVars.mapShort2, ZoneCenter, v->header.type) != NULL;
    if (container_open_check(cont->openFlag) || used || container_explode_check(cont->explodeFlag)) {
        SetVoxelActive(v, false);
        return;
    }
    // PORT: an if before the switch (was a GCC case range, "case Treasure_Herb ... Treasure_Misc - 1:")
    if (cont->LootType >= Treasure_Herb && cont->LootType <= Treasure_Misc - 1) {
        // clover patches, pepper plants, gem veins
        get_loot_reagent(v, cont);
        return;
    }
    switch (cont->LootType) {
    case Treasure_Misc:
        // represented by a misc. model
        SetVoxelActive(v, false);
        ref_obj_bitmask_flag(v->header.flagB, v->header.Bitfeild, VOXEL_Used);
        break;
    }
    if (cont->trapArmed && cont->trap_lv != 0xFF) {
        TrapMenu::InitMenu(v);
        return;
    }
    if (cont->LockLV != 0) {
        lockpicking_check(v);
        return;
    }
    {
        setEventFlag(cont->openFlag, true);
        u16 delay = 0;
        UnkVoxelFlagCheck;
        set_refObj_flag(v);
        if (cont->LootType == Treasure_Misc) {
            SetVoxelActive(GetVoxelFromObjectLink(gGlobals.gameVars.borg9DatPointer, v, VOXEL_Scene), false);
        } else {
            play_countainer_sound(v, gGlobals.gameVars.borg9DatPointer);
            delay = 60;
        }
        u8 count = 0;
        u8 i = 0;   // (set here and again in the loop: the ROM copies this zero from count's register)
        if (cont->LootCat) {
            get_chest_loot(gChestDBp, cont);
            for (i = 0; i < 7; i++) {
                u16 *drop = cont->lootCatDrop[i];
                if (drop[0] && drop[1]) {
                    items[count][0] = drop[0];
                    items[count][1] = drop[1];
                    count++;
                }
            }
        }
        SetVoxelActive(v, false);
        if (cont->item) {
            items[count][0] = cont->item;
            items[count][1] = 1;
            count++;
        }
        if (!container_explode_check(cont->explodeFlag) && !container_open_check(cont->openFlag)) {
            passto_WriteTo_VoxelChart(VoxelIndex(v), gGlobals.gameVars.mapDatA, gGlobals.gameVars.mapShort1,
                                      gGlobals.gameVars.mapShort2, ZoneCenter, v->header.type, 10);
        }
        if (!count) {
            // no items, only gold
            Gsprintf(Cstring(GotXGold), cont->Gold);
            TrekTextPopup(gGlobals.text);
            PARTY->Gold += cont->Gold;
            PLAYSFX(BORG12_CoinJingle, 0, gGlobals.VolSFX, 300, delay);
        } else {
            GenericInventory *loot = new GenericInventory();
            for (i = 0; i < count; i++) {
                loot->AddItem((ItemID)items[i][0], items[i][1]);
            }
            build_loot_menu(loot, cont->Gold, -1);
            gGlobals.playerCharStruct.gameStateB = GameStateB_19;
            if (cont->LootType == Treasure_Misc) gGlobals.playerCharStruct.gameStateB = GameStateB_7;
        }
    }
}

// PORT FIX: where the conversation of someone talked to is played: the reference point its shots, walks and people are counted
// from. Their dialogue spot (the circle that starts it when the hero walks up) has it; talking to them passed 0, the map's
// first stage: often another scene's, far away (Godric by the road: 37 units), or without some of the points the talk needs, a
// crash (Captain Amann after the storm, Keelin in Terminor, Edur in the forest). The spot nearly always comes first, but not
// from every side, and not once the story has turned it off. So the talk takes the nearest such spot's stage.
static u16 Port_TalkStage(voxelObject *npc) {
    Borg9Data *map = gGlobals.gameVars.borg9DatPointer;
    u16 stage = 0;
    f32 nearest = 0.0f;
    for (u16 i = 0; i < map->voxelObjCount; i++) {
        voxelObject *v = &map->voxelObjs[i];
        if (v->header.type != VOXEL_Dialouge || v->dialoug.borg_13 != npc->monster.borg_13 || !v->dialoug.RefPointID) continue;
        if (v->dialoug.MapDatA != gGlobals.gameVars.mapDatA || v->dialoug.MapShortA != gGlobals.gameVars.mapShort1 ||
            v->dialoug.MapShortB != gGlobals.gameVars.mapShort2)
            continue;   // (that one plays on another map)
        f32 dist = Vec3Dist(&npc->header.pos, &v->header.pos);
        if (stage && dist >= nearest) continue;
        stage = v->dialoug.RefPointID;
        nearest = dist;
    }
    if (stage) Port_Log("dialogue %u: played where its spot has it (points from %u)", npc->monster.borg_13, stage);
    return stage;
}

// Touch a monster party: talk to it, or start a battle.
void monsterpary_func(voxelObject *v, u16 A, u16 B) {
    if (Port_CartTalk(v)) return;   // PORT (U33, Q36): CART TRAVEL's carter opens his choice box instead
    if (v->monster.borg_13) {
        // a dialogue is attached
        if (!(v->monster.flags & 4)) {
            dialoug_func(v->monster.borg_13, Port_TalkStage(v), gGlobals.gameVars.mapDatA, gGlobals.gameVars.mapShort1,
                         gGlobals.gameVars.mapShort2, B);   // (PORT FIX: the original passed 0)
            // PORT (U26, the dialogue tour DL-01): a conversation that ends on its first step (a flag check straight to
            // End: Erromon's shopkeeper before flag 131) has stopped and freed itself by now: nothing to hold the NPC in
            if (dialougemode_pointer)
            monsterparty_wanderstruct(&gGlobals.wander.wanderSubstructs[v->monster.wandererIndex]);
            setEventFlag(v->header.flagB, true);
            UnkVoxelFlagCheck;
        }
    } else if (Port_ToolsNoBattles()) {
        // PORT (the cell tour): a script's `battles off`: touching a party starts no battle (port/tools.h)
    } else {
        // was the player behind the monster? (an ambush)
        vec3f dir;
        STACK_PAD(dir);
        Wanderer *w = &gGlobals.wander.wanderSubstructs[v->monster.wandererIndex];
        vec3f *playerPos = &gPlayer->collision.pos;
        playerData *monster = w->playerDat;
        Vec3Sub(&dir, &monster->collision.pos, playerPos);
        f32 dist = Vec3Normalize(&dir);
        Vec3Set(&dir, -monster->facing.x, 0.0f, -monster->facing.y);
        Vec3Normalize(&dir);
        Vec3Scale(&dir, dist);
        Vec3Sum(&dir, &dir, &monster->collision.pos);
        Vec3Sub(&dir, &dir, playerPos);
        if (Vec3Normalize(&dir) < dist) gGlobals.encounterDat.collisionByte = false;
        else gGlobals.encounterDat.collisionByte = true;
        gGlobals.encounterDat.aniByte = 0;
        battle_setup_func(v, v->header.flagB, w->VoxelIndex);
        gGlobals.playerCharStruct.gameStateB = GameStateB_2;
    }
}

// Touch a trigger: set a flag, change an animation or change the ground.
void trigger_vobject_func(voxelObject *v, u16 A, u16 B) {
    Trigger_dat *trig = &v->trigger;
    switch ((u16)trig->triggertype) {
        case VTrigger_SetFlag: {
            bool portWasSet = getEventFlag(trig->flagA) != 0;   // PORT (U77)
            setEventFlag(trig->flagA, true);
            Port_PortalTriggered(trig->flagA, portWasSet);   // PORT (U77): a stone portal's gate touched: a note
            UnkVoxelFlagCheck;
            set_refObj_flag(v);
            break;
        }
        case VTrigger_ChangeAni: {
            Borg7Header *b7 = GetVoxelFromObjectLink(gGlobals.gameVars.borg9DatPointer, v, VOXEL_Scene)
                                  ->scene.borgArray[0].b7;
            if (b7) Borg7_SetAnimation(b7, trig->flagA);
            break;
        }
        case VTrigger_3:
            break;
        case VTrigger_BorgPhys: {
            // grounds of a toggle group change their flags
            Borg9Data *map = gGlobals.gameVars.borg9DatPointer;
            u16 *flags = &v->trigger.flagA;  // flags A (group), B (keep mask), C (set)
            for (u16 i = 0; i < map->borghpys_count; i++) {
                borg9_phys *p = &map->phys_pointer[i];
                u16 ground = p->GroundType;
                if ((ground & B9Ground_mf000) == B9Ground_CanToggle && ((ground >> 5) & 0x7F) == flags[0]) {
                    p->flags &= flags[1];
                    p->flags |= flags[2];
                }
            }
        }
        case VTrigger_5:
            break;
    }
    ref_obj_bitmask_flag(v->header.flagB, v->header.Bitfeild, VOXEL_Used);
}

// Save points: you can save anywhere, so they do nothing.
void savepoint_func(voxelObject *v, u16 A, u16 B) {
}

// May the player use map objects now? (walking around, not paused or busy)
u8 vobject_pause_check() {
    if (gGlobals.gameStateA == GameStateA_1) {
        if (!isPaused()) {
            if (!check_some_toggle()) return gGlobals.playerCharStruct.gameStateB == GameStateB_3;
            return false;
        }
        return false;
    }
    return true;
}

// Touch a dialogue object: start its dialogue.
void dialouge_vobject_func(voxelObject *v, u16 A, u16 B) {
    dialoug_dat *d = &v->dialoug;
    if (vobject_pause_check()) {
        if (Port_NoReturnHold(v)) return;   // PORT (N2, Q18): a voyage that can't be undone asks first (nothing as shipped)
        dialoug_func(d->borg_13, d->RefPointID, d->MapDatA, d->MapShortA, d->MapShortB, B);
    }
}

// Is an object shown? Bit 7 of its flags, flipped by event flag C (flag 1:
// always flipped).
u8 check_reference_object(voxelObject *v, Borg9Data *map) {
    u16 flag = v->header.flagC;
    u32 shown = (v->header.Bitfeild >> 7) & 1;
    if (flag != 0) {
        if (flag == 1) shown = !shown;
        else shown = (u16)(getEventFlag(flag) ^ shown);
    }
    return shown;
}

// Is a scene object shown?
u8 scene_object_check(voxelObject *v, Borg9Data *map) {
    return check_reference_object(v, map);
}

// Is an exploding container still there (not yet used)?
u8 exploding_container_sub(voxelObject *v, Borg9Data *map) {
    if (!trigger_event_flag_check(v->header.flagC, v->header.Bitfeild, VOXEL_CheckFlagC)) return false;
    if (some_ref_obj_lookup_func((u16)(v - map->voxelObjs), gGlobals.gameVars.mapDatA, gGlobals.gameVars.mapShort1,
                                 gGlobals.gameVars.mapShort2, ZoneCenter, v->header.type))
        return false;
    return trigger_event_flag_check(v->header.flagA, v->header.Bitfeild, VOXEL_Flag100);
}

// Is a container shown? Opened or blown up chests get their opened model.
u8 exploding_container_check(voxelObject *v, Borg9Data *map) {
    voxelObject *scene = GetVoxelFromObjectLink(map, v, VOXEL_Scene);
    container_Dat *cont = &v->container;
    s32 type = cont->LootType;
    if (type <= Treasure_Misc) {
        if (type >= Treasure_Herb) {
            // reagent sources and misc. loot: shown until used
            u8 shown = exploding_container_sub(v, map);
            SetVoxelActive(scene, shown != false);
            SetVoxelActive(v, shown != false);
            return shown;
        }
    }
    SetVoxelActive(scene, true);
    SetVoxelActive(v, true);
    bool used = some_ref_obj_lookup_func((u16)(v - map->voxelObjs), gGlobals.gameVars.mapDatA,
                                         gGlobals.gameVars.mapShort1, gGlobals.gameVars.mapShort2, ZoneCenter,
                                         v->header.type) != NULL;
    if (container_open_check(cont->openFlag) || used) {
        // opened: show the opened model, nothing left inside
        replace_container_voxel(v, 1, map);
        cont->LockLV = 0;
        cont->trapArmed = 0;
        cont->Gold = 0;
        SetVoxelActive(v, false);
        return false;
    }
    if (container_explode_check(cont->explodeFlag)) {
        // blown up: show the broken model
        replace_container_voxel(v, 2, map);
        SetVoxelActive(v, false);
        return false;
    }
    return true;  // still closed
}

// Is a door shown? Also clears its secret/trap/lock once they are solved.
u8 TP_lock_secret_check(voxelObject *v, Borg9Data *map) {
    teleport_dat *door = &v->teleport;
    if (!trigger_event_flag_check(v->header.flagC, v->header.Bitfeild, VOXEL_CheckFlagC)) return false;
    if (door->secretDoorVal) {
        if (!teleport_secret_check(door->secrect_door_flag)) {
            // hidden until the party is good enough at finding secrets
            if (PARTY->SecretLock() < door->secretDoorVal) return false;
            door->secretDoorVal = 0;
        } else door->secretDoorVal = 0;
    }
    if (door->trapBool16) {
        if (teleport_trap_check(door->TrapFlag)) door->trapBool16 = 0;
    }
    if (door->lock_lv) {
        if (Teleport_lock_check(door->lock_flag)) door->lock_lv = 0;
    }
    return true;
}

// Is a monster party shown? (not after its battle was won; a talking NPC not while its character is in the party)
u8 some_monster_check(voxelObject *v, Borg9Data *map) {
    if (Port_CartHidden(v)) return false;   // PORT (U107, S5-A2): CART TRAVEL's carter, the row off since his map loaded
    // PORT (K11f, B25): a talking NPC isn't shown while its character is in the party (Sholeh's desert spot only
    // hid once the Ugarit gate was passed, and talking to her again added her twice)
    if (v->monster.borg_13) return IsObjectShown(v->header.flagA, v->header.Bitfeild) && !(PARTY && PARTY->GetMemberById(v->monster.entityID));
    // a battle: gone once it was won (flag B)
    u8 shown = IsObjectShown(v->header.flagA, v->header.Bitfeild);
    bool notWon = !getEventFlag(v->header.flagB);
    return shown && notWon;
}

// Is a trigger shown?
u8 some_trigger_check(voxelObject *v, Borg9Data *map) {
    return trigger_event_flag_check(v->header.flagC, v->header.Bitfeild, VOXEL_CheckFlagC);
}

// Dialogue triggers are always shown.
u8 some_dialouge_trigger_check(voxelObject *v, Borg9Data *map) {
    return true;
}

// Save points are always shown.
u8 savepoint_appear_check(voxelObject *v, Borg9Data *map) {
    return true;
}

// Is the player close to a container that still has something in it?
u8 container_obj_check(voxelObject *v, playerData *player) {
    container_Dat *cont = &v->container;
    if (Vec3Dist(&v->header.pos, &player->collision.pos) > cont->chestSize + player->scaleRad) return false;
    s32 type = cont->LootType;
    if (type <= Treasure_Misc) {
        if (type >= Treasure_Herb) return true;  // reagent sources and misc. loot
    }
    if (container_open_check(cont->openFlag)) return false;
    u8 ret = false;
    if (cont->Gold || cont->LootCat || cont->item) ret = true;
    return ret;
}

// Is a point inside an object (and the object active by flag A)?
u8 IsPointInVoxel(voxelObject *v, vec3f *pos) {
    if (Vec3Dist(&v->header.pos, pos) > v->header.size) return false;
    return trigger_event_flag_check(v->header.flagA, v->header.Bitfeild, VOXEL_Flag100);
}

// Is the player at a teleporter (if checkDist), and is it active?
u8 Teleporter_DistCheck(voxelObject *v, playerData *player, bool checkDist) {
    if (checkDist && Vec3Dist(&v->header.pos, &player->collision.pos) > v->header.size) return false;
    return trigger_event_flag_check(v->header.flagA, v->header.Bitfeild, VOXEL_Flag100) != false;
}

// Is the player at a teleporter?
u8 teleporter_obj_check(voxelObject *v, playerData *player) {
    return Teleporter_DistCheck(v, player, true);
}

// Monster parties are always "close" (the wanderer touches the player).
u8 monsterparty_obj_check(voxelObject *v, playerData *player) {
    return true;
}

// Is the player inside a trigger (if checkDist), and is it active?
u8 trigger_obj_check_prox(voxelObject *v, playerData *player, bool checkDist) {
    if (checkDist && Vec3Dist(&v->header.pos, &player->collision.pos) > v->header.size) return false;
    return trigger_event_flag_check(v->header.flagA, v->header.Bitfeild, VOXEL_Flag100);
}

// Is the player inside a trigger?
u8 trigger_obj_check(voxelObject *v, playerData *player) {
    return trigger_obj_check_prox(v, player, true);
}

// Is a point inside a dialogue trigger (if checkDist), and is it active?
u8 dialouge_trigger_check(voxelObject *v, vec3f *pos, bool checkDist) {
    f32 dist = 0.0f;
    if (checkDist) dist = Vec3Dist(&v->header.pos, pos);
    if (dist > v->header.size) return false;
    return trigger_event_flag_check(v->header.flagA, v->header.Bitfeild, VOXEL_Flag100);
}

// Is the player inside a dialogue trigger? (the third argument is not used)
u8 dialoug_obj_func(voxelObject *v, playerData *player, u8 unused) {
    return dialouge_trigger_check(v, &player->collision.pos, true);
}

// Is the player inside a dialogue trigger? (table entry)
u8 dialoug_obj_check(voxelObject *v, playerData *player) {
    return dialoug_obj_func(v, player, true);
}

// Is the player at a save point?
u8 savepoint_prox_check(voxelObject *v, playerData *player) {
    if (Vec3Dist(&v->header.pos, &player->collision.pos) > v->header.size) return false;
    return true;
}

// Never close (table entry for objects that can't be touched).
u8 VoxelObj_Ret0(voxelObject *v, playerData *player) {
    return 0;
}

// Update a container's linked model.
void render_container(voxelObject *v, Borg9Data *map) {
    if (v->header.type == VOXEL_Container) set_container_obj_visible(v, map);
}

// Show a container's linked model (reagent sources only while active).
void set_container_obj_visible(voxelObject *v, Borg9Data *map) {
    voxelObject *scene = GetVoxelFromObjectLink(map, v, VOXEL_Scene);
    s32 type = v->container.LootType;
    u8 shown = true;
    if (type <= Treasure_Misc) {
        if (type >= Treasure_Herb) shown = v->header.Bitfeild >> 15;
    }
    SetVoxelActive(scene, shown);
}

// A/B button of a text popup: close it.
BaseWidget *textbox_func_AB(BaseWidget *self, BaseWidget *w) {
    w->SetState(WidgetS_Closing);
    gGlobals.playerCharStruct.text_window = NULL;
    return NULL;
}

// A/B button of the "secret door" popup: close it and go through the door.
BaseWidget *secretdoor_widget_AB(BaseWidget *self, BaseWidget *w) {
    teleporter_func((voxelObject *)w->substruct, 0, 0x7FFF);
    w->SetState(WidgetS_Closing);
    gGlobals.playerCharStruct.text_window = NULL;
    return NULL;
}

// Show a text popup in the middle of the screen.
BaseWidget *TrekTextPopup(const char* text) {
    Color32 textColor;
    STACK_PAD(textColor);
    Color32 backColor;
    STACK_PAD(backColor);
    SetColor(&textColor, COLOR_OFFWHITE);
    backColor.R = 0x32;
    backColor.G = 0x32;
    backColor.B = 0x32;
    backColor.A = 0x96;
    BaseWidget *w = TextBox_Centered(text, 150, &textColor, &backColor, 1);
    w->AButtonFunc = textbox_func_AB;
    w->BButtonFunc = textbox_func_AB;
    w->CDownButtonFunc = NULL;
    w->CUpButtonFunc = NULL;
    gGlobals.playerCharStruct.text_window = w;
    return w;
}

// Has the container with this "opened" flag been opened?
u8 container_open_check(u16 flag) {
    return getEventFlag(flag);
}

// Has the container with this flag blown up?
u8 container_explode_check(u16 flag) {
    return getEventFlag(flag);
}

// Has the lock with this flag been opened?
u8 Teleport_lock_check(u16 flag) {
    return getEventFlag(flag);
}

// Has the door trap with this flag been dealt with?
u8 teleport_trap_check(u16 flag) {
    return getEventFlag(flag);
}

// Has the secret door with this flag been found?
u8 teleport_secret_check(u16 flag) {
    return getEventFlag(flag);
}

// Is the object shown? Bit 8 of its flags, flipped by an event flag (flag 1: always).
u8 IsObjectShown(u16 flag, u32 bits) {
    u8 state = (bits >> 8) & 1;
    switch (flag) {
        case 0: return state;
        case 1: return state ^ 1;
        default: return getEventFlag(flag) ^ state;
    }
}

// (bits & mask) != 0, flipped by an event flag (flag 1: always).
u8 trigger_event_flag_check(u16 flag, u16 bits, u16 mask) {
    s32 state = (mask & bits) != 0;
    switch (flag) {
        case 0: return state;
        case 1: return state ^ 1;
        default: return (getEventFlag(flag) ^ state) > 0;
    }
}

// Set an event flag to "bits & mask is clear".
void ref_obj_bitmask_flag(u16 flag, u16 bits, u16 mask) {
    setEventFlag(flag, (mask & bits) == 0);
    UnkVoxelFlagCheck;
}

// Is this a secret door that hasn't been found yet?
u8 IsUnfoundSecretDoor(voxelObject *v) {
    teleport_dat *door = &v->teleport;
    if (door->secretDoorVal == 0) return false;
    return getEventFlag(door->secrect_door_flag) == false;
}

// A secret door was found: tell the player, then go through on A/B.
void secret_door_func(voxelObject *v) {
    BaseWidget *w = TrekTextPopup(Cstring(DoorSecret));
    v->teleport.secretDoorVal = 0;
    setEventFlag(v->teleport.secrect_door_flag, true);
    UnkVoxelFlagCheck;
    w->AButtonFunc = secretdoor_widget_AB;
    w->BButtonFunc = secretdoor_widget_AB;
    w->substruct = v;
}
