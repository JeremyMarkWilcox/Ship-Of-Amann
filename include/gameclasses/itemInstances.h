// Item instances: one weapon, armor or spell a character carries, with its enchantments.
// Code: src/gameclasses/ItemInstance.cpp, src/gameclasses/Item.cpp, src/gameclasses/TempWeapon.cpp, src/gameclasses/StatMod.cpp, src/gameclasses/TempArmor.cpp

#pragma once

#include "gameclasses/itemID.h"

// Forward declarations: these types are used below before their definitions.
struct SpellCharges;
//for use in the "generic/" scripts

struct Temp_enchant {
    u8 index;
    u8 lv;
    u8 school;
    s8 varA;   /* s8: compared with -1 */
    u32 varB;
    u32 timer;
    u32 unkc; /* unused by the ROM; PORT (U5): the stat change a drain really made (see applied) */
    u32 unk10; /* unused by the ROM; PORT (U5): 1 when unkc holds it */
    u32 SpellVisualIndex;
};

struct ElemResist { /* resistance and element when loaded into temp item */
    u8 element;
    float percent;
};

struct StatMod {
    u8 stat;   /* u8: read with lbu */
    s8 mod;
};
void SetStatMod(StatMod *statMod, u8 stat, s8 mod);

class ItemInstance {
    public:
    ItemID id;
    u16 unk0x2;
    char *name;
    u8 aspect;
    u8 unk0x9;
    u16 price;
    StatMod *statMod;
    SpellCharges *spellCharge;
    void InitItem(ItemID id);
    void RemoveStatSpell();
    void InitArmor(ItemID id);
    void InitWeapon(ItemID id);
    void InitPotion(ItemID id);
    void InitGear(ItemID id);
    u16 GetPrice();
    void SetMagicCharges(s8 charges);
};

struct WeaponInstance {
    ItemInstance base;
    char unk14;
    char unk15;
    u8 unk16;
    u8 reqStr;
    StatMod *SkillMod;
    Temp_enchant *enchantment;
    ElemResist *resist;
    u8 weaponType;
    u8 hit;
    u8 damage;
    u8 range;
    u8 animation;
    u8 element;
    u8 unk0x2a;
    u8 unk0x2b;
};
struct SpellInstance{
    ItemInstance base;
    u8 level;
    u8 school;
    u8 damage;
    u8 stamina;
    u8 cast;
    u8 target;
    u8 wizard;
    u8 special;
    u8 range;
    u8 cost;
    u16 expMod;
    u8 aspect_flag;
};

struct SpellCharges {
    SpellInstance *Spell;
    u8 Charges;
};

struct ArmorInstance {
    ItemInstance base;
    u8 unk14;
    u8 unk15;
    u8 unk0x16;
    u8 rom0x1d;
    StatMod* skillmod;
    Temp_enchant *enchantment;
    ElemResist *resist;
    u8 DEF;
    u8 Protect;
    s8 dex;   /* s8: read with lb */
    u8 stealth;
};

struct GearInstance {
    ItemInstance base;
    u8 damage;
    u8 Protection;
    u8 STR;
    u8 INT;
    StatMod* skillMod;
    Temp_enchant *enchantment;
    ElemResist *resist;
};

union EquipInstance {
    WeaponInstance W;
    GearInstance G;
    ItemInstance P;
    ArmorInstance A;
    SpellInstance S;
};

void make_temp_item(GearInstance *item,ItemID id);
void clear_weapon_effects(WeaponInstance *item);
void make_temp_armor_2(ArmorInstance *armor);
void make_temp_weapon_2(WeaponInstance *weapon);
void make_GearInstance_2(GearInstance *gear);
void pass_to_make_temp_potion(ItemInstance *item);

void make_temp_armor_3(ArmorInstance *armor, ItemID id);
void ArmorInstance_ClearEffect(ArmorInstance *armor);

void createTempWeapon(WeaponInstance *w,ItemID id);
void passto_clear_weapon_effects(WeaponInstance *w);
bool isBreathSpitOrSpikes(WeaponInstance *w);
