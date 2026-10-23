// =============================================================================
// Game classes: skills (CharSkills)
//
// Every character has a level (0-10) in 12 skills (Alchemist ... Wizard), in
// 11 weapon classes and in shields. A level of -1 means "can't learn it".
// Each level is kept twice: the base level (what was trained) and the modded
// level (base plus spell and equipment bonuses). This file sets the levels up
// from the entity database, saves and loads them, prices training in
// experience and gold, and raises or lowers levels.
// (The original file name was ../gameclasses/skills.cpp.)
//
// Used by: characters (entity), training shops, the skill menus, combat.
//
// ROM: 0x7A9F0-0x7B440 (Rev 1)
// =============================================================================
// BUILD: statsSkills 7a9f0

#include "globals.h"
#include "gameclasses/entity.h"
#include "game/eventFlag.h"

// Raise every skill in `skills` (`count` of them) that is below 0 to 0.
void FloorSkill(s8* skills, u32 count) {
    for (u32 i = 0; i < count; i++) {
        FLOOR(skills[i], 0);
    }
}

// Set the levels to those of entity `id` in the entity database.
void CharSkills::Init(ItemID id) {
    EntityRAM* entity = &gEntityDB->entities[GETINDEX(id)];
    memcpy(SkillBase, entity->Skills, sizeof(SkillBase));
    memcpy(SkillModded, entity->Skills, sizeof(SkillModded));
    memcpy(WeaponBase, entity->weaponProf, sizeof(WeaponBase));
    memcpy(WeaponModded, entity->weaponProf, sizeof(WeaponModded));
    FloorSkill(SkillModded, sizeof(SkillModded));
    FloorSkill(WeaponModded, sizeof(WeaponModded));
    ShieldBase = entity->sheildStat;
    u8 shield = entity->sheildStat;
    if (entity->sheildStat < 0) shield = 0;
    ShieldModded = shield;
}

// Save the base levels of a party member (not the monster-only weapons).
void CharSkills::Save(SaveFile* save) {
    SaveParty::SaveBits(save, SkillBase[SKILL_Alchemist], SaveBits_SkillLV);
    SaveParty::SaveBits(save, SkillBase[SKILL_Diplomat], SaveBits_SkillLV);
    SaveParty::SaveBits(save, SkillBase[SKILL_Healer], SaveBits_SkillLV);
    SaveParty::SaveBits(save, SkillBase[SKILL_Loremaster], SaveBits_SkillLV);
    SaveParty::SaveBits(save, SkillBase[SKILL_Mechanic], SaveBits_SkillLV);
    SaveParty::SaveBits(save, SkillBase[SKILL_Merchant], SaveBits_SkillLV);
    SaveParty::SaveBits(save, SkillBase[SKILL_Ranger], SaveBits_SkillLV);
    SaveParty::SaveBits(save, SkillBase[SKILL_Stealth], SaveBits_SkillLV);
    SaveParty::SaveBits(save, SkillBase[SKILL_Theif], SaveBits_SkillLV);
    SaveParty::SaveBits(save, SkillBase[SKILL_Troubador], SaveBits_SkillLV);
    SaveParty::SaveBits(save, SkillBase[SKILL_Warrior], SaveBits_SkillLV);
    SaveParty::SaveBits(save, SkillBase[SKILL_Wizard], SaveBits_SkillLV);
    SaveParty::SaveBits(save, WeaponBase[WEAPON_Hafted], SaveBits_SkillLV);
    SaveParty::SaveBits(save, WeaponBase[WEAPON_Missle], SaveBits_SkillLV);
    SaveParty::SaveBits(save, WeaponBase[WEAPON_Pole], SaveBits_SkillLV);
    SaveParty::SaveBits(save, WeaponBase[WEAPON_Sword], SaveBits_SkillLV);
    SaveParty::SaveBits(save, WeaponBase[WEAPON_Thrown], SaveBits_SkillLV);
    SaveParty::SaveBits(save, ShieldBase, SaveBits_SkillLV);
}

