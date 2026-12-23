// =============================================================================
// Game classes: characters (Entity)
//
// A CharSheet is one character, party member or monster: its stats, skills,
// experience, equipment, spell book, and the spell and potion effects on it.
// The functions here make and free a character from the entity database,
// work out hit points (Endurance + Stamina + Level points), take damage and
// heal, equip and remove gear, drink potions, put spells on and take them
// off (buffs, debuffs, control spells, dispels), and give experience.
// (The original file name was ../gameclasses/entity.cpp.)
//
// Used by: party, combat, camp, menus, save games.
//
// ROM: 0x6EC40-0x732C0 (Rev 1); yaml name "gameclasses/entity"
// BUILD: gameclasses/entity 6ec40
//
// All 93 functions match in C++.
// =============================================================================

#define FILENAME "../gameclasses/entity.cpp"

#include "globals.h"
#include "port/tools.h"   // PORT (stage T9): god mode
#include "gameclasses/entity.h"
#include "gameclasses/party.h"
#include "data/weapondb.h"
#include "data/armordb.h"
#include "data/itemDB.h"
#include "combat/CombatStruct.h"
#include "ui/widgets/textPopup.h"
#include "game/eventFlag.h"
#include "port/enhance.h"   // PORT (Q22): the Sapphire Gem

// Experience needed for each level (level 40 is the last).
extern u32 EXP_TNL[];

#define MAX_LEVEL 40

// Is `id` a real item? (The game compares IDs as signed 16-bit numbers with -1.)
#define IS_ID(id) ((s16)(id) != Item_NONE)

// The full item ID of an entity or weapon (the type is added in the high byte).
#define ENTITY_ID(name) (entityList[EntInd_##name] + (DB_ENTITY << 8))
#define WEAPON_ID(name) (weaponList[WeaponInd_##name] + (DB_WEAPON << 8))

// Helpers defined further down (in ROM order) but used before.
s8 LimitStatAdd(CharSheet* chara, u8 stat, s8 mod);
s8 LimitStatSub(CharSheet* chara, u8 stat, s8 mod);
u8 ret1_800791c8(CharSheet* chara, u8 id, u8 level, u8 pow);

// Is `id` one of the elementals (or the Firelord)?
u8 Entity::IsElemental(ItemID id) {
    if (ITEMIDTYPE(id) != DB_ENTITY) return false;
    u8 index = GETINDEX(id);
    if (index != EntInd_AirElemental && index != EntInd_EarthElemental && index != EntInd_FireElemental &&
        index != EntInd_WaterElemental)
        return index == EntInd_Firelord;
    return true;
}

typedef void (*CharINIT)(CharSheet*, EntityRAM*);

// Finish making a party member: portrait, potion slots, experience for its
// level, and its weapons (the first one equipped, the others to the party).
void Entity::EquipFunc0(CharSheet* chara, EntityRAM* data) {
    chara->portrait = loadBorg8(gEntityDB->GetPortrait(chara->ID));
    ALLOCS(chara->potionEffects, sizeof(PotionEffect*) * POTION_FXMAX, 193);
    N64memset(chara->potionEffects, 0, sizeof(PotionEffect*) * POTION_FXMAX);
    chara->EXP->total = EXP_TNL[CharStats::getBase(chara->Stats, STAT_LV)];
    chara->weapons = NULL;
    if (IS_ID(data->weapon[0])) EquipWeapon(chara, data->weapon[0], 0);
    if (IS_ID(data->weapon[1])) {
        if (chara->weapons == NULL) EquipWeapon(chara, data->weapon[1], 0);
        else PARTY->Inventory->AddItem(data->weapon[1], 1);
    }
    if (IS_ID(data->weapon[2])) {
        if (chara->weapons == NULL) EquipWeapon(chara, data->weapon[2], 0);
        else PARTY->Inventory->AddItem(data->weapon[2], 1);
    }
}

// Finish making a combat character: potion slots and one weapon.
void Entity::EquipFunc1(CharSheet* chara, EntityRAM* data) {
    ALLOCS(chara->potionEffects, sizeof(PotionEffect*) * POTION_FXMAX, 216);
    N64memset(chara->potionEffects, 0, sizeof(PotionEffect*) * POTION_FXMAX);
    chara->weapons = NULL;
    if (IS_ID(data->weapon[2])) EquipWeapon(chara, data->weapon[2], 0);
    if (IS_ID(data->weapon[0]) && chara->weapons == NULL) EquipWeapon(chara, data->weapon[0], 0);
}

// Finish making a character that only needs a weapon (the first it can use).
void Entity::EquipFunc2(CharSheet* chara, EntityRAM* data) {
    chara->weapons = NULL;
    if (IS_ID(data->weapon[0])) EquipWeapon(chara, data->weapon[0], 0);
    if (IS_ID(data->weapon[1])) {
        if (chara->weapons == NULL) EquipWeapon(chara, data->weapon[1], 0);
    }
    if (IS_ID(data->weapon[2]) && chara->weapons == NULL) EquipWeapon(chara, data->weapon[2], 0);
}

// Make character `id` from the entity database. `kind` picks how it is
// finished (0 party member, 1 combat, 3 weapon only).
void Entity::Init(CharSheet* chara, ItemID id, u8 kind) {
    CLEAR(chara);
    u8 index = GETINDEX(id);
    chara->ID = id;
    EntityRAM* data = &gEntityDB->entities[index];
    strlen(data->Name);
    chara->name = data->Name;
    ALLOC(chara->Stats, 257);
    CharStats::Init(chara->Stats, chara->ID);
    ALLOC(chara->EXP, 260);
    chara->EXP->Init(chara->ID);
    ALLOC(chara->Skills, 263);
    chara->Skills->Init(chara->ID);
    ALLOCS(chara->armor, 2 * sizeof(ArmorInstance*), 266);
    chara->armor[0] = NULL;
    chara->armor[1] = NULL;
    if (IS_ID(data->Armor)) EquipArmor(chara, data->Armor, 0);
    if (IS_ID(data->Sheild)) EquipSheild(chara, data->Sheild, NULL);
    ALLOC(chara->pItemList, 273);
    chara->pItemList->Init(GEARTOTAL);
    ALLOC(chara->spellbook, 276);
    chara->spellbook->Reset(5);
    for (u8 i = 0; i < 5; i++) {
        if (IS_ID(data->spells[i])) {
            ALLOCL(chara->spellbook->spells[i], 282);
            TempSpell::Init(chara->spellbook->spells[i], data->spells[i], data->Spell_levels[i]);
            chara->spellbook->count++;
        }
    }
    ALLOCS(chara->effects, sizeof(Temp_enchant*) * MAGIC_FXMAX, 287);
    N64memset(chara->effects, 0, sizeof(Temp_enchant*) * MAGIC_FXMAX);
    CharINIT finish[] = {EquipFunc0, EquipFunc1, NULL, EquipFunc2};
    STACK_PAD(finish);
    (*finish[kind])(chara, data);
    chara->spellSwitch = 0;
    chara->spellVal = -1;
}

// Free a character and everything it owns.
void Entity::Free(CharSheet* chara) {
    FREEPTR(chara->EXP, 322);
    if (chara->armor) {
        if (chara->armor[0]) {
            ArmorInstance_ClearEffect(chara->armor[0]);
            FREE(chara->armor[0], 331);
        }
        if (chara->armor[1]) {
            ArmorInstance_ClearEffect(chara->armor[1]);
            FREE(chara->armor[1], 338);
        }
        FREE(chara->armor, 342);
    }
    if (chara->weapons) {
        passto_clear_weapon_effects(chara->weapons);
        FREE(chara->weapons, 349);
    }
    if (chara->pItemList) {
        chara->pItemList->Free();
        FREE(chara->pItemList, 356);
    }
    if (chara->spellbook) {
        chara->spellbook->Clear();
        FREE(chara->spellbook, 363);
    }
    if (chara->effects) {
        RemoveAllEffects(chara);
        FREE(chara->effects, 371);
    }
    if (chara->potionEffects) {
        ClearAllPotionEffects(chara);
        FREE(chara->potionEffects, 379);
    }
    if (chara->portrait) {
        FREEQB8(chara->portrait);
        chara->portrait = NULL;
    }
    FREEPTR(chara->Stats, 392);
    FREEPTR(chara->Skills, 398);
}

// Maximum hit points: base Endurance + Stamina + Level.
u8 Entity::getHPMax(CharSheet* chara) {
    if (!chara->Stats) return 0;
    return CharStats::getBase(chara->Stats, STAT_END) + CharStats::getBase(chara->Stats, STAT_STAM) +
           CharStats::getBase(chara->Stats, STAT_LV);
}

// Current hit points: the used values of the same three stats (at most the maximum).
u8 Entity::getHPCurrent(CharSheet* chara) {
    if (!chara->Stats) return 0;
    u8 hp = CharStats::getModded(chara->Stats, STAT_END) + CharStats::getModded(chara->Stats, STAT_STAM) +
            CharStats::getModded(chara->Stats, STAT_LV);
    u8 max = getHPMax(chara);
    if (max < hp) hp = max;
    return hp;
}

