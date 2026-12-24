// =============================================================================
// Game flow: the combat game state
//
// When a fight starts, the game leaves the trek and runs this state until the
// fight ends. It sets up the combat data and the battlefield map
// (init_combat_struct), and frees it all at the end (clear_combat_func). Each
// frame it runs one function of the combat state machine (gGlobals.combatBytes[0]
// selects it): waiting for an animation, hitting a target, the thrown weapon
// flying, the victory and the game over, the pause. It also draws the combat
// frame, and handles the Shadow that drains the fighters near it until it
// merges with Alaron.
// (The original file name was ./src/gamecombat.cpp.)
//
// Used by: the game state machine (Combat_GameState), the combat engine and AI
// (state changes, damage numbers, deaths), the pause menu.
//
// ROM: 0x21DA0-0x24B60 (Rev 1); yaml name "gamecombat"
// All 66 functions match.
// =============================================================================
// BUILD: gamecombat 21da0

#define FILENAME "./src/gamecombat.cpp"

#include "globals.h"
#include "include_rom.h"
#include "game/game.h"
#include "world/skyObjects.h"
#include "combat/CombatStruct.h"
#include "combat/CombatEntity.h"
#include "combat/CombatStat.h"
#include "combat/SpellMarker.h"
#include "combat/Visuals.h"
#include "combat/markers.h"
#include <cstring>   // PORT (U14: memcpy)
#include "combat/CombatCamera.h"
#include "combat/CombatGui.h"
#include "combat/control.h"
#include "ui/widgets/WidgetCombatTextbox.h"
#include "ui/widgets/PauseWidget.h"
#include "world/voxelChart.h"
#include "world/vobjects.h"
#include "engine/memaker.h"
#include "game/gameover.h"
#include "port/enhance.h"   // PORT (Q22)
#include "port/autosave.h"  // PORT (O2)
#include "port/hunt.h"   // PORT (U34, Q37)
#include "world/ZoneEngine.h"
#include "world/world.h"
#include "world/sky.h"
#include "audio/SFX.h"
#include "game/eventFlag.h"
#include "game/Flagindecies.h"
#include "dialogue/cinematics.h"
#include "port/battle_text.h"   // PORT (U36, Q38): BATTLE TEXT
#include "port/aim_info.h"   // PORT (U48, Q56): AIM INFO
#include "port/turn_order.h"   // PORT (U51, Q57): TURN ORDER
#include "port/port_log.h"   // PORT (Q62, Q64): the snapshots' log lines
#include "port/gfx_readback.h"   // PORT (Q62, Q64): the world-only frames

// Globals of this file (their data is still in the ROM's data block):
u32 gCombatNeedsInit;   // set up the combat data on the next frame  // PORT: was extern (N64 data block). initial values from ROM 0xDBCE4, filled at start-up (port/data_image.h)
u32 gCombatNeedsFree;   // the fight is over: free the combat data  // PORT: was extern (N64 data block). zero in the ROM too (0xDBCE8)
u16 gCombatStateTimer;   // frames spent in a waiting state (pause, game over)  // PORT: was extern (N64 data block). zero in the ROM too (0xDBCEC)
float gWeaponFlightTime;   // thrown weapon: length of the flight  // PORT: was extern (N64 data block). zero in the ROM too (0xDBCF0)
float gWeaponFlightStep;   // thrown weapon: speed  // PORT: was extern (N64 data block). zero in the ROM too (0xDBCF4)
float gWeaponArcHeight;   // thrown weapon: height of the arc  // PORT: was extern (N64 data block). zero in the ROM too (0xDBCF8)
float gWeaponSpinStep;   // thrown weapon: spin per frame  // PORT: was extern (N64 data block). zero in the ROM too (0xDBCFC)
float gWeaponFlightPos;   // thrown weapon: distance flown so far  // PORT: was extern (N64 data block). zero in the ROM too (0xDBD00)
float gWeaponSpin;   // thrown weapon: current spin  // PORT: was extern (N64 data block). zero in the ROM too (0xDBD04)
SceneData* gWeaponScene;   // thrown weapon: its model (NULL: none in the air)  // PORT: was extern (N64 data block). zero in the ROM too (0xDBD08)
u32 gCombatHideMarkers;   // hide the fighters' markers  // PORT: was extern (N64 data block). zero in the ROM too (0xDBD0C)
u16 gCombatEndWaitTimer;   // frames to wait before the turn ends  // PORT: was extern (N64 data block). zero in the ROM too (0xDBD10)
// One per combat state, read from the ROM (0x800DB114, ROM 0xDBD14). States 9, 10, 11, 15 and 25 share
// CombatStateFunc_1. PORT: was extern (N64 data block); values from the US Rev 1 ROM.
u8 (*gCombatStateFuncs[32])(Gfx**, u16) = {
    CombatStateFunc_0,  CombatStateFunc_1,  CombatStateFunc_2,  CombatStateFunc_3,
    CombatStateFunc_4,  CombatStateFunc_5,  CombatStateFunc_6,  CombatStateFunc_7,
    CombatStateFunc_8,  CombatStateFunc_1,  CombatStateFunc_1,  CombatStateFunc_1,
    CombatStateFunc_12, CombatStateFunc_13, CombatStateFunc_14, CombatStateFunc_1,
    CombatStateFunc_16, CombatStateFunc_17, CombatStateFunc_18, CombatStateFunc_19,
    CombatStateFunc_20, CombatStateFunc_21, CombatStateFunc_22, CombatStateFunc_23,
    CombatStateFunc_24, CombatStateFunc_1,  CombatStateFunc_26, CombatStateFunc_27,
    CombatStateFunc_28, CombatStateFunc_29, CombatStateFunc_30, CombatStateFunc_31,
};
vec3f gCombatPosOld;   // the walking fighter's position last frame  // PORT: was extern (N64 data block). zero-filled (bss) on the N64 too
vec3f gCombatPosNow;   // ... and this frame  // PORT: was extern (N64 data block). zero-filled (bss) on the N64 too
vec3f gWeaponDir;   // thrown weapon: step per frame  // PORT: was extern (N64 data block). zero-filled (bss) on the N64 too
vec3f gWeaponPos;   // thrown weapon: start position  // PORT: was extern (N64 data block). zero-filled (bss) on the N64 too

// Smaller and larger of two values (the original code clamps with these).
#define MIN(a, b) ((a) > (b) ? (b) : (a))
#define MAX(a, b) ((a) < (b) ? (b) : (a))

// Hide (or show) the fighters' markers.
void Combat_SetHideMarkers(u32 hide) {
    gCombatHideMarkers = hide;
}

// Make an actor fall over (dying animation).
void Set_keelover_aniType(playerData* actor) {
    if (actor) {
        actor->ani_type = AniType_Dying;
        actor->lastAniType = 9;
    }
}

// Show the damage and healing numbers over an actor.
void Print_damage_healing(playerData* actor, u16 damage, u16 healing, u8 isDead, CharSheet* sheet) {
    if (damage) {
        CombatStatIndicator::AddItem(actor, 0, damage);
        // (the debug build complains here when the actor has no locator 3 for blood)
        if (actor->borg7P) Scene::HasLocator(actor->borg7P->sceneDat, 3);
    }
    if (healing) CombatStatIndicator::AddItem(actor, 1, healing);
}

