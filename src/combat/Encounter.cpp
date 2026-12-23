// =============================================================================
// Combat: setting up and ending a battle (the original "combat.cpp")
//
// - Starting a battle: read the encounter, put the party, an ally (Sholeh)
//   and the enemies on the battlefield at its reference points, choose the
//   enemies' leader.
// - During the battle: bring in enemy reinforcements when a fighter falls.
// - After the battle: work out the loot, gold and experience, free
//   everything.
// - The combat text boxes.
//
// Used by: the combat game state, the combat turn code, the combat menus.
//
// ROM: 0x5CBF0-0x5F350 (Rev 1); yaml name "combat/encounter"
// =============================================================================
// BUILD: combat/encounter 5cbf0   (yaml file name, ROM start: this file is finished and built into the ROM)
// All 38 functions match.

#include "globals.h"
#include "combat/CombatStruct.h"
#include "combat/CombatCamera.h"
#include "combat/Visuals.h"
#include "game/romstring.h"
#include "ui/widgets/WidgetCombatTextbox.h"
#include "data/weapondb.h"
#include "data/armordb.h"
#include "port/rom_offsets.h"   // PORT: ROM positions as offsets
#include "port/battle_grid.h"    // PORT (BT-05): Port_BattleFreeStart
#include "port/battle_text.h"    // PORT (U36, Q38): BATTLE TEXT
#include "port/turn_order.h"     // PORT (U76e): TURN ORDER's next round
#include <cstdio>                // PORT (BT-05): the log's name

#define FILENAME "../combatengine/combat.cpp"

// The combat text table in the ROM.
static u8* const combatstrings_ROM_START = ROM_PTR(u8, combatstrings_ROM_START_OFFSET);  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC
static u8* const combatstrings_ROM_END = ROM_PTR(u8, combatstrings_ROM_END_OFFSET);  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC

// Diameter of entity `id`'s collision circle. (A macro: the original reads
// the radius and scale again each time.)
#define COLLIDE_DIAMETER(id) (gEntityDB->GetCollideRadius(id) * gEntityDB->GetScale(id) * 2)

// size = entity `id`'s size in grid cells: its diameter rounded, at least 1.
#define GET_CELL_SIZE(id, size)                                                   \
    size = COLLIDE_DIAMETER(id) > 0.0f ? (u8)(int)(COLLIDE_DIAMETER(id) + 0.5)   \
                                       : (u8)-(int)(0.5 - COLLIDE_DIAMETER(id)); \
    if (size == 0) size = 1

// Is `id` an entity that can't take part in a battle (or not an entity)?
bool EntityCannotFight(ItemID id) {
    s32 index = GETINDEX(id);
    if (ITEMIDTYPE(id) != DB_ENTITY) return true;
    // PORT: ifs (were GCC case ranges, "case a ... b:")
    if ((index >= 0 && index <= EntInd_NightBoss3 - 1) ||
        (index >= EntInd_Cadme && index <= EntInd_Pandara - 1) ||
        (index >= EntInd_Trahern && index <= EntInd_Farris - 1))
        return true;
    return false;
}

// Clear the combat struct for a new battle and load the combat texts.
void memset_combat_struct(CombatStruct* combat) {
    N64memset(combat, 0, sizeof(CombatStruct));
    combat->waitTimer = 0;
    combat->SenseAuraWidget = NULL;
    combat->loot_pool = NULL;
    gCameraCombatStartFlag = true;
    combat->TroubadorLV = 0;
    combat->textArray = RomString::Load(combatstrings_ROM_START, combatstrings_ROM_END - combatstrings_ROM_START);
    N64memset(combat->textboxes[0], 0, sizeof(combat->textboxes[0]));
    N64memset(combat->textboxes[1], 0, sizeof(combat->textboxes[1]));
    N64memset(combat->textboxes[2], 0, sizeof(combat->textboxes[2]));
    combat->TextboxFlag = 0;
    combat->reinforcmentsWillFlee = 0;
    combat->TurnCount = 0;
    combat->AniTimer = 0;
    Vec2Set(&combat->entity_XY, 0.0f, 0.0f);
    combat->hasFleeRefpoints = 0;
    combat->renderTicker = 0;
}

