// =============================================================================
// Combat AI: how computer-controlled fighters choose what to do
//
// - Morale: will an enemy (or a waiting reinforcement) flee?
// - Choosing: every possible action (a target, a place to move to, a spell)
//   is scored into gAIScoreList (AiScores.cpp); the best one wins. Each
//   fighter has a "command" (its fighting style, see AiInfo.cpp) that picks
//   which scoring to run.
// - Doing: walk the chosen path, run to a "flee" point, attack, cast.
//
// Used by: the combat turn code for enemies and Sholeh.
//
// ROM: 0x57940-0x5C570 (Rev 1); yaml name "combat/ai"
// =============================================================================
// BUILD: combat/ai 57940

#include "globals.h"
#include "combat/CombatStruct.h"
#include "combat/CombatEntity.h"
#include "combat/substructB.h"
#include "lib/stringN64.h"

// For each AI spell slot: the spell "page" and slot to select (data, in
// another file).
u8 D_800ef6e0[8];  // PORT: was extern (N64 data block). initial values from ROM 0xE17B0, filled at start-up (port/data_image.h) (no Rev 1 address known yet)
u8 D_800ef6e8[8];  // PORT: was extern (N64 data block). initial values from ROM 0xE17B8, filled at start-up (port/data_image.h) (no Rev 1 address known yet)

// One AI command: the function that scores the choices for a fighting style.
struct CombatAi_command {
    u32 unk; // always 0xFFFF
    void (*cmd)(CombatAIInfo*);
};
CombatAi_command combatAI_commands[12];  // PORT: was extern (N64 data block). initial values from ROM 0xE17C0, filled at start-up (port/data_image.h) (size from the N64 layout)

// The smaller / larger of two values.
#define MIN(a, b) ((a) > (b) ? (b) : (a))
#define MAX(a, b) ((a) < (b) ? (b) : (a))

// How long the combat waits after an AI fighter moved (frames).
#define AI_MOVE_WAIT_FRAMES 240

void AICommand_Nearest(CombatAIInfo* info);
void ChooseFleeCell(CombatAIInfo* info);
void ScoreByDistance(CombatAIInfo* info, s32 param);
void ChooseAttackCells(CombatAIInfo* info);
void AICommand_AttackCell(CombatAIInfo* info);
void AICommand_MeleeOrKeepAway(CombatAIInfo* info);
void AICommand_AttackCell2(CombatAIInfo* info);
u8 RunToNearFleePoint(CombatAIInfo* info, u8 x, u8 y);
u8 StepUpToTarget(CombatAIInfo* info, u8 x, u8 y);
void MoveFraction(CombatAIInfo* ai, float x0, float y0, float x1, float y1, float scale, playerData* pDat);
u8 ChooseMoveOrAct(CombatAIInfo* info, u8* x, u8* y);
void StuckAllyTurn(CombatAIInfo* info);
void ActInPlace(CombatAIInfo* info);
u8 ChooseTarget(CombatAIInfo* info);

// Does nothing (gets the target number).
void NOOP_8005ff90(s8 target) {}

// Will waiting enemy `id` flee instead of joining the battle?
u8 CombatAI::WillTheyFlee(ItemID id) {
    if (gCombatP->hasFleeRefpoints == 0) return false;
    EntityRAM* entity = &gEntityDB->entities[GETINDEX(id)];
    s8 morale = entity->morale;
    if (morale >= 12) return false;
    if (gCombatP->EnemiesAlive <= gCombatP->enemyCount >> 1) return false;
    u8 aspect = ASPECT_SOLAR;
    if (entity->aspect != ASPECT_SOLAR) aspect = ASPECT_LUNAR;
    if (NotAspectBonus(aspect)) morale--;
    if (gCombatP->EnemiesAlive < gCombatP->enemyCount >> 1) morale--;
    CombatEntity* leader = gCombatP->combatEnts[gCombatP->leaderIndex];
    if (gCombatP->leaderDead || !leader->Flag1()) morale -= 4;
    // the leader's morale: 8-10 gives +1, 11 and up +2
    if (gCombatP->leaderMorale >= 8 && gCombatP->leaderMorale <= 10) morale += 1;
    else if (gCombatP->leaderMorale >= 11) morale += 2;
    morale = MIN(MAX(morale, 2), 11);
    return morale < (u8)RollD(2, 6);
}

// The morale of fighter `ent` (with the leader's state if `useLeader`).
// Also stores it as the leader's morale when it's the leader's own check.
s8 CombatAI::JudgeAIMorale(CombatEntity* ent, u32 useLeader) {
    CombatEntity* leader = gCombatP->combatEnts[gCombatP->leaderIndex];
    ent->aiP->flags &= ~AIFlag_02;
    s8 morale = ent->aiP->morale;
    if (ent->getNotAspectBonus()) morale--;
    if (ent->aiP->flags & AIFlag_10) morale -= 2;
    if (!CharStats::getModded(ent->charSheetP->Stats, STAT_STAM)) morale--;
    if (gCombatP->EnemiesAlive < gCombatP->enemyCount >> 1) morale--;
    // under a magic effect
    for (u8 i = 0; i < 15; i++) {
        Temp_enchant* effect = ent->charSheetP->effects[i];
        if (effect && effect->varB) {
            morale--;
            break;
        }
    }
    if (gCombatP->partyAlive < gCombatP->partyCount >> 1) morale += 2;
    if (!ent->SpellEffectsPartyInArea() && ent->aiP->entIndex != -1) {
        CombatEntity* target = gCombatP->combatEnts[ent->aiP->entIndex];
        if (target && !CharStats::getModded(target->charSheetP->Stats, STAT_STAM)) morale += 3;
    }
    if (ent->aiP->flags & AIFlag_04) morale += 2;
    if (useLeader) {
        if (gCombatP->leaderDead || !leader->Flag1()) morale -= 4;
        if (gCombatP->leaderMorale >= 8 && gCombatP->leaderMorale <= 10) morale += 1;
        else if (gCombatP->leaderMorale >= 11) morale += 2;
    }
    s8 result = MIN(MAX(morale, 2), 11);
    if (!useLeader) gCombatP->leaderMorale = result;
    return result;
}

// Is fighter `ent` tired (no stamina), or are its friends mostly gone?
u8 CombatAI::IsTiredOrLonely(CombatEntity* ent) {
    if (ent->aiP->flags & AIFlag_02) return true;
    if (CharStats::getModded(ent->charSheetP->Stats, STAT_STAM) < 1) return true;
    if (ent->aiP->flags & AIFlag_01) return false;
    return gCombatP->EnemiesAlive <= gCombatP->enemyCount >> 1;
}

// Should fighter `ent` start fleeing?
void CombatAI::DebateFleeing(CombatEntity* ent, u32 canFlee) {
    CombatEntity* leader = gCombatP->combatEnts[gCombatP->leaderIndex];
    if (canFlee && ent->aiP->morale < 12 && IsTiredOrLonely(ent)) {
        if (!gCombatP->leaderDead) JudgeAIMorale(leader, false);
        if (JudgeAIMorale(ent, true) < (u8)RollD(2, 6)) LookToFlee(ent->aiP);
        else ent->aiP->flags &= ~AIFlag_01;
    }
}

// Is `target` alive, in the battle and on the other side?
u8 CombatAI::IsNotDeadNorAlly(CombatAIInfo* info, CombatEntity* target) {
    if (!target) return false;
    if (Entity::isDead(target->charSheetP)) return false;
    if (!target->Flag1()) return false;
    return target->Flag4() != info->combatEnt->Flag4();
}

// Can any scored target reach us this turn?
u8 CombatAI::CanMoveToTarget(CombatAIInfo* info) {
    for (u32 i = 0; i < gAIScoreList.count; i++) {
        CombatEntity* target = gAIScoreList.scores[i].combatEnt;
        target->SetMovementRange();
        if (info->combatEnt->Get2DProximity(target) <= target->moveRange) return true;
    }
    return false;
}