// Draw the thrown weapon flying along its arc.
Gfx* DrawThrownWeapon(Gfx* g) {
    if (gWeaponScene == NULL) return g;
    MtxF_t align;
    Scene::MatrixARotate(gWeaponScene, 0.0, gWeaponSpin, 0.0);
    guAlignF(align, 0.0, gWeaponDir.x, gWeaponDir.y, gWeaponDir.z);
    guMtxCatF(gWeaponScene->matrixA, align, gWeaponScene->matrixA);
    float arc = __sinf((gWeaponFlightPos / gWeaponFlightTime) * 3.14159f);
    Scene::MatrixASetPos(gWeaponScene, gWeaponPos.x, gWeaponPos.y + gWeaponArcHeight * arc, gWeaponPos.z);
    SetSceneColors(gWeaponScene, 0xff, 1, 0);
    float scale = gEntityDB->GetScale(gCombatP->current_Ent->charSheetP->ID);
    Scene::MatrixANormalizeScale(gWeaponScene, scale, scale, scale);
    return BorgAnimDrawScene(g, gWeaponScene);
}

// Draw the spell target marker while a spell (or a potion throw) is aimed.
Gfx* DrawSpellTargetMarker(Gfx* g, u16 delta, CharSheet* caster) {
    CombatBlock* combat = COMBAT_BLOCK;
    SpellInstance* spell = Entity::GetSpell(caster);
    if (combat->combatBytes[0] == CombatState_11) {
        if (spell) {
            u8 range = Entity::CheckSpellWizard(caster, spell);
            if (GETINDEX(spell->base.id) == SpellInd_Teleportation) range = 1;
            return CombatSpellMarker::Tick(g, delta, range, 0xff0000ff);
        }
    } else if (combat->combatBytes[0] == CombatState_10) {
        if (spell) return CombatSpellMarker::Tick(g, delta, spell->range * Entity::CheckSpellWizard(caster, spell), 0xff0000ff);
    } else if (combat->combatBytes[0] == CombatState_18) {
        // PORT (U14, sweep 4 A4-01): SetSceneColors reads the colour's bytes as R, G, B, A in memory; the ROM's
        // 0x00ff00ff (green on the big-endian N64) reads as magenta on PC. The same bytes, in memory order:
        static const Color32 kGreen = {0x00, 0xff, 0x00, 0xff};
        u32 green;
        memcpy(&green, &kGreen, sizeof green);
        g = CombatSpellMarker::Tick(g, delta, 1, green);
    }
    return g;
}

// Draw one combat frame: the world, markers, effects, numbers and menus.
Gfx* Combat_Render(Gfx* g, s16 delta) {
    CombatBlock* combat = COMBAT_BLOCK;
    playerData* actor = combat->combatActors[gCombatP->current_Ent->index];
    CharSheet* sheet = gCombatP->current_Ent->charSheetP;
    g = Graphics::StartDisplay(g, FULL_SCREENSPACE);
    if ((u8)(combat->combatBytes[0] - CombatState_10) < 2) CombatTargetVisuals::Render(true, delta);
    else CombatTargetVisuals::Render(false, delta);
    g = Lensflare::Render(g);
    handleZoneEngineFrame(&g, delta, actor);
    g = DrawThrownWeapon(g);
    if (gCombatHideMarkers == 0) g = CombatMarkers::RenderMarkers(g, delta);
    g = SpellVisualsFrame(g, delta);
    g = ret_a0_80094204(g, delta);
    g = CombatAttackVisuals::Render(g, delta);
    g = CombatStatIndicator::Tick(g, delta);
    g = DrawSpellTargetMarker(g, delta, sheet);
    Port_AimInfoFrame();   // PORT (U48, Q56): AIM INFO: the box names whom the player aims at
    g = combatgui_frame(g, delta);
    g = Port_TurnOrderDraw(g);   // PORT (U51, Q57): TURN ORDER: the round's coming turns along the top
    g = N64Print::Draw(g, delta);
    refersh_terrain_check_anidat_alaronMerge();
    gCombatP->renderTicker++;
    return g;
}

// PORT (Q62, Q64, the art audit): a frame of the battlefield alone (no markers, effects, numbers, portraits, text box
// or radar), drawn before a menu's picture is taken: the picture is read from two frames back (port/gfx_readback.h)
static Gfx* Port_CombatRenderWorld(Gfx* g, s16 delta) {
    Port_GfxWorldFrame();   // (its task notes it: port/gfx_readback.h)
    CombatBlock* combat = COMBAT_BLOCK;
    playerData* actor = combat->combatActors[gCombatP->current_Ent->index];
    g = Graphics::StartDisplay(g, FULL_SCREENSPACE);
    g = Lensflare::Render(g);
    handleZoneEngineFrame(&g, delta, actor);
    return g;
}
static u8 sPortWorldFrames = 0;   // the world-only frames drawn so far for the picture to come

// State 0: leave the fight for the title screen.
u8 CombatStateFunc_0(Gfx** gg, u16 delta) {
    gCombatNeedsFree = true;
    return GameStateA_0;
}

// Count animation time; true once the current fighter's actor has finished and 30 frames passed.
bool WaitForActorAnimation(Gfx** gg, u16 delta) {
    CombatStruct* combat = gCombatP;
    u32 timer = combat->AniTimer + delta;
    combat->AniTimer = timer;
    if (combat->current_Ent == NULL || gGlobals.combatActors[combat->current_Ent->index] == NULL ||
        gGlobals.combatActors[combat->current_Ent->index]->lastAniType != 0)
        return false;
    if (timer < 30) return false;
    combat->AniTimer = 0;
    return true;
}

// State 2: after an attack animation: hit (or miss) the target, or throw the weapon.
u8 CombatStateFunc_2(Gfx** gg, u16 delta) {
    // (pins, last resort: the ROM gives delta $s4 and gg $s6, so combat gets $s7;
    // GCC's own priorities rotate them. 10 unpinned shapes failed)
    Gfx** g IN_REG("$22") = gg;
    CombatBlock* combat = COMBAT_BLOCK;
    u32 d IN_REG("$20") = delta;
    u8 targetIndex = gCombatP->some_index;
    CombatEntity* user = gCombatP->current_Ent;
    CombatEntity* target = gCombatP->combatEnts[targetIndex];
    // PORT (U25, the spell tour SP-01): Escape frees its target's actor as it applies (Escaped), and this state then
    // waited for that actor for ever: the battle hung on every Escape (on the caster at level 1; at a higher level it
    // takes several party members, the first of them freed here before the others are reached). A fled caster's turn
    // ends the way the AI's fleeing ends it (the fixed wait, then the next turn); a fled target counts as hit (state 4,
    // where FinishAttack takes it as finished too); a lone escaper loses under the game's rule, as a held one does.
    if (user->Flag6()) {
        EndTurnAfterWait();
        *g = Combat_Render(*g, d);
        return GameStateA_Combat;
    }
    if (WaitForActorAnimation(gg, delta)) {
        playerData* actor = combat->combatActors[targetIndex];
        if (actor == NULL) {
            if (target->Flag6()) {   // PORT (U25): the target fled: on to the finish
                combat->combatBytes[0] = CombatState_4;
                copy_to_textbox_1(gCombatP);
            }
            return GameStateA_Combat;
        }
        if (user->throwingFlag && gCombatP->substruct2[0].chosenCount) {
            u8 type = user->AtkType;
            if (type == ATKT_2 || type == ATKT_4 || type == ATKT_Potion) {
                gamecombat_weapon_func();
                combat->combatBytes[0] = CombatState_3;
                gCombatP->SpellMarkerPos.x = user->GetCoordX();
                gCombatP->SpellMarkerPos.y = user->GetCoordY();
                return GameStateA_Combat;
            }
        }
        if (target->damage != 0) func_keel_over_after_ambush(target, actor);
        else if (user->Flag4() == target->Flag4()) {
            actor->ani_type = AniType_10;
            Print_damage_healing(actor, 0, target->Healing, Entity::isDead(target->charSheetP), target->charSheetP);
        } else actor->ani_type = AniType_8;
        if (Entity::isDead(target->charSheetP)) Set_keelover_aniType(actor);
        combat->combatBytes[0] = CombatState_4;
        copy_to_textbox_1(gCombatP);
    }
    *g = Combat_Render(*g, d);
    return GameStateA_Combat;
}