// The battlefield reference point "<good|bad><number><letter>".
voxelObject* get_refpoint_by_name(u32 number, u32 letter, bool good) {
    char* sides[2];
    STACK_PAD(sides);
    union { char* p; u8 bytes[4]; } init[2];   // (the original's hidden copy of the initial values)
    STACK_PAD(init);
    // (pin, last resort: the ROM loads the first text table pointer into $v0; ~20 shapes failed)
    char** text IN_REG("$2") = gCombatP->textArray;
    init[0].p = text[COMBATSTRING_RefPoint1];
    init[1].p = ComString(RefPoint0);
    sides[0] = init[0].p;
    sides[1] = init[1].p;
    char name[64];
    sprintf(name, ComString(SUC), sides[good], number, letter + 'a');
    return FindReferncePointName(gGlobals.gameVars.borg9DatPointer, name, true);
}

// Where fighter number `index` starts: a reference point chosen by side
// (party/ally or enemy), ambush and the encounter's approach.
void Combat_GetSpawnPoint(CombatStruct* combat, u8* x, u8* z, u8* rand, u8 size, u8 ambush, int ally,
                          int sameRow, u8 index) {
    u8 lo = 5;
    u32 hi = 7;
    if (ally || combat->encounter_dat->collisionByte) {
        lo = 1;
        hi = 3;
    }
    u8 r = rand_range(lo, hi);
    u8 row;
    if (sameRow) row = 0;
    else row = 4 - combat->encounter_dat->aniByte;
    u32 good = true;
    if (combat->encounter_dat->collisionByte == 2) {
        good = false;
        if (ally) {
            if (ambush == 0) {
                if (combat->encounter_dat->aniByte == EncountAni_Run) row = 3;
                else row = 4;
            }
            else if (ambush == 1) {
                if (combat->encounter_dat->aniByte != EncountAni_Default) row++;
            }
            else if (ambush >= 4 && combat->encounter_dat->aniByte != EncountAni_Run) row--;
        }
    }
    // enemies stand on the other side
    u8 side = good != 0;
    if (!ally) side = !side;
    voxelObject* ref = get_refpoint_by_name(row, index, side);
    *x = (u8)ref->header.pos.x;
    *z = (u8)ref->header.pos.z;
    *rand = r;
}

// Make the actor for fighter `index` (freeing any old one) and set it up.
void combatEnt_setup(CombatStruct* combat, u8 index) {
    CombatEntity** ents = combat->combatEnts;
    CombatEntity* ent = ents[index];
    ent->SetMovementRange();
    CombatBlock* block = COMBAT_BLOCK;
    playerData** actors = block->combatActors;
    playerData** actor = &actors[index];
    if (*actor) {
        PotionVisualsStopFollowing(*actor);
        StopFollowingActor(*actor);
        Actor::FreePlayer(*actor);
        *actor = NULL;
    }
    ItemID id = ent->charSheetP->ID;
    init_combatgui_struct(id, index, combat->partyCount <= index);
    if (GETINDEX(id) == EntInd_Shadow) set_shadow_index(index);
    if (GETINDEX(id) == EntInd_Alaron) set_alaron_index(index);
    float radius = gEntityDB->GetCollideRadius(id);
    float x = ent->GetCoordX();
    float y = ent->GetCoordY();
    playerData* pDat = Actor::AllocPlayer(radius, x, 1.0f, y, gEntityDB->GetBorg7(id));
    *actor = pDat;
    pDat->ent_ID = id;
    pDat->Ent_index = GETINDEX(id);
    float scale = gEntityDB->GetScale(id);
    pDat->scale = scale;
    pDat->scaleRad = pDat->collision.radius * scale;
    pDat->shadowAlpha = gEntityDB->BattleCheck(id);
    pDat->combatAlly = true;
    if (combat->partyCount <= index) {
        pDat->combatAlly = false;
        pDat->flags |= ACTOR_200;
    }
    Actor::CheckCollision(pDat, 0.0f, 0, 0);
    ent->SetPlayerRotate();
    ent->WalkActor();
    ent->SetAktRangeMulti(false);
}

// How many enemies the encounter lists.
u16 count_enemies(EncounterDat* enc) {
    u16 count = 0;
    for (u16 i = 0; i < 4; i++) {
        if (enc->enemy_entities[i]) count++;
    }
    return count;
}

// Sholeh's place in the encounter's enemy list, plus 1 (0 if she isn't
// in it).
u16 find_sholeh(EncounterDat* enc) {
    for (u16 i = 0; i < 4; i++) {
        if (enc->enemy_entities[i] == IDEntInd(Sholeh)) return i + 1;
    }
    return 0;
}

