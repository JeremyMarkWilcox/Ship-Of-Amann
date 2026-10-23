// Entities and character sheets: who a character is, its stats, gear, spells and experience.
// Code: src/gameclasses/Entity.cpp, src/data/EntityDB.cpp, src/gameclasses/Item.cpp, src/combat/visuals/HPColor.cpp, src/gameclasses/EntityInfo.cpp

#pragma once

#include "gameclasses/CharStats.h"
#include "gameclasses/CharSkills.h"
#include "gameclasses/itemInstances.h"
#include "gameclasses/spells.h"
#include "gameclasses/potion.h"

enum ENTITY_CATEGORY{
    ENTITY_GENERIC,
    ENTITY_HUMANOID,
    ENTITY_NAMED,
    ENTITY_PARTY,
    ENTITY_CHAOS,
    ENTITY_NATURAL
    };

#pragma pack (push, 1) //struct is 1-byte aligned.
struct Entity_ROM { /* Entity data stored in Rom */
    char name[20];
    char internalName[20];
    u8 category; /* only checks for Chaos type */
    ItemID_ROM id;
    u8 unk0x2b; /* passed to ram 0x19 */
    u8 Aspect;
    u8 trueName;
    u8 Heavy;
    u8 Alchemist; /* base skill lv's */
    u8 Diplomat; /* FF=Cannot learn */
    u8 Healer;
    u8 Loremaster;
    u8 Mechanic;
    u8 Merchant;
    u8 Ranger;
    u8 Stealth;
    u8 Theif;
    u8 Troubador;
    u8 Warrior;
    u8 Wizard;
    u8 Bite;
    u8 Breath;
    u8 Claw;
    u8 Hafted;
    u8 Missle;
    u8 Pole;
    u8 Spit;
    u8 Sting;
    u8 Sword;
    u8 Throw;
    u8 Tusk;
    u8 Intelligence; /* base Stat lv's */
    u8 Willpower;
    u8 Dexterity;
    u8 Endurance;
    u8 Strength;
    u8 Stamina;
    u8 morale;
    u8 Level;
    u8 unk0x4e;
    ItemID_ROM Weapons[3]; /* Endian swapped */
    u8 unk0x55;
    u8 unk0x56;
    ItemID_ROM spells[5]; /* endian Swapped */
    u8 MagicSchool; /* MagicSchoolEnum. Chaos=All Schools (u8: an enum would take 4 bytes) */
    u8 spell_levels[5];
    u8 unk0x67[9];
    ItemID_ROM Armor;
    u8 protection;
    ItemID_ROM sheild;
    u8 SheildSkill;
    u8 ElementResist1;
    u8 ResistAmmount1; /* 100-(25*x) */
    u8 ElementResist2;
    u8 ResistAmmount2; /* 100-(25*x) */
    u8 ritualIDs[8];
    u8 RiualLvs[4];
    u8 EXP_X75; /* x50, then 1.5 on EXP func */
    u8 LootCategory;
};
#pragma pack(pop)

struct EntityRAM { /* entity data in Ram */
    ItemID ID;
    char Name[21];
    u8 Category;
    u8 flags; /* 2 bits determined by rom0x2d */
    u8 rom0x2b;
    u8 aspect;
    u8 morale; //determines how likely enemies are to flee batte
    u8 Level;
    u8 BaseDamage; /* rom0x4d */
    u8 School;
    u8 BaseProtect; /* sheild related? */
    u8 perception; // how far it sees (for sneaking); 10 or 0 (was unk0x20)
    u8 unk0x21;
    u8 Skills[12];
    u8 weaponProf[11];
    u8 stats[7];
    ItemID weapon[3];
    ItemID spells[5];
    u8 Spell_levels[5];
    u8 unk0x55[5]; // rom0x68. Unused
    u8 unk0x5a[4]; // rom0x6d. Unused.
    ItemID Armor;
    ItemID Sheild;
    s8 sheildStat;
    u8 Resist[2];
    u8 align[3];
    float resistAmmount[2];
    u16 ritualIDs[4]; //originally starting "Rituals". unused in final game
    u8 RiualLvs[4]; //originally starting "Rituals". unused in final game
    u16 EXP;
    u8 loot_Category;
    u8 unk0x7f;
};

struct EntityExtra{
	u16 index; //+1 off from entity's usual index.
	u32 Model; //index of "borg7" file.
	u32 portrait; //index of "borg8" file.
	float hitPoint; //where the hit lands: fraction of the attack animation (see GetFloatA)
	float height; //estimated height of model at 1x scale
	float radius; //radius of collision sphere
	float scale; //scale of model
};


typedef enum CharSheetFlags {
    CHAR_TrueName=1,
    CHAR_IsHeavy=2,
    CHAR_IsSolar=4 //false for lunar aspect.
} CharSheetFlags;

class CharExp { /* data containing EXP, School, Aspect and more. */
    public:
    u8 rom0x2b; /* Ent_rom data 0x2b. seems unused */
    u8 school;
    u8 protection;
    u8 damage; //effected by equipment, unused in battle calculation?
    u32 total; /* for level up */
    u32 spending; /* for training */
    u8 flags; // true name, heavy, aspect
    void Init(ItemID id);
    u8 GetAspect();
};

