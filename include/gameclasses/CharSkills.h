// Character skills and weapon classes.
// Code: src/gameclasses/Skills.cpp

#pragma once

#include "gameclasses/itemID.h"
#include "save/savefiles.h"

enum WeaponClassEnum {
    WEAPON_Bite,
    WEAPON_Breath,
    WEAPON_Claw,
    WEAPON_Hafted,
    WEAPON_Missle,
    WEAPON_Pole,
    WEAPON_Spit,
    WEAPON_Sting,
    WEAPON_Sword,
    WEAPON_Thrown,
    WEAPON_Tusk,
    WEAPON_Total
} ;

enum SkillEnum {
 	SKILL_Alchemist, SKILL_Diplomat, SKILL_Healer, SKILL_Loremaster,
    SKILL_Mechanic, SKILL_Merchant, SKILL_Ranger, SKILL_Stealth,
    SKILL_Theif, SKILL_Troubador, SKILL_Warrior, SKILL_Wizard, 
    SKILL_Total,SKILL_NONE=255
};

#define SKILLCOUNT SKILL_Total
#define WEAPONCOUNT WEAPON_Total
#define SKILLMAXBASE 10
#define SKILLMAXMOD 15

class CharSkills { /* Skill and weapon levels. Also sheild. */
   public: 
    s8 SkillBase[SKILLCOUNT];
    s8 WeaponBase[WEAPONCOUNT];
    s8 ShieldBase;
    s8 SkillModded[SKILLCOUNT];
    s8 WeaponModded[WEAPONCOUNT];
    s8 ShieldModded;
    public:
    void Init(ItemID id);
    void Save(SaveFile* save);
    void Copy(CharSkills* other);
    s8 LoadOne(SaveFile *save, s8 skill);   // s8: the ROM loads the result with lb
    void LoadAll(SaveFile *save);
    u32 GetSkillXpMod(u8 skill);
    u32 GetWeaponXpMod(u8 weapon);
    u32 GetShieldXpPrice();
    u32 GetGoldTrainPrice(u8 skill);
    u32 GetWeaponGoldTrainPrice(u8 weapon);
    u32 GetShieldGoldTrainPrice();
    void AddToBaseSkill(u8 skill, s8 mod);
    void AddToBaseWeapon(u8 weapon, s8 mod);
    void AddToBaseShield(s8 mod);
    void ModdedSkillAdd(u8 skill, s8 mod);
    void ModdedWeaponAdd(u8 weapon, s8 mod);
    void ModdedShieldAdd(s8 mod);
    s8 capSkillBaseMax(u8 skill);
    s8 capWeaponBaseMax(u8 weapon);
    s8 capSheildBaseMax();
    s8 getModdedSkill(u8 skill);
    s8 getModdedWeapon(u8 weapon);
    s8 getModdedSheild();
    u8 isSkillCapped(u8 skill);
    u8 isWeaponCapped(u8 weapon);
    u8 isShieldCapped();
};

extern char** skill_strings;
extern char** weapon_strings;