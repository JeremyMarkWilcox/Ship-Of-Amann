// =============================================================================
// Combat: turns and rounds (the original ../combatengine/turn.cpp)
//
// At the start of each round the fighters are sorted into turns: a fighter
// gets 3, 2 or 1 turns per round, or one turn every other round, depending on
// its speed (CombatEntity::DEXCheck). The turns are put in a random order:
// first the "every other round" fighters, then the third, second and first
// turns. Then each turn starts in turn (camera, text, markers, the AI), and
// after every turn the fighters are counted to see if a side has won.
//
// Used by: the combat game states (CombatStruct.turn).
//
// All 11 functions match.
//
// ROM: 0x6AC60-0x6BA50 (Rev 1); yaml name "combat/battleEnd"
// =============================================================================
// BUILD: combat/battleEnd 6ac60

#include "globals.h"
#include "combat/CombatStruct.h"
#include "combat/CombatCamera.h"
#include "combat/markers.h"
#include "ui/widgets/WidgetCombatTextbox.h"
#include "port/enhance.h"   // PORT (Q21): Alaron's fall
#include "port/turn_order.h"   // PORT (U76e): TURN ORDER's look at the next round
#include "port/port_log.h"
#include <vector>

// Combat entity number i.
static inline CombatEntity* CombatEnt(u32 i) {
    CombatEntity** ents = gCombatP->combatEnts;
    return ents[i];
}

// The original reaches several gGlobals fields through the address of
// gGlobals.combatBytes (as if they were one block starting there), so the
// code below keeps that address in `state`. combatActors was this many bytes
// after it on the N64 (PORT: not on PC: ClearShownDamage uses the field).
#define ACTORS_AFTER_COMBATBYTES 0x34

// PORT (U76e, Jeremy 2026-11-28: "Alaron went twice in a row and it didn't show that he was going to. That is really
// the advantage of having this system"): with TURN ORDER on, the next round's order is drawn when a round's is (the
// same rules and the same random picks as below, with the round's oddness flipped), shown after this round's turns,
// and used when the next round starts if its fighters' turns are still the same (the fallen left out); otherwise that
// round is drawn afresh as the game does. With it off nothing changes (the game's random draws as shipped).
static void PortRoundMembers(u32 oddRound, s32* thrice, s32* twice, s32* once, s32* everyOther) {
    u8 entCount = gCombatP->EntCount;
    u32 keep = gCombatP->turn.oddRound;
    gCombatP->turn.oddRound = oddRound;   // (DEXCheck reads it)
    for (u8 i = 0; i < entCount && i < 32; i++) {
        thrice[i] = twice[i] = once[i] = everyOther[i] = 0;
        CombatEntity* ent = CombatEnt(i);
        if (ent == NULL || Entity::isDead(ent->charSheetP) || ent->Flag6() || !ent->Flag1()) continue;
        switch (ent->DEXCheck()) {
            case 3: thrice[i] = 1;   // (falls through: three turns are a third, a second and a first)
            case 2: twice[i] = 1;
            case 1: once[i] = 1; break;
            case 0: if (oddRound) everyOther[i] = 1; break;
        }
    }
    gCombatP->turn.oddRound = keep;
}
static void PortDrawRound(const s32* thriceIn, const s32* twiceIn, const s32* onceIn, const s32* everyOtherIn,
                          std::vector<u8>* out) {
    u8 entCount = gCombatP->EntCount;
    s32 lists[4][32];
    const s32* in[4] = { everyOtherIn, thriceIn, twiceIn, onceIn };   // (the game's order of the lists)
    out->clear();
    for (int l = 0; l < 4; l++) {
        u32 left = 0;
        for (u8 i = 0; i < 32; i++) {
            lists[l][i] = i < entCount ? in[l][i] : 0;
            left += lists[l][i] ? 1 : 0;
        }
        while (left) {
            u8 i = rand_range(0, entCount - 1);
            if (lists[l][i]) {
                out->push_back(i);
                lists[l][i] = 0;
                left--;
            }
        }
    }
}
static void PortPredictNextRound(CombatTurn_s* turn) {
    s32 thrice[32], twice[32], once[32], everyOther[32];
    PortRoundMembers(turn->oddRound ^ 1, thrice, twice, once, everyOther);
    std::vector<u8> next;
    PortDrawRound(thrice, twice, once, everyOther, &next);
    Port_TurnOrderSetNext(next, turn->oddRound ^ 1);
}
// The kept order for this round if it gives every fighter the turns the round gives them now (the fallen taken out);
// written into turn->order (total entries). False: draw it as the game does.
static bool PortUseKeptRound(CombatTurn_s* turn, u8 total, const s32* thrice, const s32* twice, const s32* once,
                             const s32* everyOther) {
    std::vector<u8> kept;
    if (!Port_Enhanced(PORT_ENH_TURN_ORDER) || !Port_TurnOrderTakeNext(&kept, turn->oddRound)) return false;
    u8 want[32] = {};
    for (int i = 0; i < 32 && i < gCombatP->EntCount; i++) want[i] = (u8)(thrice[i] + twice[i] + once[i] + everyOther[i]);
    std::vector<u8> order;
    for (u8 i : kept)
        if (i < 32 && want[i]) order.push_back(i);
    u8 have[32] = {};
    for (u8 i : order) have[i]++;
    bool same = order.size() == total;
    for (int i = 0; i < 32; i++) same = same && have[i] == want[i];
    if (!same) {
        Port_Log("turn order: the next round drawn again (its fighters' turns changed)");
        return false;
    }
    for (u8 n = 0; n < total; n++) turn->order[n] = order[n];
    Port_Log("turn order: the round as shown (%u turns)", (unsigned)total);
    return true;
}

