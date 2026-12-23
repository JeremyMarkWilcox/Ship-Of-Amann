// =============================================================================
// Game: small global helpers (dice, encounters, text)
//
//   - random numbers and dice rolls (rand_range, RollD)
//   - the skill-check table (gSkillCheck)
//   - setting up a random battle: the battlefield for the terrain, the enemy
//     party from a monster party (with fewer enemies when the party is much
//     stronger), and the camp ambush
//   - AppendText, and the minimap on/off helpers
//
// The retail game still prints "./src/globals.cpp - <line>" into gGlobals.text
// at many points of the encounter code (a leftover debug trace).
//
// Used by: wandering monsters and voxel triggers (battles), camp, dialogue,
// skills and items (dice).
//
// ROM: 0x90B0-0xA440 (Rev 1; splat name gfx, the middle part of it)
// BUILD: globals 90b0
// =============================================================================

#include "globals.h"
#include "world/world.h"
#include "lib/stringN64.h"
#include "gameclasses/party.h"
#include "engine/romcopy.h"
#include "world/MiniMap.h"
#include "port/rom_offsets.h"   // PORT: ROM positions as offsets
#include "port/rom_records.h"   // PORT: the camp ambush table is big-endian (A3 D5)
#include "port/tools.h"   // PORT (N5): the `roll` test tool
#include "port/hunt.h"    // PORT: the camp ambush table's row

#define FILENAME "./src/globals.cpp"

u16 SkillCheckSteps[22];   // in the data block (not split yet)  // PORT: was extern (N64 data block). initial values from ROM 0xDAF88, filled at start-up (port/data_image.h) (size from the N64 layout)
char *sGlobalsFmt;   // "%s - %d"  // PORT: was extern (N64 data block). initial values from ROM 0xDAFB4, filled at start-up (port/data_image.h)
char *sGlobalsFilename;   // "./src/globals.cpp"  // PORT: was extern (N64 data block). initial values from ROM 0xDAFB8, filled at start-up (port/data_image.h)
// The texts those two point to (they are this file's first constants in the ROM;
// load_camp_ambush passes the file name's address directly).
extern const char sGlobalsFmtText[] = "%s - %d";
extern const char sGlobalsFilenameText[] = FILENAME;

// The debug trace: "./src/globals.cpp - <line>" into gGlobals.text.
#define TRACE(line) Gsprintf(sGlobalsFmt, sGlobalsFilename, line)

// A random number from a to b (both included).
u32 rand_range(u32 a, u32 b) {
    if (a != b) a = RAND.func(a, b);
    return a;
}

// Roll <dice> dice with <sides> sides and add them up.
u16 RollD(u8 dice, u8 sides) {
    u16 sum = 0;
    if (Port_ToolsForcedRoll()) {   // PORT (N5): a script's forced roll (debug tool)
        u16 shown = Port_ToolsForcedRoll() > sides ? sides : Port_ToolsForcedRoll();
        return (u16)(shown * dice);
    }
    for (u8 i = 0; i < dice; i++) sum += rand_range(1, sides);
    return sum;
}

// The skill-check level (1-22) a value reaches in SkillCheckSteps.
u32 gSkillCheck(s16 value) {
    u8 i = 21;
    do {
        if (i == 0) break;
        i--;
    } while (value < SkillCheckSteps[i]);
    return (u8)(i + 1);
}