// Load one level from a save file. A skill the character can't learn
// (`skill` below 0) stays -1.
s8 CharSkills::LoadOne(SaveFile* save, s8 skill) {
    s8 choice[2];
    STACK_PAD(choice);
    choice[0] = SaveParty::LoadBits(save, SaveBits_SkillLV);
    choice[1] = -1;
    return choice[skill < 0];
}

// Load all levels of a party member (base and modded are the same then).
void CharSkills::LoadAll(SaveFile* save) {
#define LoadSkill(x) SkillModded[SKILL_##x] = SkillBase[SKILL_##x] = LoadOne(save, SkillBase[SKILL_##x])
#define LoadWeapon(x) WeaponModded[WEAPON_##x] = WeaponBase[WEAPON_##x] = LoadOne(save, WeaponBase[WEAPON_##x])
    LoadSkill(Alchemist);
    LoadSkill(Diplomat);
    LoadSkill(Healer);
    LoadSkill(Loremaster);
    LoadSkill(Mechanic);
    LoadSkill(Merchant);
    LoadSkill(Ranger);
    LoadSkill(Stealth);
    LoadSkill(Theif);
    LoadSkill(Troubador);
    LoadSkill(Warrior);
    LoadSkill(Wizard);
    LoadWeapon(Hafted);
    LoadWeapon(Missle);
    LoadWeapon(Pole);
    LoadWeapon(Sword);
    LoadWeapon(Thrown);
    ShieldModded = ShieldBase = LoadOne(save, ShieldBase);
    FloorSkill(SkillModded, sizeof(SkillModded));
    FloorSkill(WeaponModded, sizeof(WeaponModded));
    FLOOR(ShieldModded, 0);
#undef LoadSkill
#undef LoadWeapon
}

// Copy all levels from `other`.
void CharSkills::Copy(CharSkills* other) {
    ShieldBase = other->ShieldBase;
    ShieldModded = other->ShieldModded;
    memcpy(SkillBase, other->SkillBase, sizeof(SkillBase));
    memcpy(SkillModded, other->SkillModded, sizeof(SkillModded));
    memcpy(WeaponBase, other->WeaponBase, sizeof(WeaponBase));
    memcpy(WeaponModded, other->WeaponModded, sizeof(WeaponModded));
}

// Experience needed to train `skill` one level up.
u32 CharSkills::GetSkillXpMod(u8 skill) {
    s32 next = SkillBase[skill] + 1;
    s32 squared = SQ(next);
    s32 skill_xp_multis[] = {1500, 500, 1000, 750, 500, 750, 1000, 500, 1000, 1000, 1000, 1500};   // Rev 1 values
    STACK_PAD(skill_xp_multis);
    return squared * skill_xp_multis[skill];
}

// Experience needed to train weapon class `weapon` one level up
// (0 for the monster-only classes).
u32 CharSkills::GetWeaponXpMod(u8 weapon) {
    u32 next = WeaponBase[weapon] + 1;
    u32 squared = SQ(next);
    u32 weapon_xp_multis[] = {0, 0, 0, 400, 600, 400, 0, 0, 600, 400, 0};
    STACK_PAD(weapon_xp_multis);
    return squared * weapon_xp_multis[weapon];
}

// Experience needed to train shields one level up.
u32 CharSkills::GetShieldXpPrice() {
    s32 next = ShieldBase + 1;
    return SQ(next) * 500;
}

// Gold a trainer asks to raise a level `level` skill.
s32 GetSkillTrainGoldPrice(int level) {
    if (level == 0) return 200;
    return (level + 1) * 40;
}

// Gold to train `skill`.
u32 CharSkills::GetGoldTrainPrice(u8 skill) {
    return GetSkillTrainGoldPrice(SkillBase[skill]);
}

// Gold to train weapon class `weapon`.
u32 CharSkills::GetWeaponGoldTrainPrice(u8 weapon) {
    return GetSkillTrainGoldPrice(WeaponBase[weapon]);
}

// Gold to train shields.
u32 CharSkills::GetShieldGoldTrainPrice() {
    return GetSkillTrainGoldPrice(ShieldBase);
}