// How much the AI wants to cast spell `spell` now (0: not at all). Priorities are
// scores up to 100; the highest-scored choice in gAIScoreList wins.
u8 CombatAI::GetSpellPriority(CombatAIInfo* info, u8 spell) {
    s8 balance = 0;
    u8 priority;
    u8 i;
    CombatEntity* ent;
    CombatSubstructB* spellTargets = &gCombatP->substruct2[1];
    switch (spell) {
        case SpellInd_Darkness:
        case SpellInd_Light:
            // darkness at day or light at night only
            if (spell == SpellInd_Darkness && TerrainPointer->partOfDay != TIME_NIGHT) {}
            else if (spell == SpellInd_Light && TerrainPointer->partOfDay == TIME_NIGHT) {}
            else goto none;
            for (i = 0; i < gCombatP->EntCount; i++) {
                ent = gCombatP->combatEnts[i];
                if (ent) {
                    balance += ent->getNotAspectBonus() == (ent->Flag4() == info->combatEnt->Flag4()) ? 1 : -1;
                }
            }
            if (balance < 1) goto none;
            priority = 85;
            break;
        case SpellInd_ControlElem:
            if (!ElementalInCombat(info)) goto none;
            priority = 84;
            break;
        case SpellInd_Banishing:
            if (!ElementalInCombat(info)) goto none;
            priority = 82;
            break;
        case SpellInd_CheatDeath:
            priority = 82;
            break;
        case SpellInd_ControlZombies:
            if (!ZombieInCombat(info)) goto none;
            priority = 84;
            break;
        case SpellInd_Charming:
            priority = 84;
            break;
        case SpellInd_RemovePoison:
            if (!IsSomeonePoisoned(info)) goto none;
        case SpellInd_Photosynthesis:
            priority = 83;
            break;
        case SpellInd_DispelElemental:
        case SpellInd_DispelNaming:
        case SpellInd_DispelNecro:
        case SpellInd_DispelStar: {
            u8 school;
            if (spell == SpellInd_DispelElemental) school = SCHOOL_Elemental;
            else if (spell == SpellInd_DispelNaming) school = SCHOOL_Naming;
            else if (spell == SpellInd_DispelNecro) school = SCHOOL_Necromancy;
            else school = SCHOOL_Star;
            for (i = 0; i < gCombatP->EntCount; i++) {
                ent = gCombatP->combatEnts[i];
                CharSheet* chara = ent->charSheetP;
                if (spellTargets->canTarget[i]) {
                    u8 sameSide = ent->Flag4() == info->combatEnt->Flag4();
                    for (u8 j = 0; j < MAGIC_FXMAX; j++) {
                        Temp_enchant* effect = chara->effects[j];
                        if (effect && effect->school == school && effect->timer != 0xFFFFFFFF) {
                            balance += effect->varB == sameSide ? 1 : -1;
                        }
                    }
                }
            }
            if (balance <= 0) goto none;
            priority = 81;
            break;
        }
        case SpellInd_Haste:
            priority = 73;
            break;
        case SpellInd_Mirror:
            priority = 72;
            break;
        case SpellInd_VsElemental:
        case SpellInd_VsNaming:
        case SpellInd_VsNecromancy:
        case SpellInd_VsStar:
            priority = 71;
            break;
        case SpellInd_AirShield:
        case SpellInd_SpiritShield:
        case SpellInd_StarlightShield:
            priority = 61;
            break;
        case SpellInd_Dexterity:
            priority = 56;
            break;
        case SpellInd_tapStamina:
            priority = 55;
            break;
        case SpellInd_Stamina:
            priority = 54;
            break;
        case SpellInd_Brilliance:
            priority = 53;
            break;
        case SpellInd_Endurance:
            priority = 52;
            break;
        case SpellInd_Strength:
            priority = 51;
            break;
        case SpellInd_WebOfStarlight:
            priority = 43;
            break;
        case SpellInd_WallOfBones:
        case SpellInd_FrozenDoom:
            priority = 42;
            break;
        case SpellInd_StellarGravity:
            priority = 41;
            break;
        case SpellInd_WraithTouch:
            priority = 36;
            break;
        case SpellInd_Clumsiness:
            priority = 35;
            break;
        case SpellInd_Exhaustion:
            priority = 34;
            break;
        case SpellInd_Stupidity:
            priority = 33;
            break;
        case SpellInd_Weakness:
            priority = 32;
            break;
        case SpellInd_debilitation:
            priority = 31;
            break;
        case SpellInd_Immolation:
        case SpellInd_AcidBolt:
            priority = 22;
            break;
        case SpellInd_Poison:
            priority = 21;
            break;
        case SpellInd_Fireball:
            priority = 14;
            break;
        case SpellInd_EarthSmite:
        case SpellInd_CrushingDeath:
        case SpellInd_Whitefire:
            priority = 13;
            break;
        case SpellInd_DragonFlames:
        case SpellInd_Wind:
            priority = 12;
            break;
        case SpellInd_Lightning:
            priority = 11;
            break;
        default:
        none:   // written this way to match the original: every "no" jumps to this one block
            priority = 0;
            break;
    }
    return priority;
}

// Score every enemy as a target where it stands.
void CombatAI::ScoreTargetsWhereTheyStand(CombatAIInfo* info) {
    u8 count = gCombatP->EntCount;
    CombatAIScore::Reset(count);
    for (u8 i = 0; i < count; i++) {
        CombatEntity* ent = gCombatP->combatEnts[i];
        if (IsNotDeadNorAlly(info, ent)) CombatAIScore::SetEntry(ent->GetCoordXU8(), ent->GetCoordYU8(), 0, 0, ent);
    }
}

// Score every cell we can walk to from which a weapon target can be hit,
// with the nearest such target.
void CombatAI::ScoreWeaponCells(CombatAIInfo* info) {
    s8 cx, cy;   // (declared up here, x first, as in the original: it decides their stack slots)
    u8 range = info->combatEnt->moveRange;
    // PORT FIX: room for the fighter's own cell when it can't move at all (Stellar Gravity takes the whole range since
    // U7). A list of no entries was never allocated, and the game stopped reading its first one: at the turn of an
    // archer or a knife thrower under the spell with an enemy beside it.
    CombatAIScore::Reset(range ? range * 4 * range : 1);
    float x = info->combatEnt->GetCoordX();
    float y = info->combatEnt->GetCoordY();
    u8 myX = info->combatEnt->GetCoordXU8();
    u8 myY = info->combatEnt->GetCoordYU8();
    u8 size = info->combatEnt->size;
    CombatSubstructA* grid = &gCombatP->substruct;
    CombatSubstructB* targets = gCombatP->substruct2;
    MarkSquareFree(grid, myX, myY, size);
    for (cy = myY - range; cy <= myY + range; cy++) {
        for (cx = myX - range; cx <= myX + range; cx++) {
            if (sub_square_add_sqrt(cx, cy, myX, myY) <= range && SquareIsFree(grid, cx, cy, size)) {
                info->combatEnt->SetCoords(cx, cy);
                Targets_Start(targets, info->combatEnt);
                if (targets->chosenCount) {
                    u8 best = 0xFF;
                    u32 nearest = 0;
                    for (u8 i = 0; i < gCombatP->EntCount; i++) {
                        CombatEntity* ent = gCombatP->combatEnts[i];
                        if (targets->canTarget[i]) {
                            u8 dist = sub_square_add_sqrt(cx, cy, ent->GetCoordXU8(), ent->GetCoordYU8());
                            if (dist < best) {
                                nearest = i;
                                best = dist;
                            }
                        }
                    }
                    CombatAIScore::SetEntry(cx, cy, 0, 0, gCombatP->combatEnts[nearest]);
                }
            }
        }
    }
    info->combatEnt->SetCoords(x, y);
    MarkSquareTaken(grid, myX, myY, size);
    clear_combat_substruc2(targets);
}