// Apply a fighter's damage, play the hit animation and show the number.
void func_keel_over_after_ambush(CombatEntity* target, playerData* actor) {
    Entity::DamageToLevel(target->charSheetP, target->damage, target);
    CombatBlock* combat = COMBAT_BLOCK;
    actor->ani_type = AniType_Hit;
    if (combat->encounterDat.EncounterID == FLAG_GoblinAmbush && target->index == 0 && combat->GoblinHitTally == 0)
        Set_keelover_aniType(actor);
    Print_damage_healing(actor, target->damage, 0, Entity::isDead(target->charSheetP), target->charSheetP);
    target->damage = 0;
    target->Healing = 0;
}

// The thrown weapon arrived: hit the target and give the weapon back.
void ThrownWeaponArrived() {
    CombatBlock* combat = COMBAT_BLOCK;
    CombatEntity* user = gCombatP->current_Ent;
    CombatEntity* target = gCombatP->combatEnts[gCombatP->some_index];
    playerData* actor = combat->combatActors[gCombatP->some_index];
    if (user->AtkType == ATKT_Potion) {
        user->FlaskAttack(target, user->damage);
        if (!user->aiP) user->ShowWeaponFlask();   // PORT: the last flask of its kind: the weapon back in hand now (see SubtractPotion)
    }
    if (target->damage != 0) func_keel_over_after_ambush(target, actor);
    else if (user->Flag4() == target->Flag4()) {
        actor->ani_type = AniType_10;
        Print_damage_healing(actor, 0, target->Healing, Entity::isDead(target->charSheetP), target->charSheetP);
    } else actor->ani_type = AniType_8;
    if (Entity::isDead(target->charSheetP)) Set_keelover_aniType(actor);
    FREEQSCENE(gWeaponScene);
    user->ShowWeaponSheild();
    copy_to_textbox_1(gCombatP);
    combat->combatBytes[0] = CombatState_4;
}

// State 3: the thrown weapon flies to its target.
u8 CombatStateFunc_3(Gfx** gg, u16 delta) {
    gCombatP->AniTimer += delta;
    if (gWeaponScene == NULL) {
        if (gCombatP->AniTimer >= 30) ThrownWeaponArrived();
    } else if (gWeaponFlightPos < gWeaponFlightTime) {
        // the weapon is still flying
        float step = delta;
        gWeaponFlightPos += gWeaponFlightStep * step;
        gWeaponPos.x += gWeaponDir.x * step;
        gWeaponPos.y += gWeaponDir.y * step;
        gWeaponPos.z += gWeaponDir.z * step;
        gWeaponSpin += gWeaponSpinStep * step;
        *gg = Combat_Render(*gg, delta);
        return GameStateA_Combat;
    } else if (gCombatP->AniTimer >= 30) {
        gCombatP->AniTimer = 0;
        ThrownWeaponArrived();
    }
    *gg = Combat_Render(*gg, delta);
    return GameStateA_Combat;
}

// A fighter died: remove its actor and effects, and draw crossbones in its place.
void Combat_ActorDeath(playerData* actor, u8 index, CombatEntity* fighter) {
    if (actor) {
        fighter->ClearSpellEffects();
        Entity::ClearAllPotionEffects(fighter->charSheetP);
        // PORT FIX: the end of a Weakness or an Exhaustion gives its points back, to one who dies of poison too: he stood
        // again without a figure, and the game stopped at his next turn. Dead is dead (as DamageToLevel does it).
        if (!Entity::isDead(fighter->charSheetP)) Entity::DoubleTap(fighter->charSheetP);
        StopFollowingActor(actor);
        PotionVisualsStopFollowing(actor);
        Actor::DeathFlag(actor);
        pass_to_draw_crossbones(actor->ent_ID, index);
        gGlobals.combatActors[index] = NULL;
        u8 id = GETINDEX(actor->ent_ID);
        if (id == EntInd_Shadow) clear_shadow_index();
        if (id == EntInd_Alaron) clear_alaron_index();
    }
}

// After the hit animations: remove the dead, give the camera back, and go on to
// the next target of an area attack.
void FinishAttack() {
    u8 targetIndex = gCombatP->some_index;
    CombatEntity* user = gCombatP->current_Ent;
    u8 remaining = gCombatP->substruct2[0].chosenCount + gCombatP->substruct2[1].chosenCount;
    CombatBlock* combat = COMBAT_BLOCK;
    playerData* actor = combat->combatActors[targetIndex];
    playerData** actors = combat->combatActors;
    CombatEntity* target = gCombatP->combatEnts[targetIndex];
    // PORT (U25, SP-01): a target that fled (Escape: no actor any more) is finished with at once
    bool fled = actor == NULL && target && target->Flag6();
    if (remaining && (fled || (actor && actor->lastAniType == 0 && gCombatP->AniTimer >= 60))) {
        remaining--;
        gCombatP->AniTimer = 0;
        if (actor) Actor::UnsetFlag(actor, ACTOR_800);
        if (actor && Entity::isDead(target->charSheetP)) Combat_ActorDeath(actor, targetIndex, target);
        actor = actors[user->index];
        if (actor) {
            Actor::UnsetFlag(actor, ACTOR_800);
            GiveCameraToPlayer(actor);
        } else if (actors[targetIndex]) {
            GiveCameraToPlayer(actors[targetIndex]);
        }
        clear_arrayB_entry(&gCombatP->substruct2[0], targetIndex);
        clear_arrayB_entry(&gCombatP->substruct2[1], targetIndex);
        if (remaining) {
            // aim at the next chosen target
            for (targetIndex = 0; targetIndex < gCombatP->EntCount; targetIndex++) {
                if (gCombatP->substruct2[0].chosen[targetIndex] || gCombatP->substruct2[1].chosen[targetIndex]) {
                    gCombatP->some_index = targetIndex;
                    if (targetIndex == user->index) {
                        combat->combatBytes[0] = CombatState_6;
                        return;
                    }
                    target = gCombatP->combatEnts[targetIndex];
                    user->AdjustFacing(target->GetCoordXU8(), target->GetCoordYU8());
                    user->TurnActorToFacing();
                    return;
                }
            }
        }
    }
}

// State 4: wait for the hit animations, then end the turn.
u8 CombatStateFunc_4(Gfx** gg, u16 delta) {
    CombatEntity* fighter = gCombatP->current_Ent;
    gCombatP->AniTimer += delta;
    // PORT (U36, Q38): BATTLE TEXT: a described line stays until it has been read (40 frames and 5 a word)
    if (Port_BattleTextHold(delta)) {
        *gg = Combat_Render(*gg, delta);
        return GameStateA_Combat;
    }
    FinishAttack();
    if ((u8)(gCombatP->substruct2[0].chosenCount + gCombatP->substruct2[1].chosenCount) == 0) {
        if (!gCombatP->SenseAuraWidget) fighter->EndTurn();
    }
    *gg = Combat_Render(*gg, delta);
    return GameStateA_Combat;
}