// Does nothing.
void NOOP_800658a0(u8 players, u8 enemies) {}

// The next enemy after number `i` in the encounter's list (12 if none).
u16 recount_enemy_party(EncounterDat* enc, u16 i) {
    for (i++; i < 12; i++) {
        if (enc->enemy_entities[i]) return i;
    }
    return 12;
}

// The strongest flask the party carries, as a number for the AI.
int look_for_flasks(void) {
    IInventory* inv = PARTY->Inventory;
    if (inv->HasItem(Potion_Inferno)) return 7;
    if (inv->HasItem(Potion_Fire)) return 5;
    return inv->HasItem(Potion_Sleep) ? 4 : (inv->HasItem(Potion_Acid) != 0) << 2;
}

// Put the living party members on the battlefield. Returns their number.
u16 Combat_CreatePartyMembers(u8 ambush) {
    u16 count = 0;
    u16 i = 0;  // written this way to match the original: i is set to 0 twice
    for (i = 0; i < MAXPARTY; i++) {
        CharSheet* chara = PARTY->Members[i];
        if (chara == NULL) continue;
        if (Entity::isDead(chara)) {
            gCombatP->partyCount--;
            gCombatP->EntCount--;
        }
        else {
            u8 size;
            GET_CELL_SIZE(chara->ID, size);
            u8 x, z, rand, spell;
            Combat_GetSpawnPoint(gCombatP, &x, &z, &rand, size, ambush, true, false, count);
            Port_BattleFreeStart(&gCombatP->substruct, &x, &z, size, chara->name);   // PORT (BT-05): not inside another fighter
            gCombatP->combatEnts[count] = (CombatEntity*)HALLOC(sizeof(CombatEntity), 570);
            gCombatP->combatEnts[count]->Init(chara, 0, x, z, rand, size, 0, count);
            count++;
            spell = 0;
            if (chara->spellbook->HaveSpell(IDSpell(SpellList[SpellInd_Fireball]), &spell)) {
                u8 flask = Entity::CheckSpellWizard(chara, chara->spellbook->spells[spell]) << 1;
                if (gCombatP->flask_byte < flask) gCombatP->flask_byte = flask;
            }
        }
    }
    return count;
}

// Put the ally `id` (Sholeh) on the battlefield as fighter `count`.
// Returns the new number of fighters.
u16 Combat_CreateAlly(ItemID id, u16 count, u8 ambush) {
    if (id) {
        u8 size;
        GET_CELL_SIZE(id, size);
        u8 x, z, rand, spell;
        Combat_GetSpawnPoint(gCombatP, &x, &z, &rand, size, ambush, true, false, 3);
        Port_BattleFreeStart(&gCombatP->substruct, &x, &z, size, "the ally");   // PORT (BT-05): not inside another fighter
        CombatEntity* ent = (CombatEntity*)HALLOC(sizeof(CombatEntity), 607);
        gCombatP->combatEnts[count] = ent;
        ent->charSheetP = (CharSheet*)HALLOC(sizeof(CharSheet), 611);
        Entity::Init(ent->charSheetP, id, 1);
        ent->Init(ent->charSheetP, 0, x, z, rand, size, 0, count);
        ent->aiP = (CombatAIInfo*)HALLOC(sizeof(CombatAIInfo), 618);
        CombatAI::Init(ent->aiP, id, ent);
        count++;
        spell = 0;
        CharSheet* chara = ent->charSheetP;
        if (chara->spellbook->HaveSpell(IDSpell(SpellList[SpellInd_Fireball]), &spell)) {
            u8 flask = Entity::CheckSpellWizard(chara, chara->spellbook->spells[spell]) << 1;
            if (gCombatP->flask_byte < flask) gCombatP->flask_byte = flask;
        }
    }
    return count;
}

// Bosses can't be fled from; the Shadow can.
void look_for_boss_shadow(ItemID id) {
    u8 index = GETINDEX(id);
    if (index == EntInd_Shadow) gCombatP->encounter_dat->canFlee = true;
    else {
        u8 bosses[] = {EntInd_Kitarak, EntInd_Marquis, EntInd_Pochanargat, EntInd_Ehud,
                       EntInd_Sheridan, EntInd_Behrooz, EntInd_Nasim, EntInd_Golnar,
                       EntInd_Mehrdad, EntInd_Shatrevar, EntInd_Ksathra, EntInd_Assim, 0xFF};
        STACK_PAD(bosses);
        for (u32 i = 0; bosses[i] != 0xFF; i++) {
            if (bosses[i] == index) {
                gCombatP->encounter_dat->canFlee = false;
                return;
            }
        }
    }
}