// Score every reachable cell from which each target can be hit, keeping
// the nearest cell per target.
void CombatAI::ScoreNearestCellPerTarget(CombatAIInfo* info) {
    u8 range = info->combatEnt->moveRange;
    u8 myX, myY, size;
    u8 targetX, targetY, lastX, lastY;
    combat_aiscore* score = NULL;
    lastY = 0;
    lastX = 0;
    targetY = 0;
    targetX = 0;
    CombatAIScore::Reset(range ? range * 4 * range : 1);   // PORT FIX: as in ScoreWeaponCells
    float x = info->combatEnt->GetCoordX();
    float y = info->combatEnt->GetCoordY();
    myX = info->combatEnt->GetCoordXU8();
    myY = info->combatEnt->GetCoordYU8();
    size = info->combatEnt->size;
    CombatSubstructB* targets = gCombatP->substruct2;
    CombatSubstructA* grid = &gCombatP->substruct;
    s8 cx, cy;   // (declared here to match the original, with the `range = 0` at the end)
    MarkSquareFree(grid, myX, myY, size);
    for (cy = myY - range; cy <= myY + range; cy++) {
        for (cx = myX - range; cx <= myX + range; cx++) {
            if (sub_square_add_sqrt(cx, cy, myX, myY) > range || !SquareIsFree(grid, cx, cy, size)) continue;
            info->combatEnt->SetCoords(cx, cy);
            Targets_Start(targets, info->combatEnt);
            if (targets->chosenCount == 0) continue;
            for (u8 i = 0; i < gCombatP->EntCount; i++) {
                CombatEntity* ent = gCombatP->combatEnts[i];
                if (!targets->canTarget[i]) continue;
                bool known = false;
                for (u16 j = 0; j < gAIScoreList.count; j++) {
                    score = &gAIScoreList.scores[j];
                    if (score->combatEnt == ent) {
                        targetX = ent->GetCoordXU8();
                        targetY = ent->GetCoordYU8();
                        lastX = score->x;
                        lastY = score->y;
                        known = true;
                        break;
                    }
                }
                u8 reachable = CanMoveToTarget(info);
                if (!known) CombatAIScore::SetEntry(cx, cy, 0, reachable, ent);
                else {
                    if (reachable || score->spell_pri == 0) {
                        if (sub_square_add_sqrt(cx, cy, targetX, targetY) >=
                            sub_square_add_sqrt(lastX, lastY, targetX, targetY))
                            continue;
                    }
                    score->x = cx;
                    score->y = cy;
                    score->spell_pri = reachable;
                }
            }
        }
    }
    MarkSquareTaken(grid, myX, myY, size);
    info->combatEnt->SetCoords(x, y);
    clear_combat_substruc2(targets);
    // written this way to match the original (last resort): a dead store, dropped by the compiler,
    // that only changes the order of the loop's spill slots
    range = 0;
}

// Aim the spell marker at the middle of the enemies; how many more enemies
// than friends the fireball would hit.
int CombatAI::FireballCalc(CombatAIInfo* info) {
    float yTotal = 0.0f;
    float xTotal = 0.0f;
    float count = 0.0f;
    u32 i;
    for (i = 0; i < gCombatP->EntCount; i++) {
        CombatEntity* ent = gCombatP->combatEnts[i];
        if (IsNotDeadNorAlly(info, ent)) {
            xTotal += ent->GetCoordX();
            yTotal += ent->GetCoordY();
            count += 1.0f;
        }
    }
    CombatEntity* me = info->combatEnt;
    gCombatP->SpellMarkerPos.x = xTotal / count;
    gCombatP->SpellMarkerPos.y = yTotal / count;
    Targets_Start(&gCombatP->substruct2[1], me);
    if (gCombatP->substruct2[1].chosenCount == 0) return 0;
    int balance = 0;
    for (i = 0; i < gCombatP->EntCount; i++) {
        CombatEntity* ent = gCombatP->combatEnts[i];
        if (gCombatP->substruct2[1].canTarget[i]) {
            if (ent->Flag4() != info->combatEnt->Flag4()) balance++;
            else balance--;
        }
    }
    return balance;
}

// How many spell targets there are, less one.
s32 some_prioirty_getter(CombatAIInfo* info) {
    Targets_Start(&gCombatP->substruct2[1], info->combatEnt);
    return gCombatP->substruct2[1].chosenCount - 1;
}

// Score every spell from every reachable cell. Returns whether there is
// enough stamina for some spell.
u32 CombatAI::FireballFunc2(CombatAIInfo* info) {
    u8 range = info->combatEnt->moveRange;
    if (range == 0) return SpellStamina(info);
    float x = info->combatEnt->GetCoordX();
    float y = info->combatEnt->GetCoordY();
    u8 myX = info->combatEnt->GetCoordXU8();
    u8 myY = info->combatEnt->GetCoordYU8();
    CharSheet* chara = info->combatEnt->charSheetP;
    u8 size = info->combatEnt->size;
    u32 canCast = false;
    CombatSubstructB* spellTargets = &gCombatP->substruct2[1];
    CombatSubstructA* grid = &gCombatP->substruct;
    u8 oldSpell = chara->currSpell;
    u8 oldSwitch = chara->spellSwitch;
    CombatAIScore::Reset(range * 4 * range * 8);
    MarkSquareFree(grid, myX, myY, size);
    for (u32 slot = 0; slot < 8; slot++) {
        if (info->spells[slot] == SpellInd_NONE) continue;
        chara->currSpell = D_800ef6e0[slot];
        chara->spellSwitch = D_800ef6e8[slot];
        SpellInstance* spell = Entity::GetSpell(chara);
        u8 wizard = Entity::CheckSpellWizard(chara, spell);
        if (!canCast)
            canCast = CharStats::getModded(chara->Stats, STAT_STAM) >= Entity::SpellStaminaSubtract(chara, spell, wizard);
        for (s32 cy = myY - range; cy <= myY + range; cy++) {
            for (s32 cx = myX - range; cx <= myX + range; cx++) {
                if (sub_square_add_sqrt(cx, cy, myX, myY) > range || !SquareIsFree(grid, cx, cy, size)) continue;
                info->combatEnt->SetCoords(cx, cy);
                int balance;
                if (info->spells[slot] == SpellInd_Fireball) balance = FireballCalc(info);
                else balance = some_prioirty_getter(info);
                if (spellTargets->chosenCount) {
                    u8 priority = GetSpellPriority(info, info->spells[slot]);
                    if (priority) {
                        // written this way to match the original: the score built up step by step
                        int score = balance * 10;
                        score += spell->level;
                        CombatAIScore::SetEntry(cx, cy, slot + 1, priority + score,
                                                gCombatP->combatEnts[spellTargets->cursor]);
                    }
                }
            }
        }
    }
    chara->currSpell = oldSpell;
    chara->spellSwitch = oldSwitch;
    MarkSquareTaken(grid, myX, myY, size);
    info->combatEnt->SetCoords(x, y);
    clear_combat_substruc2(spellTargets);
    return canCast;
}

// Score every spell from where we stand. Returns whether there is enough
// stamina for some spell.
u8 CombatAI::SpellStamina(CombatAIInfo* info) {
    CombatSubstructB* spellTargets = &gCombatP->substruct2[1];
    u8 canCast = false;
    CharSheet* chara = info->combatEnt->charSheetP;
    u8 oldSpell = chara->currSpell;
    u8 oldSwitch = chara->spellSwitch;
    int myX = info->combatEnt->GetCoordXU8();
    int myY = info->combatEnt->GetCoordYU8();
    CombatAIScore::Reset(8);
    for (u32 slot = 0; slot < 8; slot++) {
        if (info->spells[slot] == SpellInd_NONE) continue;
        chara->currSpell = D_800ef6e0[slot];
        chara->spellSwitch = D_800ef6e8[slot];
        SpellInstance* spell = Entity::GetSpell(chara);
        u8 wizard = Entity::CheckSpellWizard(chara, spell);
        if (!canCast)
            canCast = CharStats::getModded(chara->Stats, STAT_STAM) >= Entity::SpellStaminaSubtract(chara, spell, wizard);
        int balance;
        if (info->spells[slot] == SpellInd_Fireball) balance = FireballCalc(info);
        else balance = some_prioirty_getter(info);
        if (spellTargets->chosenCount) {
            u8 priority = GetSpellPriority(info, info->spells[slot]);
            if (priority) {
                // written this way to match the original: the score built up step by step
                int score = balance * 10;
                score += spell->level;
                CombatAIScore::SetEntry(myX, myY, slot + 1, priority + score, gCombatP->combatEnts[spellTargets->cursor]);
            }
        }
    }
    chara->currSpell = oldSpell;
    chara->spellSwitch = oldSwitch;
    clear_combat_substruc2(spellTargets);
    return canCast;
}

// Find the reachable cell farthest from all scored targets (for running
// away); it becomes the first score entry.
void ChooseFleeCell(CombatAIInfo* info) {
    u8 range = info->combatEnt->moveRange;
    u8 myX = info->combatEnt->GetCoordXU8();
    u8 myY = info->combatEnt->GetCoordYU8();
    u8 size = info->combatEnt->size;
    u32 bestX, bestY;
    u16 bestDist;
    bestY = 0;
    bestX = 0;
    bestDist = 0;
    CombatSubstructB* targets = gCombatP->substruct2;
    CombatSubstructA* grid = &gCombatP->substruct;
    MarkSquareFree(grid, myX, myY, size);
    for (s8 cy = myY - range; cy <= myY + range; cy++) {
        for (s8 cx = myX - range; cx <= myX + range; cx++) {
            u16 total = 0;
            if (sub_square_add_sqrt(cx, cy, myX, myY) > range || !SquareIsFree(grid, cx, cy, size)) continue;
            for (u16 k = 0; k < gAIScoreList.count; k++) {
                CombatEntity* ent = gAIScoreList.scores[k].combatEnt;
                total += sub_square_add_sqrt(cx, cy, ent->GetCoordXU8(), ent->GetCoordYU8());
            }
            if (bestDist < total) {
                // (written this way to match the original: the new cell and distance go through their own
                // locals, which gives the ROM's stack slots for the row loop)
                bestX = (u8)cx;
                u16 cellY = (u8)cy;
                bestY = cellY;
                u32 newDist = total;
                bestDist = newDist;
            }
        }
    }
    u16 cellX = bestX;
    combat_aiscore* first = gAIScoreList.scores;
    first->x = cellX;
    first->y = bestY;
    first->combatEnt = NULL;
    MarkSquareTaken(grid, myX, myY, size);
    clear_combat_substruc2(targets);
}