// Current hit points as a part of the maximum (at most 1).
float Entity::getHPPercent(CharSheet* chara) {
    return (float)getHPCurrent(chara) / (float)getHPMax(chara) < 1.0f ?
               (float)getHPCurrent(chara) / (float)getHPMax(chara) : 1.0f;
}

// Is the character out of hit points?
bool Entity::isDead(CharSheet* chara) {
    if (!chara->Stats) return false;
    return !getHPCurrent(chara);
}

// Take `dmg` damage from Stamina first, then from Endurance.
void Entity::DecreaseHP(CharSheet* chara, u16 amount) {
    if (Port_ToolsGodProtects(chara)) return;   // PORT (stage T9): god mode: a party member takes no damage
    s16 dmg = amount;
    if (dmg <= CharStats::getModded(chara->Stats, STAT_STAM)) CharStats::addModdedHealth(chara->Stats, STAT_STAM, -dmg);
    else {
        dmg -= CharStats::getModded(chara->Stats, STAT_STAM);
        CharStats::addModdedHealth(chara->Stats, STAT_STAM, -CharStats::getModded(chara->Stats, STAT_STAM));
        if (dmg < 1) return;
        if (dmg <= CharStats::getModded(chara->Stats, STAT_END)) CharStats::addModdedHealth(chara->Stats, STAT_END, -dmg);
        else CharStats::addModdedHealth(chara->Stats, STAT_END, -CharStats::getModded(chara->Stats, STAT_END));
    }
}

// Does the character have Cheat Death on it?
u8 Entity::hasCheatDeath(CharSheet* chara) {
    for (u32 i = 0; i < MAGIC_FXMAX; i++) {
        if (chara->effects[i] && chara->effects[i]->index == SpellInd_CheatDeath) return true;
    }
    return false;
}

// Take `dmg` damage, from the Level points first. When the character dies,
// Cheat Death saves it once; otherwise its effects are cleared.
void Entity::DamageToLevel(CharSheet* chara, u16 amount, CombatEntity* cEnt) {
    if (Port_ToolsGodProtects(chara)) return;   // PORT (stage T9): god mode
    s16 dmg = amount;
    if (cEnt && cEnt->Flag2()) cEnt->TroubadourEnd();
    if (dmg <= CharStats::getModded(chara->Stats, STAT_LV)) CharStats::addModdedHealth(chara->Stats, STAT_LV, -dmg);
    else {
        dmg -= CharStats::getModded(chara->Stats, STAT_LV);
        CharStats::addModdedHealth(chara->Stats, STAT_LV, -CharStats::getModded(chara->Stats, STAT_LV));
        DecreaseHP(chara, dmg);
        if (isDead(chara)) {
            for (u32 i = 0; i < MAGIC_FXMAX; i++) {
                if (chara->effects[i] && chara->effects[i]->index == SpellInd_CheatDeath) {
                    addHP(chara, chara->effects[i]->varA * 2);
                    ClearSpellEffect(chara, i, cEnt);
                    return;
                }
            }
            if (Port_EnhanceLifeCrystal(chara)) return;   // PORT (Q22): a Sapphire Gem saves them (after Cheat Death)
            if (cEnt) cEnt->ClearSpellEffects();
            ClearAllPotionEffects(chara);
            if (!isDead(chara)) DoubleTap(chara);
        }
    }
}

// Heal `amount` hit points: Endurance first, then Stamina, then Level points.
void Entity::addHP(CharSheet* chara, u16 heal) {
    u8 need;   // what the stat is missing
    if (CharStats::getModded(chara->Stats, STAT_END) < CharStats::getBase(chara->Stats, STAT_END)) {
        need = CharStats::getBase(chara->Stats, STAT_END) - CharStats::getModded(chara->Stats, STAT_END);
        if (need <= heal) {
            CharStats::addModdedHealth(chara->Stats, STAT_END, need);
            heal -= need;
        } else {
            CharStats::addModdedHealth(chara->Stats, STAT_END, (s8)heal);
            heal = 0;
        }
    }
    if (heal == 0) return;
    if (CharStats::getModded(chara->Stats, STAT_STAM) < CharStats::getBase(chara->Stats, STAT_STAM)) {
        need = CharStats::getBase(chara->Stats, STAT_STAM) - CharStats::getModded(chara->Stats, STAT_STAM);
        if (need <= heal) {
            CharStats::addModdedHealth(chara->Stats, STAT_STAM, need);
            heal -= need;
        } else {
            CharStats::addModdedHealth(chara->Stats, STAT_STAM, (s8)heal);
            heal = 0;
        }
    }
    if (heal == 0) return;
    if (CharStats::getModded(chara->Stats, STAT_LV) < CharStats::getBase(chara->Stats, STAT_LV)) {
        need = CharStats::getBase(chara->Stats, STAT_LV) - CharStats::getModded(chara->Stats, STAT_LV);
        if (need <= heal) {
            CharStats::addModdedHealth(chara->Stats, STAT_LV, need);
            heal -= need;
        } else {
            CharStats::addModdedHealth(chara->Stats, STAT_LV, (s8)heal);
            heal = 0;
        }
    }
}

// Rest the character's Stamina back to its base (or to 80% of it).
void Entity::addStamina(CharSheet* chara, u32 pointEight) {
    s8 mod;
    if (pointEight)
        mod = (s32)(CharStats::getBase(chara->Stats, STAT_STAM) * 0.8f) - CharStats::getModded(chara->Stats, STAT_STAM);
    else mod = CharStats::getBase(chara->Stats, STAT_STAM) - CharStats::getModded(chara->Stats, STAT_STAM);
    if (mod > 0) CharStats::addModdedHealth(chara->Stats, STAT_STAM, mod);
}

// Can't the character wear armor? (Always false.)
u8 Entity::ret0(CharSheet* chara, ItemID id) { return 0; }

// Has the character no shield skill?
u8 Entity::NoSheildSkill(CharSheet* chara, ItemID id) { return chara->Skills->getModdedSheild() == 0; }

// Can the character use weapon `id`? 0 yes, 1 no skill (or Niesen's staff
// only), 3 too weak.
u8 Entity::canEquipWeapon(CharSheet* chara, ItemID id) {
    WeaponRam* weapon = &gWeaponsDB->weapons[GETINDEX(id)];
    if (CharStats::getTrained(chara->Stats, STAT_STR) < weapon->ReqSTR) return 3;   // PORT (K6, E07): the trained value, not a buffed one
    if (!chara->Skills->getModdedWeapon(weapon->wepClass)) return 1;
    if (chara->ID == ENTITY_ID(Niesen) && id != WEAPON_ID(ArchmageStaff)) return 1;   // Niesen: only her staff
    return 0;
}

// Can the character wear gear `id`? 0 yes, 1 no room, 2 not clever enough, 3 too weak.
u8 Entity::GearMinStatCheck(CharSheet* chara, ItemID id) {
    if (!chara->pItemList->HasRoom(id)) return 1;
    Gear_RAM* gear = &gItemDBp->Gear[search_item_array(id)];
    if (CharStats::getTrained(chara->Stats, STAT_STR) < gear->STR) return 3;   // PORT (K6, E07): the trained values
    if (CharStats::getTrained(chara->Stats, STAT_INT) < gear->INT) return 2;
    return 0;
}

// Put on body armor `id` (with stat change `mod`, if any).
void Entity::EquipArmor(CharSheet* chara, u16 id, StatMod* mod) {
    EquipArmorOrShield(chara, id, mod, false);
}

// Put on shield `id`; returns true (and does nothing) without shield skill.
u8 Entity::EquipSheild(CharSheet* chara, u16 id, StatMod* mod) {
    u8 noSkill = NoSheildSkill(chara, id);
    if (noSkill) return noSkill;
    EquipArmorOrShield(chara, id, mod, true);
    return false;
}

// Take weapon `id` in hand; returns canEquipWeapon's answer.
u8 Entity::EquipWeapon(CharSheet* chara, u16 id, StatMod* mod) {
    u8 result = canEquipWeapon(chara, id);
    if (result) return result;
    ALLOC(chara->weapons, 887);
    createTempWeapon(chara->weapons, id);
    ApplyEquipment(chara, chara->weapons, mod, 0);
    return 0;
}

// Put on gear `id`; returns GearMinStatCheck's answer.
u32 Entity::EquipGear(CharSheet* chara, ItemID id, StatMod* mod) {
    u32 result = GearMinStatCheck(chara, id);
    if (result) return result;
    chara->pItemList->AddItem(id);
    CharGear* list = chara->pItemList;
    GearInstance* gear = list->pItem[list->GetSlotByID(id)];
    ApplyEquipment(chara, (WeaponInstance*)gear, mod, 1);
    chara->EXP->protection += gear->Protection;
    chara->EXP->damage += gear->damage;
    return 0;
}

// PORT FIX: the current Endurance not above its maximum (but 1 at least): a drain that ends after another change was
// held at 1 gives back more than there is room for.
static void HoldEndurance(CharStats_s* stats) {
    s32 most = (s8)stats->magicMod[STAT_END] > 1 ? (s8)stats->magicMod[STAT_END] : 1;
    if (stats->Modded[STAT_END] > most) CharStats::addModdedHealth(stats, STAT_END, most - stats->Modded[STAT_END]);
}