// Put the encounter's enemies on the battlefield, from fighter `count` on,
// and choose their leader (the one with the highest Intelligence).
void Combat_CreateEnemies(u16 count, u8 ambush) {
    for (u16 i = 0; i < 4; i++) {
        ItemID id = gCombatP->encounter_dat->enemy_entities[i];
        if (id == 0) continue;
        if (EntityCannotFight(id)) gCombatP->encounter_dat->enemy_entities[i] = 0;
        else {
            u8 size;
            GET_CELL_SIZE(id, size);
            u8 x, z, rand;
            Combat_GetSpawnPoint(gCombatP, &x, &z, &rand, size, ambush, false, false, i);
            char portName[16];   // PORT (BT-05): not inside another fighter
            snprintf(portName, sizeof portName, "enemy %04X", id);
            Port_BattleFreeStart(&gCombatP->substruct, &x, &z, size, portName);
            CombatEntity* ent = (CombatEntity*)HALLOC(sizeof(CombatEntity), 709);
            gCombatP->combatEnts[count] = ent;
            ent->charSheetP = (CharSheet*)HALLOC(sizeof(CharSheet), 713);
            Entity::Init(ent->charSheetP, id, 1);
            ent->Init(ent->charSheetP, -1, x, z, rand, size, 1, count);
            s32 intel = CharStats::getBase(ent->charSheetP->Stats, STAT_INT);
            if (intel > CharStats::getBase(gCombatP->combatEnts[gCombatP->leaderIndex]->charSheetP->Stats, STAT_INT))
                gCombatP->leaderIndex = count;
            look_for_boss_shadow(id);
            count++;
        }
    }
    gCombatP->leaderMorale = gCombatP->combatEnts[gCombatP->leaderIndex]->aiP->morale;
}

// Some encounters set their own "can flee" rule.
void encounter_id_check(u16 encounterID) {
    struct { u16 id, canFlee; } rules[] = {{FLAG_GoblinAmbush, false}, {0x1482, true}, {0xEA5, true}, {0xFFFF, 0xFFFF}};
    STACK_PAD(rules);
    for (u32 i = 0; rules[i].id != 0xFFFF; i++) {
        if (rules[i].id == encounterID) {
            gCombatP->encounter_dat->canFlee = rules[i].canFlee;
            return;
        }
    }
}

// Move the encounter's enemies to the front of the list, without gaps.
void scoot_enemy_list(EncounterDat* enc) {
    for (u32 i = 0; i < 12; i++) {
        if (enc->enemy_entities[i] == 0) {
            u32 to = i;
            for (u32 j = i + 1; j < 12; j++) {
                if (enc->enemy_entities[j]) {
                    enc->enemy_entities[to++] = enc->enemy_entities[j];
                    enc->enemy_entities[j] = 0;
                }
            }
        }
    }
}