// Pick the battlefield for the terrain the party stands on.
void get_battle_terrain(EncounterDat *encounter) {
    TRACE(487);
    switch (World::getTerrain(TerrainPointer)) {
    case 0:
        encounter->battlefield = rand_range(6, 7);
        break;
    case 1:
    case 24:
        encounter->battlefield = rand_range(2, 3);
        break;
    case 2:
        encounter->battlefield = rand_range(0, 1);
        break;
    case 3:
    case 27:
        encounter->battlefield = rand_range(14, 15);
        break;
    case 4:
        encounter->battlefield = 19;
        break;
    case 5:
    case 17:
        encounter->battlefield = rand_range(4, 5);
        break;
    case 6:
        encounter->battlefield = 18;
        break;
    case 7:
        encounter->battlefield = rand_range(6, 7);
        break;
    case 8:
        encounter->battlefield = rand_range(12, 13);
        break;
    case 9:
        encounter->battlefield = 17;
        break;
    case 10:
        encounter->battlefield = 16;
        break;
    case 11:
        encounter->battlefield = 23;
        break;
    case 12:
        encounter->battlefield = 22;
        break;
    case 14:
        encounter->battlefield = 24;
        break;
    case 15:
        encounter->battlefield = 25;
        break;
    case 16:
        encounter->battlefield = 26;
        break;
    case 18:
        encounter->battlefield = 20;
        break;
    case 19:
    case 23:
    case 26:
        encounter->battlefield = rand_range(8, 11);
        break;
    case 20:
        if (RollD(1, 2) == 1) encounter->battlefield = rand_range(6, 7);
        else encounter->battlefield = rand_range(8, 11);
        break;
    case 21:
        if (RollD(1, 2) == 1) encounter->battlefield = rand_range(2, 3);
        else encounter->battlefield = rand_range(8, 11);
        break;
    case 22:
        if (RollD(1, 2) == 1) encounter->battlefield = rand_range(0, 1);
        else encounter->battlefield = rand_range(8, 11);
        break;
    case 13:
    case 25:
        encounter->battlefield = 27;
        break;
    }
    TRACE(595);
}

// When the party is much stronger than the <count> enemies of the encounter,
// drop some of them (up to 30% of each kind). Returns the new count.
// written this way to match the original: the enemy list's elements through element pointers
// (&list[n]), which adds the list base first.
u16 get_enemy_avg_lv(u16 count, monsterparty_dat *party) {
    TRACE(600);
    u16 levels = 0;
    s32 partyLevel = PARTY->GetAvgLevel();
    u16 i = 0;
    TRACE(601);
    TRACE(602);
    TRACE(603);
    TRACE(606);
    if (count == 0) return 0;
    ItemID *list = gGlobals.encounterDat.enemy_entities;
    TRACE(609);
    for (; i < count; i++) {
        TRACE(611);
        ItemID *enemy = &list[i];
        u8 index = GETINDEX(*enemy);
        TRACE(612);
        levels += gEntityDB->entities[index].Level;
    }
    TRACE(616);
    levels = levels / count;   // now the enemies' average level
    TRACE(619);
    if (levels == 0) return count;
    TRACE(622);
    if ((u16)partyLevel >= levels) return count;
    TRACE(626);
    u32 ratio = (partyLevel * 3.0f) / levels; // 0-2: how much weaker the party is
    TRACE(627);
    float dropShares[] = {0.3f, 0.2f, 0.1f, 0.0f};
    STACK_PAD(dropShares);
    TRACE(628);
    float drop = dropShares[ratio];
    TRACE(631);
    if (drop == 0.0f) return count;
    TRACE(634);
    for (i = 0; i < 8; i++) {
        TRACE(637);
        monsterpartyEntry *entry = &party->enemyEntries[i];
        TRACE(638);
        if (entry->enemyID) {
            u16 j;
            s32 toDrop = 0;
            TRACE(641);
            TRACE(644);
            for (j = 0; j < count; j++) {   // how many of this kind
                ItemID *other = &list[j];
                if (*other == entry->enemyID) toDrop++;
            }
            j = 0;
            TRACE(650);
            toDrop = toDrop * drop;
            TRACE(652);
            while (j < count && toDrop != 0) {
                TRACE(655);
                ItemID *slot = &list[j];
                u32 next = j + 1;
                if (*slot == entry->enemyID) { // take it out of the list
                    TRACE(659);
                    for (u32 k = j; k < count - 1u; k++) list[k] = list[k + 1];
                    TRACE(663);
                    toDrop--;
                    count--;
                    TRACE(664);
                    TRACE(667);
                    ItemID *last = &list[count];
                    *last = 0;
                }
                j = next;
            }
        }
    }
    TRACE(671);
    return count;
}

