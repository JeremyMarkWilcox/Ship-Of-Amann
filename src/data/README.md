# src/data: the game's databases

Aidyn Chronicles keeps most of its game rules in tables: every weapon, piece
of armor, ring, spell, monster, shop and treasure chest is one record in a
table on the cartridge. The files in this folder copy those tables from the
cartridge (ROM) into the console's memory (RAM) when the game starts, and
answer simple questions about them ("what does this item cost?", "which 3D
model does this weapon use?").

Nothing here runs during play except the small look-up functions; the
loading happens once.

## When the tables are loaded

`init_DBs()` in `src/game/Game.cpp` makes one object for each database and
calls its `Init()`, in this order:

1. spells (`SpellDB`)
2. weapons (`WeaponDB`)
3. other gear (`ItemDB`)
4. entities: characters and monsters (`EntityDB`)
5. armor and shields (`ArmorDB`)
6. chests / loot (`ChestDB`)
7. shops (`ShopDB`)
8. the characters you can talk to (`DialogEntityDB`)

Spells come first because weapons, armor and gear can carry a spell, and their
loaders look the spell up in the spell table (`getRomEquipSpell` in
`ArmorDB.cpp`) to store its position instead of its ID.

The database objects are globals: `gSpellDBp`, `gWeaponsDB`, `gItemDBp`,
`gEntityDB`, `gArmorDBp`, `gChestDBp`, `gShopDBP` and `gDialogEntityDBp`.
The rest of the game reads them directly, e.g. a weapon's price is
`gWeaponsDB->weapons[index].price`.

## How a table is read from the ROM

Every database works the same way:

- **The table starts with a small header**: the number of records, then 3
  unused bytes. `load_db_array_size()` (`DataGlobals.cpp`) reads it and moves
  the read position past it. Tables with groups (armor: body armor, then
  shields; weapons: 11 weapon classes; gear: 11 gear types; spells: 6 schools;
  entities: 7 categories) have one such header before each group. The loader
  remembers where each group starts, so the game can find e.g. "the first
  sword" quickly.
- **Each record is copied with `RomCopy`** (`engine/romcopy.h`, the `ROMCOPYS`
  macro) into a 64-byte buffer on the stack, then field by field into the RAM
  record. (The 64-byte buffer is how the original compiled: see "ROM record
  reads" in CLAUDE.md's matching tips.) `FILENAME` at the top of each file is
  the original source file name that RomCopy prints if a copy fails.
- **Two shapes per record**: a `..._ROM`/`...Rom` struct (exactly as the bytes
  sit on the cartridge) and a `...RAM`/`...Ram` struct (the game's own layout).
  The loader converts one into the other: it joins 16-bit numbers that the ROM
  stores low byte first (`price[0] + price[1] * 0x100`), turns item IDs around,
  scales some values (element resistance is stored in quarters), and adds the
  0 that ends each name.
- **`Free()`** gives the RAM table back to the heap. Each file also has an
  `Orphaned()` function (and some an `Orphaned2()`) that the game never calls:
  leftovers that read only the table sizes or load a single record.

## Item IDs (`Ids.cpp`)

An item ID (`ItemID`, 16 bits) names any thing in any database: the high byte
says which database (`ITEMIDTYPE`, the `DB_...` values in
`include/gameclasses/itemIDList.h`: weapon, armor, shield, ring, spell,
entity, potion, ...), the low byte which entry. `GetIDIndex()` (macro
`GETINDEX`) turns an ID into the entry's position in its RAM table. The other
functions in `Ids.cpp` find the 3D model ("Borg 5") that shows a weapon,
shield or item; their small tables are Rev 1's own (read from the ROM, they
differ from the older game version the pseudocode came from).

## The files

| File | Table | Key structs (header) |
|---|---|---|
| `DataGlobals.cpp` | the shared header reader `load_db_array_size` | `ArrayHeader` (`gameclasses/itemID.h`) |
| `ArmorDB.cpp` | body armor, then shields; `GetBorg5` = a shield's model | `ArmorRom`, `ArmorRam`, `ArmorDB` (`data/armordb.h`) |
| `WeaponDB.cpp` | weapons in 11 classes (bite, breath, claw, hafted, missile, pole, spit, sting, sword, thrown, tusk) | `Weapon_ROM`, `WeaponRam`, `WeaponDB` (`data/weapondb.h`) |
| `ItemDB.cpp` | other gear (helmets, cloaks, gloves, rings, wands, belts, boots, ...) in 11 groups | `Gear_Rom`, `Gear_RAM`, `ItemDB` (`data/itemDB.h`) |
| `SpellDB.cpp` | spells in 6 schools; `GetIcon` = a spell's menu icon | `Spell_ROM`, `SpellRAM`, `SpellDB` (`gameclasses/spells.h`) |
| `EntityDB.cpp` | characters and monsters (136-byte records): stats, skills, weapons, spells, armor, resistances, experience, loot; plus look-ups of model, portrait, size, ... in the `gEntityExtras` table | `Entity_ROM`, `EntityRAM`, `EntityExtra`, `EntityDB` (`gameclasses/entity.h`) |
| `ChestDB.cpp` | loot categories: gold, armor/weapon drop chances, a reagent and up to 6 more items; `get_chest_loot` rolls one chest | `loot_ROM`, `Loot_RAM`, `ChestDB` (`data/chestdb.h`) |
| `ShopDB.cpp` | shops: the shopkeeper and up to 23 items in stock, with price bytes | `shop_ROM`, `shop_ram`, `ShopItem`, `ShopDB` (`data/shopdb.h`) |
| `DialogEntityDB.cpp` | names and IDs of the characters you can talk to | `DialougeEntity_ROM`, `DialougEnt_RAM`, `DialogEntityDB` (`data/dialougEnt.h`) |
| `Ids.cpp` | item ID -> table position, item -> 3D model | (functions only) |
| `globals/` | the database pointers and tables that used to be defined in the headers; they wait here until their real source file is written (not compiled) | |

The cartridge tables themselves (`armorDBROM` and friends) are not C++ here:
the build takes them straight from the ROM.

## What is still parked

Everything in this folder is C++ and built into the ROM, except one function:

- **`EntityDB::Load`** (`EntityDB.cpp`): the right instructions and size
  (242/242 words), but the original compiler stored three fields in another
  order and put its six spilled field pointers in other stack slots. It is
  parked: the build uses the ROM's own bytes, and the best C++ attempt is kept
  next to it under `#if 0`. See its `NOT MATCHING YET` note and STUCK.md.