// Start the battle for encounter `enc`.
void Combat_InitEncounter(CombatStruct* combat, EncounterDat* enc) {
    Party* party = PARTY;
    combat->encounter_dat = enc;
    combat->partyCount = party->PartySize;
    combat->enemyCount = 0;
    combat->enemyCount = count_enemies(enc);
    ItemID ally = 0;
    u8 sholeh = find_sholeh(combat->encounter_dat);
    if (sholeh) {
        // Sholeh fights on the party's side
        combat->enemyCount--;
        combat->encounter_dat->enemy_entities[sholeh - 1] = 0;
        combat->partyCount++;
        ally = IDEntInd(Sholeh);
    }
    scoot_enemy_list(combat->encounter_dat);
    NOOP_800658a0(combat->partyCount, combat->enemyCount);
    combat->enemy_index = recount_enemy_party(combat->encounter_dat, combat->enemyCount - 1);
    combat->TroubadorLV = 0;
    combat->some_index = 0;
    combat->firstKill = 0;
    combat->leaderDead = 0;
    combat->partOfDay = TerrainPointer->partOfDay;
    combat->EntCount = combat->partyCount + combat->enemyCount;
    u8 ambush = 0;
    combat->flask_byte = look_for_flasks();
    combat->EXP_pool = 0;
    combat->gold_pool = 0;
    init_combat_substruct(&combat->substruct, combat->encounter_dat->battlefield);
    if (enc->collisionByte == 2) ambush = party->AmbushDamage();
    u8 count = Combat_CreatePartyMembers(ambush);
    // (pin, last resort: the ROM trims the new count into $v1; 30+ shapes failed)
    u32 total IN_REG("$3") = (u8)Combat_CreateAlly(ally, count, ambush);
    // (the leader is chosen among the enemies, from the first one on)
    combat->leaderIndex = total;
    Combat_CreateEnemies(total, ambush);
    check_battlefeild_fleeing_refpoints(combat);
    combat->turn.oddRound = 0;
    Port_TurnOrderReset();   // PORT (U76e): no next round kept from another battle
    CombatTurn::Init(&combat->turn);
    combat->SpellMarkerPos.x = combat->current_Ent->GetCoordX();
    float y = combat->current_Ent->GetCoordY();
    u16 id = combat->encounter_dat->EncounterID;
    combat->SpellMarkerPos.y = y;
    encounter_id_check(id);
}

// Skip the waiting enemies that would flee anyway. False if none is left.
bool SkipFleeingEnemies(CombatStruct* combat) {
    while (combat->enemy_index < 12) {
        ItemID id = combat->encounter_dat->enemy_entities[combat->enemy_index];
        if (!CombatAI::WillTheyFlee(id)) return true;
        combat->reinforcmentsWillFlee = true;
        draw_dead_crossbones(id);
        combat->enemy_index = recount_enemy_party(combat->encounter_dat, combat->enemy_index);
    }
    return false;
}

// Remove fighter `index` if it is dead or fled. (Unused.)
bool Ofunc_CombatLeaderDead(CombatStruct* combat, s32 index) {
    CombatEntity* ent = combat->combatEnts[index];
    if (ent == NULL) return true;
    if (!Entity::isDead(ent->charSheetP) && !ent->Flag6()) return false;
    if (index == combat->leaderIndex) combat->leaderDead = true;
    Entity::Free(ent->charSheetP);
    HFREE(ent->charSheetP, 941);
    ent->FreeAi();
    HFREE(ent, 945);
    combat->combatEnts[index] = NULL;
    return true;
}

// Is (x, y) far enough from every fighter for entity `id` to stand there?
bool some_combat_proximity_check(CombatStruct* combat, ItemID id, float x, float y) {
    vec2f here;
    STACK_PAD(here);
    vec2f there;
    STACK_PAD(there);
    float radius = gEntityDB->GetCollideRadius(id) * gEntityDB->GetScale(id);
    N64memset(&here, 0, sizeof(here));
    here.x = x;
    here.y = y;
    CombatBlock* block = COMBAT_BLOCK;
    for (u32 i = 0; i < combat->EntCount; i++) {
        CombatEntity* ent = combat->combatEnts[i];
        if (ent == NULL) continue;
        playerData* actor = block->combatActors[ent->index];
        if (actor == NULL) continue;
        Vec2Set(&there, actor->collision.pos.x, actor->collision.pos.z);
        if (Vec2Dist(&here, &there) > actor->scaleRad + radius) continue;
        return false;
    }
    return true;
}

// Look through reference points "<side><number>a" to "...d" for a free
// place for entity `id`. True (and the place) if one is found.
bool FindRefpointPlace(CombatStruct* combat, u32 number, u16 id, u8 size, float* outX, float* outY, u32 enemy) {
    for (u32 i = 0; i < 2; i++) {
        for (u32 j = 0; j < 4; j++) {
            voxelObject* ref = get_refpoint_by_name(number, j, i != enemy);
            u8 x, y;
            if (ref->header.pos.x > 0.0f) x = (u8)(int)(ref->header.pos.x + 0.5);
            else x = (u8)-(int)(0.5 - ref->header.pos.x);
            if (ref->header.pos.z > 0.0f) y = (u8)(int)(ref->header.pos.z + 0.5);
            else y = (u8)-(int)(0.5 - ref->header.pos.z);
            if (!combat_substruct_lookup(&combat->substruct, x, y, size) &&
                some_combat_proximity_check(combat, id, ref->header.pos.x, ref->header.pos.z)) {
                *outX = ref->header.pos.x;
                *outY = ref->header.pos.z;
                return true;
            }
        }
    }
    return false;
}