// Free the turn order list.
void CombatTurn::FreeArray(CombatTurn_s* turn) {
    FREEPTR(turn->order, 41);
}

// Count the fighters still standing and make this round's turn order.
void CombatTurn::Init(CombatTurn_s* turn) {
    s32 thrice[32];      // fighters with a third turn this round
    s32 twice[32];       // fighters with a second turn
    s32 once[32];        // fighters with a turn
    s32 everyOther[32];  // slow fighters (a turn every other round)
    u8 i;
    u8 thriceCount, twiceCount, onceCount, everyOtherCount;
    // written this way to match the original: one chained assignment in this order, and the
    // `i = 0` at the end below. cse treats all these zeros as one value; the variable used last
    // (here i) stands for it, which decides which zero the prologue sets first.
    thriceCount = twiceCount = onceCount = everyOtherCount = i = 0;
    CombatStruct* combat = gCombatP;
    u8 entCount = combat->EntCount;
    u8 n;   // first the DEXCheck() result, later the number of turns given out
    combat->EnemiesAlive = 0;
    combat->partyAlive = 0;
    combat->EntsAlive = 0;
    u32 size = entCount * sizeof(s32);
    N64memset(thrice, 0, size);
    N64memset(twice, 0, size);
    N64memset(once, 0, size);
    N64memset(everyOther, 0, size);
    for (; i < entCount; i++) {
        CombatEntity* ent = CombatEnt(i);
        if (ent == NULL || Entity::isDead(ent->charSheetP) || ent->Flag6()) continue;
        gCombatP->EntsAlive++;
        if (i < gCombatP->partyCount) gCombatP->partyAlive++;
        else gCombatP->EnemiesAlive++;
        if (!ent->Flag1()) continue;
        n = ent->DEXCheck();
        switch (n) {
            case 3:
                thriceCount++;
                twiceCount++;
                onceCount++;
                thrice[i] = 1;
                twice[i] = 1;
                once[i] = 1;
                break;
            case 2:
                twiceCount++;
                onceCount++;
                twice[i] = 1;
                once[i] = 1;
                break;
            case 1:
                once[i] = 1;
                onceCount++;
                break;
            case 0:
                if (turn->oddRound) {
                    everyOther[i] = 1;
                    everyOtherCount++;
                }
                break;
        }
    }
    u8 total = thriceCount + twiceCount + onceCount + everyOtherCount;
    if (total == 0) {
        turn->current = 0;
        turn->count = 0;
        return;
    }
    ALLOCS(turn->order, total, 251);
    N64memset(turn->order, 0, total);
    // pick the fighters at random, one list after the other (i is now the
    // picked fighter, n counts the turns given out)
    n = 0;
    if (PortUseKeptRound(turn, total, thrice, twice, once, everyOther)) {   // PORT (U76e)
        everyOtherCount = thriceCount = twiceCount = onceCount = 0;
        n = total;
    }
    while (everyOtherCount) {
        i = rand_range(0, entCount - 1);
        if (everyOther[i]) {
            turn->order[n++] = i;
            everyOtherCount--;
            everyOther[i] = 0;
        }
    }
    while (thriceCount) {
        i = rand_range(0, entCount - 1);
        if (thrice[i]) {
            turn->order[n++] = i;
            thriceCount--;
            thrice[i] = 0;
        }
    }
    while (twiceCount) {
        i = rand_range(0, entCount - 1);
        if (twice[i]) {
            turn->order[n++] = i;
            twiceCount--;
            twice[i] = 0;
        }
    }
    while (onceCount) {
        i = rand_range(0, entCount - 1);
        if (once[i]) {
            turn->order[n++] = i;
            onceCount--;
            once[i] = 0;
        }
    }
    turn->count = total;
    turn->current = i = 0;   // (i = 0: see the top)
    gCombatP->current_Ent = CombatEnt(turn->order[0]);
    if (Port_Enhanced(PORT_ENH_TURN_ORDER)) PortPredictNextRound(turn);   // PORT (U76e)
}