// Adjust score `score` for friends standing within `radius` of (x, y):
// +5 for each (or -5 each, down to 0, when `avoid` is 0).
u8 AdjustScoreForFriends(CombatAIInfo* info, u8 x, u8 y, u8 score, int avoid, u8 radius) {
    for (u8 i = 0; i < gCombatP->EntCount; i++) {
        if (i == info->combatEnt->index) continue;
        CombatEntity* ent = gCombatP->combatEnts[i];
        if (Entity::isDead(ent->charSheetP)) continue;
        if (ent->Flag4() != info->combatEnt->Flag4()) continue;
        if (sub_square_add_sqrt(x, y, ent->GetCoordXU8(), ent->GetCoordYU8()) > radius) continue;
        if (avoid) score += 5;
        else {
            if (score < 5) return 0;
            score -= 5;
        }
    }
    return score;
}

// Score each entry by its distance from us (and friends near it).
void ScoreByDistance(CombatAIInfo* info, s32 avoid) {
    u8 flask = 0;
    if (gCombatP->leaderDead == 0) flask = gCombatP->flask_byte;
    u8 pos[2];
    info->combatEnt->GetCoordU8(&pos[0], &pos[1]);
    for (u16 i = 0; i < gAIScoreList.count; i++) {
        combat_aiscore* s = &gAIScoreList.scores[i];
        s->spell_pri = sub_square_add_sqrt(pos[0], pos[1], s->x, s->y);
        if (flask) s->spell_pri = AdjustScoreForFriends(info, s->x, s->y, s->spell_pri, avoid, flask);
    }
}

// For each scored target, find the best cell to attack it from (backstab,
// higher ground, a weak target, a ranged weapon...).
void ChooseAttackCells(CombatAIInfo* info) {
    // written this way to match the original: declared up here, in this order, for its stack slots
    u8 myX, myY, size;
    u8 index;
    u8 bestX, bestY;
    u8 flask;
    CombatSubstructB* targets;
    CombatSubstructA* grid;
    CharSheet* chara;
    WeaponInstance* weapon;
    s8 cy, cx;
    flask = 0;
    if (gCombatP->leaderDead == 0) flask = gCombatP->flask_byte;
    float x = info->combatEnt->GetCoordX();
    float y = info->combatEnt->GetCoordY();
    myX = info->combatEnt->GetCoordXU8();
    myY = info->combatEnt->GetCoordYU8();
    grid = &gCombatP->substruct;
    size = info->combatEnt->size;
    targets = gCombatP->substruct2;
    MarkSquareFree(grid, myX, myY, size);
    for (u16 i = 0; i < gAIScoreList.count; i++) {
        combat_aiscore* score = &gAIScoreList.scores[i];
        bestX = score->x;
        bestY = score->y;
        CombatEntity* target = score->combatEnt;
        u8 tx = target->GetCoordXU8();
        u8 ty = target->GetCoordYU8();
        chara = target->charSheetP;
        index = target->index;
        weapon = chara->weapons;
        for (cy = ty - size; cy <= ty + target->size; cy++) {
            for (cx = tx - size; cx <= tx + target->size; cx++) {
                if (!SquareIsFree(grid, cx, cy, size)) continue;
                info->combatEnt->SetCoords(cx, cy);
                info->combatEnt->FaceCell(tx, ty);
                Targets_Start(targets, info->combatEnt);
                if (!targets->canTarget[index]) continue;
                u8 total = 0;
                if (cx == myX && cy == myY) total = 25;
                if (info->combatEnt->IsFacedByTarget(target, tx, ty)) total += 20;
                u8 cellX = cx;   // (its own local, as in the original: it keeps (u8)cx in its register)
                if (HeightDifference(grid, cellX, cy, tx, ty) < 0) total += 50;
                total += (u32)((1.0f - Entity::getHPPercent(chara)) * 15.0f);
                if (weapon && weapon->range) total += 10;
                if (flask) total = AdjustScoreForFriends(info, cellX, cy, total, 0, flask);
                if (score->spell_pri < total) {
                    score->spell_pri = total;
                    bestX = cellX;
                    bestY = cy;
                }
            }
        }
        score->x = bestX;
        score->y = bestY;
    }
    MarkSquareTaken(grid, myX, myY, size);
    info->combatEnt->SetCoords(x, y);
    clear_combat_substruc2(targets);
}

// Score the spells; if any, keep the best and sort them by distance.
u8 TrySpells(CombatAIInfo* info) {
    CombatAI::FireballFunc2(info);
    if (gAIScoreList.count == 0) return false;
    CombatAIScore::Sort(false);
    CombatAIScore::MoveEntry();
    ScoreByDistance(info, 1);
    CombatAIScore::Sort(true);
    return true;
}

// Command 0: the nearest enemy.
void AICommand_Nearest(CombatAIInfo* info) {
    CombatAI::ScoreTargetsWhereTheyStand(info);
    ScoreByDistance(info, 1);
    CombatAIScore::Sort(true);
}

// Command 1: the best place to attack an enemy from.
void AICommand_AttackCell(CombatAIInfo* info) {
    CombatAI::ScoreTargetsWhereTheyStand(info);
    ChooseAttackCells(info);
    CombatAIScore::Sort(false);
}

// Command 2: a ranged attack from a reachable cell (or melee).
void AICommand_Ranged(CombatAIInfo* info) {
    CombatAI::ScoreWeaponCells(info);
    if (gAIScoreList.count == 0) {
        CombatAIScore::Free();
        u8 oldType = info->combatEnt->AtkType;
        info->combatEnt->AtkType = oldType == 1 ? 2 : 1;
        CombatAI::ScoreWeaponCells(info);
        info->combatEnt->AtkType = oldType;
        if (gAIScoreList.count == 0) {
            CombatAIScore::Free();
            CombatAI::ScoreTargetsWhereTheyStand(info);
        }
        else info->wantedMode = info->combatEnt->AtkType == 1;
    }
    ScoreByDistance(info, 1);
    CombatAIScore::Sort(true);
}

// Command 3: melee if an enemy is near; else ranged or run.
void AICommand_MeleeOrKeepAway(CombatAIInfo* info) {
    if (!info->combatEnt->NotNearEnemy()) {
        u8 oldType = info->combatEnt->AtkType;
        info->combatEnt->AtkType = 1;
        CombatAI::ScoreWeaponCells(info);
        ChooseAttackCells(info);
        CombatAIScore::Sort(false);
        info->combatEnt->AtkType = oldType;
        info->wantedMode = 0;
    }
    else if (info->combatEnt->AtkType == 1) {
        CombatAI::ScoreTargetsWhereTheyStand(info);
        ChooseFleeCell(info);
        info->wantedMode = 1;
    }
    else {
        CombatAI::ScoreNearestCellPerTarget(info);
        if (gAIScoreList.count == 0) {
            CombatAIScore::Free();
            AICommand_Nearest(info);
        }
        else {
            CombatAIScore::Sort(true);
            u8 none = false;
            if (gAIScoreList.scores->spell_pri == 0) {
                CombatAIScore::MoveEntry();
                none = true;
            }
            ScoreByDistance(info, none);
            CombatAIScore::Sort(none);
        }
    }
}

// Command 4: like command 1.
void AICommand_AttackCell2(CombatAIInfo* info) {
    CombatAI::ScoreTargetsWhereTheyStand(info);
    ChooseAttackCells(info);
    CombatAIScore::Sort(false);
}

// Command 5: a spell, else the nearest enemy.
void AICommand_SpellOrNearest(CombatAIInfo* info) {
    if (!TrySpells(info)) {
        CombatAIScore::Free();
        AICommand_Nearest(info);
    }
}