// Apply the skill and stat changes of an item being equipped (and its spell, if `withEffect`).
void Entity::ApplyEquipment(CharSheet* chara, WeaponInstance* item, StatMod* mod, int withEffect) {
    StatMod* skill = item->SkillMod;
    if (skill && chara->Skills->capSkillBaseMax(skill->stat)) chara->Skills->ModdedSkillAdd(skill->stat, skill->mod);
    if (mod == NULL) mod = item->base.statMod;
    else {
        if (item->base.statMod) FREE(item->base.statMod, 950);
        item->base.statMod = mod;
    }
    if (mod && mod->stat != STAT_STAM) {
        s8 amount = LimitStatAdd(chara, mod->stat, mod->mod);
        if (mod->stat != STAT_END) CharStats::AddModded(chara->Stats, mod->stat, amount);
        else {
            // PORT (U13, sweep 3 B-04): the maximum takes the item's whole amount; only the current value is held
            // at 1 or more. The ROM limited both, so on and off didn't cancel while wounded (max HP crept up).
            CharStats::AddModdedMagic(chara->Stats, STAT_END, amount);
            chara->Stats->magicMod[STAT_END] += mod->mod - amount;
            chara->Stats->health[STAT_END] += amount - mod->mod;   // PORT FIX: what 1 or more let him keep, the save keeps too
        }
    }
    chara->spellSwitch = 0;
    if (withEffect) ApplyEquipEffect(chara, item);
}

// Put on armor (`shield` false) or a shield (true).
void Entity::EquipArmorOrShield(CharSheet* chara, ItemID id, StatMod* mod, u32 shield) {
    ALLOCL(chara->armor[shield], 991);
    make_temp_armor_3(chara->armor[shield], id);
    ApplyEquipment(chara, (WeaponInstance*)chara->armor[shield], mod, true);
    CharStats::AddModded(chara->Stats, STAT_DEX, chara->armor[shield]->dex);
    chara->Skills->ModdedSkillAdd(SKILL_Stealth, chara->armor[shield]->stealth);
}

// Take off the body armor.
void Entity::RemoveArmor(CharSheet* chara) { RemoveArmorOrShield(chara, 0); }

// Take off the shield.
void Entity::RemoveShield(CharSheet* chara) { RemoveArmorOrShield(chara, 1); }

// Take off armor slot `slot` (0 armor, 1 shield).
void Entity::RemoveArmorOrShield(CharSheet* chara, int slot) {
    if (chara->armor[slot]) {
        RemoveEquipment(chara, (WeaponInstance*)chara->armor[slot], true);
        CharStats::SubModded(chara->Stats, STAT_DEX, chara->armor[slot]->dex);
        chara->Skills->ModdedSkillAdd(SKILL_Stealth, -chara->armor[slot]->stealth);
        ArmorInstance_ClearEffect(chara->armor[slot]);
        FREE(chara->armor[slot], 1053);
    }
}

// Put the weapon away.
void Entity::UnequipWeapons(CharSheet* chara) {
    if (chara->weapons) {
        RemoveEquipment(chara, chara->weapons, false);
        passto_clear_weapon_effects(chara->weapons);
        FREE(chara->weapons, 1070);
    }
}

// Take off gear slot `slot`.
void Entity::UnequipGear(CharSheet* chara, u8 slot) {
    GearInstance* gear = chara->pItemList->pItem[slot];
    if (gear) {
        RemoveEquipment(chara, (WeaponInstance*)gear, true);
        chara->EXP->protection -= gear->Protection;
        chara->EXP->damage -= gear->damage;
        chara->pItemList->RemoveItem(slot);
    }
}

// PORT FIX: does another piece he wears keep the lasting spell of `item` on him (two Rings of Healing)? Taking one off
// ended the other's too, until the next battle or load.
static bool WearsSpellTwice(CharSheet* chara, WeaponInstance* item) {
    auto same = [&](void* worn) {
        WeaponInstance* w = (WeaponInstance*)worn;
        return w && w != item && w->enchantment && w->enchantment->index == item->enchantment->index && w->enchantment->timer == -1;
    };
    for (u32 i = 0; i < 2; i++) if (same(chara->armor[i])) return true;
    for (u32 i = 0; i < chara->pItemList->maxItems; i++) if (same(chara->pItemList->pItem[i])) return true;
    return false;
}

// Undo the skill and stat changes of an item being taken off (and end its
// spell, if `withEffect`).
void Entity::RemoveEquipment(CharSheet* chara, WeaponInstance* item, u32 withEffect) {
    if (item->SkillMod) {
        StatMod* skill = item->SkillMod;
        if (chara->Skills->capSkillBaseMax(skill->stat)) chara->Skills->ModdedSkillAdd(skill->stat, -skill->mod);
    }
    StatMod* mod = item->base.statMod;
    if (mod) {
        if (mod->stat != STAT_STAM) {
            s8 amount = LimitStatSub(chara, mod->stat, mod->mod);
            if (mod->stat != STAT_END) CharStats::SubModded(chara->Stats, mod->stat, amount);
            else {
                // PORT (U13, B-04): the maximum gives back the item's whole amount (see ApplyEquipment)
                CharStats::SubModdedMagic(chara->Stats, STAT_END, amount);
                chara->Stats->magicMod[STAT_END] -= mod->mod - amount;
                chara->Stats->health[STAT_END] += mod->mod - amount;   // PORT FIX: as above
                HoldEndurance(chara->Stats);
            }
        }
    }
    chara->spellSwitch = 0;
    if (withEffect) {
        Temp_enchant* ench = item->enchantment;
        if (ench && !WearsSpellTwice(chara, item)) {
            for (u32 i = 0; i < MAGIC_FXMAX; i++) {
                Temp_enchant* effect = chara->effects[i];
                if (effect && effect->index == ench->index && effect->timer == -1) {
                    ClearSpellEffect(chara, i, NULL);
                    return;
                }
            }
        }
    }
}

// Take everything off.
void Entity::UnequipAll(CharSheet* chara) {
    UnequipWeapons(chara);
    RemoveShield(chara);
    RemoveArmor(chara);
    // PORT (K10): every slot (the ROM looped to usedItems, which each unequip lowers: every second piece stayed on)
    for (u32 i = 0; i < chara->pItemList->maxItems; i++) UnequipGear(chara, i);
}

// Does potion `id` work on the character right now?
bool Entity::HasPotionEffect(CharSheet* chara, u8 id) {
    for (u8 i = 0; i < POTION_FXMAX; i++) {
        if (chara->potionEffects[i] && chara->potionEffects[i]->ID == id) return true;
    }
    return false;
}

// Start potion `pot` on the character (strength `pow`, for `time` ticks).
void Entity::ApplyPotionEffect(CharSheet* chara, u8 pot, u8 pow, u32 time) {
    for (u32 slot = 0; slot < POTION_FXMAX; slot++) {
        if (chara->potionEffects[slot] == NULL) {
            ALLOCL(chara->potionEffects[slot], 1185);
            chara->potionEffects[slot]->Init(pot, pow, time);
            switch (pot) {
                case POTION_STRENGTH: EffectModStats(chara, STAT_STR, 10); break;
                case POTION_DEXTERITY: EffectModStats(chara, STAT_DEX, 10); break;
                case POTION_CLARITY: chara->Skills->ModdedSkillAdd(SKILL_Loremaster, 3); break;
                case POTION_CHARISMA: chara->Skills->ModdedSkillAdd(SKILL_Diplomat, 3); break;
                case POTION_STEALTH: chara->Skills->ModdedSkillAdd(SKILL_Stealth, 3); break;
            }
            return;
        }
    }
}

// Undo the effect of the potion in slot `slot`.
void Entity::ReversePotionEffect(CharSheet* chara, u8 slot) {
    if (!chara->potionEffects[slot]) return;
    switch (chara->potionEffects[slot]->ID) {
        case POTION_STRENGTH: RemoveStatBuff(chara, STAT_STR, 10); break;
        case POTION_DEXTERITY: RemoveStatBuff(chara, STAT_DEX, 10); break;
        case POTION_CLARITY: chara->Skills->ModdedSkillAdd(SKILL_Loremaster, -3); break;
        case POTION_CHARISMA: chara->Skills->ModdedSkillAdd(SKILL_Diplomat, -3); break;
        case POTION_STEALTH: chara->Skills->ModdedSkillAdd(SKILL_Stealth, -3); break;
    }
}

// Count the potion timers down; remove the potions that ran out.
s32 Entity::IncPotionEffect(CharSheet* chara, u32 noCombat, u32 delta) {
    if (isDead(chara)) return false;
    for (u32 i = 0; i < POTION_FXMAX; i++) {
        PotionEffect* potion = chara->potionEffects[i];
        if (potion && potion->DecTimer(noCombat ? TerrainPointer->daySpeed : 0, delta)) RemovePotion(chara, i);
    }
    return false;
}

// End the potion in slot `slot`.
void Entity::RemovePotion(CharSheet* chara, u8 slot) {
    if (chara->potionEffects[slot]) {
        ReversePotionEffect(chara, slot);
        chara->potionEffects[slot]->RemoveSpellVisual();
        FREE(chara->potionEffects[slot], 1291);
    }
}