// Add `mod` to modded level `index`, if the character can learn that skill.
void AddToModdedSkill(s8* base, s8* modded, u8 index, s8 mod) {
    if (base[index] > -1) modded[index] += mod;
}

// Add `mod` to base level `index` (at most up to 10), and change the modded
// level by as much as the (capped) base level changed.
void AddToSkill(s8* base, s8* modded, u8 index, s8 mod) {
    s8* level = base + index;
    s8 before = *level > SKILLMAXBASE ? SKILLMAXBASE : (u8)*level;
    if (before != -1) {
        if (*level + mod > SKILLMAXBASE) mod = SKILLMAXBASE - *level;
        *level += mod;
        s8 after = *level > SKILLMAXBASE ? SKILLMAXBASE : (u8)*level;
        AddToModdedSkill(base, modded, index, after - before);
    }
}

// Train `skill` by `mod` levels.
void CharSkills::AddToBaseSkill(u8 skill, s8 mod) {
    AddToSkill(SkillBase, SkillModded, skill, mod);
}

// Train weapon class `weapon` by `mod` levels.
void CharSkills::AddToBaseWeapon(u8 weapon, s8 mod) {
    AddToSkill(WeaponBase, WeaponModded, weapon, mod);
}

// Train shields by `mod` levels.
void CharSkills::AddToBaseShield(s8 mod) {
    AddToSkill(&ShieldBase, &ShieldModded, 0, mod);
}

// Change modded `skill` by `mod` (a spell or equipment bonus).
void CharSkills::ModdedSkillAdd(u8 skill, s8 mod) {
    s8 before = SkillModded[skill];
    AddToModdedSkill(SkillBase, SkillModded, skill, mod);
    if (before != SkillModded[skill]) event_flag_skill_(skill);
}

// Change modded weapon class `weapon` by `mod`.
void CharSkills::ModdedWeaponAdd(u8 weapon, s8 mod) {
    AddToModdedSkill(WeaponBase, WeaponModded, weapon, mod);
}

// Change the modded shield level by `mod`.
void CharSkills::ModdedShieldAdd(s8 mod) {
    AddToModdedSkill(&ShieldBase, &ShieldModded, 0, mod);
}

// `skill` limited to 0..`cap`.
s8 CapModdedSkillMax(s8 skill, s8 cap) {
    if (skill > cap) return cap;
    if (skill < 0) return 0;
    return skill;
}

// Base level of `skill`, at most 10.
s8 CharSkills::capSkillBaseMax(u8 skill) {
    return SkillBase[skill] > SKILLMAXBASE ? SKILLMAXBASE : (u8)SkillBase[skill];
}

// Base level of weapon class `weapon`, at most 10.
s8 CharSkills::capWeaponBaseMax(u8 weapon) {
    return WeaponBase[weapon] > SKILLMAXBASE ? SKILLMAXBASE : (u8)WeaponBase[weapon];
}

// Base shield level, at most 10.
s8 CharSkills::capSheildBaseMax() {
    return ShieldBase > SKILLMAXBASE ? SKILLMAXBASE : (u8)ShieldBase;
}

// Modded level of `skill` (0..15).
s8 CharSkills::getModdedSkill(u8 skill) {
    return CapModdedSkillMax(SkillModded[skill], SKILLMAXMOD);
}

// Modded level of weapon class `weapon` (0..15).
s8 CharSkills::getModdedWeapon(u8 weapon) {
    return CapModdedSkillMax(WeaponModded[weapon], SKILLMAXMOD);
}

// Modded shield level (0..15).
s8 CharSkills::getModdedSheild() {
    return CapModdedSkillMax(ShieldModded, SKILLMAXMOD);
}

// Is `skill` fully trained?
u8 CharSkills::isSkillCapped(u8 skill) {
    return SkillBase[skill] >= SKILLMAXBASE;
}

// Is weapon class `weapon` fully trained?
u8 CharSkills::isWeaponCapped(u8 weapon) {
    return WeaponBase[weapon] >= SKILLMAXBASE;
}

// Are shields fully trained?
u8 CharSkills::isShieldCapped() {
    return ShieldBase >= SKILLMAXBASE;
}