// Command 6: a spell, else a weapon attack.
void AICommand_SpellOrWeapon(CombatAIInfo* info) {
    if (!TrySpells(info)) {
        CombatAIScore::Free();
        CombatAI::ScoreWeaponCells(info);
        if (gAIScoreList.count == 0) {
            CombatAIScore::Free();
            AICommand_AttackCell(info);
            info->wantedMode = 0;
        }
        else {
            ChooseAttackCells(info);
            CombatAIScore::Sort(false);
            info->wantedMode = 0;
        }
    }
}

// Command 7: a spell, else command 3.
void AICommand_SpellOrMeleeOrKeepAway(CombatAIInfo* info) {
    if (!TrySpells(info)) {
        CombatAIScore::Free();
        AICommand_MeleeOrKeepAway(info);
    }
}

// Command 8: a spell, else command 4.
void AICommand_SpellOrAttackCell(CombatAIInfo* info) {
    if (!TrySpells(info)) {
        CombatAIScore::Free();
        AICommand_AttackCell2(info);
    }
}

// Command 9: a spell, else a reachable weapon target.
void AICommand_SpellOrReachable(CombatAIInfo* info) {
    if (!TrySpells(info)) {
        CombatAIScore::Free();
        CombatAI::ScoreWeaponCells(info);
        if (gAIScoreList.count == 0) {
            CombatAIScore::Free();
            CombatAI::ScoreTargetsWhereTheyStand(info);
        }
        ChooseAttackCells(info);
        CombatAIScore::Sort(false);
        info->wantedMode = 0;
    }
}

// Command 10: a spell, else like command 3.
void AICommand_SpellOrMeleeOrKeepAway2(CombatAIInfo* info) {
    if (!TrySpells(info)) {
        CombatAIScore::Free();
        if (!info->combatEnt->NotNearEnemy()) {
            u8 oldType = info->combatEnt->AtkType;
            info->combatEnt->AtkType = 1;
            CombatAI::ScoreWeaponCells(info);
            ChooseAttackCells(info);
            CombatAIScore::Sort(false);
            info->combatEnt->AtkType = oldType;
            info->wantedMode = 0;
        }
        else if (info->combatEnt->AtkType == 1) {
            CombatAI::ScoreTargetsWhereTheyStand(info);
            ChooseFleeCell(info);
            info->wantedMode = 1;
        }
        else {
            CombatAI::ScoreNearestCellPerTarget(info);
            if (gAIScoreList.count == 0) {
                CombatAIScore::Free();
                CombatAI::ScoreTargetsWhereTheyStand(info);
                ChooseFleeCell(info);
            }
            else {
                CombatAIScore::Sort(true);
                if (gAIScoreList.scores->spell_pri == 0) CombatAIScore::MoveEntry();
                ScoreByDistance(info, 1);
                CombatAIScore::Sort(true);
            }
        }
    }
}

// Run the fighter's command and take the best choice: the target, the
// spell to use and the cell to go to.
void combatAI_run_cmd(CombatAIInfo* info, u8* x, u8* y) {
    (*combatAI_commands[info->command].cmd)(info);
    combat_aiscore* best = gAIScoreList.scores;
    info->entIndex = -1;
    if (best->combatEnt) info->entIndex = best->combatEnt->index;
    if (best->spellSlot) {
        best->spellSlot--;
        CharSheet* chara = info->combatEnt->charSheetP;
        chara->currSpell = D_800ef6e0[best->spellSlot];
        chara->spellSwitch = D_800ef6e8[best->spellSlot];
    }
    *x = best->x;
    *y = best->y;
    CombatAIScore::Free();
    // the Shadow runs to Alaron when he blows the Horn of Kynon
    if (info->combatEnt->index == (u8)gGlobals.ShadowIndex && HasHornOfKynon()) {
        CombatEntity* alaron = gCombatP->combatEnts[0];
        if (alaron) {
            *x = alaron->GetCoordXU8();
            *y = alaron->GetCoordYU8();
        }
    }
}

// Aim a fireball: try every cell in range and keep the one that hits the
// most enemies (minus friends).
void AimFireball(CombatAIInfo* info) {
    CharSheet* chara = info->combatEnt->charSheetP;
    CombatSubstructB* targets = &gCombatP->substruct2[1];
    // written this way to match the original: declared up here, in this order, for its stack slots
    s8 cx, cy;
    u8 range;
    u8 best;
    u8 myX, myY, bestX, bestY;
    CombatSubstructA* grid = &gCombatP->substruct;
    SpellInstance* spell = Entity::GetSpell(chara);
    if (spell && GETINDEX(spell->base.id) == SpellInd_Fireball) {
        range = spell->range * Entity::CheckSpellWizard(chara, spell);
        myX = info->combatEnt->GetCoordXU8();
        myY = info->combatEnt->GetCoordYU8();
        best = 0;
        bestX = gCombatP->SpellMarkerPos.x;
        bestY = gCombatP->SpellMarkerPos.y;
        for (cy = myY - range; cy <= myY + range; cy++) {
            for (cx = myX - range; cx <= myX + range; cx++) {
                if (SquareOutsideField(grid, cx, cy, 1)) continue;
                if (sub_square_add_sqrt(myX, myY, cx, cy) > range) continue;
                // written this way to match the original (last resort): `targets` is put in $a0
                // before `info` is reloaded, and the no-code barrier keeps that order
                CombatSubstructB* callTargets = targets;
                COMPILER_BARRIER();
                CombatEntity* me = info->combatEnt;
                gCombatP->SpellMarkerPos.x = cx;
                gCombatP->SpellMarkerPos.y = cy;
                Targets_Start(callTargets, me);
                if (targets->chosenCount == 0) continue;
                s8 balance = 0;
                for (u8 i = 0; i < gCombatP->EntCount; i++) {
                    CombatEntity* ent = gCombatP->combatEnts[i];
                    if (targets->canTarget[i]) balance += ent->Flag4() != info->combatEnt->Flag4() ? 1 : -1;
                }
                if (best < balance) {
                    bestX = cx;
                    bestY = cy;
                    best = balance;
                }
            }
        }
        gCombatP->SpellMarkerPos.x = bestX;
        gCombatP->SpellMarkerPos.y = bestY;
    }
}

// Where the path from `from` to `to` first comes within `radius` of
// `center` (into `out`). False if it never does.
bool PathEntersRadius(vec2f* center, float radius, vec2f* from, vec2f* to, vec2f* out) {
    vec2f toFrom;
    STACK_PAD(toFrom);
    vec2f path;
    STACK_PAD(path);
    if (center->x == from->x && center->y == from->y) {
        Vec2Sub(out, to, from);
        Vec2Normalize(out);
        Vec2Scale(out, radius);
        Vec2Sum(out, out, from);
        return true;
    }
    else {
        Vec2Sub(&toFrom, from, center);
        Vec2Sub(&path, to, from);
        float a = Vec2Dot(&path, &path);
        float b = Vec2Dot(&toFrom, &path);
        float c = Vec2Dot(&toFrom, &toFrom);
        // where the line from + k * path meets the circle: a k^2 + 2 b k + c - radius^2 = 0
        float disc = b * b - a * (c - radius * radius) * 4.0f;
        if (disc < 0.0f) return false;
        disc = _sqrtf(disc);
        float inv = 1.0f / (a + a);
        float t1 = (disc - b) * inv;
        float t2 = (-disc - b) * inv;
        // written this way to match the original: the result t starts as t1 and both
        // tests use it; each branch calls Vec2Sum and returns (one shared call in the ROM)
        float t = t1;
        if (0.0f <= t && t <= 1.0f) {
            if (0.0f <= t2 && t2 <= 1.0f) {
                if (t < t2) t = t1;
                else t = t2;
            }
        }
        else {
            if (t2 < 0.0f) return false;
            if (1.0f < t2) return false;
            t = t2;
        }
        Vec2Scale(&path, t);
        Vec2Sum(out, &path, from);
        return true;
    }
}