// State 5: a fighter walks; stop when it arrives (or gets stuck).
u8 CombatStateFunc_5(Gfx** gg, u16 delta) {
    CombatEntity* fighter = gCombatP->current_Ent;
    CombatBlock* combat = COMBAT_BLOCK;
    playerData* actor = combat->combatActors[fighter->index];
    Vec3Copy(&actor->collision.pos, &gCombatPosNow);
    if (actor->borg7P == NULL) return CombatStateFunc_1(gg, delta);
    // hardly moving (or the walk animation ended): count down to giving up
    // PORT FIX: looked at every three ticks, a frame of the N64 (as Actor::MoveTo counts): at one tick a frame nearly every
    // step was "hardly", and four seconds ended the way of all who had far to go
    static u16 sTicks = 0;
    sTicks += delta;
    if (sTicks >= 3) {
        u8 moved = Vec3Dist(&gCombatPosNow, &gCombatPosOld) * 100.0f;
        if (moved < 3 || actor->borg7P->moved.z < NORMALIZE_MIN) gCombatP->waitTimer -= sTicks;
        Vec3Copy(&gCombatPosNow, &gCombatPosOld);
        sTicks = 0;
    }
    if ((actor->flags & ACTOR_CANMOVE) == 0) {
        combat->combatBytes[0] = combat->combatBytes[1];
        if (combat->combatBytes[1] == CombatState_8) {
            combat->combatBytes[1] = CombatState_8;
            fighter->TurnActorToFacing();
            combat->combatBytes[0] = CombatState_6;
        } else fighter->EndTurn();
    } else if (gCombatP->waitTimer <= 0) {
        if (fighter->aiP) StuckAllyTurn(fighter->aiP);
        else fighter->EndTurn();
    }
    *gg = Combat_Render(*gg, delta);
    return GameStateA_Combat;
}

// State 6: the fighter has turned to the target: attack (or end the turn).
u8 CombatStateFunc_6(Gfx** gg, u16 delta) {
    CombatEntity* user = gCombatP->current_Ent;
    CombatBlock* combat = COMBAT_BLOCK;
    if (user == NULL) return GameStateA_Combat;
    u32 targetIndex = gCombatP->some_index;
    CombatEntity* target = gCombatP->combatEnts[targetIndex];
    playerData* actor = combat->combatActors[user->index];
    if (actor == NULL) {
        user->EndTurn();
        return GameStateA_Combat;
    }
    if ((actor->flags & ACTOR_CANROTATE) == 0) {
        user->SetPlayerRotate();
        COMBAT_BLOCK->combatBytes[0] = combat->combatBytes[1];
        if (combat->combatBytes[1] == CombatState_8) StuckAllyTurn(user->aiP);
        else if (gCombatP->substruct2[0].chosen[targetIndex]) user->CalculateAttack(target, true, 1021, FILENAME);
        else if (user->charSheetP->spellVal >= 0) user->CalculateAttack(target, false, 1026, FILENAME);
        else if (user->aiP && gCombatP->substruct2[1].chosen[targetIndex]) user->CalculateAttack(target, false, 1030, FILENAME);
        else user->EndTurn();
    }
    *gg = Combat_Render(*gg, delta);
    return GameStateA_Combat;
}

// State 7: the fighter has turned: start walking.
u8 CombatStateFunc_7(Gfx** gg, u16 delta) {
    CombatEntity* fighter = gCombatP->current_Ent;
    CombatBlock* combat = COMBAT_BLOCK;
    if ((combat->combatActors[fighter->index]->flags & ACTOR_CANROTATE) == 0) {
        fighter->SetPlayerRotate();
        fighter->WalkActorToCell();
        // (COMBAT_BLOCK-> here, `combat->` elsewhere: this access keeps the full address, as in the ROM)
        COMBAT_BLOCK->combatBytes[0] = CombatState_5;
    }
    *gg = Combat_Render(*gg, delta);
    return GameStateA_Combat;
}

// State 8: an AI fighter decides.
u8 CombatStateFunc_8(Gfx** gg, u16 delta) {
    TakeTurn(gCombatP->current_Ent->aiP);
    *gg = Combat_Render(*gg, delta);
    return GameStateA_Combat;
}

// State 12: victory: after the fade, give out the loot and the experience.
u8 CombatStateFunc_12(Gfx** gg, u16 delta) {
    CombatBlock* combat = COMBAT_BLOCK;
    // PORT (Q64, the art audit): the picture behind the TRAIN and TREASURE pages was taken after the fade to black (a
    // black photo: in a wide window, black bars beside the page). Before the fade starts, the fade is held for two
    // frames of the battlefield alone and the picture taken of the first; then the fade goes on as before. The pages
    // draw it at the sides only (PauseMenu.cpp: the middle stays black, as the N64's). Memory short: none, as before.
    static u8 sVictoryStep = 0;
    static u8 sVictoryFade = 0;
    static float sVictoryBright = 1.0f;
    if (sVictoryStep <= kPortWorldFramesMax) {
        if (sVictoryStep == 0) sVictoryFade = gGlobals.screenFadeMode, sVictoryBright = gGlobals.brightness;
        gGlobals.screenFadeMode = ScreenFade_None;   // (held: the frames keep this brightness)
        if (sVictoryStep < 2 || (!Port_GfxWorldFrameDrawn(sVictoryStep) && sVictoryStep < kPortWorldFramesMax)) {   // (B132)
            sVictoryStep++;
            *gg = Port_CombatRenderWorld(*gg, delta);
            return GameStateA_Combat;
        }
        sVictoryStep = kPortWorldFramesMax + 1;
        bool taken = GetSnapshot_();
        gPortSnapshotVictory = taken;
        Port_Log("snapshot: the battlefield at the victory%s", taken ? "" : ": not taken (memory short), black as before");
        gGlobals.screenFadeMode = sVictoryFade;
        gGlobals.brightness = sVictoryBright;
    }
    if (gGlobals.screenFadeMode != ScreenFade_None) {
        gCombatHideMarkers = true;
        *gg = Combat_Render(*gg, delta);
        return GameStateA_Combat;
    }
    gCombatNeedsFree = true;
    EncounterDat* encounter = &combat->encounterDat;
    if (encounter->fromMapObject) {
        setEventFlag(encounter->EncounterID, true);
        if (IsObjectShown(encounter->VoxelFlagA, encounter->VoxelBitfield) && !getEventFlag(encounter->EncounterID)) {
            WriteTo_VoxelChart(encounter->VoxelIndex, encounter->mapDatA, encounter->MapSAhortA, encounter->MapShortB,
                               ZoneCenter, 5, 3);
        }
    }
    set_boss_flag(gCombatP);
    Port_HuntVictory();   // PORT (U34, Q37): a hunt won: the camp's rest follows
    gGlobals.screenFadeMode = ScreenFade_In;
    combat->combatBytes[1] = CombatState_15;
    gCombatStateTimer = 0;
    if (!gPortSnapshotVictory) passto_getSnapshot();   // PORT (Q64): the victory's picture is kept
    sVictoryStep = 0;
    build_loot_menu(gCombatP->loot_pool, gCombatP->gold_pool, -1);
    gCombatP->loot_pool = NULL;
    combat->combatBytes[1] = CombatState_16;
    gGlobals.expGained = gCombatP->EXP_pool;
    return GameStateA_6;
}