// Put the minimum number of each enemy of <party> into the encounter (at most
// the party's maximum, and 12). Returns how many.
u16 add_to_enemy_encounters(EncounterDat *encounter, monsterparty_dat *party) {
    TRACE(676);
    u16 count = 0;
    TRACE(678);
    monsterpartyEntry *entry = party->enemyEntries;
    for (u32 i = 0; i < 8; i++, entry++) {
        TRACE(681);
        TRACE(682);
        if (entry->enemyID) {
            TRACE(685);
            for (u32 j = 0; j < entry->min; j++) {
                TRACE(688);
                encounter->enemy_entities[count++] = entry->enemyID;
                TRACE(691);
                if (count >= party->maxsize) return count;
                TRACE(694);
                if (count >= 12) return count;
            }
        }
    }
    TRACE(699);
    return count;
}

// Fill the encounter from <party>: the minimum of each enemy, then a random
// number more (up to its maximum). Returns how many, 0 if fewer than the
// party's minimum size.
u16 make_enemy_encounter(EncounterDat *encounter, monsterparty_dat *party) {
    TRACE(704);
    u16 count = add_to_enemy_encounters(encounter, party);
    TRACE(707);
    if (count >= party->maxsize) return party->maxsize;
    u16 i = 0;   // (set before the trace: written this way to match the original)
    TRACE(710);
    TRACE(711);
    for (; i < 8; i++) {
        TRACE(714);
        monsterpartyEntry *entry = &party->enemyEntries[i];
        TRACE(715);
        if (entry->enemyID) {
            TRACE(718);
            if (entry->min < entry->max) {
                TRACE(721);
                u8 extra = rand_range(0, entry->max - entry->min);
                TRACE(724);
                for (u16 j = 0; j < extra; j++) {
                    TRACE(726);
                    s16 id = entry->enemyID;   // (through a signed, then an unsigned 16-bit local:
                    u16 value = id;            // written this way to match the original's registers)
                    encounter->enemy_entities[count++] = value;
                    TRACE(729);
                    if (count >= party->maxsize) return count;
                    TRACE(730);
                    if (count >= 12) return count;
                }
            }
        }
    }
    TRACE(735);
    if (count < party->minsize) return 0;
    TRACE(738);
    return count;
}

// Make the encounter's enemy list from <party> (a lone skeleton if it comes
// out empty), and clear the rest of the list.
void Emergency_skeleton_func(monsterparty_dat *party) {
    TRACE(743);
    TRACE(746);
    CLEAR(&gGlobals.encounterDat.enemy_entities);
    TRACE(749);
    u16 count = make_enemy_encounter(&gGlobals.encounterDat, party);
    TRACE(752);
    count = get_enemy_avg_lv(count, party);
    TRACE(755);
    if (count == 0) {
        count = 1;
        gGlobals.encounterDat.enemy_entities[0] = entityList[EntInd_Skeleton] + (DB_ENTITY << 8); // (added, not or-ed)
    }
    TRACE(759);
    if (count < 12) N64memset(&gGlobals.encounterDat.enemy_entities[count], 0, (12 - count) * sizeof(ItemID));
}

// Start a battle with the monster party of voxel object <obj> (<index>).
void battle_setup_func(voxelObject *obj, u16 encounterID, u16 index) {
    TRACE(766);
    monsterparty_dat *monsters = &obj->monster;
    TRACE(767);
    EncounterDat *encounter = &gGlobals.encounterDat;
    TRACE(770);
    encounter->fromMapObject = 1;
    TRACE(771);
    encounter->mapDatA = gGlobals.gameVars.mapDatA;
    TRACE(772);
    encounter->MapSAhortA = gGlobals.gameVars.mapShort1;
    TRACE(773);
    encounter->MapShortB = gGlobals.gameVars.mapShort2;
    TRACE(774);
    encounter->globalLoot = monsters->globalLoot;
    TRACE(775);
    encounter->EncounterID = encounterID;
    TRACE(776);
    encounter->canFlee = true;
    TRACE(777);
    encounter->VoxelIndex = index;
    TRACE(778);
    encounter->VoxelFlagA = obj->header.flagA;
    TRACE(779);
    encounter->VoxelBitfield = obj->header.Bitfeild;
    TRACE(782);
    gGlobals.combatBytes[2] = true;
    TRACE(785);
    get_battle_terrain(encounter);
    TRACE(788);
    Emergency_skeleton_func(monsters);
    TRACE(789);
}