// The fighter's turn is over: clear its actor's flag 4 (if it still fights).
void CombatTurn::FinishTurn(CombatEntity* ent) {
    if (!Entity::isDead(ent->charSheetP) && !ent->Flag6() && gGlobals.combatActors[ent->index])
        Actor::UnsetFlag4(gGlobals.combatActors[ent->index]);
}

// End of a round: troubadours pay stamina for their song, effects tick,
// rituals count down, and the next round's order is made. Returns true
// (and does nothing) if the Shadow fight takes over.
bool CombatTurn::EndRound(CombatTurn_s* turn) {
    u32 i = 0;
    if (shadow_combat_func()) return true;
    for (; i < gCombatP->EntCount; i++) {
        CombatEntity* ent = CombatEnt(i);
        if (ent == NULL) continue;
        CharSheet* chara = ent->charSheetP;
        if (chara == NULL) continue;
        CharStats_s* stats = chara->Stats;
        if (stats == NULL) continue;
        if (ent->Flag2()) {  // still singing
            if (CharStats::getModded(stats, STAT_STAM) > 0)
                CharStats::addModdedHealth(stats, STAT_STAM, -1);
            else ent->TroubadourEnd();
        }
        ent->numMoves = 0;
        ent->UnsetFlag(COMBATENT_FLAG3);
        Entity::IncEffects(chara, ent, 1);
    }
    PARTY->DecRitualTimers(0, 1);
    UpdateEnemyParty(gCombatP);
    FreeArray(turn);
    turn->oddRound ^= 1;
    Init(turn);
    return false;
}

// The whole party is down: game over (or the goblin ambush story scene).
void CombatTurn::PartyDead(CombatTurn_s* turn) {
    u8* state = gGlobals.combatBytes;
    state[0] = CombatState_13;
    Combat_AlaronDown();
    if (gCombatP->current_Ent) {
        copy_string_to_combat_textbox(gCombatP, ComString(PartyKO), 0);
        if (gGlobals.goblinAmbush) {
            CombatTextboxWidget_SetText(ComString(PlotPoison));
            CombatTextboxWidget_Lock(IDEntInd(Alaron));
        }
    }
}

