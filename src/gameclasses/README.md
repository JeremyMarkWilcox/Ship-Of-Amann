# src/gameclasses: characters, the party and their things

This folder is the "role-playing" part of the game: a character with stats,
skills, experience, equipment and spells; the party of up to four characters
with its gold and inventory; and the items they carry. The databases in
`src/data/` say what an item or monster *is*; the classes here are the
*copies* the player owns, which can change (a sword's spell charges, a
character's wounds, the party's gold).

## How the pieces fit together

```
Party (PARTY = gGlobals.scene.party)
 ├─ Members[4]  ──> CharSheet (one character, see below)
 ├─ Inventory   ──> PartyInventory (252 slots of items)
 └─ Gold, walking/running/sneaking timers

CharSheet (gameclasses/entity.h)
 ├─ ID, name                      (from the entity database)
 ├─ EXP     ──> CharExp           experience, school, flags      EntityInfo.cpp
 ├─ Stats   ──> CharStats_s       7 stats, each kept 4 ways      Stats.cpp
 ├─ Skills  ──> CharSkills        12 skills + weapon classes     Skills.cpp
 ├─ armor[2]──> ArmorInstance     body armor, shield             TempArmor.cpp
 ├─ weapons ──> WeaponInstance    the weapon in hand             TempWeapon.cpp
 ├─ pItemList ─> CharGear         rings, amulets, ... (slots)    Item.cpp
 ├─ spellbook ─> SpellBook        learned spells                 Spells.cpp
 ├─ effects  ──> Temp_enchant[]   spells working on it           Spells.cpp / Entity.cpp
 └─ potionEffects ─> PotionEffect[] potions working on it        Potion.cpp
```

`Entity.cpp` is the centre: it builds a `CharSheet` from the entity database
(`Entity::Init`), frees it, works out hit points (Endurance + Stamina + Level
points), takes damage and heals, equips and removes gear, drinks potions,
puts spells on and takes them off (buffs, debuffs, control spells, dispels),
and hands out experience. Its functions are static members of `Entity`, so
calls look like `Entity::getHPMax(chara)`.

`Party.cpp` works on all members at once: adding and removing members (with
their story event flags), equip/unequip with the checks that go with them, and
every party skill action: diplomacy, lore, bartering, camping and ambushes,
lockpicking and traps, healing with hands or herbs, potion and armor
crafting, appraising. Skill checks roll 1d100 against a target built from a
stat and a skill level (for example Intelligence * 3 + skill * 10).

## Items: IDs, instances and inventories

- An **`ItemID`** (16 bits) says which database (high byte) and which entry
  (low byte); see `src/data/README.md`.
- An **`ItemInstance`** (`ItemInstance.cpp`, `gameclasses/itemInstances.h`) is
  the part every owned item has: ID, name, aspect, price, an optional stat
  change (`StatMod`) and an optional spell with charges.
  - `WeaponInstance`, `ArmorInstance` and `GearInstance` add their own values
    (damage, defence, a skill bonus, an enchantment, an element resistance).
  - `Item.cpp` makes the right kind from an ID (`make_temp_item`) and frees
    the extra parts again (`clear_weapon_effects`).
  - `TempWeapon.cpp` / `TempArmor.cpp` are the small makers for weapons and
    armor; `StatMod.cpp` fills in a `StatMod`.
- **Inventories** (`include/gameclasses/`): `IInventory` is the interface every
  item list has.
  - `GenericInventory` (64 slots, quantities up to 99): shops, chests, loot.
  - `PartyInventory` (252 slots): 128 ordinary slots, then fixed slots for the
    80 stackable items (herbs, scrolls, potions), the 31 key items (each also
    remembered by an event flag) and the 13 special pieces of equipment.
    Unused Aspect potions turn into Healing potions.

## Stats, skills, spells, potions

- **Stats** (`Stats.cpp`, `CharStats_s`): Intelligence, Willpower, Dexterity,
  Endurance, Strength, Stamina and Level. Each is kept four times: the base
  (trained) value, the current value (lowered by wounds and poison), the base
  changed by magic, and the "modded" value used in play.
- **Skills** (`Skills.cpp`, `CharSkills`): 12 skills (Alchemist ... Wizard),
  11 weapon classes and shields, each 0-10 (-1 = can't learn), kept as base
  and modded level. Training prices in experience and gold live here too.
- **Spells** (`Spells.cpp`, `gameclasses/spells.h`): a learned spell
  (`SpellInstance`) is filled in from the spell database; the `SpellBook` is
  a character's list of them; `TempEnchant` is a spell effect with a timer.
  It also prices spell training and says which spells work in battle.
- **Potions** (`Potion.cpp`, `PotionEffect`): a potion working on a character
  right now (which, how strong, how long), and the potion names read from the
  ROM's string table.

## Saving

The classes here don't write save files themselves; `src/save/SaveEntity.cpp`
and `src/save/SaveParty.cpp` pack characters and the party into the save bit
stream, calling the `Save`/`Load` functions of stats, skills and inventory.

## globals/

Global variables that used to be defined in the headers (`entity.cpp`,
`party.cpp`, `spells.cpp`, ...). They wait here, not compiled, until their real
source file is written.

## What is still parked

Every file here is C++ and built into the ROM. Six functions are still parked
(the build uses the ROM's own bytes; the best C++ attempt is kept next to each
one, with a `NOT MATCHING YET` note; details in STUCK.md):

| File | Function | What is left |
|---|---|---|
| `Entity.cpp` | `senseAura` (the Sense Aura spell's report) | same size; one global's address is loaded at another point |
| `Entity.cpp` | `ApplySpellEffect` (put a spell on a character) | same size and switch layout; only register choice differs |
| `ItemInstance.cpp` | `ItemInstance::GetPrice` | same size; the order of the two values in each table address add |
| `Party.cpp` | `isMemberUnequipped` | same size; the original keeps the result 0 in a register from the first test and sets it to 1 at the end |
| `Party.cpp` | `HerbHeal` (heal with a herb) | 2 words longer: the original needs one saved register fewer |
| `Party.cpp` | `HealingFunc2` (restore a lost stat with a herb) | same size; two values sit in other registers |

These are "the compiler chose differently" cases: the logic is the same as the
original, but no way of writing the C++ has made GCC pick the same registers
or order yet.