#define GEARTOTAL 12
class CharGear {
    public:
    GearInstance **pItem;
    u8 usedItems;
    u8 maxItems;
    void Init(u8 slots);
    void Free();
    bool AddItem(ItemID id);
    bool HasRoom(ItemID id); // id unused (the ROM passes it)
    s32 FindFreeSlot();
    ItemID GetEquippedOfType(u8 type, s32 count);
    void RemoveItem(u8 slot);
    u16 GetSlotByID(ItemID id);
};

#define MAGIC_FXMAX 15
#define POTION_FXMAX 7
struct CharSheet { /* Skills, stats and misc of Characters */
    ItemID ID;
    char *name; /* pointer to entityDB entry */
    void* unk0x8[3]; //unused, was used for some rituals
    CharExp *EXP;
    CharStats_s *Stats; /* base and modded stats of character */
    CharSkills *Skills; /* skill and weapon levels */
    ArmorInstance **armor; //first chest, second sheild
    WeaponInstance *weapons;
    CharGear *pItemList;
    SpellBook *spellbook; /* list and count of known spells */
    void* unk0x30; //may have been for "Rituals". unused in final game
    Temp_enchant** effects;
    PotionEffect** potionEffects; //potion effects on character
    s8 spellVal;
    u8 spellSwitch;
    u8 currSpell;
    u32 unk0x40;
    struct Borg8Header *portrait;
};

class EntityDB {
    public:
    u8 total;
    u8 catSizes[7];
    u8 unk[7];
    struct EntityRAM *entities;
    void OldInit();
    void Load(u8 index, s32 *pos);
    void Init();
    void Free();
    u32 GetPortrait(ItemID id);
    u32 GetBorg7(ItemID id);
    char* GetEntityName(ItemID id);
    float GetPerception(ItemID id);
    float GetVal_21h(ItemID id);
    float GetHeight(ItemID id);
    float GetHeightMinPoint2(ItemID id);
    float GetHeightplusPoint35(ItemID id);
    u8 BattleCheck(ItemID id);
    float GetFloatA(ItemID id);
    float RetPoint4(ItemID id);
    u8 IsRightHanded(ItemID id);
    float GetCollideRadius(ItemID id);
    float GetScale(ItemID id);
};

extern EntityExtra gEntityExtras[222]; //organized alphabetically for some reason.
extern EntityDB* gEntityDB;
extern u8 entityList[221];

class CombatEntity; // forward declaration

// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct Entity {
    static u8 IsElemental(ItemID id);
    static void EquipFunc0(CharSheet *chara, EntityRAM *data);
    static void EquipFunc1(CharSheet *chara, EntityRAM *data);
    static void EquipFunc2(CharSheet *chara, EntityRAM *data);
    static void Init(CharSheet *chara, ItemID id, u8 kind);
    static void Free(CharSheet *chara);
    static u8 getHPMax(CharSheet *chara);
    static u8 getHPCurrent(CharSheet *chara); // u8 in the ROM (callers use it unmasked, signed maths)
    static float getHPPercent(CharSheet *chara);
    static bool isDead(CharSheet *chara);
    static void DecreaseHP(CharSheet *chara, u16 dmg); // u16 in the ROM (callers mask with 0xFFFF)
    static u8 hasCheatDeath(CharSheet *chara);
    static void DamageToLevel(CharSheet *ent,u16 damage,CombatEntity *cEnt); // u16 in the ROM (callers mask with 0xFFFF)
    static void addHP(CharSheet *chara, u16 heal);
    static void addStamina(CharSheet *chara, u32 pointEight); // not masked in the ROM
    static u8 ret0(CharSheet *chara, ItemID id); // id unused (the ROM passes it)
    static u8 NoSheildSkill(CharSheet *chara, ItemID id); // id unused (the ROM passes it)
    static u8 canEquipWeapon(CharSheet *chara, ItemID id);
    static u8 GearMinStatCheck(CharSheet *chara, ItemID id); // 0 ok, 1 no room, 2 INT, 3 STR
    static void EquipArmor(CharSheet *chara, u16 id, StatMod* mod);
    static u8 EquipSheild(CharSheet *chara, u16 id, StatMod* mod);
    static u8 EquipWeapon(CharSheet *chara, u16 id, StatMod* mod);
    static u32 EquipGear(CharSheet *chara, ItemID id, StatMod *mod);
    static void ApplyEquipment(CharSheet *chara, WeaponInstance *item, StatMod *mod, int withEffect);
    static void RemoveEquipment(CharSheet *chara,WeaponInstance *item,u32 withEffect); // undo ApplyEquipment (was FUN_80078874)
    static void EquipArmorOrShield(CharSheet *chara, ItemID id, StatMod *mod, u32 sheild); // not masked in the ROM
    static void RemoveArmor(CharSheet *chara);
    static void RemoveShield(CharSheet *chara);
    static void RemoveArmorOrShield(CharSheet *chara, int slot);
    static void UnequipWeapons(CharSheet *chara);
    static void UnequipGear(CharSheet *chara, u8 slot);
    static void UnequipAll(CharSheet *chara);
    static bool HasPotionEffect(CharSheet *chara, u8 id);
    static void ApplyPotionEffect(CharSheet *chara,u8 pot,u8 pow,u32 time);
    static void ReversePotionEffect(CharSheet *chara, u8 slot);
    static s32 IncPotionEffect(CharSheet *chara, u32 noCombat, u32 delta); // always 0
    static void RemovePotion(CharSheet *ent,u8 slot);
    static void StaminaPotion(CharSheet *chara);
    static u8 CanUsePotion(CharSheet *chara, u8 pot, char *errTxt);
    static bool ClearDebuffSpells(CharSheet *chara);
    static u8 UsePotion(CharSheet *chara, u8 slot, u8 pot, char *errTxt);
    static u8 HasSpellEffect(CharSheet *chara, u8 id);
    static s32 FindFreeEffect(CharSheet *chara);
    static u16 ApplySpellEffect(CharSheet *chara, u8 id, u8 Level, u32 timer, u8 pow, CombatEntity *combatTarget); // the slot, or 0xFFFF
    static void ReverseSpellEffect(CharSheet *target,u8 index,CombatEntity *combatEnt);
    static s32 IncEnchantments(CharSheet *chara, CombatEntity *cEnt, s32 delta);
    static SpellInstance* GetSpell(CharSheet *chara);
    static SpellInstance* GetSpellSafe(CharSheet *chara, u32 unk1, u32 unk2);
    static u8 GetSpellCharges(CharSheet *chara);
    static void DecSpellCharge(CharSheet *chara);
    static u8 CheckSpellWizard(CharSheet *chara, SpellInstance *spell);
    static s32 SpellStaminaSubtract(CharSheet* chara, SpellInstance *spell, u8 level); // s32: CheckSpellWizard sign-extends it; the body masks to a byte
    static u8 TestEquipStamina(CharSheet *chara, s16 stam);
    static int EquipStamina(CharSheet *chara, s16 stam, u32 pay);
    static s16 AddEquipStamina(CharSheet *chara, ItemInstance *item, s16 stam, u32 pay);
    static void CampHeal(CharSheet *chara, float healing, u32 time);
    static u8 CheckSpellTimeOfDay(CharSheet *chara, SpellInstance *spell);
    static u8 CheckSpellSpecial(CharSheet *chara, SpellInstance *spell);
    static void CheckDeathFromDoT(CharSheet *chara, u16 damage, u16 healing, CombatEntity *cEnt);
    static void IncEffects(CharSheet *Ent,CombatEntity *CEnt,u32 Delta);
    static void AddExp(CharSheet *chara, s32 x);
    static void ModExpTotal(CharSheet *chara, s32 x);
    static s16 HealByPotion(CharSheet *chara, u16 low, u16 hi);
    static void RemoveAllEffects(CharSheet *chara);
    static void ClearAllPotionEffects(CharSheet *chara);
    static u16 GetLevel(CharSheet *chara);
    static s32 GetEXPTNL(CharSheet *chara);
    static void ResetEffects(CharSheet *chara);
    static void ApplyEquipEffect(CharSheet *chara, WeaponInstance *item);
    static void Teleport(CharSheet* ch, CombatEntity *cEnt);
    static void RemovePoison(CharSheet *charSheet,CombatEntity *ent,u8 pow);
    static void WraithTouch(CharSheet *chara, CombatEntity* cEnt, u8 num, u8 slot);
    static void DarknessLightMagic(CharSheet *chara, u8 spell);
    static u8 DispelMagic(CharSheet *chara, CombatEntity* cEnt, u8 spell, u8 pow);
    static void DoubleTap(CharSheet *chara);
    static u8 HealHandsCheck(CharSheet *chara);
    static u8 HealHerbsCheck(CharSheet *chara);
    static u8 TroubadorCheck(CharSheet *chara);
    static ItemInstance* HasItemEquipped(CharSheet *chara, ItemID id);
    static void AllocEnchant(CharSheet *chara, u8 spell, u8 level, u8 varA, u32 timer, s32 asBuff);
    static void EffectModStats(CharSheet *chara, u8 stat, s8 amount);
    static void RemoveStatBuff(CharSheet *chara, u8 stat, s8 amount);
    static void ClearSpellEffect(CharSheet *chara, u8 index, CombatEntity *cEnt);
    static u8 IsDebuffSpell(CharSheet* c,Temp_enchant* spell);
    static u8 GetShieldDefence(CharSheet *chara, ItemID id);
    static int GetArmorProtect(CharSheet *chara, ItemID id);
};
extern char** Spell_error_labels;
extern u32 EXP_TNL[];
u8 print_element_resist(ElemResist *resist,char *text,char *line,u8 length);
void senseAura(CombatEntity *target,u8 level);

Color32 getHPColor(CharSheet* ent); // returns the colour (ROM: struct return, not a pointer argument)
struct PlaneObj;
void SetPlaneColor(PlaneObj *plane,u8 r,u8 g,u8 b,u8 a); // unused: set all 4 vertex colours