// All enemies are down: boss flags, loot, and fade out.
void CombatTurn::EnemiesDead(CombatTurn_s* turn) {
    set_boss_flag(gCombatP);
    calc_combat_loot(gCombatP);
    gGlobals.combatBytes[0] = CombatState_12;
    gGlobals.screenFadeMode = ScreenFade_Out;
    if (gCombatP->current_Ent && gCombatP->encounter_dat->EncounterID != FLAG_GoblinAmbush)
        copy_string_to_combat_textbox(gCombatP, ComString(PartyWins), 0);
}

// Count the fighters still standing on each side.
void CombatTurn::CountFighters(CombatTurn_s* turn) {
    gCombatP->EntsAlive = gCombatP->partyAlive = gCombatP->EnemiesAlive = 0;
    for (u32 i = 0; i < gCombatP->EntCount; i++) {
        CombatEntity* ent = CombatEnt(i);
        if (ent && !ent->Flag6() && ent->Flag1() && !Entity::isDead(ent->charSheetP)) {
            gCombatP->EntsAlive++;
            if (ent->Flag4()) gCombatP->EnemiesAlive++;
            else gCombatP->partyAlive++;
        }
    }
}

// Returns true if one side has lost (and starts its ending).
bool CombatTurn::IsBattleOver(CombatTurn_s* turn) {
    if (gCombatP->partyAlive == 0) {
        PartyDead(turn);
        return true;
    }
    if (gCombatP->EnemiesAlive == 0) {
        EnemiesDead(turn);
        return true;
    }
    return false;
}

// Start the turn of fighter `ent` (turn number `index`): camera, text,
// markers, and the AI's decision (enemies) or the player's menu.
void CombatTurn::StartTurn(CombatTurn_s* turn, CombatEntity* ent, u8 index) {
    u8* state = gGlobals.combatBytes;
    playerData* actor = gGlobals.combatActors[ent->index];
    Camera_struct* camera = &gGlobals.gameVars.camera;
    if (actor) {
        GiveCameraToPlayer(actor);
        Camera::SetRestPoint(camera, &actor->collision.pos);
    }
    if (ent->flags & COMBATENT_BENCH) {
        CSprintf(XJoins, ent->charSheetP->name);
        ent->UnsetFlag(COMBATENT_BENCH);
    }
    else CSprintf(XsTurn, ent->charSheetP->name);
    if (ent->Flag2()) CSprintf(TroubContinue, ent->charSheetP->name);
    copy_string_to_combat_textbox(gCombatP, gGlobals.text, 0);
    ent->UpdatePosition();
    ent->Coord2IsCoord();
    CombatMarkers::Create(ent);
    ent->WalkActor();
    if (ent->aiP && (ent->aiP->flags & AIFlag_08)) {
        // a computer-controlled fighter
        if (gCombatP->leaderDead) CombatAI::DebateFleeing(ent, true);
        else CombatAI::DebateFleeing(ent, index != gCombatP->leaderIndex);
        state[0] = CombatState_8;
        state[1] = CombatState_8;
        if (CombatAI::IsAlly(ent->aiP)) return;
        Targets_Start(&gCombatP->substruct2[0], ent);
        Targets_Start(&gCombatP->substruct2[1], ent);
        return;
    }
    if (ent->AtkType == ATKT_Potion) {
        // the chosen potion may be gone: then go back to the weapon
        s32 slot = PARTY->Inventory->GetItemIndex(IDPotion(ent->item));
        if (slot == -1) {
            ent->AtkType = 0;
            ent->itemIndex = 0;
            u8 member = PARTY->GetMemberIndex(ent->charSheetP->ID);
            if (member != 0xff) PARTY->RemoveWeaponsFrom(member);
            ent->ShowWeaponSheild();
        }
        ent->itemIndex = slot;
    }
    Targets_Start(&gCombatP->substruct2[0], ent);
    Targets_Start(&gCombatP->substruct2[1], ent);
    state[0] = CombatState_1;
    state[1] = CombatState_1;
}