// State 13: Alaron is down: game over, or (goblin ambush) wake up in Oriana's hut next morning.
u8 CombatStateFunc_13(Gfx** gg, u16 delta) {
    CombatBlock* combat = COMBAT_BLOCK;
    if (gGlobals.screenFadeMode != ScreenFade_None) return CombatStateFunc_1(gg, delta);
    if (gGlobals.goblinAmbush) {
        EncounterDat* encounter = &combat->encounterDat;
        setEventFlag(encounter->EncounterID, true);
        if (encounter->fromMapObject) {
            WriteTo_VoxelChart(encounter->VoxelIndex, encounter->mapDatA, encounter->MapSAhortA, encounter->MapShortB,
                               0x11, VOXEL_MonsterParty, 3);
        }
        Calendar date;
        STACK_PAD(date);
        World::GetCalendarDate(TerrainPointer, &date);
        date.hour = 6;
        date.minute = 0;
        date.second = 0;
        date.day++;
        World::SetTimeFromCalendar(TerrainPointer, &date);
        gCombatNeedsFree = true;
        return GameStateA_1;
    }
    Gameover_func();
    return GameStateA_Combat;
}

// State 14: open the trainer's menu (after two frames).
u8 CombatStateFunc_14(Gfx** gg, u16 delta) {
    // PORT (Q62): the two waiting frames draw the battlefield alone (they drew nothing: the picture had the HUD)
    if (gCombatStateTimer < 2 || sPortWorldFrames < 2 ||
        (!Port_GfxWorldFrameDrawn(sPortWorldFrames) && sPortWorldFrames < kPortWorldFramesMax)) {   // (B132)
        *gg = Port_CombatRenderWorld(*gg, delta);
        sPortWorldFrames++;
        return GameStateA_Combat;
    }
    sPortWorldFrames = 0;
    FreeZoneEngineMemory();
    gGlobals.combatBytes[1] = CombatState_1;
    GetSnapshot_();
    gGlobals.pause.BackgroundTypeCopy = gGlobals.sky.Type;
    gPartyPicker = gCombatP->current_Ent->index;
    return GameStateA_Pause;
}

// State 16: back to the map.
u8 CombatStateFunc_16(Gfx** gg, u16 delta) {
    gCombatNeedsFree = true;
    return GameStateA_1;
}

// State 17: the Shadow merged with Alaron: play the cinematic.
u8 CombatStateFunc_17(Gfx** gg, u16 delta) {
    ShadowMergeBoost(gGlobals.ShadowIndex);
    gCombatNeedsFree = true;
    return GameStateA_Cinematic;
}

// State 18: aiming a heal: just draw.
u8 CombatStateFunc_18(Gfx** gg, u16 delta) {
    *gg = Combat_Render(*gg, delta);
    return GameStateA_Combat;
}

// State 19: end the turn.
u8 CombatStateFunc_19(Gfx** gg, u16 delta) {
    gCombatP->current_Ent->EndTurn();
    *gg = Combat_Render(*gg, delta);
    return GameStateA_Combat;
}

// State 20: the party fled: back to the map.
u8 CombatStateFunc_20(Gfx** gg, u16 delta) {
    gCombatNeedsFree = true;
    gGlobals.gameVars.combatFlee = true;
    return GameStateA_1;
}

// State 21: leave the fight for a dialogue.
u8 CombatStateFunc_21(Gfx** gg, u16 delta) {
    gCombatNeedsFree = true;
    return GameStateA_Dialog;
}

// State 22: the player chooses from the combat menus.
u8 CombatStateFunc_22(Gfx** gg, u16 delta) {
    *gg = Combat_Render(*gg, delta);
    *gg = Combat_RenderCVertMenu(*gg, delta);
    Combat_TickCVertMenu(delta);
    return GameStateA_Combat;
}

// State 23: same as 22.
u8 CombatStateFunc_23(Gfx** gg, u16 delta) {
    return CombatStateFunc_22(gg, delta);
}

// State 1 (also 9, 10, 11, 15, 25): just draw.
u8 CombatStateFunc_1(Gfx** gg, u16 delta) {
    *gg = Combat_Render(*gg, delta);
    return GameStateA_Combat;
}

// State 24: wait (gCombatEndWaitTimer), then end the turn.
u8 CombatStateFunc_24(Gfx** gg, u16 delta) {
    gCombatEndWaitTimer -= delta;
    if ((s16)gCombatEndWaitTimer < 1) gCombatP->current_Ent->EndTurn();
    return CombatStateFunc_1(gg, delta);
}

// State 26: same as 24.
u8 CombatStateFunc_26(Gfx** gg, u16 delta) {
    return CombatStateFunc_24(gg, delta);
}

// Pause the fight (state 27), remembering the state to come back to.
void PauseCombat() {
    CombatBlock* combat = COMBAT_BLOCK;
    u8 state = combat->combatBytes[0];
    combat->combatBytes[0] = CombatState_27;
    combat->combatByteMirror = state;
}

// State 27: take the paused picture and open the pause menu (after two frames).
u8 CombatStateFunc_27(Gfx** gg, u16 delta) {
    // PORT (Q62): the two waiting frames draw the battlefield alone (they drew nothing: the picture had the HUD)
    if (gCombatStateTimer < 2 || sPortWorldFrames < 2 ||
        (!Port_GfxWorldFrameDrawn(sPortWorldFrames) && sPortWorldFrames < kPortWorldFramesMax)) {   // (B132)
        *gg = Port_CombatRenderWorld(*gg, delta);
        sPortWorldFrames++;
        return GameStateA_Combat;
    }
    sPortWorldFrames = 0;
    if (!gExpPakFlag) FreeZoneEngineMemory();
    GetSnapshot_();
    gGlobals.pause.isCombatPause = true;
    gGlobals.pause.BackgroundTypeCopy = gGlobals.sky.Type;
    return GameStateA_Pause;
}

// State 28: the goblin ambush knocked Alaron out: after 2 seconds, fade out.
u8 CombatStateFunc_28(Gfx** gg, u16 delta) {
    if (gCombatStateTimer < 120) return CombatStateFunc_1(gg, delta);
    Combat_InitGameOver();
    return GameStateA_Combat;
}

// State 29: the Shadow vanished: after a second, fade out.
u8 CombatStateFunc_29(Gfx** gg, u16 delta) {
    u8 ret = CombatStateFunc_1(gg, delta);
    if (++gCombatP->TurnCount < 60) return ret;
    gCombatP->TurnCount = 0;
    gGlobals.screenFadeMode = ScreenFade_Out;
    gGlobals.combatBytes[0] = CombatState_30;
    return ret;
}

// State 30: after the fade, back to the map.
u8 CombatStateFunc_30(Gfx** gg, u16 delta) {
    if (gGlobals.screenFadeMode != ScreenFade_None) return CombatStateFunc_1(gg, delta);
    gCombatNeedsFree = true;
    gGlobals.screenFadeMode = ScreenFade_In;
    return GameStateA_1;
}