// The stamina potion: end Exhaustion and rest the Stamina.
void Entity::StaminaPotion(CharSheet* chara) {
    for (u32 i = 0; i < MAGIC_FXMAX; i++) {
        if (chara->effects[i] && chara->effects[i]->index == SpellInd_Exhaustion) ClearSpellEffect(chara, i, NULL);
    }
    addStamina(chara, false);
}

#define CANT_USE_POTION "That potion cannot be used right now."

// Would potion `pot` do anything for the character? If not, `errTxt` (if
// given) gets a message.
u8 Entity::CanUsePotion(CharSheet* chara, u8 pot, char* errTxt) {
    switch (pot) {
        case POTION_HEALING:
        case POTION_CURING:
            if (errTxt) N64strcpy(errTxt, CANT_USE_POTION);
            return getHPCurrent(chara) != getHPMax(chara);
        case POTION_STAMINA:
            for (u32 i = 0; i < MAGIC_FXMAX; i++) {
                if (chara->effects[i] && chara->effects[i]->index == SpellInd_Exhaustion) return true;
            }
            if (errTxt) N64strcpy(errTxt, CANT_USE_POTION);
            return CharStats::getBase(chara->Stats, STAT_STAM) > CharStats::getModded(chara->Stats, STAT_STAM);
        case POTION_ANTIDOTE:
            for (u32 i = 0; i < MAGIC_FXMAX; i++) {
                if (chara->effects[i] && chara->effects[i]->index == SpellInd_Poison) return true;
            }
            if (errTxt) N64strcpy(errTxt, CANT_USE_POTION);
            return false;
        case POTION_RESTORE:
            for (u32 i = 0; i < MAGIC_FXMAX; i++) {
                if (IsDebuffSpell(chara, chara->effects[i])) return true;
            }
            if (errTxt) N64strcpy(errTxt, CANT_USE_POTION);
            return false;
        case POTION_STRENGTH:
        case POTION_DEXTERITY:
        case POTION_CLARITY:
        case POTION_CHARISMA:
        case POTION_DEFENCE:
        case POTION_STEALTH:
            if (errTxt) N64strcpy(errTxt, CANT_USE_POTION);
            return !HasPotionEffect(chara, pot);
        default:
            if (errTxt) N64strcpy(errTxt, "That potion cannot be used in Trek mode.");
            return false;
    }
}

// End every debuff spell on the character; true if there was one.
bool Entity::ClearDebuffSpells(CharSheet* chara) {
    bool cleared = false;
    for (u32 i = 0; i < MAGIC_FXMAX; i++) {
        if (IsDebuffSpell(chara, chara->effects[i])) {
            ClearSpellEffect(chara, i, NULL);
            cleared = true;
        }
    }
    return cleared;
}

// Drink potion `pot` (from inventory slot `slot`).
u8 Entity::UsePotion(CharSheet* chara, u8 slot, u8 pot, char* errTxt) {
    if (!CanUsePotion(chara, pot, errTxt)) return false;
    switch (pot) {
        case POTION_HEALING: HealByPotion(chara, 15, 25); break;
        case POTION_STAMINA: StaminaPotion(chara); break;
        case POTION_CURING: HealByPotion(chara, 40, 60); break;
        case POTION_ANTIDOTE: ApplySpellEffect(chara, SpellInd_RemovePoison, 0, 0, 0xFF, 0); break;
        case POTION_RESTORE: ClearDebuffSpells(chara); break;
        case POTION_STRENGTH:
        case POTION_DEXTERITY:
        case POTION_JUMPING:
        case POTION_CLARITY:
        case POTION_CHARISMA:
        case POTION_DEFENCE:
        case POTION_STEALTH: ApplyPotionEffect(chara, pot, 0, HOURS(3)); break;
    }
    PARTY->Inventory->IncItemQuantity(slot, -1);
    return true;
}

// Is spell `id` on the character?
u8 Entity::HasSpellEffect(CharSheet* chara, u8 id) {
    for (u32 i = 0; i < MAGIC_FXMAX; i++) {
        if (chara->effects[i] && chara->effects[i]->index == id) return true;
    }
    return false;
}

// Does a control spell work on the character? (Always yes: the check was taken out.)
u8 ret1_800791c8(CharSheet* chara, u8 id, u8 level, u8 pow) { return true; }

// Append an "Immune/Resistant/Vulnerable to <element>" line to `text`.
u8 print_element_resist(ElemResist* resist, char* text, char* line, u8 length) {
    if (!resist->element) return length;
    const char* format = "Immune to %s";   // PORT: const (points at literals)
    if (0.0f < resist->percent) format = "Resistant to %s";
    // PORT (sweep 2, S2-01): damage is multiplied by the value, so above 1 is a weakness; the ROM said "Vulnerable"
    // only from 2 and "Resistant" for 1.25 and 1.5 (Trolls to fire, Skeletons to smashing)
    if (1.0f < resist->percent) format = "Vulnerable to %s";
    sprintf(line, format, element_labels[resist->element]);
    return AppendText(text, line, length);
}

// The Sense Aura spell: show what the caster learns about `target`.
void senseAura(CombatEntity* target, u8 level) {
    char text[832];
    char line[64];
    CharSheet* chara = target->charSheetP;
    sprintf(text, "%s\n", chara->name);
    u8 length = strlen(text);
    if (level != 0) {
        N64strcpy(line, "Follower");
        if (target->index == gCombatP->leaderIndex && !gCombatP->leaderDead) N64strcpy(line, "Leader");
        length = AppendText(text, line, length);
    }
    if (level > 2) {
        sprintf(line, "%d Total Hitpoints", Entity::getHPMax(chara));
        length = AppendText(text, line, length);
    }
    if (level > 4) {
        sprintf(line, "Level %u", CharStats::getBase(chara->Stats, STAT_LV));
        length = AppendText(text, line, length);
    }
    if (level > 6) {
        for (u32 i = 0; i < 2; i++) length = print_element_resist(&target->resists[i], text, line, length);
    }
    if (level > 8) {
        sprintf(line, "Total Armor Protection %d", target->GetSheildProtection(false));
        length = AppendText(text, line, length);
    }
    Color32 textColor;
    STACK_PAD(textColor);
    Color32 boxColor;
    STACK_PAD(boxColor);
    // (set byte by byte: an initializer would copy them from a constant, which
    // the ROM doesn't)
    textColor.R = 0xE1;   // off-white
    textColor.G = 0xE1;
    textColor.B = 0xE1;
    textColor.A = 0xFF;
    boxColor.R = 0x32;    // see-through dark grey
    boxColor.G = 0x32;
    boxColor.B = 0x32;
    boxColor.A = 0x96;
    gCombatP->SenseAuraWidget = TextBox_Centered(text, (s16)(length << 3) - (s16)length, &textColor, &boxColor, true);
}

// The first free spell effect slot (-1 if none).
s32 Entity::FindFreeEffect(CharSheet* chara) {
    for (s32 i = 0; i < MAGIC_FXMAX; i++) {
        if (chara->effects[i] == NULL) return i;
    }
    return -1;
}