// Where a new fighter starts: its spawn point, or if that is taken, the
// first free reference point.
void Combat_FindStartPlace(CombatStruct* combat, u8* outX, u8* outY, u8* rand, u8 size, u8 ambush, u32 ally,
                  u32 sameRow, u8 index, ItemID id) {
    *outX = 0;
    *outY = 0;
    Combat_GetSpawnPoint(combat, outX, outY, rand, size, ambush, ally, sameRow, index);
    float x = *outX;
    float y = *outY;
    if (combat_substruct_lookup(&combat->substruct, *outX, *outY, size) ||
        !some_combat_proximity_check(combat, id, x, y)) {
        for (u32 i = 0; i < 5; i++) {
            if (FindRefpointPlace(combat, i, id, size, &x, &y, ambush != 0)) {
                *outX = (u8)x;
                *outY = (u8)y;
                return;
            }
        }
    }
}

// Bring in waiting enemies in place of the fallen ones.
void UpdateEnemyParty(CombatStruct* combat) {
    u32 i = combat->partyCount;
    u8 x = 0, z = 0, rand = 0;
    u8 cell;   // the new fighter's size in cells
    combat->reinforcmentsWillFlee = 0;
    for (; i < combat->EntCount && combat->enemy_index < 12 &&
           combat->encounter_dat->enemy_entities[combat->enemy_index] != 0;
         i++) {
        ItemID id;
        CombatEntity* ent = combat->combatEnts[i];
        CombatEntity* fallen = NULL;   // PORT FIX: see below
        // written this way to match the original (last resort, no code): this keeps `cell` live
        // around the loop, so it gets its own saved register like in the ROM
        if (ent) {
            if (!Entity::isDead(ent->charSheetP) && !ent->Flag6()) continue;
            id = combat->encounter_dat->enemy_entities[combat->enemy_index];
            if (CombatAI::WillTheyFlee(id)) {
                // the reinforcement runs away instead
                combat->enemy_index = recount_enemy_party(combat->encounter_dat, combat->enemy_index);
                draw_dead_crossbones(id);
                combat->reinforcmentsWillFlee = true;
                continue;
            }
            if (!combat->leaderDead && i == combat->leaderIndex) combat->leaderDead = true;
            Entity::Free(ent->charSheetP);
            HFREE(ent->charSheetP, 1262);
            ent->FreeAi();
            // PORT FIX: freed once the new fighter has its place. Combat_FindStartPlace goes through every fighter,
            // this one too (its place in the list isn't cleared): the original read the memory it had just freed.
            fallen = ent;
        }
        id = combat->encounter_dat->enemy_entities[combat->enemy_index];
        u16 size;
        GET_CELL_SIZE(id, size);
        cell = size;
        Combat_FindStartPlace(combat, &x, &z, &rand, cell, 0, 0, 1, i - combat->partyCount, id);
        if (fallen) HFREE(fallen, 1266);
        ent = combat->combatEnts[i] = (CombatEntity*)HALLOC(sizeof(CombatEntity), 1281);
        ent->charSheetP = (CharSheet*)HALLOC(sizeof(CharSheet), 1284);
        Entity::Init(ent->charSheetP, id, 1);
        ent->Init(ent->charSheetP, -1, x, z, rand, cell, 1, i);
        combatEnt_setup(combat, i);
        combat->enemy_index = recount_enemy_party(combat->encounter_dat, combat->enemy_index);
        ent->flags |= COMBATENT_BENCH;
    }
}

