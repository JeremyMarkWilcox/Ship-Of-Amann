// =============================================================================
// Game classes: character stats (CharStats)
//
// Every character has 7 stats: Intelligence, Willpower, Dexterity, Endurance,
// Strength, Stamina and Level. Each is kept four times:
//   Base     what was trained (and what the entity database gave)
//   health   the current value (lowered by wounds, poison, ...)
//   magicMod Base changed by magic
//   Modded   the value used in play (with equipment, spells, ...)
// This file sets the stats up from the entity database, saves and loads them,
// raises and lowers them, caps them, and prices training.
// (The original file name was ../gameclasses/stats.cpp.)
//
// Used by: characters (entity), training shops, the stat menus, combat.
//
// ROM: 0x7BB50-0x7C1A0 (Rev 1); yaml name "gameclasses/charStats"
// BUILD: gameclasses/charStats 7bb50
//
// All 19 functions match in C++.
// =============================================================================

#include "globals.h"
#include "gameclasses/entity.h"
#include "game/eventFlag.h"

// Set the stats to those of entity `id` in the entity database.
void CharStats::Init(CharStats_s* stats, ItemID id) {
    u8 index = GETINDEX(id);
    EntityRAM* entities = gEntityDB->entities;
    memcpy(stats, entities[index].stats, 6);
    stats->Base[STAT_LV] = entities[index].Level;
    memcpy(stats->health, stats, STATCOUNT);
    memcpy(stats->Modded, stats, STATCOUNT);
    memcpy(stats->magicMod, stats, STATCOUNT);
}

// Does nothing (left over from an older build).
void Ofunc_NOOP_800845f4(void) {}

// Save the base and current stats of a party member.
void CharStats::Save(CharStats_s* stats, SaveFile* save) {
    SaveParty::SaveBits(save, stats->Base[STAT_STAM], SaveBits_StatStam);
    SaveParty::SaveBits(save, stats->Base[STAT_END], SaveBits_StatEndLV);
    SaveParty::SaveBits(save, stats->Base[STAT_LV], SaveBits_StatEndLV);
    SaveParty::SaveBits(save, stats->Base[STAT_WIL], SaveBits_StatOther);
    SaveParty::SaveBits(save, stats->Base[STAT_INT], SaveBits_StatOther);
    SaveParty::SaveBits(save, stats->Base[STAT_STR], SaveBits_StatOther);
    SaveParty::SaveBits(save, stats->Base[STAT_DEX], SaveBits_StatOther);
    SaveParty::SaveBits(save, stats->health[STAT_STAM], SaveBits_StatStam);
    // PORT (U13, sweep 3 B-05): the current Endurance leaves out the gear's bonus, so a wounded wearer of +END
    // gear has it below 0; the ROM saved -3 as 61 in 6 bits (full health and a hidden buffer after a load).
    SaveParty::SaveBits(save, stats->health[STAT_END] < 0 ? 0 : stats->health[STAT_END], SaveBits_StatEndLV);
    SaveParty::SaveBits(save, stats->health[STAT_LV], SaveBits_StatEndLV);
    SaveParty::SaveBits(save, stats->health[STAT_WIL], SaveBits_StatOther);
    SaveParty::SaveBits(save, stats->health[STAT_INT], SaveBits_StatOther);
    SaveParty::SaveBits(save, stats->health[STAT_STR], SaveBits_StatOther);
    SaveParty::SaveBits(save, stats->health[STAT_DEX], SaveBits_StatOther);
}

// Load the base and current stats of a party member.
void CharStats::Load(CharStats_s* stats, SaveFile* save) {
    stats->Base[STAT_STAM] = SaveParty::LoadBits(save, SaveBits_StatStam);
    stats->Base[STAT_END] = SaveParty::LoadBits(save, SaveBits_StatEndLV);
    stats->Base[STAT_LV] = SaveParty::LoadBits(save, SaveBits_StatEndLV);
    stats->Base[STAT_WIL] = SaveParty::LoadBits(save, SaveBits_StatOther);
    stats->Base[STAT_INT] = SaveParty::LoadBits(save, SaveBits_StatOther);
    stats->Base[STAT_STR] = SaveParty::LoadBits(save, SaveBits_StatOther);
    stats->Base[STAT_DEX] = SaveParty::LoadBits(save, SaveBits_StatOther);
    stats->health[STAT_STAM] = SaveParty::LoadBits(save, SaveBits_StatStam);
    stats->health[STAT_END] = SaveParty::LoadBits(save, SaveBits_StatEndLV);
    stats->health[STAT_LV] = SaveParty::LoadBits(save, SaveBits_StatEndLV);
    stats->health[STAT_WIL] = SaveParty::LoadBits(save, SaveBits_StatOther);
    stats->health[STAT_INT] = SaveParty::LoadBits(save, SaveBits_StatOther);
    stats->health[STAT_STR] = SaveParty::LoadBits(save, SaveBits_StatOther);
    stats->health[STAT_DEX] = SaveParty::LoadBits(save, SaveBits_StatOther);
    memcpy(stats->magicMod, stats, STATCOUNT);
    memcpy(stats->Modded, stats->health, STATCOUNT);
}