// Put spell `id` (level `level`, for `timer` ticks, power `pow`) on the
// character; `target` is its combat entity, if any. Returns the effect slot,
// or -1 if the spell isn't kept as an effect (or failed).
u16 Entity::ApplySpellEffect(CharSheet* chara, u8 id, u8 level, u32 timer, u8 pow, CombatEntity* target) {
    u8 index = GETINDEX(chara->ID);
    bool keep = true;   // store the spell as an effect
    u32 varB = 0;       // 1: a debuff (or a control spell that worked)
    s32 slot = FindFreeEffect(chara);
    u32 isNew = 0;      // a free slot, and the spell isn't on yet
    s8 applied = 0;     // PORT (U5): the stat change a drain really made
    bool keptApplied = false;
    if (!HasSpellEffect(chara, id)) isNew = (u32)~slot >> 31;
    switch (id) {
        case SpellInd_SenseAura:
            keep = false;
            if (target) senseAura(target, level);
            break;
        case SpellInd_DetectMoonPhase:
            if (isNew) Sundial::ToggleMoon(1);
            break;
        case SpellInd_DetectSunPhase:
            if (isNew) Sundial::ToggleSun(1);
            break;
        case SpellInd_Escape:
            keep = false;
            if (target && gGlobals.encounterDat.canFlee) target->Escaped();
            break;
        case SpellInd_Mirror:
            if (target && isNew) target->mirrorVal += level * 3;
            break;
        case SpellInd_AirShield:
        case SpellInd_SpiritShield:
        case SpellInd_StarlightShield:
            if (isNew) chara->EXP->protection += level * 2;
            break;
        case SpellInd_Brilliance:
            if (isNew) EffectModStats(chara, STAT_INT, level * 2);
            break;
        case SpellInd_Stupidity:
            if (isNew) {
                varB = 1;
                EffectModStats(chara, STAT_INT, -(level * 2));
            }
            break;
        case SpellInd_debilitation:
            if (isNew) {
                varB = 1;
                EffectModStats(chara, STAT_STR, -(level * 2));
            }
            break;
        case SpellInd_Strength:
            if (isNew) EffectModStats(chara, STAT_STR, level * 2);
            break;
        case SpellInd_Endurance:
            if (isNew) EffectModStats(chara, STAT_END, level * 2);
            break;
        case SpellInd_Weakness:
            if (isNew) {
                varB = 1;
                // PORT (U5, sweep S-08): keep what the drain really took (LimitStatAdd stops Endurance at 1), so its
                // end gives back that much; the ROM gave back the full level x 2: END 6, Weakness 5 -> 1 -> 11
                applied = isDead(chara) ? 0 : LimitStatAdd(chara, STAT_END, -(level * 2));
                keptApplied = true;
                EffectModStats(chara, STAT_END, -(level * 2));
            }
            break;
        case SpellInd_Exhaustion:
            if (isNew) {
                varB = 1;
                EffectModStats(chara, STAT_STAM, -(level * 2));
            }
            break;
        case SpellInd_tapStamina:
            if (isNew) {
                s32 tap = level * 2;
                varB = 1;
                if (CharStats::getModded(chara->Stats, STAT_STAM) < tap) tap = CharStats::getModded(chara->Stats, STAT_STAM);
                CharStats::addModdedHealth(chara->Stats, STAT_STAM, -tap);
            }
            break;
        case SpellInd_Stamina:
            // PORT (B33, stage L): the target gains 2 Stamina per rank, as the spell's description says; the ROM took
            // them (-(level * 2)), and its end (ReverseSpellEffect, RemoveStatBuff) took them again
            if (isNew) EffectModStats(chara, STAT_STAM, level * 2);
            break;
        case SpellInd_Dexterity:
            if (isNew) EffectModStats(chara, STAT_DEX, level * 2);
            break;
        case SpellInd_Clumsiness:
            if (isNew) {
                varB = 1;
                EffectModStats(chara, STAT_DEX, -(level * 2));
            }
            break;
        case SpellInd_Teleportation:
            keep = false;
            Teleport(chara, target);
            break;
        case SpellInd_RemovePoison:
            keep = false;
            RemovePoison(chara, target, pow);
            break;
        case SpellInd_WraithTouch:
            if (isNew) {
                WraithTouch(chara, target, pow, slot);
                return slot;
            }
            break;
        case SpellInd_AuraOfDeath:
        case SpellInd_SolarWrath:   // lowers the target's morale
            if (isNew) {
                isNew = false;
                if (target && target->aiP) {
                    isNew = true;
                    varB = 1;
                    level = MIN(target->aiP->morale, level);
                    target->aiP->morale -= level;
                    target->aiP->flags |= AIFlag_02;
                }
            }
            break;
        // (each control spell has its own copy of the control code; GCC merges the
        // copies, as in the ROM)
        case SpellInd_ControlElem:
            if (isNew && target && IsElemental(chara->ID)) {
                if (ret1_800791c8(chara, id, level, pow)) {
                    varB = 1;
                    target->ToggleFlag(COMBATENT_ALLY);
                }
            }
            break;
        case SpellInd_Charming:
            if (isNew && target) {
                if (ret1_800791c8(chara, id, level, pow)) {
                    varB = 1;
                    target->ToggleFlag(COMBATENT_ALLY);
                }
            }
            break;
        case SpellInd_ControlMarquis:
            if (isNew && target && index == EntInd_Marquis) {
                if (ret1_800791c8(chara, id, level, pow)) {
                    varB = 1;
                    target->ToggleFlag(COMBATENT_ALLY);
                }
            }
            break;
        case SpellInd_ControlZombies:
            if (isNew && target && (index == EntInd_Zombie || index == EntInd_PlagueZombie)) {
                if (ret1_800791c8(chara, id, level, pow)) {
                    varB = 1;
                    target->ToggleFlag(COMBATENT_ALLY);
                }
            }
            break;
        case SpellInd_Darkness:
        case SpellInd_Light:
            if (isNew) DarknessLightMagic(chara, id);
            break;
        case SpellInd_WallOfBones:
        case SpellInd_FrozenDoom:
        case SpellInd_WebOfStarlight:
            if (index == EntInd_Shadow) return -1;   // the Shadow can't be held
            if (isNew && target) {
                varB = 1;
                target->UnsetFlag(COMBATENT_CANMOVE);
            }
            break;
        case SpellInd_DispelElemental:
        case SpellInd_DispelNaming:
        case SpellInd_DispelNecro:
        case SpellInd_DispelStar:
            keep = false;
            DispelMagic(chara, target, id, pow);
            break;
        case SpellInd_Stealth:
            if (isNew) chara->Skills->ModdedSkillAdd(SKILL_Stealth, level * 6);
            break;
        case SpellInd_Immolation:
        case SpellInd_AcidBolt:
        case SpellInd_Poison:
        case SpellInd_StellarGravity:
            if (isNew) varB = 1;
            break;
    }
    if (!keep) return -1;
    if (!isNew) return -1;
    ALLOCL(chara->effects[slot], 2057);
    TempEnchant::Init(chara->effects[slot], id, level, timer, pow, varB);
    if (keptApplied) {   // PORT (U5)
        chara->effects[slot]->unkc = (u32)(s32)applied;
        chara->effects[slot]->unk10 = 1;
    }
    return slot;
}

// Undo spell effect `slot` of the character (`cEnt`: its combat entity).
void Entity::ReverseSpellEffect(CharSheet* chara, u8 slot, CombatEntity* cEnt) {
    Temp_enchant* ench = chara->effects[slot];
    if (ench == NULL) return;
    switch (ench->index) {
        case SpellInd_WraithTouch: RemoveStatBuff(chara, ench->varA, -ench->lv); break;
        case SpellInd_AuraOfDeath:
        case SpellInd_SolarWrath:
            if (cEnt == NULL) return;
            if (cEnt->aiP) cEnt->aiP->morale += ench->lv;
            break;
        case SpellInd_Brilliance: RemoveStatBuff(chara, STAT_INT, ench->lv * 2); break;
        case SpellInd_Stupidity: RemoveStatBuff(chara, STAT_INT, -(ench->lv * 2)); break;
        case SpellInd_AirShield: chara->EXP->protection -= ench->lv * 2; break;
        case SpellInd_ControlElem:
        case SpellInd_Charming:
        case SpellInd_ControlMarquis:
        case SpellInd_ControlZombies:
            if (cEnt == NULL) return;
            if (cEnt->Flag5()) cEnt->SetFlag(COMBATENT_ALLY);
            else cEnt->UnsetFlag(COMBATENT_ALLY);
            break;
        case SpellInd_debilitation: RemoveStatBuff(chara, STAT_STR, -(ench->lv * 2)); break;
        case SpellInd_Strength: RemoveStatBuff(chara, STAT_STR, ench->lv * 2); break;
        case SpellInd_Wind: TerrainPointer->windByte = WIND_FOG; break;
        case SpellInd_Endurance: RemoveStatBuff(chara, STAT_END, ench->lv * 2); break;
        case SpellInd_Weakness:   // PORT (U5): give back what it took (the ROM: always level x 2)
            RemoveStatBuff(chara, STAT_END, ench->unk10 == 1 ? (s8)(s32)ench->unkc : -(ench->lv * 2));
            break;
        case SpellInd_Darkness:
        case SpellInd_Light:
            World::dec_dayNightMagic(TerrainPointer);
            TerrainPointer->partOfDay = gCombatP->partOfDay;
            break;
        case SpellInd_Exhaustion: RemoveStatBuff(chara, STAT_STAM, -(ench->lv * 2)); break;
        case SpellInd_Stamina: RemoveStatBuff(chara, STAT_STAM, ench->lv * 2); break;
        case SpellInd_WallOfBones:
        case SpellInd_FrozenDoom:
        case SpellInd_WebOfStarlight:
            if (cEnt) {
                // PORT (U13, sweep 3 A-06): stay held while another hold (Wall of Bones, Frozen Doom, Web of
                // Starlight) is still on; the ROM freed the target when the first of two ended
                bool held = false;
                for (u32 i = 0; i < MAGIC_FXMAX; i++) {
                    Temp_enchant* other = chara->effects[i];
                    if (other && other != ench && (other->index == SpellInd_WallOfBones || other->index == SpellInd_FrozenDoom ||
                                                   other->index == SpellInd_WebOfStarlight)) held = true;
                }
                if (!held) cEnt->SetFlag(COMBATENT_CANMOVE);
            }
            break;
        case SpellInd_SpiritShield:
        case SpellInd_StarlightShield:
            // PORT (K11n, B32): the whole bonus (ApplySpellEffect adds level x 2, as for the Air Shield); the ROM took
            // off only level x 1, so every cast left a lasting +level protection and recasting stacked it
            chara->EXP->protection -= ench->lv * 2;
            break;
        case SpellInd_Mirror:
            // PORT (K11n, B29): the soak Mirror gave (level x 3 of spell power) ends with it; the ROM never took it off,
            // so Mirror lasted until it had soaked that much, however long
            if (cEnt) cEnt->mirrorVal = cEnt->mirrorVal > ench->lv * 3 ? cEnt->mirrorVal - ench->lv * 3 : 0;
            break;
        case SpellInd_Dexterity: RemoveStatBuff(chara, STAT_DEX, ench->lv * 2); break;
        case SpellInd_Clumsiness: RemoveStatBuff(chara, STAT_DEX, -(ench->lv * 2)); break;
        case SpellInd_Stealth: chara->Skills->ModdedSkillAdd(SKILL_Stealth, -(ench->lv * 6)); break;
    }
}