// Walk the straight line from (x, y) towards (*toX, *toY) until the way is
// blocked or too steep; *toX/*toY become the last good cell. True if we
// got anywhere.
u8 WalkStraightLine(u8 x, u8 y, u8* toX, u8* toY, u8 size) {
    s16 dx = *toX - x;
    s16 dy = *toY - y;
    s16 absX = dx < 0 ? -dx : dx;
    s16 absY = dy < 0 ? -dy : dy;
    int stepX = dx < 0 ? -1 : (dx > 0);
    int stepY = dy < 0 ? -1 : (dy > 0);
    s16 errY = absY >> 1;   // (errY first: written this way to match the original)
    CombatSubstructA* grid = &gCombatP->substruct;
    s16 errX = absX >> 1;
    s16 cx = x;   // the cell being tried
    s16 cy = y;
    u32 lastX, lastY;   // the last good cell
    // px/py: the cell as an int. Each step works out the next cell as (cell + step) << 16 before
    // stepping and takes the top half after it (written this way to match the original: it is
    // how the compiler kept the next cells there)
    if (absY <= absX) {
        int px = x;
        int py = y;
        for (s16 i = 0; i < absX; i++) {
            lastX = cx;
            lastY = cy;
            errX += absY;
            if (errX >= absX) {
                errX -= absX;
                int nextY = (py + stepY) << 16;
                py += stepY;
                cy = nextY >> 16;
            }
            int nextX = (px + stepX) << 16;
            px += stepX;
            cx = nextX >> 16;
            if (!CanWalkStep(grid, lastX, lastY, cx, cy) || !SquareIsFree(grid, cx, cy, size)) {
                // PORT (U2, sweep S-02): the last good cell, as this function's own description says; the ROM gave
                // back the blocked one (cx, cy), and FollowPath moved the fighter onto it: on top of another fighter
                // (measured: 4 of 36 enemy moves in the 10-rat fight), up a step too high, or off the field
                *toX = lastX;
                *toY = lastY;
                return lastX != x;
            }
        }
    }
    else {
        int px = x;
        int py = y;
        for (s16 i = 0; i < absY; i++) {
            lastX = cx;
            lastY = cy;
            errY += absX;
            if (errY >= absY) {
                errY -= absY;
                int nextX = (px + stepX) << 16;
                px += stepX;
                cx = nextX >> 16;
            }
            int nextY = (py + stepY) << 16;
            py += stepY;
            cy = nextY >> 16;
            if (!CanWalkStep(grid, lastX, lastY, cx, cy) || !SquareIsFree(grid, cx, cy, size)) {
                // (the original calls both checks again here and ignores the results)
                CanWalkStep(grid, lastX, lastY, cx, cy);
                SquareIsFree(grid, cx, cy, size);
                *toX = lastX;   // PORT (U2, S-02): the last good cell (the ROM: the blocked one)
                *toY = lastY;
                return lastY != y;
            }
        }
    }
    *toX = cx;
    *toY = cy;
    return *toX != x && (u8)cy != y;
}

// Face the next cell on the path.
void FaceNextPathCell(CombatAIInfo* info) {
    u32 dir = DirectionTo(&gCombatP->substruct, info->combatEnt->GetCoordXU8(), info->combatEnt->GetCoordYU8(),
                           gCombatP->aiPath[info->pathPos][0], gCombatP->aiPath[info->pathPos][1]);
    info->combatEnt->SetCardinalFacing(dir);
    info->combatEnt->facingInd = dir;
}

// Does nothing. (An empty function of its own; combat/grid/Targets has another one,
// ofunc_NOOP, so this one goes by its address.)
void AiNoop(void) {}

// Walk along the found path (gCombatP->aiPath) as far as this turn's
// moves allow. True if the fighter moves.
bool FollowPath(CombatAIInfo* info) {
    playerData* actor = gGlobals.combatActors[info->combatEnt->index];
    if (actor != NULL) {
        u32 moved = false;   // (declared before `stop` to match the original's register order)
        bool stop = false;
        u8 cell[4];   // the fighter's cell (0, 1) and the next one (2, 3)
        cell[0] = 0;
        cell[1] = 0;
        cell[2] = 0;
        cell[3] = 0;
        vec2f from;
        STACK_PAD(from);
        vec2f to;
        STACK_PAD(to);
        vec2f center;
        STACK_PAD(center);
        vec2f stopAt;
        STACK_PAD(stopAt);
        CombatSubstructA* grid = &gCombatP->substruct;
        info->combatEnt->GetCoordU8(&cell[0], &cell[1]);
        MarkSquareFree(grid, cell[0], cell[1], info->combatEnt->size);
        while (info->pathPos < info->pathEnd && !stop) {
            // (written this way to match the original: volatile stores, so SquareIsFree reads
            // the next cell back from memory instead of reusing the loaded bytes)
            *(volatile u8*)&cell[2] = gCombatP->aiPath[info->pathPos][0];
            *(volatile u8*)&cell[3] = gCombatP->aiPath[info->pathPos][1];
            if (!SquareIsFree(grid, cell[2], cell[3], info->combatEnt->size)) {
                stop = true;
                if (!WalkStraightLine(cell[0], cell[1], &cell[2], &cell[3], info->combatEnt->size)) break;
            }
            if (!CanWalkStep(grid, cell[0], cell[1], cell[2], cell[3])) {
                stop = true;
                if (!WalkStraightLine(cell[0], cell[1], &cell[2], &cell[3], info->combatEnt->size)) break;
            }
            u8 dist = sub_square_add_sqrt(info->combatEnt->GetCoord2XU8(), info->combatEnt->GetCoord2YU8(), cell[2], cell[3]);
            if (info->combatEnt->moveRange < dist) {
                // out of moves: stop where the range ends
                Vec2Set(&from, cell[0], cell[1]);
                Vec2Set(&to, cell[2], cell[3]);
                stop = true;
                Vec2Set(&center, info->combatEnt->GetCoord2X(), info->combatEnt->GetCoord2Y());
                if (!PathEntersRadius(&center, info->combatEnt->moveRange, &from, &to, &stopAt)) break;
                // written this way to match the original: round to the nearest cell
                // (add or subtract 0.5 as a double, then cut to int, then to a byte)
                cell[2] = stopAt.x > 0.0f ? (int)(stopAt.x + 0.5) : -(int)(0.5 - stopAt.x);
                cell[3] = stopAt.y > 0.0f ? (int)(stopAt.y + 0.5) : -(int)(0.5 - stopAt.y);
            }
            u32 dir = DirectionTo(&gCombatP->substruct, cell[0], cell[1], cell[2], cell[3]);
            info->combatEnt->SetCardinalFacing(dir);
            moved = true;
            info->combatEnt->facingInd = dir;
            cell[0] = cell[2];
            cell[1] = cell[3];
            SetPlayerMoveToQueue(actor, cell[0], cell[1], actor->scaleRad, 0);
            if (dist >= 3) info->combatEnt->SetFlag(COMBATENT_FLAG3);
            else info->combatEnt->UnsetFlag(COMBATENT_FLAG3);
            info->pathPos++;
        }
        MarkSquareTaken(grid, cell[0], cell[1], info->combatEnt->size);
        if (moved) {
            info->combatEnt->SetCoords(cell[0], cell[1]);
            gGlobals.combatBytes[1] = gGlobals.combatBytes[0];
            gGlobals.combatBytes[0] = CombatState_5;
            gCombatP->waitTimer = AI_MOVE_WAIT_FRAMES;
            return true;
        }
        FaceNextPathCell(info);
    }
    return false;
}

// Swap to the spare weapon.
void CombatAI::SwapWeapons(CombatAIInfo* info) {
    if (info->weapon) {
        CombatEntity* ent = info->combatEnt;
        CharSheet* chara = ent->charSheetP;
        WeaponInstance* weapon = chara->weapons;
        chara->weapons = info->weapon;
        info->weapon = weapon;
        ent->ShowWeaponSheild();
        Gsprintf(ComString(XWeaponSwap), chara->name);
        copy_string_to_combat_textbox(gCombatP, gGlobals.text, 0);
        EndTurnAfterWait();
        weapon = chara->weapons;
        if (isBreathSpitOrSpikes(weapon) && weapon->range) info->combatEnt->AtkType = 4;
    }
}

// Swap weapons if the spare one suits the planned attack better. True if
// swapped.
u8 CombatAI::ShouldSwapWeapons(CombatAIInfo* info) {
    CharSheet* chara = info->combatEnt->charSheetP;
    WeaponInstance* weapon = chara->weapons;
    info->attackMode = info->wantedMode;
    chara->spellSwitch = 0;
    u8 swapped = false;
    if (info->attackMode == 0) {
        info->combatEnt->AtkType = 1;
        if (weapon && !isBreathSpitOrSpikes(weapon) && info->weapon && isBreathSpitOrSpikes(info->weapon)) {
            SwapWeapons(info);
            swapped = true;
        }
    }
    if (info->attackMode == 1) {
        info->combatEnt->AtkType = 2;
        if (weapon && weapon->range == 0 && info->weapon && info->weapon->range) {
            SwapWeapons(info);
            swapped = true;
        }
    }
    Targets_Start(&gCombatP->substruct2[0], info->combatEnt);
    Targets_Start(&gCombatP->substruct2[1], info->combatEnt);
    return swapped;
}