// Go on to the next turn that a living fighter can take (starting a new
// round when needed), unless the battle is over.
void CombatTurn::NextTurn(CombatTurn_s* turn) {
    clear_camera_playerdata_focus();
    u8* state = gGlobals.combatBytes;
    if (state[0] == CombatState_12 || state[0] == CombatState_13) return;
    if (Entity::isDead(PARTY->Members[0])) {
        // PORT (Q21, stage L): with the enhancement the rest fight on while one of them stands, except in the goblin
        // ambush (its scripted knock-out) and in a fight with the Shadow (it ends when the Shadow reaches Alaron);
        // he gets up after the battle (Party::BringOutYourDead)
        bool fightOn = Port_Enhanced(PORT_ENH_ALARON_FALL) && !gGlobals.goblinAmbush && gGlobals.ShadowIndex == 0xFF;
        bool othersStand = false;
        for (u32 i = 1; i < MAXPARTY; i++)
            if (PARTY->Members[i] && !Entity::isDead(PARTY->Members[i])) othersStand = true;
        if (!fightOn || !othersStand) {
            Combat_AlaronDown();
            return;
        }
    }
    FinishTurn(gCombatP->current_Ent);
    CombatEntity* ent;
    u8 index;
    do {
        if (++turn->current >= turn->count) {
            if (EndRound(turn)) return;
        }
        CountFighters(turn);
        // enemy reinforcements still waiting count as alive
        bool waiting = false;
        if (gCombatP->enemy_index < 12)
            waiting = gCombatP->encounter_dat->enemy_entities[gCombatP->enemy_index] != 0;
        if (waiting) {
            gCombatP->EntsAlive++;
            gCombatP->EnemiesAlive++;
        }
        if (IsBattleOver(turn)) return;
        if (waiting) {
            gCombatP->EntsAlive--;
            gCombatP->EnemiesAlive--;
        }
        index = turn->order[turn->current];
        ent = CombatEnt(index);
        gCombatP->current_Ent = ent;
        ent->SetMovementRange();
        ent->Coord2IsCoord();
        ent->UpdateMoveFlag();
    } while (Entity::isDead(ent->charSheetP) || !ent->Flag1() || ent->Flag6());
    ent = gCombatP->current_Ent;
    gCombatP->SpellMarkerPos.x = ent->GetCoordX();
    gCombatP->SpellMarkerPos.y = ent->GetCoordY();
    ClearShownDamage(turn);
    StartTurn(turn, ent, index);
    World::Lapse10Seconds(TerrainPointer);
    if (gCombatP->reinforcmentsWillFlee) CombatTextboxWidget_SetText(ComString(ReinforceFlee));
}

// Before a turn: reset every fighter's shown damage and healing.
void CombatTurn::ClearShownDamage(CombatTurn_s* turn) {
    u8* state = gGlobals.combatBytes;
    for (u32 i = 0; i < gCombatP->EntCount; i++) {
        CombatEntity* ent = CombatEnt(i);
        if (ent) {
            ent->UpdatePosition();
            ent->damage = 0;
            ent->Healing = 0;
            // PORT: gGlobals.combatActors itself. The original reached it as 0x34 bytes after combatBytes (the N64
            // layout of gGlobals); on PC it lies elsewhere, so ending a turn read a garbage actor pointer (A5 G6).
            playerData** actors = gGlobals.combatActors;
            if (actors[i]) Actor::UnsetFlag(actors[i], ACTOR_800 | ACTOR_400);
        }
    }
}