// Count the spell timers down and apply damage over time (poison, burning,
// acid, starlight web) and Photosynthesis healing. Returns the damage done.
s32 Entity::IncEnchantments(CharSheet* chara, CombatEntity* cEnt, s32 delta) {
    if (isDead(chara)) return 0;
    s32 damageDone = 0;
    s32 healed = 0;
    for (u32 i = 0; i < MAGIC_FXMAX; i++) {
        Temp_enchant* ench = chara->effects[i];
        if (!ench) continue;
        u16 speed = 0;
        if (!cEnt) speed = TerrainPointer->daySpeed;
        if (TempEnchant::IncTimer(ench, speed, delta)) {
            ClearSpellEffect(chara, i, cEnt);
            continue;
        }
        s32 damage = 0;
        switch (ench->index) {
            case SpellInd_WebOfStarlight: {   // a Strength check to break free, else 2d6
                s32 str2 = CharStats::getModded(chara->Stats, STAT_STR) * 2;
                damage = RollD(1, 100);
                if (damage < str2 && gSkillCheck(str2 - damage)) {
                    ClearSpellEffect(chara, i, cEnt);
                    damage = 0;
                } else damage = RollD(2, 6);
                break;
            }
            case SpellInd_Immolation:
            case SpellInd_AcidBolt: damage = RollD(1, 6); break;
            case SpellInd_Poison:   // half the level, from Endurance (it can't kill)
                damage = ench->lv >> 1;
                if (CharStats::getModded(chara->Stats, STAT_END) < damage)
                    damage = CharStats::getModded(chara->Stats, STAT_END);
                if (getHPCurrent(chara) < damage) continue;
                CharStats::addModdedHealth(chara->Stats, STAT_END, -damage);
                damageDone += damage;
                damage = 0;
                break;
            case SpellInd_Photosynthesis:   // heals, except at night
                if (TerrainPointer->partOfDay == TIME_NIGHT) continue;
                addHP(chara, ench->varA);
                healed += ench->varA;
                break;
        }
        if (damage != 0 && damage <= getHPCurrent(chara)) {
            DamageToLevel(chara, damage, cEnt);
            damageDone += damage;
        }
    }
    if (healed) CheckDeathFromDoT(chara, 0, healed, cEnt);
    return damageDone;
}

// The spell the character is about to cast: from its spell book, armor,
// shield, weapon or gear (spellSwitch 1-5).
SpellInstance* Entity::GetSpell(CharSheet* chara) {
    SpellInstance* spell = NULL;
    switch (chara->spellSwitch) {
        case 1: spell = chara->spellbook->spells[chara->currSpell]; break;
        case 2: spell = chara->armor[0]->base.spellCharge->Spell; break;
        case 3: spell = chara->armor[1]->base.spellCharge->Spell; break;
        case 4: spell = chara->weapons->base.spellCharge->Spell; break;
        case 5: spell = chara->pItemList->pItem[chara->currSpell]->base.spellCharge->Spell; break;
    }
    return spell;
}

// GetSpell, but NULL for a bad spellSwitch.
SpellInstance* Entity::GetSpellSafe(CharSheet* chara, u32 unused1, u32 unused2) {
    SpellInstance* spell;
    if (chara->spellSwitch < 6) spell = GetSpell(chara);
    else spell = NULL;
    return spell;
}

// How many charges the selected spell has left (1 for the spell book).
u8 Entity::GetSpellCharges(CharSheet* chara) {
    switch (chara->spellSwitch) {
        case 1: return 1;
        case 2: return chara->armor[0]->base.spellCharge->Charges;
        case 3: return chara->armor[1]->base.spellCharge->Charges;
        case 4: return chara->weapons->base.spellCharge->Charges;
        case 5: return chara->pItemList->pItem[chara->currSpell]->base.spellCharge->Charges;
        default: return 0;
    }
}

// Use up a charge of a scroll or wand.
void Entity::DecSpellCharge(CharSheet* chara) {
    if (chara->spellSwitch == 5) {
        GearInstance* gear = chara->pItemList->pItem[chara->currSpell];
        u16 type = (u16)gear->base.id >> 8;
        if (type == DB_SCROLL || type == DB_WAND) gear->base.spellCharge->Charges--;
    }
}

// The level the selected spell is cast at (book spells: at most the Wizard skill).
u8 Entity::CheckSpellWizard(CharSheet* chara, SpellInstance* spell) {
    if (spell == NULL) return 0;
    switch (chara->spellSwitch) {
        case 1:
            if (spell->level < chara->Skills->getModdedSkill(SKILL_Wizard)) return spell->level;
            return chara->Skills->getModdedSkill(SKILL_Wizard);
        case 2:
        case 3:
        case 4:
        case 5: return spell->level;
    }
    return 0;
}

// The Stamina a spell costs (at least 1).
s32 Entity::SpellStaminaSubtract(CharSheet* chara, SpellInstance* spell, u8 level) {
    s32 cost = spell->stamina - level;
    if (cost < 1) cost = 1;
    return (u8)cost;  // the ROM masks the cost to a byte
}

// Can the equipment pay `stam` Stamina? If so, take it.
u8 Entity::TestEquipStamina(CharSheet* chara, s16 stam) {
    if (EquipStamina(chara, stam, false)) return false;
    EquipStamina(chara, stam, true);
    return true;
}

// Pay `stam` Stamina from the equipment's stamina bonuses, then from the
// character (only if `pay`). Returns what is still missing.
int Entity::EquipStamina(CharSheet* chara, s16 stam, u32 pay) {
    s16 left = AddEquipStamina(chara, &chara->weapons->base, stam, pay);
    left = AddEquipStamina(chara, &chara->armor[0]->base, left, pay);
    left = AddEquipStamina(chara, &chara->armor[1]->base, left, pay);
    for (u32 i = 0; i < chara->pItemList->maxItems; i++)   // PORT (U13, A-01): every slot
        left = AddEquipStamina(chara, &chara->pItemList->pItem[i]->base, left, pay);
    if (left <= 0) return 0;
    s16 missing = left;
    s16 own = CharStats::getModded(chara->Stats, STAT_STAM);
    missing -= own;
    if (missing < 0) {
        if (pay) CharStats::addModdedHealth(chara->Stats, STAT_STAM, -left);
        missing = 0;
    } else if (pay) CharStats::addModdedHealth(chara->Stats, STAT_STAM, -own);
    return missing;
}

// Pay Stamina from one item's stamina bonus. Returns what is still to pay.
s16 Entity::AddEquipStamina(CharSheet* chara, ItemInstance* item, s16 stam, u32 pay) {
    if (stam == 0) return 0;
    if (item == NULL) return stam;
    StatMod* mod = item->statMod;
    if (mod == NULL || mod->stat != STAT_STAM || mod->mod == 0) return stam;
    stam -= mod->mod;
    if (stam < 0) {
        if (pay) mod->mod = -stam;
        stam = 0;
    } else if (pay) mod->mod = 0;
    return stam;
}

// Rest in camp: heal a part (`healing`) of the hit points and recharge the
// equipment's stamina.
void Entity::CampHeal(CharSheet* chara, float healing, u32 time) {
    u8 max = getHPMax(chara);
    u32 converted IN_REG("$3") = max * healing;   // the ROM converts into $v1
    u16 heal = converted;
    u16 missing = max - getHPCurrent(chara);
    addHP(chara, missing < heal ? missing : heal);
    IncEffects(chara, NULL, time);
    ItemCampStamina(&chara->weapons->base, healing);
    ItemCampStamina(&chara->armor[0]->base, healing);
    ItemCampStamina(&chara->armor[1]->base, healing);
    for (u32 i = 0; i < chara->pItemList->maxItems; i++) ItemCampStamina(&chara->pItemList->pItem[i]->base, healing);
}

// Can the spell be cast at this time of day? 0 yes, 3 or 4 no.
u8 Entity::CheckSpellTimeOfDay(CharSheet* chara, SpellInstance* spell) {
    if (spell->special == 5 && TerrainPointer->partOfDay == TIME_NIGHT) return 3;   // a day spell
    if (spell->special == 6 && TerrainPointer->partOfDay != TIME_NIGHT) return 4;   // a night spell
    return 0;
}

// Does the character meet the spell's special need (true name, heavy,
// aspect)? 0 yes, else an error number.
u8 Entity::CheckSpellSpecial(CharSheet* chara, SpellInstance* spell) {
    u8 result = 0;
    if (spell->special == Magic_TrueName) {
        if (((chara->EXP->flags ^ CHAR_TrueName) & CHAR_TrueName) != 0) result = 7;
    }
    if (spell->special == Magic_IsHeavy) {
        if ((chara->EXP->flags & CHAR_IsHeavy) == 0) result = 8;
    }
    if (spell->special == Magic_SolarAspect) {
        if (chara->EXP->GetAspect() != ASPECT_SOLAR) result = 9;
    }
    if (spell->special == Magic_LunarAspect && chara->EXP->GetAspect() != ASPECT_LUNAR) result = 10;
    return result;
}