// Allies keep away from the Shadow: cut the path where it comes within 10
// of it, and round the stopping point to a cell.
void combat_ai_shadow(CombatAIInfo* info) {
    vec2f from;
    STACK_PAD(from);
    vec2f to;
    STACK_PAD(to);
    vec2f shadow;
    STACK_PAD(shadow);
    vec2f stopAt;
    STACK_PAD(stopAt);
    // written this way to match the original: ShadowIndex read once into a variable inside the
    // test, and the path cells read as signed bytes
    u8 shadowIndex;   // 0xFF: no Shadow in this fight
    if (info->combatEnt->moveRange != 1 && (shadowIndex = gGlobals.ShadowIndex) != 0xFF) {
        CombatEntity* ent = gCombatP->combatEnts[shadowIndex];
        Vec2Set(&shadow, ent->GetCoordX(), ent->GetCoordY());
        Vec2Set(&from, (s8)gCombatP->aiPath[info->pathPos][0], (s8)gCombatP->aiPath[info->pathPos][1]);
        for (u32 i = info->pathPos + 1; i < info->pathEnd; i++) {
            Vec2Set(&to, (s8)gCombatP->aiPath[i][0], (s8)gCombatP->aiPath[i][1]);
            if (!PathEntersRadius(&shadow, 10.0f, &from, &to, &stopAt)) {
                // (the "no hit" case first, as in the original)
                Vec2Copy(&to, &from);
                continue;
            }
            info->pathEnd = i + 1;
            // written this way to match the original: round to the nearest cell
            // (add or subtract 0.5 as a double, then cut to int, then to a byte)
            gCombatP->aiPath[i][0] = stopAt.x > 0.0f ? (u8)(int)(stopAt.x + 0.5) : (u8)-(int)(0.5 - stopAt.x);
            gCombatP->aiPath[i][1] = stopAt.y > 0.0f ? (u8)(int)(stopAt.y + 0.5) : (u8)-(int)(0.5 - stopAt.y);
            return;
        }
    }
}

// Find a path to (x, y). True if there is one.
bool FindPathTo(CombatAIInfo* info, u8 x, u8 y) {
    u8 myX = info->combatEnt->GetCoordXU8();
    u8 myY = info->combatEnt->GetCoordYU8();
    info->pathEnd = FindPath(&gCombatP->substruct, myX, myY, x, y, info->combatEnt->size, (s8(*)[2])gCombatP->aiPath);
    if (info->pathEnd >= get_byte_E(&gCombatP->substruct)) return false;
    info->pathPos = 0;
    combat_ai_shadow(info);
    return true;
}

// Run straight to the nearest flee point if it is close. True if so.
u8 RunToNearFleePoint(CombatAIInfo* info, u8 x, u8 y) {
    float dist = 0.0f;
    playerData* actor = gGlobals.combatActors[info->combatEnt->index];
    if (actor == NULL) return false;
    voxelObject* ref = CombatAI::FindFleeingRefpoint(info, &dist);
    if (ref == NULL) return false;
    if (dist > 2.25f) return false;
    MoveFraction(info, info->combatEnt->GetCoordX(), info->combatEnt->GetCoordY(), ref->header.pos.x,
                 ref->header.pos.z, 1.0f, actor);
    return true;
}

// Step up to the target if it is close. True if so.
u8 StepUpToTarget(CombatAIInfo* info, u8 x, u8 y) {
    if (info->entIndex == -1) return false;
    CombatEntity* target = gCombatP->combatEnts[info->entIndex];
    if (target == NULL) return false;
    CombatBlock* block = COMBAT_BLOCK;
    playerData* me = block->combatActors[info->combatEnt->index];
    if (!me) return false;
    playerData* other = block->combatActors[target->index];
    if (!other) return false;
    float dist = target->Get2DProximity(info->combatEnt);
    float touch = me->scaleRad + other->scaleRad;
    if (dist > touch + 2.25f) return false;
    float gap = dist - touch;
    if (dist == 0.0f) {
        ActInPlace(info);
        return true;
    }
    MoveFraction(info, me->collision.pos.x, me->collision.pos.z, other->collision.pos.x, other->collision.pos.z,
                 gap / dist, me);
    return true;
}

// Move the fighter `scale` of the way from (x0, y0) to (x1, y1).
void MoveFraction(CombatAIInfo* ai, float x0, float y0, float x1, float y1, float scale, playerData* pDat) {
    vec2f to;
    STACK_PAD(to);
    vec2f from;
    STACK_PAD(from);
    vec2f end;
    STACK_PAD(end);
    Vec2Set(&from, x0, y0);
    Vec2Set(&end, x1, y1);
    Vec2Sub(&to, &end, &from);
    Vec2Scale(&to, scale);
    Vec2Sum(&to, &to, &from);
    SetPlayerMoveToQueue(pDat, to.x, to.y, pDat->scaleRad, 0);
    CombatSubstructA* grid = &gCombatP->substruct;
    MarkSquareFree(grid, ai->combatEnt->GetCoordXU8(), ai->combatEnt->GetCoordYU8(), ai->combatEnt->size);
    ai->combatEnt->SetCoords(to.x, to.y);
    MarkSquareTaken(grid, ai->combatEnt->GetCoordXU8(), ai->combatEnt->GetCoordYU8(), ai->combatEnt->size);
    gGlobals.combatBytes[1] = gGlobals.combatBytes[0];
    gGlobals.combatBytes[0] = CombatState_5;
    gCombatP->waitTimer = AI_MOVE_WAIT_FRAMES;
}

// Go to (x, y): by path, or step up, or flee. True if something was done.
u8 GoTo(CombatAIInfo* info, u8 x, u8 y) {
    if (FindPathTo(info, x, y)) return false;
    if (!CombatAI::IsAlly(info)) {
        if (!StepUpToTarget(info, x, y)) ActInPlace(info);
        return true;
    }
    if (!RunToNearFleePoint(info, x, y)) StuckAllyTurn(info);
    return true;
}

// The nearest "flee" reference point (and its distance in *dist).
voxelObject* CombatAI::FindFleeingRefpoint(CombatAIInfo* info, float* dist) {
    vec2f me;
    STACK_PAD(me);
    vec2f nearest;
    STACK_PAD(nearest);
    char name[16];
    STACK_PAD(name);
    vec2f pos;
    STACK_PAD(pos);
    voxelObject* ret = NULL;
    *dist = 100000.0f;
    Vec2Set(&me, info->combatEnt->GetCoordX(), info->combatEnt->GetCoordY());
    for (u32 i = 0; i < 8; i++) {
        sprintf(name, ComString(FleeX), i);
        voxelObject* ref = FindReferncePointName(gGlobals.gameVars.borg9DatPointer, name, false);
        if (ref == NULL) continue;
        Vec2Set(&pos, ref->header.pos.x, ref->header.pos.z);
        float d = Vec2Dist(&pos, &me);
        if (*dist < d) continue;
        Vec2Copy(&pos, &nearest);
        *dist = d;
        ret = ref;
    }
    return ret;
}

// The cell of the nearest flee point. False if there is none.
u8 CombatAI::GetFleePointCoords(CombatAIInfo* info, u8 x, u8 y, u8* outX, u8* outY, float* dist) {
    voxelObject* ref = FindFleeingRefpoint(info, dist);
    if (ref == NULL) return false;
    *outX = (u8)ref->header.pos.x;
    *outY = (u8)ref->header.pos.z;
    return true;
}

// A fleeing ally heads for the nearest flee point (and escapes when
// there); without one it fights on. True if it escaped.
u8 AllyFlee(CombatAIInfo* info, u8* x, u8* y) {
    u8 myX = info->combatEnt->GetCoordXU8();
    u8 myY = info->combatEnt->GetCoordYU8();
    float dist = 0.0f;
    if (!CombatAI::GetFleePointCoords(info, myX, myY, x, y, &dist)) {
        info->flags &= ~AIFlag_01;
        return ChooseMoveOrAct(info, x, y);
    }
    Gsprintf(ComString(XFlees), info->combatEnt->charSheetP->name);
    copy_string_to_combat_textbox(gCombatP, gGlobals.text, 0);
    if (dist < 1.5f) {
        info->combatEnt->Escaped();
        EndTurnAfterWait();
        return true;
    }
    return false;
}