// The camp ambush table, read from the cartridge (at 0xB1FEE0C0, ROM offset
// 0x1FEE0C0): per terrain 80 bytes, per level tier 2 monster party entries.
static monsterpartyEntry* const campAmbushTable = ROM_PTR(monsterpartyEntry, campAmbushTable_OFFSET);  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC

// Start an ambush at camp: 2 kinds of enemies for the terrain and the party's level.
void load_camp_ambush() {
    EncounterDat *encounter = &gGlobals.encounterDat;
    get_battle_terrain(encounter);
    encounter->collisionByte = 2;
    encounter->globalLoot = 0;
    encounter->aniByte = 0;
    encounter->EncounterID = 0;
    encounter->canFlee = false;
    gGlobals.combatBytes[2] = true;
    // (one variable holds the terrain, then the level tier, then the tier's byte
    // offset: written this way to match the original)
    u32 index = World::getTerrain(TerrainPointer);
    u16 terrainOffset = Port_CampTableRow(index) * 80;   // PORT FIX (port/hunt.h): was index * 80
    u32 level = PARTY->GetAvgLevel();
    if (level > 20) index = 4;
    else if (level > 15) index = 3;
    else if (level > 10) index = 2;
    else if (level > 5) index = 1;
    else index = 0;
    monsterpartyEntry fromRom[2];
    STACK_PAD(fromRom);
    index = (u16)(index * sizeof(fromRom));
    uintptr_t romAddr = (uintptr_t)campAmbushTable + index;   // PORT: uintptr_t (was u32; campAmbushTable is a ROM table's symbol: A3)
    RomCopy::Copy(fromRom, (void *)(terrainOffset + romAddr), sizeof(fromRom), 1, (char *)sGlobalsFilenameText, 840);
    for (u32 i = 0; i < 2; i++) fromRom[i].enemyID = Port_Swap16(fromRom[i].enemyID);   // PORT: big-endian in the ROM (A3 D5)
    monsterparty_dat party;
    STACK_PAD(party);
    CLEAR(&party);
    party.minsize = fromRom[0].min + fromRom[1].min;
    party.maxsize = fromRom[0].max + fromRom[1].max;
    for (u32 i = 0; i < 2; i++) {
        party.enemyEntries[i].enemyID = fromRom[i].enemyID;
        party.enemyEntries[i].min = fromRom[i].min;
        party.enemyEntries[i].max = fromRom[i].max;
    }
    Emergency_skeleton_func(&party);
}

// Add a line of text to <str1>. Returns the longer of the line's length and <len>.
u8 AppendText(char *str1, char *str2, u8 len) {
    u8 end = strlen(str1);
    u8 lineLen = strlen(str2);
    sprintf(str1 + end, "%s\n", str2);   // PORT: \n escapes (were raw newlines inside the string)
    if (len < lineLen) return lineLen;
    return len;
}

// id 0xFFFF: set the minimap up (show) or free it.
// (`id` is an int: the ROM never masks it. Each branch takes &gGlobals itself,
// as the ROM builds the address once per branch.)
void minimap_struct_init_or_free(bool show, s32 id) {
    if (id == 0xFFFF) {
        if (show) {
            GlobalsAidyn* globals = &gGlobals;
            globals->minimap.Init();
        }
        else {
            GlobalsAidyn* globals = &gGlobals;
            globals->minimap.Free2();
        }
    }
}

// Unused (from a table at the end of .data).
void minimap_struct_init_2() { minimap_struct_init_or_free(true, 0xFFFF); }
void minimap_struct_free_2() { minimap_struct_init_or_free(false, 0xFFFF); }

// PORT: fills this file's data-block globals at start-up (generated; see port/data_image.h).
#include "port/data/game_Globals.inc"