// In combat: show damage/healing over time, and handle the character's death.
void Entity::CheckDeathFromDoT(CharSheet* chara, u16 damage, u16 healing, CombatEntity* cEnt) {
    playerData* actor;
    if (cEnt && (actor = gGlobals.combatActors[cEnt->index], actor)) {
        Print_damage_healing(actor, damage, healing, isDead(chara), chara);
        if (isDead(chara)) {
            cEnt->Death();
            Combat_ActorDeath(actor, cEnt->index, cEnt);
        }
    }
}

// Count all potion and spell timers down (and show the damage).
void Entity::IncEffects(CharSheet* chara, CombatEntity* cEnt, u32 delta) {
    u16 damage = IncPotionEffect(chara, cEnt == NULL, delta);
    damage += IncEnchantments(chara, cEnt, delta);
    CheckDeathFromDoT(chara, damage, 0, cEnt);
}

// Is weapon `id` in weapon class `wepClass`? (Unused.)
u8 IsWeaponOfClass(ItemID id, u8 wepClass) {
    u8 index = GETINDEX(id);
    u8 first = gWeaponsDB->Types2[wepClass];   // the class's first and last weapon
    u8 last = first + gWeaponsDB->Types[wepClass] - 1;
    return first <= index && index <= last;
}

// Give the character `x` * 1.5 experience (and the levels it earns).
void Entity::AddExp(CharSheet* chara, s32 x) {
    float exp = x * 1.5f;
    chara->EXP->total += (s32)exp;
    chara->EXP->spending += (s32)exp;
    // PORT (U13, sweep 3 B-06): the save keeps 24 bits of experience; held at the most it can store, so the game and
    // a loaded save agree (the ROM wrapped it, and the next gain then lowered the level)
    if ((u32)chara->EXP->total > 0xFFFFFF) chara->EXP->total = 0xFFFFFF;
    if ((u32)chara->EXP->spending > 0xFFFFFF) chara->EXP->spending = 0xFFFFFF;
    CharStats::AddBase(chara->Stats, STAT_LV, GetLevel(chara) - CharStats::getBase(chara->Stats, STAT_LV));
}

// Add `x` * 1.5 to the experience total only (to test for a level up).
void Entity::ModExpTotal(CharSheet* chara, s32 x) {
    chara->EXP->total += (s32)(x * 1.5f);
    if ((u32)chara->EXP->total > 0xFFFFFF) chara->EXP->total = 0xFFFFFF;   // PORT (U13, B-06)
}

// Heal `low`-`high` percent of the maximum hit points (not on the Shadow in combat).
s16 Entity::HealByPotion(CharSheet* chara, u16 low, u16 high) {
    if (gGlobals.gameStateA == GameStateA_Combat && gGlobals.ShadowIndex != 0xFF) return 0;
    float part = (u16)rand_range(low, high) / 100.0f;
    u16 heal = getHPMax(chara) * part;
    addHP(chara, heal);
    return heal;
}

// Free every spell effect.
void Entity::RemoveAllEffects(CharSheet* chara) {
    if (chara->effects) {
        for (u32 i = 0; i < MAGIC_FXMAX; i++) {
            if (chara->effects[i]) {
                TempEnchant::StopSpellVisual(chara->effects[i]);
                FREE(chara->effects[i], 3109);
            }
        }
    }
}

// End every potion effect.
void Entity::ClearAllPotionEffects(CharSheet* chara) {
    if (chara->potionEffects) {
        for (u32 i = 0; i < POTION_FXMAX; i++) RemovePotion(chara, i);
    }
}

// The level the experience total is worth.
u16 Entity::GetLevel(CharSheet* chara) {
    for (u32 level = 0; level <= MAX_LEVEL; level++) {
        if (chara->EXP->total < EXP_TNL[level]) return level - 1;
    }
    return MAX_LEVEL;
}

// Experience needed for the next level (-1 at the last level).
s32 Entity::GetEXPTNL(CharSheet* chara) {
    u16 next = GetLevel(chara) + 1;
    if (next == MAX_LEVEL + 1) return -1;
    return EXP_TNL[next];
}

// End all effects (but keep the stealth potion), then start the equipment's
// spells again.
void Entity::ResetEffects(CharSheet* chara) {
    u32 i;
    for (i = 0; i < POTION_FXMAX; i++) {
        if (chara->potionEffects[i] && chara->potionEffects[i]->ID != POTION_STEALTH) RemovePotion(chara, i);
    }
    for (i = 0; i < MAGIC_FXMAX; i++) {
        if (chara->effects[i]) ClearSpellEffect(chara, i, NULL);
    }
    ApplyEquipEffect(chara, (WeaponInstance*)chara->armor[0]);
    ApplyEquipEffect(chara, (WeaponInstance*)chara->armor[1]);
    for (i = 0; i < GEARTOTAL; i++) ApplyEquipEffect(chara, (WeaponInstance*)chara->pItemList->pItem[i]);
}

// Start an item's lasting spell on the character.
void Entity::ApplyEquipEffect(CharSheet* chara, WeaponInstance* item) {
    Temp_enchant* ench;
    if (item && (ench = item->enchantment, ench) && ench->timer == -1)
        ApplySpellEffect(chara, ench->index, ench->lv, ench->timer, ench->varA, NULL);
}

// The Teleportation spell: move the combat entity to the spell marker (if free).
void Entity::Teleport(CharSheet* chara, CombatEntity* cEnt) {
    if (cEnt) {
        if (!combat_substruct_lookup(&gCombatP->substruct, gCombatP->SpellMarkerPos.x, gCombatP->SpellMarkerPos.y,
                                     cEnt->size)) {
            cEnt->SetCoords(gCombatP->SpellMarkerPos.x, gCombatP->SpellMarkerPos.y);
            CombatTurn::FinishTurn(cEnt);
            cEnt->TeleportMovePlayer();
        }
    }
}

// End every poison weaker than `pow`.
void Entity::RemovePoison(CharSheet* chara, CombatEntity* cEnt, u8 pow) {
    for (u32 i = 0; i < MAGIC_FXMAX; i++) {
        Temp_enchant* ench = chara->effects[i];
        if (ench && ench->index == SpellInd_Poison && ench->varA < pow) ClearSpellEffect(chara, i, cEnt);
    }
}

// The Wraith Touch spell: lower a random stat by 2d6 (for good).
void Entity::WraithTouch(CharSheet* chara, CombatEntity* cEnt, u8 num, u8 slot) {
    u8 roll = RollD(1, 4);
    u8 stats[] = {STAT_INT, STAT_WIL, STAT_DEX, STAT_STR};
    STACK_PAD(stats);
    u8 stat = stats[roll - 1];
    u8 pow = RollD(2, 6);
    CharStats::AddModdedMagic(chara->Stats, stat, -pow);
    ALLOCL(chara->effects[slot], 3308);
    TempEnchant::Init(chara->effects[slot], SpellInd_WraithTouch, pow, -1, stat, 1);
}

// The Darkness and Light spells: end the opposite spell on everyone, and
// make it night (or midday).
void Entity::DarknessLightMagic(CharSheet* chara, u8 spell) {
    u8 opposite = SpellInd_Darkness;
    if (spell == SpellInd_Darkness) opposite = SpellInd_Light;
    for (u32 i = 0; i < gCombatP->EntCount; i++) {
        CombatEntity* cEnt = gCombatP->combatEnts[i];
        if (cEnt) {
            CharSheet* target = cEnt->charSheetP;
            for (u32 j = 0; j < MAGIC_FXMAX; j++) {
                Temp_enchant* ench = target->effects[j];
                if (ench && ench->index == opposite) {
                    ClearSpellEffect(target, j, cEnt);
                    break;
                }
            }
        }
    }
    World::inc_dayNightMagic(TerrainPointer);
    if (spell == SpellInd_Darkness) TerrainPointer->partOfDay = TIME_NIGHT;
    else TerrainPointer->partOfDay = TIME_MIDDAY;
}

// The Dispel spells: end all spells of one school if `pow` is strong enough.
u8 Entity::DispelMagic(CharSheet* chara, CombatEntity* cEnt, u8 spell, u8 pow) {
    u8 school = SCHOOL_Chaos;
    switch (spell) {
        case SpellInd_DispelElemental: school = SCHOOL_Elemental; break;
        case SpellInd_DispelNaming: school = SCHOOL_Naming; break;
        case SpellInd_DispelNecro: school = SCHOOL_Necromancy; break;
        case SpellInd_DispelStar: school = SCHOOL_Star; break;
    }
    u32 strength = 0;
    s32 count = 0;
    u32 i;
    for (i = 0; i < MAGIC_FXMAX; i++) {
        Temp_enchant* ench = chara->effects[i];
        if (ench && ench->school == school) {
            count++;
            strength += ench->varA;
        }
    }
    u8 result;
    if (count == 0 || (u32)pow * count < strength) result = false;
    else {
        for (i = 0; i < MAGIC_FXMAX; i++) {
            if (chara->effects[i] && chara->effects[i]->school == school) ClearSpellEffect(chara, i, cEnt);
        }
        result = true;
    }
    return result;
}