// Roll for the dead enemy's armor, shield and weapons to drop.
void get_gear_drop(CombatStruct* combat, EntityRAM* ent, Loot_RAM* loot) {
    if (ent == NULL) return;
    u8 index;
    s16 id = ent->Armor;
    if (loot->armorDrop && id != -1 && RollD(1, 100) <= loot->armorDrop) {
        combat->loot_pool->AddItem(id, 1);
        index = GETINDEX(id);
        combat->EXP_pool += gArmorDBp->Armor[index].expBonus;
    }
    id = ent->Sheild;
    if (loot->sheildDrop && id != -1 && RollD(1, 100) <= loot->sheildDrop) {
        combat->loot_pool->AddItem(id, 1);
        index = GETINDEX(id);
        combat->EXP_pool += gArmorDBp->Armor[index].expBonus;
    }
    for (u32 i = 0; i < 3; i++) {
        id = ent->weapon[i];
        if (loot->weaponDrop[i] && id != -1 && id != 0) {
            index = GETINDEX(id);
            WeaponRam* weapon = &gWeaponsDB->weapons[index];
            u8 canDrop[] = {false, false, false, true, true, true, false, false, true, true, false};
            STACK_PAD(canDrop);
            if (canDrop[weapon->wepClass] && RollD(1, 100) <= loot->weaponDrop[i]) {
                combat->loot_pool->AddItem(id, 1);
                combat->EXP_pool += weapon->EXPMod;
            }
        }
    }
}

// Roll for item drop number `slot` of loot table `loot`; the item's EXP bonus
// goes into the combat's EXP pool.
void get_exp_mod(CombatStruct* combat, Loot_RAM* loot, u32 slot) {
    if (loot->itemDropChances[slot] == 0) return;
    if (RollD(1, 100) > loot->itemDropChances[slot]) return;
    u32 count = 1;
    if (slot < 2) count = rand_range(loot->itemLo[slot], loot->itemHi[slot]);
    s16 id = loot->itemDrops[slot];
    combat->loot_pool->AddItem(id, (u8)count);
    u8 index;
    // (one addition per case, as in the original: GCC merges their common tail)
    switch (ITEMIDTYPE(id)) {
        case DB_ARMOR:
        case DB_SHIELD:
            index = GETINDEX(id);
            combat->EXP_pool += count * gArmorDBp->Armor[index].expBonus;
            break;
        case DB_WEAPON:
            index = GETINDEX(id);
            combat->EXP_pool += count * gWeaponsDB->weapons[index].EXPMod;
            break;
        case DB_MISC:
        case DB_HELMET:
        case DB_CLOAK:
        case DB_GLOVE:
        case DB_RING:
        case DB_WAND:
        case DB_BELT:
        case DB_BOOTS:
        case DB_SCROLL:
        case DB_KEYITEM:
        case DB_AMULET:
            index = search_item_array(id);
            combat->EXP_pool += count * gItemDBp->Gear[index].exp_multi;
            break;
    }
}

// Roll the loot of loot table `table` (gold, gear of `ent`, reagents,
// items).
void calc_loot(CombatStruct* combat, u8 table, EntityRAM* ent) {
    Loot_RAM* loot = &gChestDBp->lootCat[table];
    combat->gold_pool += rand_range(loot->GoldLo, loot->GoldHi);
    get_gear_drop(combat, ent, loot);
    if (loot->reagentchance && RollD(1, 100) <= loot->reagentchance) {
        u8 reagent = rand_range(ItemInd_Spice, ItemInd_Gemstone);
        combat->loot_pool->AddItem(itemID_array[reagent], (u8)rand_range(loot->reagentLlo, loot->reagentHi));
        combat->EXP_pool += gItemDBp->Gear[reagent].exp_multi;
    }
    for (u32 i = 0; i < 6; i++) get_exp_mod(combat, loot, i);
}

// Add the encounter's own loot: a loot table, or one item.
void add_globalLoot(CombatStruct* combat, ItemID id) {
    if (ITEMIDTYPE(id) == DB_CHEST) calc_loot(combat, GETINDEX(id), NULL);
    else combat->loot_pool->AddItem(id, 1);
}

// After a won battle: roll all the loot and give the party the experience.
void calc_combat_loot(CombatStruct* combat) {
    Party* party = PARTY;
    combat->loot_pool = new GenericInventory();
    combat->gold_pool = 0;
    combat->EXP_pool = 0;
    u8 i;
    for (i = 0; i < 12; i++) {
        if (combat->encounter_dat->enemy_entities[i]) {
            EntityRAM* ent = &gEntityDB->entities[GETINDEX(combat->encounter_dat->enemy_entities[i])];
            combat->EXP_pool += ent->EXP;
            if (ent->loot_Category)
                calc_loot(combat, GETINDEX(ent->loot_Category + ((DB_CHEST << 8) - 1)), ent);
        }
    }
    ItemID globalLoot = gGlobals.encounterDat.globalLoot;
    if (globalLoot) add_globalLoot(combat, globalLoot);
    for (i = 0; i < MAXPARTY; i++) {
        CharSheet* chara = party->Members[i];
        if (chara && !Entity::isDead(chara)) Entity::AddExp(chara, combat->EXP_pool);
    }
    // the gold found is doubled
    combat->gold_pool <<= 1;
}