// State 31: the fight fades in; then the first fighter's turn starts.
u8 CombatStateFunc_31(Gfx** gg, u16 delta) {
    u8 ret = CombatStateFunc_1(gg, delta);
    if (gGlobals.screenFadeMode != ScreenFade_None) return ret;
    u32 firstState[2] = {CombatState_1, CombatState_8}; // player's turn, AI's turn
    STACK_PAD(firstState);
    gGlobals.combatBytes[0] = firstState[gCombatP->current_Ent->aiP != NULL];
    // PORT FIX: as at the start of every other turn (CombatTurn::StartTurn). The original left the last battle's here:
    // after one that ended while the computer moved someone (a flight, say), a first turn cast on oneself crashed
    gGlobals.combatBytes[1] = gGlobals.combatBytes[0];
    return ret;
}

// Enemy reinforcements flee: show the message for a second. True while it shows.
bool fleeing_reinforcements_func() {
    if (!gCombatP->reinforcmentsWillFlee) return false;
    CombatTextboxWidget_SetText(ComString(ReinforceFlee));
    gCombatP->TurnCount += (u32)gGlobals.delta;
    if (gCombatP->TurnCount >= 60) {
        gCombatP->TurnCount = 0;
        gCombatP->reinforcmentsWillFlee = 0;
        passto_combat_widget_print_func(gCombatP);
    }
    return true;
}

// The combat state: one frame. Returns the next game state.
u8 Combat_GameState(Gfx** gg) {
    CombatBlock* combat = COMBAT_BLOCK;
    init_combat_struct();
    if (FreeActorsIfLowMemory()) return GameStateA_Combat;
    // (COMBAT_BLOCK-> here, `combat->` elsewhere: this access keeps the full address, as in the ROM)
    if (!((u8)(COMBAT_BLOCK->combatBytes[0] - CombatState_14) < 2 || COMBAT_BLOCK->combatBytes[0] == CombatState_12 ||
          COMBAT_BLOCK->combatBytes[0] == CombatState_27 || COMBAT_BLOCK->combatBytes[0] == CombatState_28))
        gCombatStateTimer = 0;
    else gCombatStateTimer++;
    int delta = combat_controls();
    {   // PORT (L7): with ENEMY TURNS / BATTLE FADES a frame counts for 1.5-3 of the game's frames in the waits, the
        // computer-controlled turns and the fades (the game is built for it: the N64 often ran with delta 2-3)
        CombatEntity* acting = gCombatP ? gCombatP->current_Ent : NULL;
        delta = Port_EnhanceCombatDelta(delta, combat->combatBytes[0], acting && acting->aiP);
        static u8 sMarkedState = 0xFF;   // (timing marks for the port's log)
        u8 st = combat->combatBytes[0];
        if (st != sMarkedState) {
            if (sMarkedState == CombatState_31) Port_BattleTimeMark("first turn");
            if (st == CombatState_12) Port_BattleTimeMark("victory");
            sMarkedState = st;
        }
    }
    gGlobals.delta = delta;
    if (fleeing_reinforcements_func()) return CombatStateFunc_1(gg, delta);
    u8 ret = gCombatStateFuncs[combat->combatBytes[0]](gg, delta);
    clear_combat_func();
    return ret;
}

// Start the current fighter's turn: message, movement range, markers.
void combat_start_turn_() {
    CombatEntity* fighter = gCombatP->current_Ent;
    CSprintf(XsTurn, fighter->charSheetP->name);
    Port_HuntOpeningText(gGlobals.text, sizeof gGlobals.text);   // PORT (U106): a hunt's Ranger line on the first turn
    copy_string_to_combat_textbox(gCombatP, gGlobals.text, 0);
    fighter->SetMovementRange();
    CombatMarkers::Create(fighter);
    fighter->WalkActor();
}

// Set up a fight (once, at its start): combat data, battlefield, fighters, camera, visuals.
void init_combat_struct() {
    if (gCombatNeedsInit) {
        Port_BattleTimeMark("loading");   // PORT (L7): the port's log times a battle's parts
        u8 i;
        some_combat_flag_ = true;
        MemoryMaker::Unload();
        MemoryMaker::Reload();
        if (!gExpPakFlag) set_AnimCache(1);
        gCombatHideMarkers = false;
        gCombatNeedsInit = false;
        Vec3Set(&gCombatPosOld, 0.0, 0.0, 0.0);
        Vec3Set(&gCombatPosNow, 0.0, 0.0, 0.0);
        clear_alaron_shadow_indices();
        CombatBlock* combat = COMBAT_BLOCK;
        playerData** actors = combat->combatActors;
        CLEAR(&combat->combatActors);
        ALLOC(gCombatP, 1745);
        memset_combat_struct(gCombatP);
        GlobalsSub* vars = &gGlobals.gameVars;
        EncounterDat* encounter = &combat->encounterDat;
        if (!combat->combatBytes[2]) {
            // no encounter was set up: make a random one
            random_enemy_generator();
            encounter->globalLoot = Loot_LizardBoss;
            encounter->EncounterID = 0;
            encounter->battlefield = rand_range(0, 27);
            encounter->collisionByte = rand_range(0, 2);
            encounter->aniByte = rand_range(0, EncountAni_Run);
            encounter->canFlee = true;
        }
        for (i = 0; i < 14; i++) combat->combatActors[i] = NULL;
        vars->mapDatA = MAPA_Battle;
        vars->mapDatC = 0;
        vars->mapDatB = encounter->battlefield;
        InitZoneEngine(GameMode_Combat, 0);
        Sky::ResetColors();
        Combat_InitEncounter(gCombatP, encounter);
        combat_gui_init();
        for (i = 0; i < gCombatP->EntCount; i++) combatEnt_setup(gCombatP, i);
        Combat_SetupTargetLists(gCombatP);
        CSprintf(XsTurn, gCombatP->current_Ent->charSheetP->name);
        copy_string_to_combat_textbox(gCombatP, gGlobals.text, 0);
        i = gCombatP->current_Ent->index;
        playerData** slot = &actors[i];
        if (*slot) {
            Camera::SetPos(vars->playerHandler.camera, &(*slot)->collision.pos);
            GiveCameraToPlayer(*slot);
        }
        clear_camera_playerdata_focus();
        CombatTargetVisuals::Init();
        CombatAttackVisuals::Init();
        CombatStatIndicator::Init();
        NOOP_800941E0();
        InitSpellVisuals();
        CombatMarkers::Init();
        combat->combatBytes[0] = CombatState_31;
        gGlobals.screenFadeMode = ScreenFade_In;
        gGlobals.goblinAmbush = false;
        gGlobals.brightness = 0.0;
        combat->GoblinHitTally = 0;
        gGlobals.screenFadeSpeed = 1.0f / 60;
        if (combat->encounterDat.EncounterID == FLAG_GoblinAmbush) {
            gGlobals.goblinAmbush = true;
            combat->GoblinHitTally = 2;
            CharSheet* alaron = PARTY->Members[0];
            Entity::addHP(alaron, Entity::getHPMax(alaron) - Entity::getHPCurrent(alaron));
        }
        CombatSpellMarker::Init();
        combat_start_turn_();
        init_combatSkill_itemValues();
        combat->combatByteMirror = CombatState_0;
    }
}