// Make the character fully dead (all hit point stats to 0).
void Entity::DoubleTap(CharSheet* chara) {
    if (CharStats::getModded(chara->Stats, STAT_END))
        CharStats::addModdedHealth(chara->Stats, STAT_END, -CharStats::getModded(chara->Stats, STAT_END));
    if (CharStats::getModded(chara->Stats, STAT_STAM))
        CharStats::addModdedHealth(chara->Stats, STAT_STAM, -CharStats::getModded(chara->Stats, STAT_STAM));
    if (CharStats::getModded(chara->Stats, STAT_LV))
        CharStats::addModdedHealth(chara->Stats, STAT_LV, -CharStats::getModded(chara->Stats, STAT_LV));
}

// Can the character lay on hands (Healer skill, enough Stamina)?
u8 Entity::HealHandsCheck(CharSheet* chara) {
    s8 healer = chara->Skills->getModdedSkill(SKILL_Healer);
    if (healer == 0) return false;
    s32 stamina = CharStats::getModded(chara->Stats, STAT_STAM);
    // PORT (U105): offered when the healer can pay its 3 (Party::PrintHeal; as the Healer menu does); as shipped the
    // battle asked for 11 - skill Stamina (10 at Healer 1)
    return stamina >= 3;
}

// Can the character heal with herbs (Healer skill, herbs, enough Stamina)?
u8 Entity::HealHerbsCheck(CharSheet* chara) {
    s32 healer = chara->Skills->getModdedSkill(SKILL_Healer);
    if (!healer) return false;
    if (!PARTY->Inventory->HasItem(itemID_array[ItemInd_Herb])) return false;
    s32 stamina = CharStats::getModded(chara->Stats, STAT_STAM);
    s32 cost = 5 - healer;
    if (cost < 1) cost = 1;
    return cost <= stamina;
}

// Can the character play a Troubador song (skill, enough Stamina)?
u8 Entity::TroubadorCheck(CharSheet* chara) {
    s8 troubador = chara->Skills->getModdedSkill(SKILL_Troubador);
    u8 result;
    if (troubador == 0) result = false;
    else {
        s32 stamina = CharStats::getModded(chara->Stats, STAT_STAM);
        s32 cost = 3 - troubador;
        if (cost < 1) cost = 1;
        result = cost <= stamina;
    }
    return result;
}

// The equipped item with ID `id`, or NULL.
ItemInstance* Entity::HasItemEquipped(CharSheet* chara, ItemID id) {
    ItemInstance* item;
    switch ((u16)id >> 8) {
        case DB_WEAPON:
            item = &chara->weapons->base;
            if (item && item->id == id) return item;
            break;
        case DB_ARMOR:
            item = &chara->armor[0]->base;
            if (item && item->id == id) return item;
            break;
        case DB_SHIELD:
            item = &chara->armor[1]->base;
            if (item && item->id == id) return item;
            break;
        default:
            for (u32 i = 0; i < chara->pItemList->maxItems; i++) {   // PORT (U13, A-01): every slot
                if (chara->pItemList->pItem[i] && chara->pItemList->pItem[i]->base.id == id)
                    return &chara->pItemList->pItem[i]->base;
            }
            break;
    }
    return NULL;
}

// Has the character enough Stamina for the spell? (Unused.)
u8 Ofunc_boolStaminaForSpell(CharSheet* chara, SpellInstance* spell) {
    if (spell == NULL) return false;
    return Entity::SpellStaminaSubtract(chara, spell, Entity::CheckSpellWizard(chara, spell)) <=
           CharStats::getModded(chara->Stats, STAT_STAM);
}

// Put spell `spell` on the character in the first free slot, and raise its Stamina.
void Entity::AllocEnchant(CharSheet* chara, u8 spell, u8 level, u8 varA, u32 timer, s32 asBuff) {
    for (u32 i = 0; i < MAGIC_FXMAX; i++) {
        if (!chara->effects[i]) {
            ALLOCL(chara->effects[i], 3555);
            TempEnchant::Init(chara->effects[i], spell, level, timer, varA, 0);
            if (asBuff) EffectModStats(chara, STAT_STAM, level * 2);
            else {
                s32 add;   // 2 Stamina per level, up to the base value
                if ((add = level * 2) + CharStats::getModded(chara->Stats, STAT_STAM) > CharStats::getBase(chara->Stats, STAT_STAM))
                    add = CharStats::getBase(chara->Stats, STAT_STAM) - CharStats::getModded(chara->Stats, STAT_STAM);
                CharStats::addModdedHealth(chara->Stats, STAT_STAM, add);
            }
            return;
        }
    }
}

// Limit a raise of Endurance or Level so the stat doesn't drop to 0 or below.
s8 LimitStatAdd(CharSheet* chara, u8 stat, s8 mod) {
    s8 value;
    if (stat == STAT_LV) {
        if (CharStats::getModded(chara->Stats, STAT_END) != 0) return mod;
        value = CharStats::getModded(chara->Stats, STAT_LV);
    } else {
        if (stat != STAT_END) return mod;
        value = CharStats::getModded(chara->Stats, STAT_END);
    }
    if (value <= -mod) mod = 1 - value;
    return mod;
}

// Limit a lowering of Endurance or Level so the stat doesn't drop to 0 or below.
s8 LimitStatSub(CharSheet* chara, u8 stat, s8 mod) {
    s8 value;
    if (stat == STAT_LV) {
        if (CharStats::getModded(chara->Stats, STAT_END) != 0) return mod;
        value = CharStats::getModded(chara->Stats, STAT_LV);
    } else {
        if (stat != STAT_END) return mod;
        value = CharStats::getModded(chara->Stats, STAT_END);
    }
    if (value <= mod) mod = value - 1;
    return mod;
}

// Raise `stat` by magic (unless the character is dead).
void Entity::EffectModStats(CharSheet* chara, u8 stat, s8 amount) {
    if (!isDead(chara)) CharStats::AddModdedMagic(chara->Stats, stat, LimitStatAdd(chara, stat, amount));
}

// Lower `stat` by magic (undo a raise; a negative `amount` undoes a drain).
// PORT (U3, sweep S-09): also while the character is down. A fall ends every spell and potion (DamageToLevel: the
// character at 0 HP), and the ROM skipped the stat part for the dead: the change stayed. As shipped the fallen were
// erased (and only Alaron came back, after the goblin ambush); the port's REVIVAL and FIGHT ON brought them back with
// the buff or drain still on (measured: a Strength spell, STR 15 -> 25, still 25 after getting up).
// PORT FIX (the Endurance spell; for gear: B-04): the maximum gives back the whole amount, and only the current value is
// held at 1 or more. The original limited both: every Endurance that ended on a wounded member left part of itself in his
// maximum until the game was loaded (END 20, the spell +12, wounded to 5 when it ended: 28).
void Entity::RemoveStatBuff(CharSheet* chara, u8 stat, s8 amount) {
    s8 taken = LimitStatSub(chara, stat, amount);
    CharStats::SubModdedMagic(chara->Stats, stat, taken);
    chara->Stats->magicMod[stat] -= amount - taken;
    chara->Stats->health[stat] += amount - taken;
    if (stat == STAT_END) HoldEndurance(chara->Stats);
}

// End spell effect `slot`.
void Entity::ClearSpellEffect(CharSheet* chara, u8 slot, CombatEntity* cEnt) {
    if (chara->effects[slot]) {
        ReverseSpellEffect(chara, slot, cEnt);
        TempEnchant::StopSpellVisual(chara->effects[slot]);
        FREE(chara->effects[slot], 3706);
    }
}

// Is `spell` a debuff (Wraith Touch, Debilitation, Weakness, Exhaustion,
// Stupidity, Clumsiness)?
u8 Entity::IsDebuffSpell(CharSheet* chara, Temp_enchant* spell) {
    if (spell == NULL) return false;
    u8 debuffs[] = {SpellInd_WraithTouch, SpellInd_debilitation, SpellInd_Weakness, SpellInd_Exhaustion,
                    SpellInd_Stupidity, SpellInd_Clumsiness, (u8)SpellInd_NONE};
    STACK_PAD(debuffs);
    for (u32 i = 0; debuffs[i] != (u8)SpellInd_NONE; i++) {
        if (spell->index == debuffs[i]) return true;
    }
    return false;
}

// The shield defence the character would have with shield `id` (0: the current one).
u8 Entity::GetShieldDefence(CharSheet* chara, ItemID id) {
    u8 defence = 0;
    if (chara->armor[1]) defence = chara->armor[1]->DEF;
    if (id && ITEMIDTYPE(id) == DB_SHIELD && !NoSheildSkill(chara, id)) return gArmorDBp->Armor[GETINDEX(id)].defence;
    return defence;
}

// The armor protection the character would have with armor or shield `id` (0: current).
int Entity::GetArmorProtect(CharSheet* chara, ItemID id) {
    int total = 0;
    for (u32 i = 0; i < 2; i++) {
        if (chara->armor[i]) total += chara->armor[i]->Protect;
    }
    if (id == 0) return total;
    u8 index = GETINDEX(id);
    u32 slot = 0;
    switch (ITEMIDTYPE(id)) {
        case DB_ARMOR:
            if (ret0(chara, id)) return total;
            break;
        case DB_SHIELD:
            if (NoSheildSkill(chara, id)) return total;
            slot = 1;
            break;
        default: return total;
    }
    if (chara->armor[slot]) total -= chara->armor[slot]->Protect;
    return total + gArmorDBp->Armor[index].protection;
}