// Copy all stats from `from` to `to`.
void CharStats::Copy(CharStats_s* to, CharStats_s* from) {
    memcpy(to->Base, from->Base, STATCOUNT);
    memcpy(to->health, from->health, STATCOUNT);
    memcpy(to->magicMod, from->magicMod, STATCOUNT);
    memcpy(to->Modded, from->Modded, STATCOUNT);
}

// Train stat `type` by `mod` points (up to its cap).
void CharStats::AddBase(CharStats_s* stats, u8 type, u32 mod) {
    if (base_stat_cap[type] < stats->Base[type] + mod) mod = base_stat_cap[type] - stats->Base[type];
    stats->Base[type] += mod;
    stats->magicMod[type] += mod;
    addModdedHealth(stats, type, mod);
}

// Change the current and used value of stat `type` by `mod`.
void CharStats::addModdedHealth(CharStats_s* stats, u8 type, s32 mod) {
    stats->health[type] += mod;
    stats->Modded[type] += mod;
    if (mod) Event_flag_stat(type);
}

// Change stat `type` by magic: `mod` points more.
void CharStats::AddModdedMagic(CharStats_s* stats, u8 type, s32 mod) {
    stats->Modded[type] += mod;
    stats->magicMod[type] += mod;
    Event_flag_stat(type);
}

// Change stat `type` by magic: `mod` points less.
void CharStats::SubModdedMagic(CharStats_s* stats, u8 type, s32 mod) {
    stats->Modded[type] -= mod;
    stats->magicMod[type] -= mod;
    Event_flag_stat(type);
}

// Raise the used value of stat `type` by `mod` (equipment).
void CharStats::AddModded(CharStats_s* stats, u8 type, s32 mod) {
    stats->Modded[type] += mod;
}

// Lower the used value of stat `type` by `mod` (equipment).
void CharStats::SubModded(CharStats_s* stats, u8 type, s32 mod) {
    stats->Modded[type] -= mod;
}

// Stat `type` with magic, capped at its base maximum.
s32 CharStats::getBase(CharStats_s* stats, u8 type) {
    // PORT FIX: read as signed. A drain of more than there is (Exhaustion 10 takes 20 Stamina) wrapped it to 250 or so: a
    // maximum of 90, which healing then filled
    return capStatMax(stats, type, (s8)stats->magicMod[type], base_stat_cap);
}

// PORT (K6, E07): the trained value of stat `type` alone, capped at its maximum: what gear requirements are
// measured against (getBase includes spell and potion buffs, which let a Strength potion equip anything).
s32 CharStats::getTrained(CharStats_s* stats, u8 type) {
    return capStatMax(stats, type, stats->Base[type], base_stat_cap);
}

// The used value of stat `type`, capped at its maximum.
s32 CharStats::getModded(CharStats_s* stats, u8 type) {
    return capStatMax(stats, type, stats->Modded[type], modded_stat_cap);
}

// Experience needed to train stat `type` one point.
s32 CharStats::GetTraningPrice(CharStats_s* stats, u8 type) {
    s32 next = stats->Base[type] + 1;
    s32 squared = SQ(next);
    s32 multipliers[STATCOUNT] = {12, 12, 24, 12, 12, 4, 500};   // Rev 1 values
    STACK_PAD(multipliers);
    return squared * multipliers[type];
}

// Is stat `type` fully trained?
u8 CharStats::isStatCapped(CharStats_s* stats, u8 type) {
    s32 cap = base_stat_cap[type];
    return cap <= stats->Base[type];
}

// The base value of stat `type`, capped at its maximum.
s32 CharStats::GetBase2(CharStats_s* stats, u8 type) {
    return capStatMax(stats, type, stats->Base[type], base_stat_cap);
}

// How far the used value of stat `type` is from its base value.
s32 CharStats::getBaseModDiff(CharStats_s* stats, u8 type) {
    return stats->Modded[type] - stats->Base[type];
}

// `value` limited to 0..caps[type].
s32 CharStats::capStatMax(CharStats_s* stats, u8 type, s32 value, s32* caps) {
    if (value < 0) return 0;
    s32 cap = caps[type];
    s32 result = cap;   // (the ROM keeps a copy of the cap as the result)
    if (cap < value) return result;
    return value;
}

// Is the current value of stat `type` below its base value (hurt)?
u8 CharStats::someStatCheck(CharStats_s* stats, u8 type) {
    return stats->Base[type] > stats->health[type];
}