// Choose where to go; if that is where we stand, act at once. True if so.
u8 ChooseMoveOrAct(CombatAIInfo* info, u8* x, u8* y) {
    u8 myX = info->combatEnt->GetCoordXU8();
    u8 myY = info->combatEnt->GetCoordYU8();
    combatAI_run_cmd(info, x, y);
    if (myX == *x && myY == *y) {
        ActInPlace(info);
        return true;
    }
    return false;
}

// Aim, then attack or cast if possible. True if nothing could be done.
u8 AimAndAct(CombatAIInfo* info) {
    AimFireball(info);
    if (ChooseTarget(info)) return false;
    EndTurnAfterWait();
    return true;
}

// Can we attack or cast at the chosen target? Fighters that prefer magic
// (attackMode == 2) check the spell first, the others the attack first.
u8 CanActOnTarget(CombatAIInfo* info) {
    NOOP_8005ff90(info->entIndex);
    gCombatP->some_index = info->entIndex;
    CombatEntity* target = gCombatP->combatEnts[info->entIndex];
    if (info->attackMode == 2) {
        if (info->combatEnt->AIShouldCastMagic(target)) return true;
        if (info->combatEnt->CanBeTargeted(target, 0)) return true;
    }
    else {
        if (info->combatEnt->CanBeTargeted(target, 0)) return true;
        // written this way to match the original: the spell check's result in its own variable
        u8 canCast = info->combatEnt->AIShouldCastMagic(target);
        if (canCast) return true;
    }
    return false;
}

// Turn to the chosen target.
void CombatAI::FaceTarget(CombatAIInfo* info) {
    info->combatEnt->FaceTarget(gCombatP->combatEnts[info->entIndex]);
}

// The AI's turn: choose, move, act.
void TakeTurn(CombatAIInfo* info) {
    u8 cell[2];
    info->combatEnt->UpdatePosition();
    info->combatEnt->Coord2IsCoord();
    cell[0] = 0;
    cell[1] = 0;
    u8 done;
    if (CombatAI::IsAlly(info)) {
        Vec2Set(&gCombatP->entity_XY, info->combatEnt->GetCoordX(), info->combatEnt->GetCoordY());
        done = AllyFlee(info, &cell[0], &cell[1]);
    }
    else done = ChooseMoveOrAct(info, &cell[0], &cell[1]);
    if (done || GoTo(info, cell[0], cell[1]) || FollowPath(info)) return;
    if (CombatAI::IsAlly(info)) {
        if (RunToNearFleePoint(info, cell[0], cell[1])) return;
        StuckAllyTurn(info);
    }
    else if (StepUpToTarget(info, cell[0], cell[1])) return;
    ActInPlace(info);
}

// A fleeing ally's turn when it can't move: escape if it can.
void StuckAllyTurn(CombatAIInfo* info) {
    u8 cell[2];
    vec2f pos;
    STACK_PAD(pos);
    float dist;
    info->combatEnt->UpdatePosition();
    if (!CombatAI::IsAlly(info)) ActInPlace(info);
    else {
        u8 escaped = false;
        if (--info->waitTurns == 0) {
            escaped = true;
            info->combatEnt->Escaped();
        }
        else {
            dist = 0.0f;
            cell[0] = 0;
            cell[1] = 0;
            if (CombatAI::GetFleePointCoords(info, info->combatEnt->GetCoordXU8(), info->combatEnt->GetCoordYU8(),
                                             &cell[0], &cell[1], &dist) &&
                dist <= 1.5f) {
                escaped = true;
                info->combatEnt->Escaped();
            }
        }
        if (!escaped) {
            Vec2Set(&pos, info->combatEnt->GetCoordX(), info->combatEnt->GetCoordY());
            if (Vec2Dist(&pos, &gCombatP->entity_XY) < 1.0f) info->combatEnt->Escaped();
        }
        EndTurnAfterWait();
    }
}

// Act where we stand: swap weapons, or attack/cast, or end the turn.
void ActInPlace(CombatAIInfo* info) {
    if ((info->wantedMode == info->attackMode || !CombatAI::ShouldSwapWeapons(info)) && !AimAndAct(info)) {
        if (CanActOnTarget(info)) CombatAI::FaceTarget(info);
        else EndTurnAfterWait();
    }
}

// Is an elemental among the spell targets?
u8 CombatAI::ElementalInCombat(void* info) {
    int* canTarget = gCombatP->substruct2[1].canTarget;
    for (u32 i = 0; i < gCombatP->EntCount; i++) {
        if (canTarget[i] && gCombatP->combatEnts[i] &&
            Entity::IsElemental(gCombatP->combatEnts[i]->charSheetP->ID))
            return true;
    }
    return false;
}

// Is a zombie among the spell targets?
u8 CombatAI::ZombieInCombat(void* info) {
    ItemID zombie = IDEntInd(Zombie);
    ItemID plagueZombie = IDEntInd(PlagueZombie);
    int* canTarget = gCombatP->substruct2[1].canTarget;
    for (u32 i = 0; i < gCombatP->EntCount; i++) {
        if (canTarget[i] && gCombatP->combatEnts[i]) {
            ItemID id = gCombatP->combatEnts[i]->charSheetP->ID;
            if (id == zombie) return true;
            if (id == plagueZombie) return true;
        }
    }
    return false;
}

// Is a spell target poisoned?
u8 CombatAI::IsSomeonePoisoned(void* info) {
    int* canTarget = gCombatP->substruct2[1].canTarget;
    for (u32 i = 0; i < gCombatP->EntCount; i++) {
        if (canTarget[i] && gCombatP->combatEnts[i]) {
            Temp_enchant** effects = gCombatP->combatEnts[i]->charSheetP->effects;
            for (u32 j = 0; j < 15; j++) {
                if (effects[j] && effects[j]->index == SpellInd_Poison) return true;
            }
        }
    }
    return false;
}

// Choose the weapon target. False if there is none.
u8 ChooseWeaponTarget(CombatAIInfo* info) {
    CombatStruct* combat = gCombatP;
    CombatSubstructB* weaponTargets = &combat->substruct2[0];
    CombatSubstructB* spellTargets = &combat->substruct2[1];
    s8 index = info->entIndex;
    if (index != -1 && weaponTargets->canTarget[index]) {
        clear_substruct2_arrayB(weaponTargets);
        Targets_Choose(weaponTargets, info->entIndex);
        clear_combat_substruc2(spellTargets);
        return true;
    }
    if (weaponTargets->targetCount && weaponTargets->chosenCount) {
        info->entIndex = weaponTargets->cursor;
        clear_combat_substruc2(spellTargets);
        return true;
    }
    return false;
}

// Choose the spell target. False if there is none.
u8 ChooseSpellTarget(CombatAIInfo* info) {
    CombatStruct* combat = gCombatP;
    CombatSubstructB* spellTargets = &combat->substruct2[1];
    CombatSubstructB* weaponTargets = &combat->substruct2[0];
    s8 index = info->entIndex;
    if (index != -1 && spellTargets->canTarget[index] && spellTargets->chosen[index]) {
        clear_combat_substruc2(weaponTargets);
        return true;
    }
    if (spellTargets->targetCount && spellTargets->chosenCount) {
        info->entIndex = spellTargets->cursor;
        clear_combat_substruc2(weaponTargets);
        return true;
    }
    return false;
}

// Choose the target for the planned attack (spell first for casters).
u8 ChooseTarget(CombatAIInfo* info) {
    info->combatEnt->UpdatePosition();
    Targets_Start(&gCombatP->substruct2[0], info->combatEnt);
    Targets_Start(&gCombatP->substruct2[1], info->combatEnt);
    if (info->attackMode == 2) {
        if (ChooseSpellTarget(info)) return true;
        return ChooseWeaponTarget(info);
    }
    if (ChooseWeaponTarget(info)) return true;
    return ChooseSpellTarget(info) != 0;
}

// Forget the target and the path.
void CombatAI::ClearEntIndex(CombatAIInfo* info) {
    info->entIndex = -1;
    info->pathPos = -1;
    info->pathEnd = 0;
}

// Is this an ally (Sholeh) that is fleeing?
u8 CombatAI::IsAlly(CombatAIInfo* info) {
    if (!info->combatEnt->Flag4()) return 0;
    return info->flags & AIFlag_01;
}

// Start fleeing, if there is somewhere to flee to.
void CombatAI::LookToFlee(CombatAIInfo* info) {
    if (!info->combatEnt->Flag7() && gCombatP->hasFleeRefpoints) {
        info->waitTurns = 4;
        info->flags |= AIFlag_01;
    }
}

// PORT: fills this file's data-block globals at start-up (generated; see port/data_image.h).
#include "port/data/combat_ai_Ai.inc"