// End a fight (once, when it is over): free everything init_combat_struct made.
void clear_combat_func() {
    if (gCombatNeedsFree) {
        gCombatNeedsInit = true;
        GlobalsAidyn* g = &gGlobals;
        CombatBlock* combat = (CombatBlock*)g->combatBytes;
        gCombatNeedsFree = false;
        combat->encounterDat.fromMapObject = 0;
        combat->combatBytes[2] = false;
        Party* party = g->scene.party;
        setCombatCameraMode(0);
        NOOP_80091404();
        if (combat->encounterDat.EncounterID == FLAG_GoblinAmbush) {
            // after the goblin ambush: heal Alaron and put him in the bed in Oriana's hut
            CharStats_s* stats = party->Members[0]->Stats;
            CharStats::addModdedHealth(stats, STAT_STR, CharStats::getBase(stats, STAT_STR));
            setEventFlag(FLAG_MeetOriana, true);
            mapFloatDat* entry = &g->gameVars.MapFloatDatEntry;
            entry->mapDatA = MAPA_Interior;
            entry->mapDatB = 0;
            entry->mapDatC = 0;
            entry->MapShort1 = 5;
            entry->MapShort2 = 3;
            Vec3Set(&entry->playerVec3, 5.9f, 0.5f, 3.0f);
            Vec2Set(&entry->playerVec2, 1.0f, 0.0f);
            Vec3Copy(&entry->playerVec3, &entry->cameraVec3);
            CharSheet* alaron = party->GetMemberById(IDEntInd(Alaron));
            if (alaron) Entity::addHP(alaron, Entity::getHPMax(alaron) - (s16)Entity::getHPCurrent(alaron));
        }
        // (the retail game doesn't call set_memUsedMirror here)
        u8 i;  // (one counter for both loops, as in the ROM)
        for (i = 0; i < gCombatP->EntCount; i++) {
            CombatEntity* fighter = gCombatP->combatEnts[i];
            if (fighter) {
                CharSheet* sheet = fighter->charSheetP;
                if (sheet) {
                    if (party->HasEntity(sheet)) Entity::ResetEffects(sheet);
                    else {
                        fighter->ClearSpellEffects();
                        Entity::ClearAllPotionEffects(sheet);
                    }
                }
            }
        }
        CombatTargetVisuals::Free();
        CombatAttackVisuals::Free();
        CombatStatIndicator::Free();
        NOOP_80094244();
        combatspellvisuals_free();
        CombatMarkers::Free();
        combatgui_free();
        for (i = 0; i < 14; i++) {
            if (combat->combatActors[i]) {
                Actor::FreePlayer(combat->combatActors[i]);
                combat->combatActors[i] = NULL;
            }
        }
        Combat_FreeFighters(gCombatP);
        FREE(gCombatP, 1968);
        FreeZoneEngine(0);
        gZoneEngineFreed = 1;
        clear_sfx_entries(&gGlobals.SFXStruct, 1);
        if (gWeaponScene) FREEQSCENE(gWeaponScene);
        CombatSpellMarker::Free();
        some_combat_flag_ = false;
        party->BringOutYourDead();
        Port_EnhanceBattleEnded();   // PORT (Q22): the gems' "saved" marks; L7: the map's fade-in after a battle
        Port_HuntBattleEnded();   // PORT (U34, Q37)
        Port_AutosaveRequest("battle");   // PORT (O2): the autosave, once the map is back
        Port_BattleTimeMark("results closed");
        if (!gExpPakFlag) set_AnimCache(3);
    }
}

// Each frame: put the fighters back to standing after other animations, update
// the terrain, and check the Shadow's merge.
void refersh_terrain_check_anidat_alaronMerge() {
    CombatBlock* combat = COMBAT_BLOCK;
    u16 i = 0;
    if (gCombatP->EntCount != 0) {
        do {
            playerData* actor = combat->combatActors[i];
            if (actor) {
                switch (actor->ani_type) {
                    case AniType_0:
                    case AniType_1:
                    case AniType_Walk:
                    case AniType_Run:
                    case AniType_20:
                    case AniType_21:
                    case AniType_22:
                    case AniType_Sneak:
                        break;
                    default:
                        actor->ani_type = AniType_0;
                }
            }
            i++;
        } while (i < gCombatP->EntCount);
    }
    World::SetTerrain(TerrainPointer, World::getTerrain(TerrainPointer));
    alaron_shadow_merge_attempt();
}

// Wait 2 seconds, then end the turn (state 24).
void EndTurnAfterWait() {
    gGlobals.combatBytes[0] = CombatState_24;
    gCombatEndWaitTimer = 120;
}

// Throw the current fighter's weapon (or potion) at the target: set up its flight.
void gamecombat_weapon_func() {
    vec3f targetPos;
    STACK_PAD(targetPos);
    vec3f ranges;
    CombatBlock* combat = COMBAT_BLOCK;
    CombatEntity* user = gCombatP->current_Ent;
    playerData* actor = combat->combatActors[user->index];
    // no weapon locator: the debug build stops with an error, the retail one gives up
    if (actor->borg7P && !Scene::HasLocator(actor->borg7P->sceneDat, user->wepLocator)) return;
    gWeaponScene = user->GetWeaponScene();
    if (gWeaponScene) {
        Scene::SetFlag40(gWeaponScene);
        Scene::SetFlag4(gWeaponScene);
        Scene::SetFogFlag(gWeaponScene);
        FreeAttachmentFromPlayer(actor, 0);
        Scene::SceneGetLocatorPos(actor->borg7P->sceneDat, &gWeaponPos, user->wepLocator);
        u8 targetIndex = gCombatP->some_index;
        actor = combat->combatActors[targetIndex];
        if (actor) {
            Vec3Copy(&actor->collision.pos, &targetPos);
            CombatEntity* target = gCombatP->combatEnts[targetIndex];
            if (user->AtkType != ATKT_Potion) {
                // aim at the middle of the target
                targetPos.y += gEntityDB->GetHeight(target->charSheetP->ID) * 0.5f - actor->collision.radius;
            }
            float four = 4.0f;
            ranges.z = 0.0;
            ranges.x = four;
            ranges.y = 8.0f;
            user->GetWeaponRanges(&ranges.x, &ranges.y, &ranges.z);
            Vec3Sub(&gWeaponDir, &targetPos, &gWeaponPos);
            gWeaponFlightTime = Vec3Normalize(&gWeaponDir);
            float speed;
            if (gWeaponFlightTime > 40.0f) speed = 2.0f;
            else speed = (gWeaponFlightTime / 40.0f) * four + -2.0f;
            gWeaponFlightStep = MAX(MIN(ranges.x + speed, 10.0f), 1.0f) * 0.05f;
            float height;
            if (gWeaponFlightTime > 40.0f) height = 4.0f;
            else height = (gWeaponFlightTime / 40.0f) * 8.0f + -4.0f;
            // written this way to match the original: the arc goes through a pointer and its own
            // variable, so it is stored once after the clamp
            float* arcP = &gWeaponArcHeight;
            float arc = (10.0f - ranges.x) + height;
            arc = MAX(MIN(arc, 10.0f), 1.0f) * 0.7f;
            *arcP = arc;
            gWeaponFlightPos = 0.0;
            gWeaponSpinStep = ranges.y;
            gWeaponSpin = ranges.z;
            Vec3Scale(&gWeaponDir, gWeaponFlightStep);
        }
    }
}