// End of battle: free the fighters (but not the party's character sheets),
// the loot list and the texts.
void Combat_FreeFighters(CombatStruct* combat) {
    CombatTurn::FreeArray(&combat->turn);
    Party* party = PARTY;
    for (u32 i = 0; i < combat->EntCount; i++) {
        CombatEntity* ent = combat->combatEnts[i];
        if (ent == NULL) continue;
        u32 j = 0;
        while (j < MAXPARTY) {
            if (party->Members[j] && ent->charSheetP == party->Members[j]) {
                Entity::ResetEffects(ent->charSheetP);
                break;
            }
            j++;
        }
        if (j == MAXPARTY) {
            // not a party member: free its character sheet too
            Entity::ClearAllPotionEffects(ent->charSheetP);
            Entity::RemoveAllEffects(ent->charSheetP);
            Entity::Free(ent->charSheetP);
            FREE(ent->charSheetP, 1662);
        }
        ent->FreeAi();
        HFREE(ent, 1668);
        combat->combatEnts[i] = NULL;
    }
    NOOP_80070c94(&combat->substruct);
    NOOP_80072228(&combat->substruct2[0]);
    NOOP_80072228(&combat->substruct2[1]);
    if (combat->loot_pool) {
        delete combat->loot_pool;
        combat->loot_pool = NULL;
    }
    if (combat->textArray) {
        RomString::Free(combat->textArray);
        combat->textArray = NULL;
    }
}

// Set up both target lists (weapon and spell) for the current fighter.
void Combat_SetupTargetLists(CombatStruct* combat) {
    init_combat_substruct2(&combat->substruct2[0], 0);
    Targets_Start(&combat->substruct2[0], combat->current_Ent);
    init_combat_substruct2(&combat->substruct2[1], 1);
    Targets_Start(&combat->substruct2[1], combat->current_Ent);
}

// Show `text` in the combat text box (and keep a copy).
void copy_string_to_combat_textbox(CombatStruct* combat, char* text, u32 flag) {
    N64strcpy(combat->textboxes[0], text);
    combat->TextboxFlag |= flag;
    CombatTextboxWidget_SetText(text);
}

// Keep `text` as the second text box line.
void print_combat_textbox(CombatStruct* combat, char* text, u32 flag) {
    N64strcpy(combat->textboxes[1], text);
    combat->TextboxFlag |= flag;
}

// Keep `text` as the third text box line.
char* copy_to_combat_textbox_2(CombatStruct* combat, char* text, u32 flag) {
    char* ret = N64strcpy(combat->textboxes[2], text);
    combat->TextboxFlag |= flag;
    return ret;
}

// Show the first text box line again.
void passto_combat_widget_print_func(CombatStruct* combat) {
    CombatTextboxWidget_SetText(combat->textboxes[0]);
}

// Show the second line (replaced by the third if flag 4 is set).
void copy_to_textbox_1(CombatStruct* combat) {
    if (combat->TextboxFlag & 4) {
        N64strcpy(combat->textboxes[1], combat->textboxes[2]);
        combat->TextboxFlag &= ~4;
    }
    copy_string_to_combat_textbox(combat, combat->textboxes[1], 0);
    Port_BattleTextShown(combat->textboxes[1]);   // PORT (U36, Q38): BATTLE TEXT's reading time starts
}

// Show the third line. (Unused.)
void ShowTextLine3(CombatStruct* combat) {
    copy_string_to_combat_textbox(combat, combat->textboxes[2], 0);
}

// Does the battlefield have "flee" reference points?
void check_battlefeild_fleeing_refpoints(CombatStruct* combat) {
    char name[64];
    combat->hasFleeRefpoints = 0;
    for (u32 i = 0; i < 8; i++) {
        sprintf(name, ComString(FleeX), i);
        if (FindReferncePointName(gGlobals.gameVars.borg9DatPointer, name, false)) {
            combat->hasFleeRefpoints = true;
            return;
        }
    }
}

// Has the battle been drawn more than 3 times yet?
bool renderTicker_GreaterThan3(CombatStruct* combat) {
    return combat->renderTicker > 3;
}