// Make a random encounter of 1 to 12 enemies that can fight.
void random_enemy_generator() {
    EncounterDat* encounter = &gGlobals.encounterDat;
    u16 i;
    u16 count = rand_range(1, 12);
    for (i = 0; i < count; i++) {
        bool found = false;
        while (!found) {
            ItemID id = gEntityDB->entities[rand_range(0, gEntityDB->total - 1)].ID;
            if (!EntityCannotFight(id)) {
                found = true;
                encounter->enemy_entities[i] = id;
            }
        }
    }
    for (; i < 12; i++) encounter->enemy_entities[i] = 0;
}

// No Shadow or Alaron in the fight (yet).
void clear_alaron_shadow_indices() {
    gGlobals.ShadowIndex = 0xFF;
    gGlobals.AlaronIndex = 0xFF;
}

// When the Shadow touches Alaron, they merge (with the Horn of Kynon) or the Shadow vanishes.
void alaron_shadow_merge_attempt() {
    if (gGlobals.combatBytes[0] == CombatState_17 || gGlobals.combatBytes[0] == CombatState_29 ||
        gGlobals.combatBytes[0] == CombatState_30)
        return;
    u8 shadowIndex = gGlobals.ShadowIndex;
    u8 alaronIndex = gGlobals.AlaronIndex;
    if (shadowIndex == 0xFF || alaronIndex == 0xFF) return;
    CombatEntity* shadowEnt = gCombatP->combatEnts[shadowIndex];
    CombatEntity* alaronEnt = gCombatP->combatEnts[alaronIndex];
    playerData* shadow = gGlobals.combatActors[shadowEnt->index];
    if (shadow == NULL) return;
    playerData* alaron = gGlobals.combatActors[alaronEnt->index];
    if (alaron == NULL) return;
    if (shadow->scaleRad + alaron->scaleRad + 0.5f < Vec3Dist(&shadow->collision.pos, &alaron->collision.pos)) return;
    if (HasHornOfKynon()) shadow_merge_cinematic();
    else merge_no_horn();
}

// The Shadow merges with Alaron: play the cinematic.
void shadow_merge_cinematic() {
    gGlobals.combatBytes[0] = CombatState_17;
    Cinematic::Load(Cinematic_Shadow, CSwitch_ToMenu, GameStateA_1);
}

// The Shadow reached Alaron without the Horn of Kynon: it vanishes.
void merge_no_horn() {
    if (HasHornOfKynon()) shadow_merge_cinematic();
    else {
        gGlobals.combatBytes[0] = CombatState_29;
        copy_string_to_combat_textbox(gCombatP, ComString(ShadowVanish), 0);
        for (u32 i = 0; i < gCombatP->EntCount; i++) {
            CombatEntity* fighter = gCombatP->combatEnts[i];
            if (fighter && gGlobals.combatActors[fighter->index]) gGlobals.combatActors[fighter->index]->ani_type = AniType_0;
        }
    }
}

// Remember which fighter is the Shadow.
void set_shadow_index(u8 index) {
    gGlobals.ShadowIndex = index;
}

// Remember which fighter is Alaron.
void set_alaron_index(u8 index) {
    gGlobals.AlaronIndex = index;
}

// The Shadow is gone.
void clear_shadow_index() {
    gGlobals.ShadowIndex = 0xFF;
}

// Alaron is gone.
void clear_alaron_index() {
    gGlobals.AlaronIndex = 0xFF;
}

// Does the party have the Horn of Kynon?
u8 HasHornOfKynon() {
    return PARTY->hasItem(itemID_array[ItemInd_HornKynon]);
}

// The Shadow's turn: drain everyone near it (much more without the Horn of
// Kynon). True when the Shadow vanished.
bool shadow_combat_func() {
    u8 shadowIndex = gGlobals.ShadowIndex;
    if (shadowIndex == 0xFF) return false;
    if (!HasHornOfKynon()) {
        if (gCombatP->TurnCount >= 4) {
        vanish:
            merge_no_horn();
            return true;
        }
        gCombatP->TurnCount++;
    }
    CombatEntity* shadow = gCombatP->combatEnts[shadowIndex];
    for (u8 i = 0; i < gCombatP->EntCount; i++) {
        if (i == shadowIndex) continue;
        CombatEntity* fighter = gCombatP->combatEnts[i];
        if (fighter == NULL || fighter->Flag6()) continue;
        CharSheet* sheet = fighter->charSheetP;
        if (sheet == NULL || Entity::isDead(sheet)) continue;
        // (category 5 is spared: ENTITY_NATURAL in entity.h, "Chaos" in the debug pseudocode)
        if (gEntityDB->entities[GETINDEX(sheet->ID)].Category == ENTITY_NATURAL) continue;
        float drain = shadow->Get2DProximity(fighter);
        if (drain >= 10.0f) continue;
        drain = 10.0f - drain;
        if (!HasHornOfKynon()) drain = SQ(drain);
        if (Entity::getHPCurrent(sheet) <= drain) goto vanish;
        Entity::DamageToLevel(sheet, drain, fighter);
        playerData* actor = gGlobals.combatActors[fighter->index];
        if (actor) Print_damage_healing(actor, drain, 0, false, fighter->charSheetP);
    }
    return false;
}

// Is fighter B within `range` cells of fighter A (on the grid, and in a circle)?
bool IsCEntInRange(CombatEntity* a, CombatEntity* b, float range) {
    float dx, dy;
    if (a->GetCoordX() - b->GetCoordX() < 0.0f) dx = -(a->GetCoordX() - b->GetCoordX());
    else dx = a->GetCoordX() - b->GetCoordX();
    if (dx > range) return false;
    if (a->GetCoordY() - b->GetCoordY() < 0.0f) dy = -(a->GetCoordY() - b->GetCoordY());
    else dy = a->GetCoordY() - b->GetCoordY();
    if (dy > range) return false;
    float dist2 = SQ(dx) + SQ(dy);
    range *= range;
    return dist2 < range;
}

// Is anyone near the Shadow?
bool IsShadowNearAnyone(CombatEntity* shadow) {
    u8 count = gCombatP->EntCount;
    u8 self = shadow->index;
    for (u32 i = 0; i < count; i++) {
        if (i != self && IsCEntInRange(shadow, gCombatP->combatEnts[i], 10.0)) return true;
    }
    return false;
}

// Is this fighter near the Shadow (or, for the Shadow, near anyone)?
bool IsNearShadow(CombatEntity* fighter) {
    u8 shadowIndex = gGlobals.ShadowIndex;
    if (shadowIndex == 0xFF) return false;
    if (gCombatP->combatEnts[shadowIndex] == fighter) return IsShadowNearAnyone(fighter);
    return IsCEntInRange(fighter, gCombatP->combatEnts[shadowIndex], 10.0);
}

// Alaron fell: game over, or knocked out in the goblin ambush.
void Combat_AlaronDown() {
    if (gGlobals.goblinAmbush) Combat_GoblinAmbushKO();
    else Combat_InitGameOver();
}

// Start the game over: fade out (state 13).
void Combat_InitGameOver() {
    gGlobals.combatBytes[0] = CombatState_13;
    gGlobals.screenFadeMode = ScreenFade_Out;
}

// Wait 2 seconds, then end the turn (state 26).
void combat_byte_0x1a(playerData* actor) {
    EndTurnAfterWait();
    gGlobals.combatBytes[0] = CombatState_26;
}

// Alaron was knocked out in the goblin ambush (state 28).
void Combat_GoblinAmbushKO() {
    gGlobals.combatBytes[0] = CombatState_28;
}

// PORT: fills this file's data-block globals at start-up (generated; see port/data_image.h).
#include "port/data/combat_GameCombat.inc"
