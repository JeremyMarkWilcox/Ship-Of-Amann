// The data check mode. Stage A3 adds a check here for each kind of data as it gets converted.

#include <string>
#include <algorithm>
#include "combat/CombatStruct.h"
#include <functional>
#include "check_data.h"
#include "port/screenshot.h"
#include "port/controls_help.h"
#include "port/flag_patch.h"
#include "port/mouse_menu.h"   // U45 (Q48)
#include "port/button_icons.h"   // U50 (Q61)
#include "port/cursor_art.h"   // U46f
#include "check_report.h"
#include "check_borg.h"
#include "check_sched.h"
#include "check_contpak.h"
#include "check_gfx.h"
#include "check_audio.h"
#include "check_setup.h"

#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <vector>

#include "typedefs.h"
#include "engine/crash.h"
#include "engine/heapN64.h"
#include "engine/memcheck.h"
#include "engine/Controller.h"
#include "port/os_extra.h"

extern "C" uint8_t __osMaxControllers;   // libultraship's (os.cpp)
extern ContManageStruct gContManager;    // Controller.cpp
#include "engine/romcopy.h"
#include "port/crash_handler.h"
#include "port/game_heap.h"
#include "port/rom.h"
#include "port/rom_setup.h"
#include "port/rom_offsets.h"
#include "port/data_image.h"
#include "port/mods.h"
#include "dialogue/cinematics.h"
#include "gameclasses/entity.h"
#include "gameclasses/party.h"
#include "globals.h"
#include "combat/CombatEntity.h"
#include "ui/menuImages.h"
#include "world/borgMaps.h"
#include "world/skyObjects.h"
#include "borg/borg9/b9voxel.h"
#include "data/armordb.h"
#include "data/chestdb.h"
#include "data/dialougEnt.h"
#include "data/itemDB.h"
#include "data/shopdb.h"
#include "port/enhance.h"
#include "port/pad.h"
extern u16 potion_prices[24];   // src/gameclasses/ItemInstance.cpp (L0: E01)
extern float camp_float_array[30];   // src/gameclasses/Party.cpp: each kind of land's camp risk
#include "ui/menus/crafting/potion.h"
#include "gameclasses/potion.h"
#include "data/weapondb.h"
#include "game/eventFlag.h"
#include "game/romstring.h"
#include "gameclasses/PlayerData.h"
#include "gameclasses/spells.h"
#include "port/rom_records.h"
#include "port/theatre.h"
#include "save/savefiles.h"
#include "save/SaveEntity.h"   // U29
#include "port/guide.h"
#include "port/launch.h"   // the test audit's item 6
#include "port/script.h"   // (Port_PlayHereLines)
#include "port/contpak.h"
#include "port/cart_travel.h"   // U33 (Q36)
#include "port/hunt.h"   // U34 (Q37)
#include "world/world.h"
#include "world/wander.h"   // the test audit (B74)
#include "gameclasses/PartyInventory.h"
float Port_BarterFloor(float b);   // src/gameclasses/Party.cpp (K5)
class Party; struct StatMod;
void EquipGearWithCharges(Party* p, CharSheet* chara, ItemID id, StatMod* mod, s8 charges);   // Party.cpp (K10)
#include "lib/stringDecrypt.h"
#include "game/Flagindecies.h"
#include "port/skill_details.h"   // N4
#include "port/spell_details.h"   // N5
#include "port/battle_info.h"   // N6
#include "port/data_patch.h"   // U6-U8
#include "port/save_picture.h"   // U58
#include "port/report.h"   // U107 (S5-E1)
#include "port/font_slim.h"      // U68
#include "port/turn_order.h"     // U76
#include "ui/menus/crafting/potion.h"
#include "gameclasses/potion.h"
#include "data/itemDB.h"
extern u16 key_item_flags_2[31];   // src/gameclasses/PartyInventory.cpp (U6; at file scope, not in the namespace below)

#define FILENAME "port/check_data.cpp"

// ---- the report (port/check_report.h) ----

namespace CheckReport {

FILE* gReport = nullptr;
int gPassed = 0;
int gFailed = 0;

void Line(const char* fmt, ...) {
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    if (gReport) fprintf(gReport, "%s\n", buf);
}

void Section(const char* name) {
    Line("");
    Line("== %s ==", name);
    printf("%s...\n", name);
}

void Check(bool ok, const char* fmt, ...) {
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    Line("  [%s] %s", ok ? "pass" : "FAIL", buf);
    if (ok) {
        gPassed++;
    } else {
        gFailed++;
        printf("  FAIL: %s\n", buf);
    }
}

} // namespace CheckReport

using namespace CheckReport;

std::vector<std::string> gBattleTextNames;   // U36 (Q38): filled by CollectBattleTextNames, read by check_borg.cpp

namespace {

// CRASH during a check becomes a failure of that check, not the end of the run.
void ThrowingCrashHandler(const char* pos, const char* cause) {
    GameCrash c{};
    snprintf(c.pos, sizeof c.pos, "%s", pos ? pos : "?");
    snprintf(c.cause, sizeof c.cause, "%s", cause ? cause : "?");
    throw c;
}

// ---- D1: the ROM and RomCopy ----

void CheckRom() {
    Section("D1 ROM");
    Line("  file:        %s", Rom::Path().c_str());
    Line("  stored as:   .%s", Rom::ByteOrderName());
    Check(Rom::Size() == Rom::kExpectedSize, "size 0x%zX", Rom::Size());
    std::string sha = Rom::Sha1();
    Check(sha == Rom::kExpectedSha1, "SHA-1 %s (US Rev 1)", sha.c_str());
    std::string name = Rom::InternalName();
    Check(name == "AIDYN_CHRONICLES", "internal name \"%s\"", name.c_str());
}

void CheckRomCopy() {
    Section("D1 RomCopy");
    Guarded("RomCopy", [] {
        alignas(8) u8 buf[0x40];
        RomCopy::Copy(buf, (void*)(uintptr_t)0, sizeof buf, 1, FILENAME, __LINE__);
        Check(memcmp(buf, Rom::Data(), sizeof buf) == 0, "the ROM header, read through RomCopy::Copy");

        alignas(8) u8 listing[8];
        ROMCOPYS(listing, ROM_PTR(u8, borg_listings_OFFSET), sizeof listing, __LINE__);
        u32 count = (u32)listing[0] << 24 | (u32)listing[1] << 16 | (u32)listing[2] << 8 | listing[3];
        Check(count == 14585, "the Borg listing at ROM 0x%X says %u asset files", (u32)borg_listings_OFFSET, count);

        alignas(8) u8 viaCart[0x10], viaOffset[0x10];
        RomCopy::Copy(viaCart, (void*)(uintptr_t)(0xB0000000u + borg_files_OFFSET), sizeof viaCart, 1, FILENAME,
                      __LINE__);
        RomCopy::Copy(viaOffset, ROM_PTR(u8, borg_files_OFFSET), sizeof viaOffset, 0, FILENAME, __LINE__);
        Check(RomCopy::Cancel(0, 1) && memcmp(viaCart, viaOffset, sizeof viaCart) == 0,
              "a cartridge address (0xB0000000 + offset) reads the same as the offset; type 0 + Cancel work");
    });
    Guarded("RomCopy range check", [] {
        bool crashed = false;
        try {
            alignas(8) u8 buf[8];
            RomCopy::Copy(buf, (void*)(uintptr_t)(Rom::Size() - 4), sizeof buf, 1, FILENAME, __LINE__);
        } catch (const GameCrash&) {
            crashed = true;
        }
        Check(crashed, "a read past the end of the ROM stops with CRASH");
    });
}

// ---- D2: the game heap ----

void CheckHeap() {
    Section("D2 game heap");
    if (!Port_InitGameHeap()) {
        Check(false, "couldn't get %zu MB for the game heap", kGameHeapBytes >> 20);
        return;
    }
    Line("  arena:       %zu MB at %p", Port_GameHeapSize() >> 20, Port_GameHeapStart());
    u32 used0 = get_memUsed();
    u32 free0 = get_MemFree();
    u32 freeBlocks0 = get_obj_free();
    Line("  after HeapInit: used %u, free %u, free blocks %u", used0, free0, freeBlocks0);
    Check(freeBlocks0 == 1, "one free block after HeapInit");

    Guarded("heap stress", [&] {
        // 4,000 blocks from 1 byte to 64 KB (and a few of several MB), each filled with its own pattern, checked,
        // then freed in a shuffled order. At the end the heap must be back to one free block.
        struct Blk {
            u8* p;
            u32 n;
            u8 pat;
        };
        std::vector<Blk> blocks;
        u32 seed = 12345;
        auto rnd = [&seed] {
            seed = seed * 1103515245u + 12345u;
            return seed >> 8;
        };
        for (int i = 0; i < 4000; i++) {
            u32 n = (i % 500 == 499) ? (2u << 20) + rnd() % (4u << 20) : 1 + rnd() % ((i % 7 == 0) ? 65536 : 64);
            u8* p = (u8*)HALLOC(n, __LINE__);
            u8 pat = (u8)(i * 37 + 11);
            memset(p, pat, n);
            blocks.push_back({ p, n, pat });
        }
        bool aligned = true, intact = true;
        for (const Blk& b : blocks) {
            if ((uintptr_t)b.p & 7) aligned = false;
            for (u32 k = 0; k < b.n; k++)
                if (b.p[k] != b.pat) {
                    intact = false;
                    break;
                }
        }
        Check(aligned, "every allocation is 8-byte aligned");
        Check(intact, "no allocation overlaps another (patterns intact)");
        for (size_t i = blocks.size(); i > 1; i--) std::swap(blocks[i - 1], blocks[rnd() % i]);
        for (size_t i = 0; i < blocks.size(); i++) {
            HFREE(blocks[i].p, __LINE__);
            // free half, then check the rest are still intact (merging must not touch used blocks)
            if (i == blocks.size() / 2) {
                bool ok = true;
                for (size_t j = i + 1; j < blocks.size() && ok; j++)
                    for (u32 k = 0; k < blocks[j].n; k++)
                        if (blocks[j].p[k] != blocks[j].pat) {
                            ok = false;
                            break;
                        }
                Check(ok, "freeing half the blocks left the other half intact");
            }
        }
        Check(get_memUsed() == used0 && get_MemFree() == free0, "everything freed: used %u (was %u), free %u (was %u)",
              get_memUsed(), used0, get_MemFree(), free0);
        Check(get_obj_free() == 1, "back to one free block (%u)", get_obj_free());
    });
}

// ---- D4: the data block ----

// N64 address -> ROM offset, and big-endian reads of the ROM by N64 address.
u32 RomBe32At(u32 n64) {
    return Rom::Be32(n64 - kDataBlockStart + kDataBlockRom);
}
u16 RomBe16At(u32 n64) {
    return Rom::Be16(n64 - kDataBlockStart + kDataBlockRom);
}

void CheckDataBlock() {
    Section("D4 data block");
    std::string error;
    int fillers = Port_FillData(&error);
    Check(fillers == 28, "%d source files' tables filled at start-up (28 expected: 27 from D4, sky tables A4 M5)%s%s", fillers,
          error.empty() ? "" : ": ", error.c_str());
    if (fillers < 0) return;

    // Numbers: each value equals the ROM's big-endian bytes (proves the byte order and the addresses).
    bool exp = true, rising = true;
    for (int i = 0; i < 43; i++) {
        if (EXP_TNL[i] != RomBe32At(0x800E2C44 + 4 * i)) exp = false;
        if (i > 0 && EXP_TNL[i] < EXP_TNL[i - 1] && EXP_TNL[i] != 0) rising = false;
    }
    Check(exp, "experience table (43 x u32) matches the ROM");
    Check(rising, "experience table rises level by level (%u, %u, %u, ... %u)", EXP_TNL[0], EXP_TNL[1], EXP_TNL[2],
          EXP_TNL[30]);

    bool maps = true;
    for (int i = 0; i < 173; i++) {
        u32 a = 0x800DB1D0 + 12 * i;
        const mapDataList& m = mapDataList_Overworld[i];
        if (m.mapShortA != RomBe16At(a) || m.MapShortB != RomBe16At(a + 2) || m.borg5 != RomBe16At(a + 4) || m.borg5_2 != RomBe16At(a + 6) ||
            m.borg9 != RomBe16At(a + 8) || m.terrian != RomBe16At(a + 10))
            maps = false;
    }
    Check(maps, "overworld map list (173 x 6 fields) matches the ROM; first cell: map %u-%u, model %u, collision %u",
          mapDataList_Overworld[0].mapShortA, mapDataList_Overworld[0].MapShortB, mapDataList_Overworld[0].borg5,
          mapDataList_Overworld[0].borg9);

    bool icons = true;
    for (u32 i = 0; i < 286; i++)
        if (ItemIcons[i].key != RomBe16At(0x800DEB40 + 4 * i) || ItemIcons[i].value != RomBe16At(0x800DEB42 + 4 * i))
            icons = false;
    Check(icons && ItemIconCount != 0, "item icon table (286 entries) matches the ROM; ItemIconCount = %u", ItemIconCount);

    bool font = memcmp(gCrashFont, Rom::Data() + (0x800D7B70 - kDataBlockStart + kDataBlockRom), 95 * 8) == 0;
    Check(font, "crash-screen font (95 x 8 bytes) copied as is");

    // Pointers: into slices converted as their real type.
    const CinematicPointers& c0 = gCinematicPointers[0];
    u32 pBorg6 = RomBe32At(0x800E07C0), pFlags = RomBe32At(0x800E07C4), pBorg12 = RomBe32At(0x800E07C8),
        pPlanes = RomBe32At(0x800E07CC);
    float plane0 = 0;
    bool cine = c0.borg6 && c0.flags && c0.borg12 && c0.planes && pBorg6 && pFlags && pBorg12 && pPlanes;
    if (cine) {
        u32 bits = RomBe32At(pPlanes);
        memcpy(&plane0, &bits, 4);
        cine = c0.borg6[0] == RomBe32At(pBorg6) && c0.flags[0] == RomBe16At(pFlags) &&
               c0.flags[1] == RomBe16At(pFlags + 2) && c0.borg12[0] == RomBe32At(pBorg12) && c0.planes[0][0] == plane0;
    }
    Check(cine,
          "opening cinematic: its file list, flags (u16), music list and planes (float pairs) each read as their own "
          "type (first animation file %u, flags %u %u)", cine ? c0.borg6[0] : 0, cine ? c0.flags[0] : 0,
          cine ? c0.flags[1] : 0);
    u32 pFade = RomBe32At(0x800E09D8);
    bool fades = sCFadePs[0] && pFade && sCFadePs[0]->index == Rom::Data()[pFade - kDataBlockStart + kDataBlockRom] &&
                 sCFadePs[0]->runtime == RomBe16At(pFade + 2) && sCFadePs[0]->fadeTime == RomBe16At(pFade + 4);
    Check(fades, "cinematic fades: the first fade record reads as a CinematicFade");
}

// ---- D5: the databases and the other tables copied straight from the ROM ----

// A name from a database: not empty, ends within its field, no control characters.
bool GoodName(const char* s, size_t field) {
    size_t n = strnlen(s, field);
    if (n == 0 || n == field) return false;
    for (size_t i = 0; i < n; i++)
        if ((u8)s[i] < 0x20 || s[i] == 0x7F) return false;
    return true;
}

u8 IdType(ItemID id) {
    return (u8)(id >> 8);
}

// Each database walked through the ROM by its own headers, with the record struct's size: it must end where the
// next table starts (up to 15 bytes of padding). This proves the record sizes the loaders step by. The structs
// hold only bytes, so they are the same size on PC, and the loaders build every 16-bit field from bytes.
struct DbTable {
    const char* name;
    uintptr_t start;
    int groups;   // group headers after the total (0: the records follow the total directly)
    size_t record;
    uintptr_t next;
    bool exactEnd;   // false: other data follows, so it only has to end before `next`
};

void CheckTableExtents() {
    const DbTable tables[] = {
        { "characters and monsters", entityDBROM_OFFSET, 7, sizeof(Entity_ROM), weaponDBROM_OFFSET, true },
        { "weapons", weaponDBROM_OFFSET, 11, sizeof(Weapon_ROM), armorDBROM_OFFSET, true },
        { "armor and shields", armorDBROM_OFFSET, 2, sizeof(ArmorRom), spellDBROM_OFFSET, true },
        { "spells", spellDBROM_OFFSET, 6, sizeof(Spell_ROM), itemDBRom_OFFSET, true },
        { "gear", itemDBRom_OFFSET, 11, sizeof(Gear_Rom), itemdetails_ROM_START_OFFSET, true },
        { "loot tables", chestdb_OFFSET, 0, sizeof(loot_ROM), shopDBROM_OFFSET, true },
        { "shops", shopDBROM_OFFSET, 0, sizeof(shop_ROM), dialouge_entity_OFFSET, true },
        { "dialogue characters", dialouge_entity_OFFSET, 0, sizeof(DialougeEntity_ROM), gamestatefunnel_rom_OFFSET, false },
    };
    static_assert(sizeof(ArrayHeader) == 4, "the table headers are 4 bytes");
    for (const DbTable& t : tables) {
        const u8* rom = Rom::Data();
        uintptr_t p = t.start;
        u32 total = rom[p], counted = 0;
        p += sizeof(ArrayHeader);
        if (t.groups == 0) {
            counted = total;
            p += total * t.record;
        } else {
            for (int g = 0; g < t.groups; g++) {
                u32 n = rom[p];
                counted += n;
                p += sizeof(ArrayHeader) + n * t.record;
            }
        }
        bool ends = t.exactEnd ? (p <= t.next && t.next - p < 16) : p <= t.next;
        Check(counted == total && ends, "%s: %u records of %zu bytes; the table ends at 0x%zX, %s 0x%zX", t.name, total,
              t.record, (size_t)p, t.exactEnd ? "the next one starts at" : "before", (size_t)t.next);
    }
}

// K10 (B17): an item's spell and its two numbers as the database names them (malloc_equip_spell's count and rank).
std::string SpellNote(s8 spell, const char* a, u32 va, const char* b, u32 vb) {
    if (spell < 0) return "";
    char t[96];
    snprintf(t, sizeof t, "; spell %d, %s %u, %s %u", spell, a, va, b, vb);
    return t;
}

u32 CheckDatabases() {
    Section("D5 databases");
    CheckTableExtents();
    u32 used0 = get_memUsed();
    Guarded("databases", [&] {
        ALLOC(gSpellDBp, __LINE__);
        ALLOC(gWeaponsDB, __LINE__);
        ALLOC(gItemDBp, __LINE__);
        ALLOC(gEntityDB, __LINE__);
        ALLOC(gArmorDBp, __LINE__);
        ALLOC(gChestDBp, __LINE__);
        ALLOC(gShopDBP, __LINE__);
        ALLOC(gDialogEntityDBp, __LINE__);
        gSpellDBp->Init();
        gWeaponsDB->Init();
        gItemDBp->Init();
        gEntityDB->Init();
        gArmorDBp->Init();
        gChestDBp->Init();
        gShopDBP->Init();
        gDialogEntityDBp->Init();

        // spells
        {
            SpellDB* db = gSpellDBp;
            u32 sum = 0;
            for (u8 n : db->Schools) sum += n;
            bool ok = db->Total && sum == db->Total;
            for (u32 i = 0; i < db->Total; i++)
                if (!GoodName(db->spells[i].name, sizeof db->spells[i].name) || IdType(db->spells[i].Id) != DB_SPELL) ok = false;
            Check(ok, "spells: %u in %u schools, every name readable, every ID a spell", db->Total, 6);
            for (u32 i = 0; i < db->Total && i < 400; i++)
                Line("    spell %3u  %04X  %-22s school %u damage %u stamina %u target %u range %u aspect %02X special %u", i, db->spells[i].Id, db->spells[i].name,
                     db->spells[i].school, db->spells[i].damage, db->spells[i].stamina, db->spells[i].target, db->spells[i].range, db->spells[i].aspectFlag,
                     db->spells[i].Aspect);   // (N5: target, range per cast level, the aspect bits; the spell tour: special 1 the target needs a true name, 2 heavy, 3 solar, 4 lunar)
        }
        // weapons
        {
            WeaponDB* db = gWeaponsDB;
            u32 sum = 0;
            for (u8 n : db->Types) sum += n;
            bool ok = db->Total && sum == db->Total;
            for (u32 i = 0; i < db->Total; i++)
                if (!GoodName(db->weapons[i].name, sizeof db->weapons[i].name) || IdType(db->weapons[i].ID) != DB_WEAPON) ok = false;
            Check(ok, "weapons: %u in 11 classes, every name readable, every ID a weapon", db->Total);
            for (u32 i = 0; i < db->Total; i++)
                Line("    weapon %3u  %04X  %-22s class %u hit %u damage %u price %u%s", i, db->weapons[i].ID, db->weapons[i].name,
                     db->weapons[i].wepClass, db->weapons[i].Hit, db->weapons[i].damage, db->weapons[i].price,
                     SpellNote(db->weapons[i].spell, "count", db->weapons[i].spellAmmount, "level", db->weapons[i].SpellLV).c_str());
        }
        // armor and shields
        {
            ArmorDB* db = gArmorDBp;
            bool ok = db->total;
            for (u32 i = 0; i < db->total; i++) {
                u8 t = IdType(db->Armor[i].ID);
                if (!GoodName(db->Armor[i].name, sizeof db->Armor[i].name) || (t != DB_ARMOR && t != DB_SHIELD)) ok = false;
            }
            Check(ok, "armor and shields: %u, every name readable, every ID armor or a shield", db->total);
            for (u32 i = 0; i < db->total; i++)
                Line("    armor %3u  %04X  %-22s defence %u protection %u price %u%s", i, db->Armor[i].ID, db->Armor[i].name,
                     db->Armor[i].defence, db->Armor[i].protection, db->Armor[i].price,
                     SpellNote(db->Armor[i].spell, "spellLV", db->Armor[i].spellLV, "SpellCharge", db->Armor[i].SpellCharge).c_str());
        }
        // gear
        {
            ItemDB* db = gItemDBp;
            u32 sum = 0;
            for (u8 n : db->totalPerGear) sum += n;
            bool ok = db->total && sum == db->total;
            for (u32 i = 0; i < db->total; i++) {
                u8 t = IdType(db->Gear[i].ID);
                if (!GoodName(db->Gear[i].name, sizeof db->Gear[i].name) || t == DB_EMPTY || t == DB_ENTITY ||
                    t == DB_SPELL || t == DB_WEAPON || t == DB_ARMOR || t == DB_SHIELD || t == DB_CHEST)
                    ok = false;
            }
            Check(ok, "gear: %u in 11 groups, every name readable, every ID a gear type", db->total);
            {   // K11n (B20): every scroll names a spell of the table, but a few with none (the Lighthouse Scroll among them) (the detail
                // panel now shows no wizard line for it; the ROM read "spell -1")
                u32 scrolls = 0, bad = 0, none = 0;
                std::string noneName;
                for (u32 i = 0; i < db->total; i++) {
                    if (IdType(db->Gear[i].ID) != DB_SCROLL) continue;
                    scrolls++;
                    s8 sp = db->Gear[i].spell;
                    if (sp < 0) { none++; noneName += std::string(none > 1 ? ", " : "") + db->Gear[i].name; }
                    else if ((u32)sp >= gSpellDBp->Total) bad++;
                }
                Check(scrolls > 0 && bad == 0 && noneName.find("Lighthouse") != std::string::npos,
                      "scrolls: %u; every one names a spell of the table but %u without one, whose detail shows no wizard "
                      "rank now (%s)", scrolls, none, noneName.c_str());
            }
            for (u32 i = 0; i < db->total; i++)
                Line("    gear %3u  %04X  %-22s price %u%s", i, db->Gear[i].ID, db->Gear[i].name, db->Gear[i].price,
                     SpellNote(db->Gear[i].spell, "val1", db->Gear[i].spellVal1, "val2", db->Gear[i].spellVal2).c_str());
        }
        // characters and monsters
        {
            EntityDB* db = gEntityDB;
            u32 sum = 0;
            for (u8 n : db->catSizes) sum += n;
            bool ok = db->total && sum == db->total;
            for (u32 i = 0; i < db->total; i++)
                if (!GoodName(db->entities[i].Name, sizeof db->entities[i].Name) || IdType(db->entities[i].ID) != DB_ENTITY) ok = false;
            Check(ok, "characters and monsters: %u in 7 groups, every name readable, every ID an entity", db->total);
            for (u32 i = 0; i < db->total; i++)
                Line("    entity %3u  %04X  %-22s level %u morale %u", i, db->entities[i].ID, db->entities[i].Name,
                     db->entities[i].Level, db->entities[i].morale);
            // K1 (B01): the save keeps a party member's INT, WIL, DEX and STR in 6 bits now (the N64's 5 wrapped
            // Sholeh's 35 to 3). Every starting value of the 14 recruitable characters (EntInd_Farris..EntInd_Sholeh;
            // monsters are never saved) must fit, and the ones the N64 wrapped are listed.
            {
                static const char* const names[] = {"INT", "WIL", "DEX", "END", "STR"};   // entities[].stats order
                u32 over31 = 0, over63 = 0;
                for (u32 i = EntInd_Farris; i <= EntInd_Sholeh && i < db->total; i++)
                    for (u32 k : {0u, 1u, 2u, 4u}) {
                        u32 v = db->entities[i].stats[k];
                        if (v > 63) over63++;
                        if (v > 31) {
                            over31++;
                            Line("    6-bit stat: entity %3u %-22s %s %u (the N64 saved %u)", i, db->entities[i].Name, names[k], v, v & 31);
                        }
                    }
                Check(over63 == 0, "party members' starting INT/WIL/DEX/STR fit the save's 6 bits (%u above 31, which the N64's 5 bits wrapped)", over31);
            }
        }
        // loot
        {
            ChestDB* db = gChestDBp;
            bool ok = db->total;
            for (u32 i = 0; i < db->total; i++)
                if (!GoodName(db->lootCat[i].Name, sizeof db->lootCat[i].Name) || IdType(db->lootCat[i].ID) != DB_CHEST) ok = false;
            Check(ok, "loot tables: %u, every name readable, every ID a loot table", db->total);
            for (u32 i = 0; i < db->total; i++)
                Line("    loot %3u  %04X  %-22s gold %u-%u", i, db->lootCat[i].ID, db->lootCat[i].Name, db->lootCat[i].GoldLo,
                     db->lootCat[i].GoldHi);
        }
        // shops
        {
            ShopDB* db = gShopDBP;
            bool ok = db->total;
            for (u32 i = 0; i < db->total; i++)
                if (IdType(db->shops[i].shopkeep) != DB_ENTITY) ok = false;
            Check(ok, "shops: %u, every shopkeeper an entity", db->total);
            for (u32 i = 0; i < db->total; i++)
                Line("    shop %3u  keeper %04X  stock %04X %04X %04X", i, db->shops[i].shopkeep, db->shops[i].stock[0],
                     db->shops[i].stock[1], db->shops[i].stock[2]);
        }
        // a few known records, read through the game's loaders (16-bit prices above 255 test the byte order:
        // the ROM stores them low byte first)
        {
            auto spell = [](ItemID id) -> const SpellRAM* {
                for (u32 i = 0; i < gSpellDBp->Total; i++) if (gSpellDBp->spells[i].Id == id) return &gSpellDBp->spells[i];
                return nullptr;
            };
            auto weapon = [](ItemID id) -> const WeaponRam* {
                for (u32 i = 0; i < gWeaponsDB->Total; i++) if (gWeaponsDB->weapons[i].ID == id) return &gWeaponsDB->weapons[i];
                return nullptr;
            };
            auto armor = [](ItemID id) -> const ArmorRam* {
                for (u32 i = 0; i < gArmorDBp->total; i++) if (gArmorDBp->Armor[i].ID == id) return &gArmorDBp->Armor[i];
                return nullptr;
            };
            auto gear = [](ItemID id) -> const Gear_RAM* {
                for (u32 i = 0; i < gItemDBp->total; i++) if (gItemDBp->Gear[i].ID == id) return &gItemDBp->Gear[i];
                return nullptr;
            };
            auto entity = [](ItemID id) -> const EntityRAM* {
                for (u32 i = 0; i < gEntityDB->total; i++) if (gEntityDB->entities[i].ID == id) return &gEntityDB->entities[i];
                return nullptr;
            };
            const EntityRAM* alaron = entity(0x023F);
            Check(alaron && !strcmp(alaron->Name, "Alaron") && alaron->Level == 1, "Alaron (0x023F): level %u",
                  alaron ? alaron->Level : 0);
            const EntityRAM* wolf = entity(0x0279);
            Check(wolf && !strcmp(wolf->Name, "Wolf") && wolf->Level == 2, "Wolf (0x0279): level %u", wolf ? wolf->Level : 0);
            const SpellRAM* fb = spell(0x0305);
            Check(fb && !strcmp(fb->name, "Fireball") && fb->damage == 5 && fb->stamina == 15,
                  "Fireball (0x0305): damage %u, stamina %u", fb ? fb->damage : 0, fb ? fb->stamina : 0);
            const WeaponRam* dagger = weapon(0x0726);
            const WeaponRam* sword = weapon(0x0725);
            Check(dagger && !strcmp(dagger->name, "Dagger") && dagger->price == 50 && sword &&
                      !strcmp(sword->name, "Broadsword") && sword->price == 1125 && sword->Hit == 40 && sword->damage == 3,
                  "Dagger (0x0726) price %u; Broadsword (0x0725) price %u, hit %u, damage %u", dagger ? dagger->price : 0,
                  sword ? sword->price : 0, sword ? sword->Hit : 0, sword ? sword->damage : 0);
            const ArmorRam* leather = armor(0x0501);
            Check(leather && !strcmp(leather->name, "Leather Armor") && leather->price == 80 && leather->protection == 2,
                  "Leather Armor (0x0501): price %u, protection %u", leather ? leather->price : 0,
                  leather ? leather->protection : 0);
            const Gear_RAM* belt = gear(0x0E01);
            Check(belt && !strcmp(belt->name, "Belt of Teleport") && belt->price == 25500, "Belt of Teleport (0x0E01): price %u",
                  belt ? belt->price : 0);
        }
        // dialogue characters
        {
            DialogEntityDB* db = gDialogEntityDBp;
            bool ok = db->total;
            for (u32 i = 0; i < db->total; i++)
                if (!GoodName(db->ents[i].name, sizeof db->ents[i].name)) ok = false;
            Check(ok, "dialogue characters: %u, every name readable", db->total);
            for (u32 i = 0; i < db->total; i++)
                Line("    dialogue %3u  %04X  %s", i, db->ents[i].ID, db->ents[i].name);
        }
    });
    return used0;
}

bool EntityExists(ItemID id) {
    for (u32 i = 0; i < gEntityDB->total; i++)
        if (gEntityDB->entities[i].ID == id) return true;
    return false;
}

const char* EntityName(ItemID id) {
    for (u32 i = 0; i < gEntityDB->total; i++)
        if (gEntityDB->entities[i].ID == id) return gEntityDB->entities[i].Name;
    return "?";
}

// Readable text: printable bytes, newlines and tabs, nothing else below 0x20.
bool GoodText(const char* s, size_t max) {
    size_t n = strnlen(s, max);
    if (n == max) return false;
    for (size_t i = 0; i < n; i++) {
        u8 c = (u8)s[i];
        if (c < 0x20 && c != '\n' && c != '\t' && c != '\r') return false;
    }
    return true;
}

void CheckStringTables() {
    struct Table {
        const char* name;
        uintptr_t start, end;
    } tables[] = {
        { "common strings", commonstrings_ROM_START_OFFSET, commonstrings_ROM_END_OFFSET },
        { "copyright", copyright_ROM_START_OFFSET, copyright_ROM_END_OFFSET },
        { "Controller Pak", controller_ROM_START_OFFSET, controller_ROM_END_OFFSET },
        { "combat", combatstrings_ROM_START_OFFSET, combatstrings_ROM_END_OFFSET },
        { "cheat codes", cheatstrings_ROM_START_OFFSET, cheatstrings_ROM_END_OFFSET },
        { "credits", credits_ROM_START_OFFSET, credits_ROM_END_OFFSET },
        { "potion names", potionnames_ROM_START_OFFSET, potionnames_ROM_END_OFFSET },
        { "item details", itemdetails_ROM_START_OFFSET, itemdetails_ROM_END_OFFSET },
        { "stat details", statdetails_ROM_START_OFFSET, statdetails_ROM_END_OFFSET },
        { "spell details", spelldetails_ROM_START_OFFSET, spelldetails_ROM_END_OFFSET },
        { "skill details", skilldetails_ROM_START_OFFSET, skilldetails_ROM_END_OFFSET },
        { "potion details", potiondetails_ROM_START_OFFSET, potiondetails_ROM_END_OFFSET },
    };
    for (const Table& t : tables) {
        Guarded(t.name, [&] {
            u32 used = get_memUsed();
            u32 unpacked = Rom::Be16(t.start);
            Port_RomStringFixes(false);   // U8: the ROM's raw table (the fixes are checked below)
            char** strings = RomString::Load(ROM_PTR(u8, t.start), t.end - t.start);
            Port_RomStringFixes(true);
            // the table: u16 count, then for each string a length byte and the text; it fills the unpacked size
            const u8* table = (const u8*)strings[0] - 3;
            u16 count = *(const u16*)table;
            bool ok = count > 0;
            const u8* p = table + 2;
            for (u16 i = 0; i < count && ok; i++) {
                if (strings[i] != (const char*)p + 1 || !GoodText(strings[i], *p)) ok = false;
                p += *p + 1;
            }
            size_t filled = p - table;
            ok = ok && filled <= unpacked && unpacked - filled < 4;
            Check(ok, "%s: %u strings, readable, filling the unpacked table (%zu of %u bytes); first: \"%.40s\"", t.name,
                  count, filled, unpacked, count ? strings[0] : "");
            RomString::Free(strings);
            Check(get_memUsed() == used, "%s: freed again", t.name);
        });
    }
}

// U6-U8 (the sweep): the data fixes (port/data_patch.cpp) are in place after Port_FillData and the item and text loads
void CheckSweepDataFixes() {
    Guarded("sweep data fixes", [] {
        bool regions = key_item_flags_2[14] == 0 && key_item_flags_2[15] == 799;
        u8 gems = 0xFF;
        for (const potionRecipie& r : potionRecipies)
            if (r.ID == POTION_CHARISMA) gems = r.gemstone;
        Check(regions && gems == 1, "data fixes: Cradawgh's Body reveals no region, Map 13 the Eastern Beach (799); the "
              "Charisma Potion takes %u Gemstone (the ROM: 2)", gems);
        u32 used = get_memUsed();
        char** spells = RomString::Load(ROM_PTR(u8, spelldetails_ROM_START_OFFSET), spelldetails_ROM_END_OFFSET - spelldetails_ROM_START_OFFSET);
        char** items = RomString::Load(ROM_PTR(u8, itemdetails_ROM_START_OFFSET), itemdetails_ROM_END_OFFSET - itemdetails_ROM_START_OFFSET);
        bool shields = strstr(spells[0], "add 2 per Rank") && strstr(spells[23], "add 2 per Rank") && strstr(spells[32], "add 2 per Rank");
        bool oriana = strncmp(items[16], "A scroll from Oriana.", 21) == 0;
        bool tap = strstr(items[64], "Tap Stamina spell.") != NULL;
        RomString::Free(items);
        RomString::Free(spells);
        const char* scroll = "?";
        const char* wand = "?";
        for (u32 i = 0; i < gItemDBp->total; i++) {
            if (gItemDBp->Gear[i].ID == 0x1105) scroll = gItemDBp->Gear[i].name;
            if (gItemDBp->Gear[i].ID == 0x0D15) wand = gItemDBp->Gear[i].name;
        }
        Check(shields && oriana && tap && !strcmp(scroll, "Wraith Touch") && !strcmp(wand, "Teleportation") && get_memUsed() == used,
              "text fixes: the shields' texts say 2 per rank; Oriana's Scroll and the Tap Stamina scroll described; scroll "
              "1105 \"%s\", wand 0D15 \"%s\" (the ROM had their names swapped); freed again", scroll, wand);
        // sweep 2: the Chaos Shield's price (S2-07) and Sense Aura's words for a resistance (S2-01)
        u16 chaosPrice = 0;
        u8 ironRange = 0;
        if (gWeaponsDB)
            for (u32 i = 0; i < gWeaponsDB->Total; i++)
                if (gWeaponsDB->weapons[i].ID == 0x071D) ironRange = gWeaponsDB->weapons[i].Range;
        if (gArmorDBp)
            for (u32 i = 0; i < gArmorDBp->total; i++)
                if (gArmorDBp->Armor[i].ID == 0x061B) chaosPrice = gArmorDBp->Armor[i].price;
        char* labels[17];
        for (int i = 0; i < 17; i++) labels[i] = (char*)"Fire";
        char** savedLabels = element_labels;
        element_labels = labels;
        auto word = [](float percent) {
            static char text[128], line[64];
            ElemResist r = {};
            r.element = ELEMENT_FIRE;
            r.percent = percent;
            text[0] = 0;
            print_element_resist(&r, text, line, 0);
            return std::string(text);
        };
        std::string w0 = word(0.0f), w5 = word(0.5f), w15 = word(1.5f), w125 = word(1.25f), w2 = word(2.0f);
        element_labels = savedLabels;
        Check(chaosPrice == 2500 && ironRange == 10 && w0.find("Immune") == 0 && w5.find("Resistant") == 0 && w125.find("Vulnerable") == 0 &&
                  w15.find("Vulnerable") == 0 && w2.find("Vulnerable") == 0,
              "sweep 2: the Chaos Shield costs %u (the ROM: 1,000), the Throwing Iron's range %u (the ROM: 100); Sense Aura: x0 \"%s\", x0.5 \"%s\", x1.25 \"%s\", "
              "x1.5 \"%s\", x2 \"%s\" (the ROM called 1.25 and 1.5 resistant)", chaosPrice, ironRange, w0.c_str(), w5.c_str(),
              w125.c_str(), w15.c_str(), w2.c_str());
    });
}

// U13 (sweep 3): equipment's Endurance, gear spells and potions through a save, experience's ceiling, the Acid
// Flask's text (the gear list's gaps: script gear-slots.txt). Each on a fresh Alaron sheet, freed again.
void CheckSweep3Fixes() {
    Guarded("sweep 3 fixes", [] {
        load_gamestateFunnel();
        u32 used0 = get_memUsed();
        auto make = []() {
            CharSheet* c;
            ALLOC(c, __LINE__);
            Entity::Init(c, IDEnt(entityList[EntInd_Alaron]), 3);
            c->Stats->Base[STAT_STR] = c->Stats->magicMod[STAT_STR] = c->Stats->Modded[STAT_STR] = 30;
            c->Stats->Base[STAT_INT] = c->Stats->magicMod[STAT_INT] = c->Stats->Modded[STAT_INT] = 30;
            Entity::UnequipAll(c);
            if (!c->potionEffects) {   // (kind 3 makes none)
                ALLOCS(c->potionEffects, sizeof(PotionEffect*) * POTION_FXMAX, __LINE__);
                N64memset(c->potionEffects, 0, sizeof(PotionEffect*) * POTION_FXMAX);
            }
            return c;
        };
        auto drop = [](CharSheet* c) { Entity::Free(c); HFREE(c, __LINE__); };
        auto wound = [](CharSheet* c) {   // down to Endurance 2
            s32 stam = CharStats::getModded(c->Stats, STAT_STAM), end = CharStats::getModded(c->Stats, STAT_END);
            if (end > 2) Entity::DecreaseHP(c, stam + end - 2);
        };
        auto unequip = [](CharSheet* c, ItemID id) {
            u16 slot = c->pItemList->GetSlotByID(id);
            if (slot != 0xFFFF) Entity::UnequipGear(c, (u8)slot);
        };
        // B-04: the Ring of Healing (+5 END) taken off while wounded, three times; the Haste Amulet (-3) put on wounded
        CharSheet* c = make();
        u32 max0 = Entity::getHPMax(c), maxRing = max0;
        for (int i = 0; i < 3; i++) {
            Entity::EquipGear(c, 0x0C1F, NULL);
            wound(c);
            unequip(c, 0x0C1F);
            Entity::addHP(c, 200);
            maxRing = Entity::getHPMax(c);
            if (maxRing != max0) break;
        }
        u32 maxAmulet = max0;
        for (int i = 0; i < 2; i++) {
            wound(c);
            Entity::EquipGear(c, 0x1304, NULL);
            unequip(c, 0x1304);
            Entity::addHP(c, 200);
            maxAmulet = Entity::getHPMax(c);
        }
        bool alive = !Entity::isDead(c);
        drop(c);
        // B-02 / B-03: Boots of Speed (Haste for ever) and a Strength potion through the save, as a party member's sheet
        c = make();
        Entity::EquipGear(c, 0x0F2A, NULL);
        Entity::ApplyPotionEffect(c, POTION_STRENGTH, 7, HOURS(2));
        s32 str0 = CharStats::getModded(c->Stats, STAT_STR);
        static u8 buf[4096];
        memset(buf, 0, sizeof buf);
        SaveFile sav;
        SaveParty::Init(&sav, buf);
        SaveParty::SaveCharSheetEffects(&sav, c);
        SaveParty::Init(&sav, buf);
        CharSheet* b = SaveParty::LoadCharSheet(&sav);   // as LoadCharSheetEffects, without the portrait
        if (b->potionEffects) FREE(b->potionEffects, __LINE__);
        Port_LoadSheetEffects(&sav, b);
        int haste = 0, wrong = 0;
        for (int i = 0; i < MAGIC_FXMAX; i++)
            if (b->effects[i]) {
                if (b->effects[i]->index == SpellInd_Haste && b->effects[i]->timer == (u32)-1) haste++;
                else wrong++;
            }
        u8 power = 0;
        u32 timer = 0;
        for (int i = 0; i < POTION_FXMAX; i++)
            if (b->potionEffects && b->potionEffects[i] && b->potionEffects[i]->ID == POTION_STRENGTH) {
                power = b->potionEffects[i]->power;
                timer = b->potionEffects[i]->timer;
            }
        s32 strLoaded = CharStats::getModded(b->Stats, STAT_STR);
        Entity::ResetEffects(b);   // a battle's end
        s32 str1 = CharStats::getModded(b->Stats, STAT_STR);
        unequip(b, 0x0F2A);
        int left = 0;
        for (int i = 0; i < MAGIC_FXMAX; i++)
            if (b->effects[i]) left++;
        drop(b);
        drop(c);
        // U29 (SV-02): the same member saved as the game saves him: his sheet from the bench copy BenchParty makes
        // (SaveEntity::Copy: no effects), the ROM's way and U29's (the effects from the member himself)
        c = make();
        c->Stats->health[STAT_STR] = 30;   // (make() leaves the saved current value at Alaron's own; a game's sheet agrees)
        Entity::EquipGear(c, 0x0F2A, NULL);
        Entity::ApplyPotionEffect(c, POTION_STRENGTH, 7, HOURS(2));
        s32 strLive = CharStats::getModded(c->Stats, STAT_STR);
        CharSheet* copy = SaveEntity::InitEntity(c->ID);
        SaveEntity::Copy(c, copy);
        int potRom = 0, potPort = 0, hastePort = 0, wrongPort = 0;
        s32 strPort = 0;
        for (int way = 0; way < 2; way++) {
            memset(buf, 0, sizeof buf);
            SaveParty::Init(&sav, buf);
            if (way == 0) SaveParty::SaveCharSheetEffects(&sav, copy);
            else Port_SaveSheetEffects(&sav, copy, c);
            SaveParty::Init(&sav, buf);
            CharSheet* l = SaveParty::LoadCharSheet(&sav);
            if (l->potionEffects) FREE(l->potionEffects, __LINE__);
            Port_LoadSheetEffects(&sav, l);
            int pots = 0;
            for (int i = 0; i < POTION_FXMAX; i++)
                if (l->potionEffects && l->potionEffects[i] && l->potionEffects[i]->ID == POTION_STRENGTH &&
                    l->potionEffects[i]->power == 7)
                    pots++;
            if (way == 0) potRom = pots;
            else {
                potPort = pots;
                strPort = CharStats::getModded(l->Stats, STAT_STR);
                for (int i = 0; i < MAGIC_FXMAX; i++)
                    if (l->effects[i]) {
                        if (l->effects[i]->index == SpellInd_Haste && l->effects[i]->timer == (u32)-1) hastePort++;
                        else wrongPort++;
                    }
            }
            unequip(l, 0x0F2A);
            drop(l);
        }
        unequip(copy, 0x0F2A);
        drop(copy);
        unequip(c, 0x0F2A);
        drop(c);
        // B-05: saved wounded with the ring on
        c = make();
        Entity::EquipGear(c, 0x0C1F, NULL);
        wound(c);
        u32 hpSaved = Entity::getHPCurrent(c);
        memset(buf, 0, sizeof buf);
        SaveParty::Init(&sav, buf);
        SaveParty::SaveCharSheet(&sav, c);
        SaveParty::Init(&sav, buf);
        b = SaveParty::LoadCharSheet(&sav);
        u32 hpLoaded = Entity::getHPCurrent(b), hpMax = Entity::getHPMax(b);
        drop(b);
        drop(c);
        // B-06: experience held at the 24 bits the save keeps
        c = make();
        Entity::AddExp(c, 20000000);
        u32 exp = c->EXP->total;
        u32 level = CharStats::getBase(c->Stats, STAT_LV);
        drop(c);
        // the sweep of December 22: a Stealth potion (number 16) through the save; one of two Rings of Healing taken off
        c = make();
        c->Skills->SkillBase[SKILL_Stealth] = c->Skills->SkillModded[SKILL_Stealth] = 2;
        Entity::ApplyPotionEffect(c, POTION_STEALTH, 0, HOURS(2));
        s32 stealth0 = c->Skills->getModdedSkill(SKILL_Stealth);
        memset(buf, 0, sizeof buf);
        SaveParty::Init(&sav, buf);
        Port_SaveSheetEffects(&sav, c, c);
        SaveParty::Init(&sav, buf);
        b = SaveParty::LoadCharSheet(&sav);
        if (b->potionEffects) FREE(b->potionEffects, __LINE__);
        Port_LoadSheetEffects(&sav, b);
        s32 stealth1 = b->Skills->getModdedSkill(SKILL_Stealth);
        int stealths = 0, potions1 = 0;
        for (int i = 0; i < POTION_FXMAX; i++)
            if (b->potionEffects[i]) {
                potions1++;
                stealths += b->potionEffects[i]->ID == POTION_STEALTH && b->potionEffects[i]->timer == HOURS(2);
            }
        drop(b);
        drop(c);
        c = make();
        for (int i = 0; i < 2; i++) Entity::EquipGear(c, 0x0C1F, NULL);
        unequip(c, 0x0C1F);
        bool ringStays = Entity::HasSpellEffect(c, SpellInd_Photosynthesis);
        unequip(c, 0x0C1F);
        bool ringEnds = !Entity::HasSpellEffect(c, SpellInd_Photosynthesis);
        drop(c);
        u32 usedEnd = get_memUsed();   // (before the flag table goes)
        clear_gamestatefunnel();
        // A-04: the Acid Flask's text
        char** potions = RomString::Load(ROM_PTR(u8, potiondetails_ROM_START_OFFSET), potiondetails_ROM_END_OFFSET - potiondetails_ROM_START_OFFSET);
        bool acid = strstr(potions[3], "lowering its Protection") != NULL;
        char acidText[72];
        snprintf(acidText, sizeof acidText, "%s", potions[3]);
        RomString::Free(potions);
        Check(maxRing == max0 && maxAmulet == max0 && alive,
              "sweep 3 B-04: Endurance gear on and off while wounded leaves max HP %u (ring: %u, amulet: %u; the ROM grew it)",
              max0, maxRing, maxAmulet);
        Check(haste == 1 && wrong == 0 && power == 7 && timer == HOURS(2) && str1 <= strLoaded && left == 0,
              "sweep 3 B-02/B-03: after a save and load the boots' Haste is back for ever (%d, %d wrong), the Strength potion "
              "power %u timer %u (saved 7, %u); a battle's end leaves STR %d (loaded %d, saved %d; the ROM's Debilitation "
              "reversed gave +10); taking the boots off ends it (%d left)",
              haste, wrong, power, timer, (u32)HOURS(2), str1, strLoaded, str0, left);
        Check(potRom == 0 && potPort == 1 && strPort == strLive && hastePort == 1 && wrongPort == 0,
              "U29 (SV-02): a Strength potion drunk on the map, saved through the bench copy: the ROM's way keeps %d, U29's "
              "%d with STR %d (live %d); the boots' Haste once from the gear (%d, %d other)",
              potRom, potPort, strPort, strLive, hastePort, wrongPort);
        Check(hpLoaded <= hpSaved + 5 && hpLoaded < hpMax,
              "sweep 3 B-05: saved wounded with the Ring of Healing on at %u HP, loaded at %u of %u (the ROM: full)", hpSaved,
              hpLoaded, hpMax);
        Check(stealths == 1 && potions1 == 1 && stealth1 == stealth0 && ringStays && ringEnds,
              "sweep of December 22: a Stealth potion lasts through a save (%d of %d effects, Stealth %d, saved %d); one of two "
              "Rings of Healing taken off leaves the other's spell (%d), the second ends it (%d)",
              stealths, potions1, stealth1, stealth0, ringStays, ringEnds);
        Check(exp == 0xFFFFFF && level == 40, "sweep 3 B-06: experience held at %u (24 bits), level %u", exp, level);
        Check(acid && usedEnd == used0, "sweep 3 A-04: the Acid Flask's text says it lowers Protection (\"%s...\"); freed again (%d bytes left)", acidText, (int)(usedEnd - used0));
    });
}

// V1 (Q34): the quest guide's table walks the story. For each main step, with its own flags set and every earlier
// main step done (its first clear flag set), it is current; a flag that can't be set (a computed one) is noted.
// Every hint fits (<= 38 characters, no % or ;); the main ids rise (1-46; 48 main steps with M30a, M30b, M33a; M16 optional).
void CheckGuide() {
    Guarded("quest guide", [] {
        int steps = Port_GuideStepCount(), mains = 0, walked = 0, lastId = 0, lastSub = 0;
        bool order = true, hints = true, labels = true;
        std::string bad, computed;
        u32 used = get_memUsed();
        for (int k = 0; k < steps; k++) {
            const PortGuideStep* s = Port_GuideStep(k);
            size_t len = strlen(s->hint);
            char own[8];   // (its label names it, as the story run finds steps: V5's went by `main`, so M16, optional, was O-84)
            Port_GuideLabel(s, own);
            if ((own[0] != 'M' && own[0] != 'O') || (own[0] == 'M') != (s->id < 100) ||
                atoi(own + 1) + (own[0] == 'O' ? 100 : 0) != s->id || own[3] != s->sub)
                labels = false;
            // (2026-11-23) the buffers hold 57 after "Next: " / "NEXT: " (guide.cpp: char[64]; Journal.cpp's "<diamond> Main: " has char[96], U56), and the map line
            // splits at most 16 words with its "NEXT:" (was 38, the first draft's rule; measured: 57 normal characters fit)
            int words = 0;
            for (const char* c = s->hint; *c; c++) words += (*c != ' ' && (c == s->hint || c[-1] == ' '));
            if (len == 0 || len > 57 || words > 15 || strchr(s->hint, '%') || strchr(s->hint, ';')) hints = false;
            if (!s->main) continue;
            if (s->id * 256 + s->sub <= lastId * 256 + lastSub) order = false;   // (ascending, a sub-step after its id; M16
            lastId = s->id;                                                    // Pandara is optional since V1: 45 main steps,
            lastSub = s->sub;                                                  // 48 with M30a, M30b, M33a since 2026-11-24)
            char label[8];
            Port_GuideLabel(s, label);
            mains++;
            load_gamestateFunnel();
            for (int j = 0; j < k; j++) {
                const PortGuideStep* e = Port_GuideStep(j);
                if (e->main && e->clear[0]) setEventFlag(e->clear[0], true);
            }
            bool settable = true;
            for (int n = 0; n < 3 && s->needs[n]; n++) {
                setEventFlag(s->needs[n], true);
                if (!getEventFlag(s->needs[n])) {
                    settable = false;
                    computed += std::string(" ") + label + ":" + std::to_string(s->needs[n]);
                }
            }
            if (Port_GuideStepCurrent(k)) walked++;
            else if (settable && bad.size() < 60) bad += std::string(" ") + label;
            else if (!settable) walked++;   // (a computed need: its inputs are the game's, not the table's)
            clear_gamestatefunnel();
        }
        Check(order && hints && labels && mains == 48 && walked == mains && bad.empty() && get_memUsed() == used,
              "quest guide: %d steps (%d main, ids in order); each main step is current with its flags set and the ones "
              "before done (%d of %d%s%s); computed needs not set by the check:%s; hints fit; labels name their steps",
              steps, mains, walked, mains, bad.empty() ? "" : ", not current:", bad.c_str(), computed.empty() ? " none" : computed.c_str());
    });
}

// U14 (sweep 4, B4-01 to B4-05): the game clears some of the guide's done flags again later (dialogue 1072 and the
// docks: 3210; Roog's Cave's entrance: 587; a member leaving: the joined flags 412 Niesen, 89-91 the castle's three,
// 574 Dougal). Walk the main chain (each earlier step's needs and first done flag; the castle's companions joined
// once M06 is behind: 5004 is computed from 89-91), then clear those flags: the first current main step must stay the same unless the step's own needs went.
// Also Dougal's step (O17) after his betrayal (574 cleared, 582 set).
void CheckGuideClears() {
    Guarded("quest guide: flags the game clears", [] {
        static const u16 kCleared[] = {3210, 587, 412, 574, 89, 90, 91};
        int steps = Port_GuideStepCount(), cases = 0, kept = 0;
        std::string bad;
        u32 used = get_memUsed();
        auto firstMain = [&]() {
            for (int i = 0; i < steps; i++)
                if (Port_GuideStep(i)->main && Port_GuideStepCurrent(i)) return (int)Port_GuideStep(i)->id;
            return 0;
        };
        for (int k = 0; k < steps; k++) {
            const PortGuideStep* s = Port_GuideStep(k);
            if (!s->main) continue;
            load_gamestateFunnel();
            for (int j = 0; j < k; j++) {   // (the steps before: their needs too, as in play; the companions once M06 is behind)
                const PortGuideStep* e = Port_GuideStep(j);
                if (!e->main) continue;
                for (int n = 0; n < 3 && e->needs[n]; n++) setEventFlag(e->needs[n], true);
                if (e->clear[0]) setEventFlag(e->clear[0], true);
                if (e->id == 6) {
                    setEventFlag(89, true);
                    setEventFlag(90, true);
                }
            }
            for (int n = 0; n < 3 && s->needs[n]; n++) setEventFlag(s->needs[n], true);
            int before = firstMain();
            for (u16 f : kCleared) setEventFlag(f, false);
            bool needsGone = false;
            for (int n = 0; n < 3 && s->needs[n]; n++)
                if (!getEventFlag(s->needs[n])) needsGone = true;
            if (!needsGone && before) {
                cases++;
                int after = firstMain();
                if (after == before) kept++;
                else if (bad.size() < 60) bad += " M" + std::to_string(before) + "->M" + std::to_string(after);
            }
            clear_gamestatefunnel();
        }
        // O17: Dougal's step after he turned enemy
        bool dougal = false;
        for (int k = 0; k < steps; k++) {
            if (Port_GuideStep(k)->id != 117) continue;
            load_gamestateFunnel();
            setEventFlag(551, true);
            setEventFlag(574, true);
            setEventFlag(574, false);
            setEventFlag(582, true);
            dougal = !Port_GuideStepCurrent(k);
            clear_gamestatefunnel();
        }
        Check(cases > 30 && kept == cases && dougal && get_memUsed() == used,
              "quest guide: the flags the game clears again (3210, 587, the joined flags) leave the next main step "
              "where it was (%d of %d steps%s%s); Dougal's step ends with his betrayal: %s",
              kept, cases, bad.empty() ? "" : ", moved:", bad.c_str(), dougal ? "yes" : "no");
    });
}

void CheckCinematicText() {
    Guarded("cinematic captions", [] {
        u32 used = get_memUsed();
        cinematictext_struct* text;
        ALLOC(text, __LINE__);
        memset(text, 0, sizeof *text);
        gCinematicTextP = text;
        CinematicText::AllocPointer8();
        u16 words = (cinematicTextTable_ROM_END_OFFSET - cinematicTextTable_ROM_START_OFFSET) / 2;
        u16 scenes = text->sceneCount;
        // walk the table as Sequence does: per scene a line count, then 3 numbers per line
        u32 pos = 1, lines = 0;
        for (u16 s = 0; s < scenes && pos < words; s++) {
            u16 n = text->captionTable[pos++];
            lines += n;
            pos += 3 * n;
        }
        bool fits = scenes > 0 && pos <= words && words - pos < 8;
        Check(fits, "caption table: %u scenes, %u lines, %u of its %u u16 used", scenes, lines, pos, words);

        // every line of every scene, through the game's own Sequence and LoadNextLine
        bool ok = fits;
        u32 checked = 0;
        char first[64] = "";
        for (u16 s = 0; s < scenes && ok; s++) {
            CinematicText::Sequence(s);
            u16 n = text->caption_scene_max;
            u16 prevStart = 0;
            for (u16 l = 0; l < n && ok; l++) {
                if (!GoodText(text->nextCaption, sizeof text->nextCaption) || text->nextCaption[0] == 0) ok = false;
                if (text->runtime < prevStart || text->captionTime == 0 || text->captionTime > 60 * 60) ok = false;
                if (!ok) Line("    scene %u line %u: time %u for %u: \"%.60s\"", s, l, text->runtime, text->captionTime,
                              text->nextCaption);
                if (checked == 0) snprintf(first, sizeof first, "%s", text->nextCaption);
                prevStart = text->runtime;
                checked++;
                if (l + 1 < n) CinematicText::LoadNextLine();
            }
        }
        Check(ok && checked == lines,
              "all %u caption lines unpack to readable text with rising times; first: \"%.50s\"", checked, first);
        CinematicText::FreePointer8();
        HFREE(text, __LINE__);
        gCinematicTextP = nullptr;
        Check(get_memUsed() == used, "captions: freed again");
    });
}

void CheckEventFlags() {
    Guarded("event flags", [] {
        u32 used = get_memUsed();
        load_gamestateFunnel();
        GameStateFunnel* g = gameStates;
        const u8* rom = Rom::Data() + gamestatefunnel_rom_OFFSET;
        Check(g->flagTotal == 5001 + 626 && g->bitFlags == 5001 && g->flagCountB == 1372,
              "event flag table: %u flags (%u one-bit), %u input-list entries", g->flagTotal, g->bitFlags, g->flagCountB);
        Check(g->States_pointer == g->states && g->other_pointer == g->unklist,
              "its two offsets point at its own arrays on PC (states, input lists)");
        bool same = true;   // (otherStates follows states directly; the records: 5397's input list is the port's fix, port/flag_patch.h; K11h)
        for (int i = 0; i < 5001 + 626; i++) {
            const Struct_State& s = g->states[i];
            const u8* r = rom + 0x20 + 8 * i;
            if (i == 5397 || i == 5551) continue;
            if (s.shortA != Port_ReadBe16(r) || s.shortB != Port_ReadBe16(r + 2) || s.type != r[4] || s.command != r[5] ||
                s.length != r[7])
                same = false;
        }
        for (int i = 0; i < 1372; i++)
            if (g->unklist[i] != Port_ReadBe16(rom + 0xAFF8 + 2 * i)) same = false;
        Check(same, "every flag record and input list matches the ROM (the Flag bytes may change: computed at load; "
                    "5397 and 5551 are fixed)");
        {   // K11h (B21): Tamberlain's first-meeting flag
            const u8* r = rom + 0x20 + 8 * 5397;
            u16 romAt = Port_ReadBe16(r + 2);
            u8 romLen = r[7];
            const u16 want[5] = {372, 400, 399, 402, 3149};
            bool romRule = r[4] == FLAG_LOG && r[5] == FLAG_MSK && Port_ReadBe16(r) == 0 && romLen == 5;
            for (int i = 0; romRule && i < 5; i++) romRule = Port_ReadBe16(rom + 0xAFF8 + 2 * (romAt + i)) == want[i];
            const Struct_State& t = g->states[5397];
            bool fixed = t.type == FLAG_LOG && t.command == FLAG_MSK && t.shortA == 0 && t.length == 2 &&
                         g->unklist[t.shortB] == 372 && g->unklist[t.shortB + 1] == 481 && t.shortB == g->states[5398].shortB;
            {   // K11m (B11): Pandara's pre-gate scene: 5158 = 458 and 4239 set, 479 clear (no test of 480, the gate passed)
                const Struct_State& p = g->states[5158];
                bool rule = p.type == FLAG_LOG && p.command == FLAG_MSK && p.shortA == 5 && p.length == 3 &&
                            g->unklist[p.shortB] == 458 && g->unklist[p.shortB + 1] == 479 && g->unklist[p.shortB + 2] == 4239;
                g->states[480].Flag = 1;   // the gate passed, as a loaded save has it
                g->states[479].Flag = 0;
                Port_ApplyFlagImplications(g);
                bool follows = g->states[479].Flag == 1;
                g->states[480].Flag = 0;
                g->states[479].Flag = 0;
                set_gamestateFunnel_f(g);
                Check(rule && follows, "flag fixes: Pandara's pre-gate scene (5158) tests 458, 479 and 4239 but not 480 (the gate "
                      "passed); a save with 480 set loads with 479 (her scene done) set too");
            }
            {   // K11l (B27): Becan's shop flag
                const u8* rb = rom + 0x20 + 8 * 5551;
                u16 at = Port_ReadBe16(rb + 2);
                bool romB = rb[4] == FLAG_LOG && rb[5] == FLAG_MSK && Port_ReadBe16(rb) == 0 && rb[7] == 2 &&
                            Port_ReadBe16(rom + 0xAFF8 + 2 * at) == 71 && Port_ReadBe16(rom + 0xAFF8 + 2 * (at + 1)) == 194;
                const Struct_State& b = g->states[5551];
                bool fixedB = b.length == 1 && b.shortB == at + 1 && g->unklist[b.shortB] == 194 && b.shortA == 0;
                Check(romB && fixedB, "flag fixes: 5551 (Becan at his shop) is \"neither 71 nor 194\" in the ROM and \"not 194\" "
                      "now (the second slot of its own list)");
            }
            Check(romRule && fixed, "flag fixes: 5397 (Tamberlain met at the inn) is \"none of 372 400 399 402 3149\" in the ROM "
                  "and \"neither 372 nor 481\" now (5398's list; no list changed)");
        }
        bool inputs = true;
        for (int i = 0; i < 5001 + 626; i++) {
            const Struct_State& s = g->states[i];
            if (s.type < FLAG_BIT && s.shortB + s.length > 1372) inputs = false;
        }
        Check(inputs, "every computed flag's input list lies inside the table");
        Check(getEventFlag(1) && !getEventFlag(0), "flag 1 reads true, flag 0 false");
        // K11e: AMANN_EXPLAIN_FLAGS=<n>,... prints how each computed flag is made from other flags (two levels deep)
        if (const char* ef = getenv("AMANN_EXPLAIN_FLAGS")) {
            static const char* kType[] = {"LOG", "VAL", "CNT", "BIT"};
            static const char* kCmd[] = {"AND", "IOR", "EOR", "NOT", "MSK", "EQU", "GRT", "LST", "NEQ"};
            std::function<void(u16, int)> explain = [&](u16 f, int depth) {
                const Struct_State& s = g->states[f];
                char ins[160] = "";
                if (s.type < FLAG_BIT)
                    for (u16 i = 0; i < s.length; i++)
                        snprintf(ins + strlen(ins), sizeof ins - strlen(ins), " %u", g->unklist[s.shortB + i]);
                Line("    %*sflag %u = %u: %s %s value %u, inputs:%s", depth * 2, "", f, getEventFlag(f),
                     s.type < 4 ? kType[s.type] : "?", s.command < 9 ? kCmd[s.command] : "?", s.shortA,
                     s.type < FLAG_BIT ? ins : " (a plain flag)");
                if (s.type < FLAG_BIT && depth < 2)
                    for (u16 i = 0; i < s.length; i++)
                        if (g->unklist[s.shortB + i] != 0xFFFF) explain(g->unklist[s.shortB + i], depth + 1);
            };
            for (const char* p = ef; *p;) {
                explain((u16)strtoul(p, (char**)&p, 10), 0);
                while (*p == ',' || *p == ' ') p++;
            }
        }
        clear_gamestatefunnel();
        Check(get_memUsed() == used, "event flags: freed again");
    });
}

void CheckAudioKeys() {
    Guarded("audio keys", [] {
        u32 used = get_memUsed();
        audiokey_struct* k = load_audiokey();
        Check(k->a == k->d && k->b == k->e && k->c == k->f, "audio keys: the three offsets point at the PC struct's arrays");
        Check(k->aLen == 220 && k->bLen == 276 && k->cLen == 560, "audio keys: %u actors, %u keys, %u list entries",
              k->aLen, k->bLen, k->cLen);
        bool ok = true;
        for (const audiokeyEntryA& a : k->d)
            if (a.first + a.count > 560) ok = false;
        for (u16 c : k->f)
            if (c >= 276) ok = false;
        for (const audioKeyEntryB& b : k->e)
            if (b.frame > 65500 || b.arrLen > 4) ok = false;
        Check(ok, "audio keys: every actor's list, key index and frame is in range (first actor: %u keys from %u)",
              k->d[0].count, k->d[0].first);
        Audiokey_free(k);
        Check(get_memUsed() == used, "audio keys: freed again");
    });
}

// K5 (E02): the shop's buy and sell prices (WidgetInvShop::GetGoldPrice's arithmetic, u16 truncation included) with
// Party::Barter's factor: with the port's floor the shop never pays more than it charges; without it, it did.
void CheckBarter() {
    auto buy = [](u32 price, float b) { float gold = price; return (u16)(b * gold + gold); };
    auto sell = [](u32 price, float b) { return (u16)(price * (1.0f - b) * 0.5f); };
    u32 loopsFloored = 0, loopsRaw = 0, pairs = 0;
    float worst = 0;
    for (int shop = 0; shop <= 20; shop++)
        for (int party = 0; party <= 20; party++) {
            float raw = (shop - party) * 0.05f, b = Port_BarterFloor(raw);
            if (b < worst) worst = b;
            pairs++;
            for (u32 price = 1; price <= 30000; price++) {   // (the buy price fits a u16 for every factor here)
                if (sell(price, b) > buy(price, b)) loopsFloored++;     // a loop: the shop pays more than it charges
                if (sell(price, raw) > buy(price, raw)) loopsRaw++;   // (ties at prices under 10 are truncation: no gain)
            }
        }
    Check(loopsFloored == 0 && loopsRaw > 0 && worst >= -0.30f,
          "barter: with the floor (%.2f) a shop never pays more than it charges (%u loops in %u skill pairs x 30000 prices); unfloored it did %u times",
          worst, loopsFloored, pairs, loopsRaw);
}

// L0: the enhancements' table (port/enhance.h): every row found by its script name, ID and flag name; unique names
// and CVars; the first setting ORIGINAL; each setting found by its name; the texts fit the options page; a step wraps
// round. Then E01 (potion prices): the recipes against the ROM's prices, and the four settings.
void CheckEnhancements() {
    bool ok = PORT_ENH_COUNT > 0;
    std::string why;
    for (u8 i = 0; i < PORT_ENH_COUNT; i++) {
        const PortEnhanceDef* r = Port_EnhanceDef(i);
        auto bad = [&](const char* what) { ok = false; why += std::string(r->id) + ": " + what + "; "; };
        if (Port_EnhanceFind(r->name) != i || Port_EnhanceFind(r->id) != i || Port_EnhanceFind(r->flag) != i) bad("not found by name");
        for (u8 j = 0; j < i; j++)
            if (!strcmp(r->cvar, Port_EnhanceDef(j)->cvar) || !strcmp(r->name, Port_EnhanceDef(j)->name)) bad("name or CVar taken");
        if (strncmp(r->cvar, "gAmannEnh", 9)) bad("CVar not gAmannEnh...");
        if (r->settings < 2 || r->settings > PORT_ENH_MAX_SETTINGS) bad("settings");
        if (strcmp(r->settingNames[0], "ORIGINAL")) bad("setting 0 not ORIGINAL");
        if (Port_EnhanceParseSetting(i, "off") != 0) bad("off");
        if (Port_EnhanceParseSetting(i, "on") != (r->settings == 2 ? 1 : -1)) bad("on");
        for (u8 k = 0; k < r->settings && k < PORT_ENH_MAX_SETTINGS; k++) {
            if (!r->settingNames[k] || !r->help[k]) { bad("a setting without a name or help"); continue; }
            if (Port_EnhanceParseSetting(i, r->settingNames[k]) != k) bad("a setting not found by its name");
            std::string dashed = r->settingNames[k];   // (a script's word: spaces as dashes, lower case)
            for (char& ch : dashed) ch = ch == ' ' ? '-' : (char)tolower((unsigned char)ch);
            if (Port_EnhanceParseSetting(i, dashed.c_str()) != k) bad("a setting not found by its script word");
            if (strlen(r->label) + 2 + strlen(r->settingNames[k]) > 30) bad("the line is longer than 30");
            // (a help line's width: measured in pixels by CheckHelpLines, port/check_borg.cpp: B92)
        }
        Line("    enhancement %s %-18s %-22s %-24s %u settings", r->id, r->flag, r->name, r->cvar, r->settings);
    }
    // a step wraps round both ways; nothing is left on
    Port_EnhanceStep(PORT_ENH_POTION_PRICES, -1, false);
    u8 back = Port_EnhanceLevel(PORT_ENH_POTION_PRICES);
    Port_EnhanceStep(PORT_ENH_POTION_PRICES, 1, false);
    u8 round = Port_EnhanceLevel(PORT_ENH_POTION_PRICES);
    Port_EnhanceResetAll();
    bool allOff = true;
    for (u8 i = 0; i < PORT_ENH_COUNT; i++) allOff = allOff && !Port_Enhanced(i);
    Check(ok && back == Port_EnhanceDef(PORT_ENH_POTION_PRICES)->settings - 1 && round == 0 && allOff,
          "enhancements: %u row(s), each found by name, ID and flag; texts fit; a step wraps round (%u, %u) %s",
          (unsigned)PORT_ENH_COUNT, back, round, why.c_str());

    // S11: the controls pop-up's texts are drawable in the game's font (it has no '%', ';' draws as ':', N3)
    {
        char why[96];
        bool ok2 = Port_ControlsCheckTexts(why, sizeof(why));
        Check(ok2, "controls pop-up: every page's text has the game's font cells %s", why);
    }

    // N4 (Q14): the skill texts with the numbers: one for each of the 18 lines when WITH NUMBERS (the Ranger's and
    // the Thief's follow their fix rows), none when ORIGINAL, each under 280 characters (the panel's twelve lines)
    {
        bool none = true;
        for (int i = 0; i < 18; i++) none = none && Port_SkillDetailsText(i) == NULL;
        Port_EnhanceSet(PORT_ENH_SKILL_DETAILS, 1, false);
        bool all = true;
        size_t longest = 0;
        for (int i = 0; i < 18; i++) {
            const char* t = Port_SkillDetailsText(i);
            if (!t) all = false;
            else if (strlen(t) > longest) longest = strlen(t);
        }
        const char* ranger0 = Port_SkillDetailsText(6);
        const char* thief0 = Port_SkillDetailsText(8);
        Port_EnhanceSet(PORT_ENH_RANGER_HARVEST, 1, false);
        Port_EnhanceSet(PORT_ENH_THIEF_HIT, 1, false);
        bool follow = Port_SkillDetailsText(6) != ranger0 && Port_SkillDetailsText(8) != thief0 && strstr(Port_SkillDetailsText(6), "1 + skill / 10") && strstr(Port_SkillDetailsText(8), "from behind only");
        Port_EnhanceResetAll();
        Check(none && all && longest <= 280 && follow, "skill details: none at ORIGINAL, all 18 with numbers (the longest %zu characters), the Ranger's and Thief's texts follow their fix rows", longest);
    }

    // U104 (Q94): every skill that costs Stamina says so: at ORIGINAL the game's own text with its added sentence (seven
    // skills: Healer, Mechanic, Merchant, Ranger, Thief, Troubadour, Wizard), under 280 characters; the others as shipped
    {
        Port_EnhanceResetAll();
        char** texts = RomString::Load(ROM_PTR(u8, skilldetails_ROM_START_OFFSET), skilldetails_ROM_END_OFFSET - skilldetails_ROM_START_OFFSET);
        int noted = 0;
        size_t longest = 0;
        bool ok = true;
        const int costs[] = { 2, 4, 5, 6, 8, 9, 11 };
        for (int i = 0; i < 18; i++) {
            std::string orig = texts[i];
            std::string shown = Port_SkillDescription(i, texts[i]);
            bool costsStamina = std::find(std::begin(costs), std::end(costs), i) != std::end(costs);
            if (costsStamina) {
                noted++;
                ok = ok && shown.size() > orig.size() && shown.compare(0, orig.size(), orig) == 0 && shown.find("Stamina") != std::string::npos;
            } else ok = ok && shown == orig;
            if (shown.size() > longest) longest = shown.size();
        }
        RomString::Free(texts);
        Check(ok && noted == 7 && longest <= 280, "skill descriptions (U104): the seven skills that cost Stamina say so at ORIGINAL, the rest as shipped (the longest %zu characters)", longest);
    }

    // N5 (Q16): SPELL DETAILS: none at ORIGINAL, every message with numbers (under 80 characters: three box lines)
    {
        Port_EnhanceResetAll();
        Port_SpellChanceParts(12, 2, 3, "day", 0.75f, 1.0f, 38);
        bool none = !Port_SpellFailText("Brenna", 38, 71, 5, 2) && !Port_SpellNoChargesText("Alaron") &&
                    !Port_SpellResistText("Goblin", 36, 12, 2, 1, 0) && !Port_SpellCapText("Goblin", 3);
        Port_SpellBegin("Brenna", "Fireball", "Goblin");
        Port_SpellWeakened(3, 2);
        Port_SpellMultiplier(0.5f);
        none = none && !*Port_SpellNotes();
        Port_EnhanceSet(PORT_ENH_SPELL_DETAILS, 1, false);
        size_t longest = 0;
        bool all = true, digits = true;
        auto take = [&](const char* t, const char* needle) {
            if (!t || !strstr(t, needle)) all = false;
            else {
                if (strlen(t) > longest) longest = strlen(t);
                if (strchr(t, '%') || strchr(t, ';')) digits = false;
            }
        };
        take(Port_SpellFailText("Brenna", 38, 71, 5, 2), "rolled 71 vs 38 (INT 12, spell lv 2 of 5, day x0.75)");
        take(Port_SpellNoChargesText("Alaron"), "no spell charges");
        take(Port_SpellResistText("Goblin", 36, 12, 2, 1, 12), "will 36 vs roll 12, strength 2 holds off power 1 (Vs +12)");
        take(Port_SpellCapText("Goblin", 3), "3 foes already controlled or stone");
        Port_SpellBegin("Brenna", "Fireball", "Goblin");
        Port_SpellWeakened(3, 2);
        Port_SpellMultiplier(0.5f);
        char line[256] = "Fireball cast on Goblin";
        Port_SpellNotesAppend(line);
        take(line, "Fireball cast on Goblin, power 3 - 2, resists: damage x0.50");
        bool cleared = !*Port_SpellNotes();
        Port_EnhanceResetAll();
        Check(none && all && digits && cleared && longest < 80, "spell details: none at ORIGINAL, every message with its numbers (the longest %zu characters, the box holds about 66), the notes appended once", longest);
    }

    // N6 (Q06): BATTLE INFO: Alaron's Fireball (stamina 15, spice): its cost at his Wizard skill, the menu entry and
    // whether he can pay it, the panel line; the stamina colour
    {
        load_gamestateFunnel();
        CharSheet* chara;
        ALLOC(chara, 952);
        Entity::Init(chara, IDEntInd(Alaron), 3);
        SpellInstance spell;
        memset(&spell, 0, sizeof spell);
        TempSpell::Init(&spell, (ItemID)((DB_SPELL << 8) | SpellList[SpellInd_Fireball]), 3);
        int wizard = chara->Skills->getModdedSkill(SKILL_Wizard);
        int castLevel = wizard < 3 ? wizard : 3;
        int cost = Port_BattleInfoSpellCost(chara, &spell);
        int wantCost = spell.stamina - castLevel < 1 ? 1 : spell.stamina - castLevel;
        char entry[64], line[48];
        bool canPay = Port_BattleInfoEntry(chara, &spell, entry, sizeof entry);
        int stamina = CharStats::getModded(chara->Stats, STAT_STAM);
        bool wantPay = false;   // no party: the spice can't be in a pack
        Port_BattleInfoPanelLine(&spell, line, sizeof line);
        char wantEntry[64], wantLine[48];
        snprintf(wantEntry, sizeof wantEntry, "%s  %d ST  Spice x0", spell.base.name, wantCost);
        snprintf(wantLine, sizeof wantLine, "Spice x0, %d ST", spell.stamina);   // (no owner found: the spell's own stamina)
        Color32 c;
        Port_BattleInfoStaminaColor(&c);
        bool ok = cost == wantCost && !strcmp(entry, wantEntry) && canPay == wantPay && !strcmp(line, wantLine) && c.G > c.R && c.G > c.B;   // (2026-12-14: pale green, was pale blue)
        Entity::Free(chara);
        HFREE(chara, __LINE__);
        clear_gamestatefunnel();
        Check(ok, "battle info: Alaron's Fireball (stamina %u, Wizard %d) costs %d ST (level %d), entry \"%s\" (his stamina %d, can pay: %d), panel \"%s\"",
              spell.stamina, wizard, cost, castLevel, entry, stamina, canPay, line);
    }

    // E01: what each potion sells for (the shop's arithmetic at barter 0) in each setting, and its ingredients' cost
    auto sell = [](u32 base) { return (u16)(base * (1.0f - 0.0f) * 0.5f); };
    u32 overFair = 0, overStrict = 0, overGenerous = 0, raised = 0, recipes = 0;
    for (u8 p = 0; p < MAXPOTIONS; p++) {
        ItemID id = (ItemID)((DB_POTION << 8) | p);
        u32 cost = Port_EnhanceIngredientCost(p);
        u32 s0 = sell(potion_prices[p]);
        u32 s[4];
        for (u8 l = 0; l < 4; l++) {
            s[l] = sell(Port_EnhancePotionSellBase(id, potion_prices[p], l));
            if (s[l] > s0) raised++;
        }
        if (cost) {
            recipes++;
            if (s[1] > 2 * cost) overGenerous++;
            if (s[2] > cost) overFair++;
            if (s[3] > cost / 2) overStrict++;
        }
        Line("    potion %2u  ingredients %4u  sells for %4u / %4u / %4u / %4u (original, generous, fair, strict)", p, cost,
             s[0], s[1], s[2], s[3]);
    }
    const ItemID restore = (ItemID)((DB_POTION << 8) | POTION_RESTORE);
    u32 r0 = sell(Port_EnhancePotionSellBase(restore, potion_prices[POTION_RESTORE], 0));
    u32 r1 = sell(Port_EnhancePotionSellBase(restore, potion_prices[POTION_RESTORE], 1));
    u32 r2 = sell(Port_EnhancePotionSellBase(restore, potion_prices[POTION_RESTORE], 2));
    u32 r3 = sell(Port_EnhancePotionSellBase(restore, potion_prices[POTION_RESTORE], 3));
    bool cut = Port_EnhanceIngredientCost(POTION_ASPECT) == 0 && Port_EnhanceIngredientCost(POTION_JUMPING) == 0;
    ItemID spice = itemID_array[ItemInd_Spice];
    u32 notPotion = Port_EnhancePotionSellBase(spice, 50, 3);
    Check(recipes == 15 && r0 == 1250 && r1 == 300 && r2 == 150 && r3 == 75 && overGenerous == 0 && overFair == 0 &&
              overStrict == 0 && raised == 0 && cut && notPotion == 50,
          "E01 potion prices: %u recipes; Restore sells for %u / %u / %u / %u; none above its setting's cap (%u, %u, %u), "
          "none raised (%u); the cut potions have no recipe; other items untouched",
          recipes, r0, r1, r2, r3, overGenerous, overFair, overStrict, raised);

    // L7 (Q23, Q24): the combat time scale, in half steps (2 = as shipped). ORIGINAL: 2 everywhere. FASTER: x2 for a
    // computer-controlled turn (8, 5, 2) and the waits anyone's turn ends with (4, 24); the player's choosing (1) and
    // walk (5) as shipped; FAST x1.5, 10 frames of delta 1 making exactly 15 (the half frames carried); SHORT fades: x3
    // for the fade-in (31) and the victory (12), never the game over (13)
    Port_EnhanceResetAll();
    bool scaleOk = true;
    for (u8 st = 0; st < 32; st++)
        if (Port_EnhanceCombatTimeHalves(st, true) != 2 || Port_EnhanceCombatTimeHalves(st, false) != 2) scaleOk = false;
    int originalSum = 0;
    for (int i = 0; i < 10; i++) originalSum += Port_EnhanceCombatDelta(2, 5, true);
    Port_EnhanceSet(PORT_ENH_ENEMY_TURNS, 2, false);
    Port_EnhanceSet(PORT_ENH_BATTLE_FADES, 1, false);
    int aiWalk = Port_EnhanceCombatTimeHalves(5, true), aiDecide = Port_EnhanceCombatTimeHalves(8, true);
    int aiHit = Port_EnhanceCombatTimeHalves(2, true), playerWalk = Port_EnhanceCombatTimeHalves(5, false);
    int playerChoose = Port_EnhanceCombatTimeHalves(1, false), playerPause = Port_EnhanceCombatTimeHalves(24, false);
    int playerHitWait = Port_EnhanceCombatTimeHalves(4, false), fadeIn = Port_EnhanceCombatTimeHalves(31, false);
    int victory = Port_EnhanceCombatTimeHalves(12, false), gameOver = Port_EnhanceCombatTimeHalves(13, true);
    float fade = Port_EnhanceBattleFadeSpeed(1.0f / 30);
    Port_EnhanceSet(PORT_ENH_ENEMY_TURNS, 1, false);
    int fastWalk = Port_EnhanceCombatTimeHalves(5, true);
    int fastSum = 0, fastMax = 0;
    for (int i = 0; i < 10; i++) {
        int d = Port_EnhanceCombatDelta(1, 5, true);
        fastSum += d;
        if (d > fastMax) fastMax = d;
    }
    Port_EnhanceCombatDelta(1, 1, false);   // (the player's turn: back as shipped, nothing owed)
    Port_EnhanceResetAll();
    Check(scaleOk && originalSum == 20 && aiWalk == 4 && aiDecide == 4 && aiHit == 4 && playerWalk == 2 && playerChoose == 2 &&
              playerPause == 4 && playerHitWait == 4 && fadeIn == 6 && victory == 6 && gameOver == 2 && fastWalk == 3 &&
              fastSum == 15 && fastMax == 2 && fade > 0.099f && fade < 0.101f,
          "L7 combat time scale (half steps): ORIGINAL 2 in every state (10 frames of 2 -> %d); FASTER x2 for a computer's turn "
          "(walk %d, decide %d, attack %d) and the waits (pause %d, hits %d), the player's walk %d and choosing %d as shipped; "
          "FAST walk %d, 10 frames of 1 -> %d (at most %d a frame); SHORT fades: in %d, victory %d, game over %d, the map's "
          "fade 1/30 -> %.3f", originalSum, aiWalk, aiDecide, aiHit, playerPause, playerHitWait, playerWalk, playerChoose,
          fastWalk, fastSum, fastMax, fadeIn, victory, gameOver, fade);

    // Layout 3 (the mouse, port/pad.h): the right button is C-down; with `look` (held while walking) 100 pixels right
    // and 50 up turn the camera as 4 and 2.25 of the camera stick's push (once: the next read without movement is 0 but
    // still holds the camera); let go, nothing
    Port_PadSetMouse(false, true, true, 100, -50);
    Port_PadRead(0.0f, 0.0f, 0);
    float mouseCamX = Port_PadCameraX(), mouseCamY = Port_PadCameraY();
    u16 mouseBits = Port_PadMouseButtons();
    Port_PadSetMouse(false, true, true, 0, 0);
    Port_PadRead(0.0f, 0.0f, 0);
    bool stillHeld = Port_PadCameraHeld() && Port_PadCameraX() == 0.0f;
    Port_PadSetMouse(false, false, false, 0, 0);
    Port_PadRead(0.0f, 0.0f, 0);
    bool released = !Port_PadCameraHeld() && Port_PadMouseButtons() == 0;
    Check(mouseCamX > 3.99f && mouseCamX < 4.01f && mouseCamY > 2.24f && mouseCamY < 2.26f && mouseBits == 0x0004 &&
              stillHeld && released,
          "layout 3 mouse: right button -> 0x%04X (C-down); 100 px right, 50 up -> camera %.2f, %.2f; held still: %s; "
          "let go: %s", mouseBits, mouseCamX, mouseCamY, stillHeld ? "holds" : "NOT held", released ? "free" : "STILL HELD");

    // L8 (Q25): CUTSCENE SPEED scales a conversation frame only while it is locked (the menu hidden): ORIGINAL as
    // shipped; FAST 10 locked frames of 1 -> 15 (at most 2 a frame); FASTER 10 of 1 -> 20; unlocked always as shipped
    Port_EnhanceResetAll();
    int cutOriginal = 0, cutFast = 0, cutFastMax = 0, cutFaster = 0, cutOpen = 0;
    for (int i = 0; i < 10; i++) cutOriginal += Port_EnhanceCutsceneDelta(1, true);
    Port_EnhanceSet(PORT_ENH_CUTSCENE_SPEED, 1, false);
    for (int i = 0; i < 10; i++) {
        int d = Port_EnhanceCutsceneDelta(1, true);
        cutFast += d;
        if (d > cutFastMax) cutFastMax = d;
    }
    Port_EnhanceSet(PORT_ENH_CUTSCENE_SPEED, 2, false);
    for (int i = 0; i < 10; i++) cutFaster += Port_EnhanceCutsceneDelta(1, true);
    for (int i = 0; i < 10; i++) cutOpen += Port_EnhanceCutsceneDelta(1, false);
    Port_EnhanceResetAll();
    Check(cutOriginal == 10 && cutFast == 15 && cutFastMax == 2 && cutFaster == 20 && cutOpen == 10,
          "L8 cutscene speed: 10 locked frames of 1 -> ORIGINAL %d, FAST %d (at most %d a frame), FASTER %d; 10 unlocked "
          "frames at FASTER -> %d (reading time as shipped)", cutOriginal, cutFast, cutFastMax, cutFaster, cutOpen);

    // Q22: the item the life crystal takes is the ROM's Sapphire Gem
    const char* gemName = "";
    for (u32 i = 0; i < gItemDBp->total; i++)
        if (gItemDBp->Gear[i].ID == Item_Sapphire) gemName = gItemDBp->Gear[i].name;
    Check(!strcmp(gemName, "Sapphire Gem"), "Q22: item %04X (Item_Sapphire, the life crystal) is the ROM's \"%s\"",
          (unsigned)Item_Sapphire, gemName);

    // Q36 (U33): CART TRAVEL's fares (10 gold a cell, the longer distance; 5 percent off a Merchant point, 30 at most;
    // an hour for each 4 cells). (Its map objects: check_borg.cpp, CheckCartObjects.)
    Guarded("Q36 cart travel", [] {
        u32 fare = 0, hours = 0, cells = 0;
        int off = 0;
        bool ok1 = Port_CartFare(0, 1, 0, &fare, &hours, &cells, &off) && cells == 10 && fare == 100 && hours == 3;
        bool ok2 = Port_CartFare(1, 5, 3, &fare, &hours, &cells, &off) && cells == 18 && off == 15 && fare == 153 && hours == 5;
        bool ok3 = Port_CartFare(0, 2, 9, &fare, &hours, &cells, &off) && cells == 5 && off == 30 && fare == 35 && hours == 2;   // (U109: Gwernia's cart in (13, 8), was 6 cells, 42 gold)
        bool bad = Port_CartFare(2, 2, 0, &fare, &hours, &cells, &off) || Port_CartFare(0, 6, 0, &fare, &hours, &cells, &off);
        // Q37 (U34): HUNT's tier: load_camp_ambush's level bands (above 5, 10, 15, 20), or the twin 5 further on
        bool tiers = Port_HuntTier(1, false) == 0 && Port_HuntTier(5, false) == 0 && Port_HuntTier(6, false) == 1 &&
                     Port_HuntTier(11, true) == 7 && Port_HuntTier(20, false) == 3 && Port_HuntTier(21, true) == 9 &&
                     Port_HuntTier(40, false) == 4;
        Check(tiers, "Q37: HUNT's tiers: level 1-5 tier 0 (or 5), 6-10 1 (6), 11-15 2 (7), 16-20 3 (8), above 20 4 (9)");
        // The sweep of December 22: wherever the party can camp, the camp ambush table has monsters (terrain 27, where the
        // desert begins, lies past its end)
        int lands = 0, past = 0;
        std::string empty;
        for (u32 t = 0; t < 30; t++) {
            if (!(camp_float_array[t] > 0.0f)) continue;
            lands++;
            past += t >= 27;
            monsterpartyEntry rows[20];
            RomCopy::Copy(rows, (void*)((uintptr_t)ROM_PTR(u8, campAmbushTable_OFFSET) + Port_CampTableRow(t) * 80), sizeof rows, 1, __FILE__, __LINE__);
            for (int i = 0; i < 20; i++)
                if (EntityCannotFight(Port_Swap16(rows[i].enemyID)) || rows[i].min < 1 || rows[i].max < rows[i].min || rows[i].max > 6)
                    empty += " " + std::to_string(t) + ":" + std::to_string(i / 2);
        }
        Check(lands == 14 && past == 1 && empty.empty(), "the camp ambush table has monsters for each of the %d kinds of land the party can camp in (%d past the "
              "table's end, the desert's edge); without:%s", lands, past, empty.empty() ? " none" : empty.c_str());
        Check(ok1 && ok2 && ok3 && !bad && Port_CartTownCount() == 6,
              "Q36: fares: Gwernia-Erromon 100 gold 3 hours; Erromon-Ugarit at Merchant 3 153 gold (15 off) 5 hours; "
              "Gwernia-Talewok at Merchant 9 35 gold (30 off, the limit); no fare to the same town or a seventh");
    });
}

// K6 (E07): gear requirements are measured against the trained stat, not a buffed one. Alaron's sheet, the first
// weapon whose Strength requirement is above his: too weak (3); +10 Strength by magic (a Strength potion): still 3;
// +10 trained: allowed.
void CheckEquipRequirement() {
    Guarded("equip requirement", [] {
        load_gamestateFunnel();   // (Entity::Init reads event flags)
        u32 used = get_memUsed();
        CharSheet* chara;
        ALLOC(chara, 952);
        Entity::Init(chara, IDEntInd(Alaron), 3);
        s32 str = CharStats::getTrained(chara->Stats, STAT_STR);
        s32 pick = -1;
        for (u32 i = 0; i < gWeaponsDB->Total && pick < 0; i++)
            if (gWeaponsDB->weapons[i].ReqSTR > str && gWeaponsDB->weapons[i].ReqSTR <= str + 10) pick = (s32)i;
        bool ok = pick >= 0;
        u8 tooWeak = 0, buffed = 0, trained = 0;
        const char* name = "?";
        if (ok) {
            ItemID id = gWeaponsDB->weapons[pick].ID;
            name = gWeaponsDB->weapons[pick].name;
            tooWeak = Entity::canEquipWeapon(chara, id);
            CharStats::AddModdedMagic(chara->Stats, STAT_STR, 10);   // as a Strength potion
            buffed = Entity::canEquipWeapon(chara, id);
            CharStats::SubModdedMagic(chara->Stats, STAT_STR, 10);
            chara->Stats->Base[STAT_STR] += 10;                      // trained
            memcpy(chara->Stats->magicMod, chara->Stats->Base, STATCOUNT);
            trained = Entity::canEquipWeapon(chara, id);
            ok = tooWeak == 3 && buffed == 3 && trained != 3;
        }
        Entity::Free(chara);
        HFREE(chara, __LINE__);
        Check(ok, "equip: Alaron (STR %d) and %s (needs %u): too weak %u, with +10 by magic %u (vanilla let it through), trained +10 %u",
              str, name, pick >= 0 ? gWeaponsDB->weapons[pick].ReqSTR : 0, tooWeak, buffed, trained);
        Check(get_memUsed() == used, "equip: freed again");
        clear_gamestatefunnel();
    });
}

// K10 (B17/E04): gear charges survive a save and load in every slot. Alaron wears a piece of gear first (one
// without a spell, then one with), then the Wall of Bones wand set to 3 of its 5 charges;
// SaveParty::SaveCharSheet / LoadCharSheet (the game's own) must give each piece its own count back. And two of the
// same wand worn keep their own counts through EquipGearWithCharges.
void CheckGearCharges() {
    Guarded("gear charges", [] {
        load_gamestateFunnel();
        u32 heap0 = get_memUsed();
        const ItemID wand = 0x0D7C;   // Wall of Bones (wand: 5 charges)
        auto strong = [](CharSheet* c) {   // trained STR and INT 30: any gear's requirement met
            c->Stats->Base[STAT_STR] = c->Stats->magicMod[STAT_STR] = c->Stats->Modded[STAT_STR] = 30;
            c->Stats->Base[STAT_INT] = c->Stats->magicMod[STAT_INT] = c->Stats->Modded[STAT_INT] = 30;
        };
        // a piece Alaron can wear of another kind than the wand: one without a spell, one with
        s32 plain = -1, spelled = -1;
        CharSheet* probe;
        ALLOC(probe, 952);
        Entity::Init(probe, IDEntInd(Alaron), 3);
        strong(probe);
        for (u32 i = 0; i < gItemDBp->total; i++) {
            const Gear_RAM& g = gItemDBp->Gear[i];
            u8 t = IdType(g.ID);
            if (t == DB_WAND || t == DB_SCROLL || Entity::GearMinStatCheck(probe, g.ID)) continue;
            if (g.spell < 0 && plain < 0 && g.price > 0) plain = i;
            if (g.spell >= 0 && spelled < 0) spelled = i;
        }
        u32 wandCheck = Entity::GearMinStatCheck(probe, wand);
        Entity::Free(probe);
        HFREE(probe, __LINE__);
        bool ok = plain >= 0 && spelled >= 0 && wandCheck == 0;
        if (wandCheck) Line("    gear charges: Alaron can't wear the wand (%u)", wandCheck);
        u32 results[2][2] = {{0, 0}, {0, 0}};   // [case][0 the other piece's charges, 1 the wand's]
        for (int c = 0; c < 2 && ok; c++) {
            ItemID first = gItemDBp->Gear[c == 0 ? plain : spelled].ID;
            CharSheet* chara;
            ALLOC(chara, 952);
            Entity::Init(chara, IDEntInd(Alaron), 3);
            strong(chara);
            Entity::UnequipAll(chara);
            EquipGearWithCharges(NULL, chara, first, NULL, -1);
            EquipGearWithCharges(NULL, chara, wand, NULL, 3);
            static u8 buf[4096];
            memset(buf, 0, sizeof buf);
            SaveFile sav;
            SaveParty::Init(&sav, buf);
            SaveParty::SaveCharSheet(&sav, chara);
            SaveParty::Init(&sav, buf);
            CharSheet* back = SaveParty::LoadCharSheet(&sav);
            CharGear* g = back ? back->pItemList : NULL;
            s32 ws = g ? (s32)g->GetSlotByID(wand) : -1, fs = g ? (s32)g->GetSlotByID(first) : -1;
            ok = ok && ws >= 0 && ws < 16 && fs >= 0 && fs < 16 && g->pItem[ws]->base.spellCharge;
            if (ok) {
                results[c][1] = g->pItem[ws]->base.spellCharge->Charges;
                results[c][0] = g->pItem[fs]->base.spellCharge ? g->pItem[fs]->base.spellCharge->Charges : 0;
                ok = results[c][1] == 3 && (c == 0 || results[c][0] == gItemDBp->Gear[spelled].spellVal1);
            }
            if (back) { Entity::Free(back); HFREE(back, __LINE__); }
            Entity::Free(chara);
            HFREE(chara, __LINE__);
        }
        Check(ok, "gear charges: a wand (3 left) worn after %s and after %s: %u and %u after a save and load (the ROM gave 0 and the other piece's; "
                  "%s kept %u)", plain >= 0 ? gItemDBp->Gear[plain].name : "?", spelled >= 0 ? gItemDBp->Gear[spelled].name : "?",
              results[0][1], results[1][1], spelled >= 0 ? gItemDBp->Gear[spelled].name : "?", results[1][0]);
        // two of the same wand worn: their own counts
        CharSheet* two;
        ALLOC(two, 952);
        Entity::Init(two, IDEntInd(Alaron), 3);
        strong(two);
        Entity::UnequipAll(two);
        EquipGearWithCharges(NULL, two, wand, NULL, 2);
        EquipGearWithCharges(NULL, two, wand, NULL, 4);
        u32 a = 99, b = 99, n = 0;
        for (u32 i = 0; i < two->pItemList->maxItems; i++) {
            GearInstance* gi = two->pItemList->pItem[i];
            if (gi && gi->base.id == wand && gi->base.spellCharge) { (n++ == 0 ? a : b) = gi->base.spellCharge->Charges; }
        }
        Entity::Free(two);
        HFREE(two, __LINE__);
        Check(n == 2 && a == 2 && b == 4, "gear charges: two of the same wand worn keep their own counts (%u and %u; the ROM gave the second's to the first)", a, b);
        // the recruits' starting gear (Entity::UnequipAll took off only every second piece; LoadCharSheet calls it)
        u32 multi = 0;
        for (u32 e = EntInd_Farris; e <= EntInd_Sholeh && e < gEntityDB->total; e++) {
            CharSheet* r;
            ALLOC(r, 952);
            Entity::Init(r, IDEnt(entityList[e]), 3);
            u32 worn = r->pItemList ? r->pItemList->usedItems : 0;
            if (r->pItemList) Entity::UnequipAll(r);
            u32 left = r->pItemList ? r->pItemList->usedItems : 0;
            if (worn >= 2) {
                multi++;
                Line("    gear: %s starts with %u pieces of gear; %u left after UnequipAll", gEntityDB->entities[e].Name, worn, left);
            }
            if (left) ok = false;
            Entity::Free(r);
            HFREE(r, __LINE__);
        }
        Check(ok, "gear: UnequipAll takes off every piece (%u recruits start with two or more; the ROM left every second one on)", multi);
        // K10 (B05): equipping, saving, loading and freeing all that gave back every byte (the ROM leaked a spell
        // record per item with a spell each time one was freed)
        u32 heap1 = get_memUsed();
        Check(heap1 == heap0, "gear: no memory lost over the equips, saves, loads and frees above (%d bytes; the ROM leaked each item's spell)",
              (int)(heap1 - heap0));
        clear_gamestatefunnel();
    });
}

// K10a (B17): a used wand keeps its own inventory slot. Two fresh Wall of Bones wands (5 charges) in one stack;
// one taken out (equipped), 3 used, put back: two slots, 5 and 2. A looted fresh one joins the 5s; the 2 is taken
// by its slot. A save and load keeps both slots; the heap is unchanged.
void CheckInventoryCharges() {
    Guarded("inventory charges", [] {
        load_gamestateFunnel();   // (the key items are event flags)
        u32 heap0 = get_memUsed();
        const ItemID wand = 0x0D7C;
        auto count = [](PartyInventory* inv, s32 charges, u32* slots) {
            u32 q = 0;
            *slots = 0;
            for (s32 i = 0; i < 128; i++) {
                Inventory_item* e = inv->GetItemEntry(i);
                if (!e || e->base.id != wand || !e->base.spellCharge || e->base.spellCharge->Charges != charges) continue;
                q += e->Quantity;
                (*slots)++;
            }
            return q;
        };
        PartyInventory* inv = new PartyInventory();
        inv->AddItem(wand, 2);
        s32 first = inv->GetItemIndex(wand);
        bool taken = inv->TakeItemAt(&inv->GetItemEntry(first)->base);
        inv->AddItemKeeping(wand, 2, NULL);   // back, with 3 of its 5 used
        u32 s5, s2;
        u32 q5 = count(inv, 5, &s5), q2 = count(inv, 2, &s2);
        bool split = taken && q5 == 1 && q2 == 1 && s5 == 1 && s2 == 1;
        inv->AddItem(wand, 1);                // loot: a fresh one
        q5 = count(inv, 5, &s5);
        q2 = count(inv, 2, &s2);
        bool joined = q5 == 2 && s5 == 1 && q2 == 1;
        // a save and load of the inventory keeps both slots
        static u8 buf[8192];
        memset(buf, 0, sizeof buf);
        SaveFile sav;
        SaveParty::Init(&sav, buf);
        inv->Save(&sav);
        PartyInventory* back = new PartyInventory();
        SaveParty::Init(&sav, buf);
        back->Load(&sav);
        u32 b5s, b2s;
        u32 b5 = count(back, 5, &b5s), b2 = count(back, 2, &b2s);
        bool kept = b5 == 2 && b2 == 1;
        // the used one taken by its slot: the fresh ones stay
        s32 used = -1;
        for (s32 i = 0; i < 128 && used < 0; i++) {
            Inventory_item* e = inv->GetItemEntry(i);
            if (e && e->base.id == wand && e->base.spellCharge && e->base.spellCharge->Charges == 2) used = i;
        }
        bool bySlot = used >= 0 && inv->TakeItemAt(&inv->GetItemEntry(used)->base);
        q5 = count(inv, 5, &s5);
        q2 = count(inv, 2, &s2);
        bySlot = bySlot && q5 == 2 && q2 == 0;
        delete back;
        delete inv;
        s32 lost = (s32)(get_memUsed() - heap0);
        Check(split && joined && kept && bySlot && lost == 0,
              "inventory: a used wand put back keeps its own slot (%s), a fresh one joins the fresh (%s), both survive a save and "
              "load (%u + %u), the used one is taken by its slot (%s); %d bytes lost",
              split ? "yes" : "no", joined ? "yes" : "no", b5, b2, bySlot ? "yes" : "no", lost);
        clear_gamestatefunnel();
    });
}

// K11c (B24): a character made and freed gives back every byte (Entity::Init / Entity::Free), for every recruit.
void CheckEntityLeak() {
    // U3 (sweep S-09): a fall ends every spell while the character is at 0 HP; the ROM skipped the stat part for the
    // dead (RemoveStatBuff), so a member brought back (REVIVAL, FIGHT ON) kept the buff or drain
    Guarded("a spell ends on a fallen character", [] {
        load_gamestateFunnel();
        CharSheet* c;
        ALLOC(c, 952);
        Entity::Init(c, IDEnt(entityList[EntInd_Alaron]), 3);
        s32 str0 = CharStats::getModded(c->Stats, STAT_STR), dex0 = CharStats::getModded(c->Stats, STAT_DEX);
        u16 s1 = Entity::ApplySpellEffect(c, SpellInd_Strength, 5, 100, 5, NULL);
        u16 s2 = Entity::ApplySpellEffect(c, SpellInd_Clumsiness, 5, 100, 5, NULL);
        s32 strUp = CharStats::getModded(c->Stats, STAT_STR), dexDown = CharStats::getModded(c->Stats, STAT_DEX);
        Entity::DamageToLevel(c, 500, NULL);
        bool down = Entity::isDead(c);
        Entity::ClearSpellEffect(c, (u8)s1, NULL);   // as CombatEntity::ClearSpellEffects at the fall
        Entity::ClearSpellEffect(c, (u8)s2, NULL);
        Entity::addHP(c, 1);                          // as the REVIVAL enhancement
        s32 str1 = CharStats::getModded(c->Stats, STAT_STR), dex1 = CharStats::getModded(c->Stats, STAT_DEX);
        Entity::Free(c);
        HFREE(c, __LINE__);
        clear_gamestatefunnel();
        Check(strUp == str0 + 10 && dexDown == dex0 - 10 && down && str1 == str0 && dex1 == dex0,
              "a spell ends on a fallen character: Strength 5 (STR %d -> %d) and Clumsiness 5 (DEX %d -> %d), the character "
              "falls, both end at 0 HP, then gets up: STR %d, DEX %d (the ROM kept the spells' changes)", str0, strUp, dex0, dexDown, str1, dex1);
    });
    // U5 (sweep S-08): Weakness stops Endurance at 1; the ROM gave back the full level x 2 when it ended
    Guarded("Weakness gives back what it took", [] {
        load_gamestateFunnel();
        CharSheet* c;
        ALLOC(c, 952);
        Entity::Init(c, IDEnt(entityList[EntInd_Alaron]), 3);
        CharStats::addModdedHealth(c->Stats, STAT_END, 6 - CharStats::getModded(c->Stats, STAT_END));   // END 6
        s32 e0 = CharStats::getModded(c->Stats, STAT_END);
        u16 s1 = Entity::ApplySpellEffect(c, SpellInd_Weakness, 5, 100, 5, NULL);   // -10, stopped at 1
        s32 e1 = CharStats::getModded(c->Stats, STAT_END);
        Entity::ClearSpellEffect(c, (u8)s1, NULL);
        s32 e2 = CharStats::getModded(c->Stats, STAT_END);
        u16 s2 = Entity::ApplySpellEffect(c, SpellInd_Weakness, 2, 100, 5, NULL);   // -4: no floor
        s32 e3 = CharStats::getModded(c->Stats, STAT_END);
        Entity::ClearSpellEffect(c, (u8)s2, NULL);
        s32 e4 = CharStats::getModded(c->Stats, STAT_END);
        Entity::Free(c);
        HFREE(c, __LINE__);
        clear_gamestatefunnel();
        Check(e0 == 6 && e1 == 1 && e2 == 6 && e3 == 2 && e4 == 6,
              "Weakness gives back what it took: rank 5 on END %d -> %d, ended: %d (the ROM: 11); rank 2 -> %d, ended: %d",
              e0, e1, e2, e3, e4);
    });
    Guarded("entity init and free", [] {
        load_gamestateFunnel();
        u32 worst = 0;
        const char* worstName = "";
        for (u32 e = EntInd_Farris; e <= EntInd_Sholeh && e < gEntityDB->total; e++) {
            u32 before = get_memUsed();
            CharSheet* c;
            ALLOC(c, 952);
            Entity::Init(c, IDEnt(entityList[e]), 3);   // (kind 3: without the portrait, which check mode can't load)
            Entity::Free(c);
            HFREE(c, __LINE__);
            u32 lost = get_memUsed() - before;
            Line("    entity %s: %u bytes not given back by Entity::Free", gEntityDB->entities[e].Name, lost);
            if (lost > worst) { worst = lost; worstName = gEntityDB->entities[e].Name; }
        }
        Check(worst == 0, "entity: every recruit made and freed gives back every byte (worst %s, %u)", worstName, worst);
        clear_gamestatefunnel();
    });
}

// K11i (B28): Cheat Death as the game has it: a killing blow leaves the character alive with twice the spell's power
// in hit points, once; the effect lasts the level x 30 seconds it is cast with, and in combat each round takes 10 s
// off (TempEnchant::IncTimer), so a level-n cast lasts 3n rounds.
void CheckCheatDeath() {
    Guarded("cheat death", [] {
        load_gamestateFunnel();
        u32 before = get_memUsed();
        CharSheet* c;
        ALLOC(c, 952);
        Entity::Init(c, IDEnt(entityList[EntInd_Alaron]), 3);
        u8 full = Entity::getHPCurrent(c);
        Entity::ApplySpellEffect(c, SpellInd_CheatDeath, 1, 30 * 60, 5, nullptr);
        bool on = Entity::hasCheatDeath(c);
        Entity::DamageToLevel(c, 255, nullptr);
        u8 afterFirst = Entity::getHPCurrent(c);
        bool usedUp = !Entity::hasCheatDeath(c);
        Entity::DamageToLevel(c, 255, nullptr);
        bool deadSecond = Entity::isDead(c);
        // the timer: level 1 = 30 s; combat rounds take 10 s each (daySpeed 0)
        Entity::addHP(c, full);
        Entity::ApplySpellEffect(c, SpellInd_CheatDeath, 1, 30 * 60, 5, nullptr);
        Temp_enchant* e = nullptr;
        for (u32 i = 0; i < MAGIC_FXMAX; i++)
            if (c->effects[i] && c->effects[i]->index == SpellInd_CheatDeath) e = c->effects[i];
        int rounds = 0;
        while (e && rounds < 20 && !TempEnchant::IncTimer(e, 0, 1)) rounds++;
        for (u32 i = 0; i < MAGIC_FXMAX; i++)
            if (c->effects[i]) Entity::ClearSpellEffect(c, (u8)i, nullptr);
        Entity::Free(c);
        HFREE(c, __LINE__);
        Check(on && afterFirst == 10 && usedUp && deadSecond && rounds == 3 && get_memUsed() == before,
              "cheat death: a killing blow leaves %u HP (twice the power 5) and uses it up; the next one kills; a level-1 "
              "cast lasts %d combat rounds (3 a level)", afterFirst, rounds);
        clear_gamestatefunnel();
    });
}

// The test audit (2026-11-23): fixes that had no test of their own, each run on made-up
// characters and fights (only what the fixed function reads is filled in).
void CheckAuditFixes() {
    // B39 (U4, sweep S-07): the Shadow merge raises Alaron's Shield skill to the Shadow's (8), at least +2; the ROM's
    // test was inverted, so he got nothing. ShadowMergeBoost on a party of Alaron and a fight whose fighter 0 is the
    // Shadow.
    Guarded("B39: the Shadow merge", [] {
        load_gamestateFunnel();
        u32 before = get_memUsed();
        CharSheet *alaron, *shadow;
        ALLOC(alaron, 952);
        ALLOC(shadow, 952);
        Entity::Init(alaron, IDEnt(entityList[EntInd_Alaron]), 3);
        Entity::Init(shadow, IDEnt(entityList[EntInd_Shadow]), 3);
        s8 shield0 = alaron->Skills->capSheildBaseMax();
        s8 shadowShield = shadow->Skills->getModdedSheild();
        alignas(Party) static u8 partyStore[sizeof(Party)];
        alignas(CombatStruct) static u8 combatStore[sizeof(CombatStruct)];
        alignas(CombatEntity) static u8 shadowStore[sizeof(CombatEntity)];
        memset(partyStore, 0, sizeof partyStore);
        memset(combatStore, 0, sizeof combatStore);
        memset(shadowStore, 0, sizeof shadowStore);
        Party* fakeParty = (Party*)partyStore;
        fakeParty->Members[0] = alaron;
        CombatEntity* shadowFighter = (CombatEntity*)shadowStore;
        shadowFighter->charSheetP = shadow;
        CombatStruct* fakeCombat = (CombatStruct*)combatStore;
        fakeCombat->combatEnts[0] = shadowFighter;
        Party* party0 = PARTY;
        CombatStruct* combat0 = gCombatP;
        u8 merged0 = getEventFlag(FLAG_ShadowMerge);
        PARTY = fakeParty;
        gCombatP = fakeCombat;
        ShadowMergeBoost(0);
        PARTY = party0;
        gCombatP = combat0;
        s8 shield1 = alaron->Skills->capSheildBaseMax();
        bool merged = getEventFlag(FLAG_ShadowMerge);
        setEventFlag(FLAG_ShadowMerge, merged0);
        Entity::Free(alaron);
        Entity::Free(shadow);
        HFREE(alaron, __LINE__);
        HFREE(shadow, __LINE__);
        Check(shadowShield > 0 && shield1 >= shield0 + 2 && shield1 >= shadowShield && merged && get_memUsed() == before,
              "B39: the Shadow merge raises Alaron's Shield skill %d -> %d (the Shadow's %d; the ROM gave nothing)", shield0,
              shield1, shadowShield);
        clear_gamestatefunnel();
    });

    // B55 (U13, sweep 3 A-05): Fire and Inferno Flasks meet the target's fire resistance, as weapons and spells do (the
    // ROM's flasks skipped it: the fire-immune Fire Elemental took the whole blast). FlaskAttack by a made-up thrower
    // on a Fire Elemental standing where the flask burst (both at (0, 0)), with the resistances CombatEntity::Init
    // takes from its entity row.
    Guarded("B55: fire flasks", [] {
        load_gamestateFunnel();
        u32 before = get_memUsed();
        CharSheet *thrower, *elemental;
        ALLOC(thrower, 952);
        ALLOC(elemental, 952);
        Entity::Init(thrower, IDEnt(entityList[EntInd_Alaron]), 3);
        Entity::Init(elemental, IDEnt(entityList[EntInd_FireElemental]), 3);
        alignas(CombatStruct) static u8 combatStore[sizeof(CombatStruct)];
        alignas(CombatEntity) static u8 byStore[sizeof(CombatEntity)];
        alignas(CombatEntity) static u8 targetStore[sizeof(CombatEntity)];
        memset(combatStore, 0, sizeof combatStore);
        memset(byStore, 0, sizeof byStore);
        memset(targetStore, 0, sizeof targetStore);
        CombatEntity* by = (CombatEntity*)byStore;
        CombatEntity* target = (CombatEntity*)targetStore;
        by->charSheetP = thrower;
        target->charSheetP = elemental;
        EntityRAM* row = &gEntityDB->entities[EntInd_FireElemental];
        for (u32 i = 0; i < 2; i++) {
            target->resists[i].element = row->Resist[i];
            target->resists[i].percent = row->resistAmmount[i];
        }
        CombatStruct* fakeCombat = (CombatStruct*)combatStore;
        fakeCombat->EntCount = 1;
        fakeCombat->combatEnts[0] = target;
        fakeCombat->textArray = RomString::Load(ROM_PTR(u8, combatstrings_ROM_START_OFFSET),   // the fight's messages
                                                combatstrings_ROM_END_OFFSET - combatstrings_ROM_START_OFFSET);
        CombatStruct* combat0 = gCombatP;
        playerData* actor0 = COMBAT_BLOCK->combatActors[0];   // no actors to animate
        playerData* actor1 = gGlobals.combatActors[0];
        COMBAT_BLOCK->combatActors[0] = nullptr;
        gGlobals.combatActors[0] = nullptr;
        gCombatP = fakeCombat;
        bool ok = true;
        char line[160] = "";
        std::string said;   // (U40) the battle text's line for each flask
        for (u8 flask : {(u8)POTION_FIRE, (u8)POTION_INFERNO}) {
            by->item = flask;
            s16 want = by->CalcAttackResist(target, 10, ELEMENT_FIRE);
            int hp0 = Entity::getHPCurrent(elemental);
            gGlobals.text[0] = 0;
            by->FlaskAttack(target, 10);
            said += std::string(said.empty() ? "" : " / ") + gGlobals.text;
            int hp1 = Entity::getHPCurrent(elemental);
            snprintf(line + strlen(line), sizeof line - strlen(line), "%s%s 10 -> %d, HP %d -> %d", line[0] ? "; " : "",
                     flask == POTION_FIRE ? "Fire" : "Inferno", target->damage, hp0, hp1);
            if (want >= 10 || target->damage != want || hp0 - hp1 != want) ok = false;
        }
        gCombatP = combat0;
        COMBAT_BLOCK->combatActors[0] = actor0;
        gGlobals.combatActors[0] = actor1;
        RomString::Free(fakeCombat->textArray);
        Entity::Free(thrower);
        Entity::Free(elemental);
        HFREE(thrower, __LINE__);
        HFREE(elemental, __LINE__);
        Check(ok && get_memUsed() == before, "B55: flasks on the Fire Elemental (fire x%.2f) meet its resistance: %s (the "
              "ROM: the whole 10)", row->Resist[0] == ELEMENT_FIRE ? row->resistAmmount[0] : row->resistAmmount[1], line);
        // U40 (the test audit's finding, 2026-11-24): an immune target took nothing and the line said it lost 1 HP
        // (PrintDamage's 1-HP line for anything below 2); now it says the target is immune and takes no damage
        Check(said.find("is immune: no damage") != std::string::npos && said.find("hit point") == std::string::npos,
              "U40: the flasks' line on the immune Fire Elemental: \"%s\" (the ROM: it loses 1 hit point)", said.c_str());
        clear_gamestatefunnel();
    });

    // B56 (U13, sweep 3 A-06): with two holds on a fighter, the first to end leaves it held; the second frees it (the
    // ROM freed it when the first ended). Wall of Bones and Web of Starlight on Alaron as a made-up fighter.
    Guarded("B56: two holds", [] {
        load_gamestateFunnel();
        u32 before = get_memUsed();
        CharSheet* alaron;
        ALLOC(alaron, 952);
        Entity::Init(alaron, IDEnt(entityList[EntInd_Alaron]), 3);
        alignas(CombatEntity) static u8 heldStore[sizeof(CombatEntity)];   // only the flags are used by holds
        memset(heldStore, 0, sizeof heldStore);
        CombatEntity* held = (CombatEntity*)heldStore;
        held->SetFlag(COMBATENT_CANMOVE);
        Entity::ApplySpellEffect(alaron, SpellInd_WallOfBones, 2, 30 * 60, 5, held);
        Entity::ApplySpellEffect(alaron, SpellInd_WebOfStarlight, 2, 30 * 60, 5, held);
        bool heldByBoth = !(held->flags & COMBATENT_CANMOVE);
        auto clear = [&](u8 spell) {
            for (u32 i = 0; i < MAGIC_FXMAX; i++)
                if (alaron->effects[i] && alaron->effects[i]->index == spell) Entity::ClearSpellEffect(alaron, (u8)i, held);
        };
        clear(SpellInd_WallOfBones);
        bool stillHeld = !(held->flags & COMBATENT_CANMOVE);
        clear(SpellInd_WebOfStarlight);
        bool freed = (held->flags & COMBATENT_CANMOVE) != 0;
        for (u32 i = 0; i < MAGIC_FXMAX; i++)
            if (alaron->effects[i]) Entity::ClearSpellEffect(alaron, (u8)i, nullptr);
        Entity::Free(alaron);
        HFREE(alaron, __LINE__);
        Check(heldByBoth && stillHeld && freed && get_memUsed() == before, "B56: two holds (Wall of Bones, Web of "
              "Starlight): the first ended leaves the fighter held (%s), the second frees it (%s); the ROM freed it at "
              "the first", stillHeld ? "yes" : "no", freed ? "yes" : "no");
        clear_gamestatefunnel();
    });

    // B69 (U15, sweep 4 C4-04): Heal With Herbs checks the healer's Stamina before the herb is taken: too tired, the
    // herb stays (the ROM took it first); rested, it is used. HerbHeal on a party of Alaron, hurt, healing himself, in
    // a made-up fight (out of one it updates the pause menu's pack). HealingFunc2 (a herb's stat restore) got the same
    // fix; it always updates the pause menu, so it can't run here.
    Guarded("B69: herbs", [] {
        load_gamestateFunnel();
        u32 before = get_memUsed();
        alignas(Party) static u8 partyStore[sizeof(Party)];
        alignas(CombatStruct) static u8 combatStore[sizeof(CombatStruct)];
        memset(combatStore, 0, sizeof combatStore);
        Party* party = (Party*)partyStore;
        party->Init();
        CharSheet* alaron;
        ALLOC(alaron, 952);
        Entity::Init(alaron, IDEnt(entityList[EntInd_Alaron]), 3);
        party->Members[0] = alaron;
        party->PartySize = 1;
        ItemID herb = itemID_array[ItemInd_Herb];
        party->Inventory->AddItem(herb, 2);
        auto herbs = [&] {
            s32 i = party->Inventory->GetItemIndex(herb);
            return i < 0 ? 0 : (int)party->Inventory->GetItemQuantity(i);
        };
        CharStats_s* stats = alaron->Stats;
        int stamina = CharStats::getModded(stats, STAT_STAM);
        CharStats::addModdedHealth(stats, STAT_STAM, -stamina);   // no Stamina left (and so hurt)
        bool hurt = Entity::getHPCurrent(alaron) < Entity::getHPMax(alaron);
        CombatStruct* combat0 = gCombatP;
        gCombatP = (CombatStruct*)combatStore;
        char** strings0 = gGlobals.CommonStrings;   // its messages
        gGlobals.CommonStrings = RomString::Load(ROM_PTR(u8, commonstrings_ROM_START_OFFSET),
                                                 commonstrings_ROM_END_OFFSET - commonstrings_ROM_START_OFFSET);
        int herbs0 = herbs();
        party->HerbHeal(0, 0);
        int tired = herbs();
        CharStats::addModdedHealth(stats, STAT_STAM, stamina);
        CharStats::addModdedHealth(stats, STAT_END, -3);   // rested, still hurt
        hurt = hurt && Entity::getHPCurrent(alaron) < Entity::getHPMax(alaron);
        party->HerbHeal(0, 0);
        int rested = herbs();
        gCombatP = combat0;
        RomString::Free(gGlobals.CommonStrings);
        gGlobals.CommonStrings = strings0;
        party->Free();
        Check(hurt && herbs0 == 2 && tired == 2 && rested == 1 && get_memUsed() == before, "B69: Heal With Herbs with no "
              "Stamina keeps the herb (%d -> %d), rested it uses one (-> %d); the ROM took it either way", herbs0, tired,
              rested);
        clear_gamestatefunnel();
    });

    // B74 (U22, the battle tour BT-02): leaving the map for a battle frees the wanderer list (FreeWanderHead); the
    // battle's end then frees the battlefield cell's wanderers (Zonedat_clear -> FreeWandererFromZone). The ROM kept
    // the freed list's pointer and count, so that walk went through the freed list: where the heap had put the
    // battle's own data, whatever looked like an active wanderer of the cell was freed ("FreePlayer: Invalid Free").
    // A list of four made and freed, the same room taken again and filled as an active wanderer of cell 7 (no actor),
    // then cell 7's wanderers freed: the new owner's data must be left alone.
    Guarded("B74: the freed wanderer list", [] {
        u32 before = get_memUsed();
        WanderManager wm;
        memset(&wm, 0, sizeof wm);
        WanderHead(&wm, 4);
        Wanderer* old = wm.wanderSubstructs;
        FreeWanderHead(&wm);
        Wanderer* room;
        ALLOCS(room, 4 * sizeof(Wanderer), __LINE__);
        bool reused = room == old;
        memset(room, 0, 4 * sizeof(Wanderer));
        room[0].isActive = 1;
        room[0].MapTally = 7;
        FreeWandererFromZone(&wm, 7);
        bool untouched = room[0].isActive == 1 && wm.wanderers == 0;
        HFREE(room, __LINE__);
        Check(wm.wanderSubstructs == nullptr && wm.wanderersmax == 0 && untouched && get_memUsed() == before,
              "B74: a battle's end leaves the freed wanderer list alone (%s, count %d; the room %s taken again, %s); "
              "the ROM walked it", wm.wanderSubstructs ? "THE OLD POINTER KEPT" : "no pointer", (int)wm.wanderersmax,
              reused ? "was" : "wasn't", untouched ? "untouched" : "FREED AS A WANDERER");
    });
}

// K11n (B29, B32): spell effects end cleanly: the shields give back all the protection they added (the Spirit and
// Starlight Shields gave back half in the ROM: a lasting bonus per cast), and Mirror's soak ends with it.
void CheckSpellEnds() {
    Guarded("spell effects end", [] {
        load_gamestateFunnel();
        u32 before = get_memUsed();
        CharSheet* c;
        ALLOC(c, 952);
        Entity::Init(c, IDEnt(entityList[EntInd_Alaron]), 3);
        u8 p0 = c->EXP->protection;
        bool shields = true;
        char line[96] = "";
        for (u8 sp : {(u8)SpellInd_AirShield, (u8)SpellInd_SpiritShield, (u8)SpellInd_StarlightShield}) {
            Entity::ApplySpellEffect(c, sp, 3, 30 * 60, 5, nullptr);
            u8 on = c->EXP->protection;
            for (u32 i = 0; i < MAGIC_FXMAX; i++)
                if (c->effects[i]) Entity::ClearSpellEffect(c, (u8)i, nullptr);
            u8 off = c->EXP->protection;
            snprintf(line + strlen(line), sizeof line - strlen(line), " %u>%u>%u", p0, on, off);
            if (on != p0 + 6 || off != p0) shields = false;
        }
        alignas(CombatEntity) static u8 store[sizeof(CombatEntity)];   // only mirrorVal is used by these two
        memset(store, 0, sizeof store);
        CombatEntity* ce = (CombatEntity*)store;
        Entity::ApplySpellEffect(c, SpellInd_Mirror, 2, 30 * 60, 5, ce);
        u8 mirrorOn = ce->mirrorVal;
        for (u32 i = 0; i < MAGIC_FXMAX; i++)
            if (c->effects[i]) Entity::ClearSpellEffect(c, (u8)i, ce);
        u8 mirrorOff = ce->mirrorVal;
        // B33: the Stamina spell at ranks 1-10 gives +2 per rank and takes exactly that back when it ends
        bool stamina = true;
        char sline[200] = "";
        for (u8 rank = 1; rank <= 10; rank++) {
            int s0 = CharStats::getModded(c->Stats, STAT_STAM);
            Entity::ApplySpellEffect(c, SpellInd_Stamina, rank, 30 * 60, 5, nullptr);
            int on = CharStats::getModded(c->Stats, STAT_STAM);
            for (u32 i = 0; i < MAGIC_FXMAX; i++)
                if (c->effects[i]) Entity::ClearSpellEffect(c, (u8)i, nullptr);
            int off = CharStats::getModded(c->Stats, STAT_STAM);
            if (rank == 1 || rank == 5 || rank == 10)
                snprintf(sline + strlen(sline), sizeof sline - strlen(sline), " rank %u: %d>%d>%d", rank, s0, on, off);
            if (on != s0 + 2 * rank || off != s0) stamina = false;
        }
        Entity::Free(c);
        HFREE(c, __LINE__);
        Check(stamina, "B33: the Stamina spell gives +2 Stamina per rank and takes it back when it ends (%s)", sline);
        Check(shields && mirrorOn == 6 && mirrorOff == 0 && get_memUsed() == before,
              "spell ends: the Air, Spirit and Starlight Shields at level 3 give +6 protection and take it all back "
              "(protection%s); Mirror at level 2 soaks %u and %u after it ends", line, mirrorOn, mirrorOff);
        clear_gamestatefunnel();
    });
}

// The sweep of December 22, 2026 (B157): whatever a member goes through, his greatest hit points are his own again once
// everything is off him. An Endurance (or an Endurance ring) that ended on a wounded member left part of itself in his
// maximum, and an Exhaustion of more Stamina than he has gave him a maximum of 90 for its time, which healing filled.
// 2,000 made-up members, 40 things each (gear, armor, spells and potions put on or taken off, blows, poison, healing), the
// maximum of Endurance and Stamina counted along beside the game after each: what he trained, and the pieces and spells on
// him. At the end all of it off and healed: every stat and skill as before.
void CheckMaximums() {
    Guarded("maximum hit points", [] {
        load_gamestateFunnel();
        const u32 before = get_memUsed();
        u32 seed = 20261222;
        auto roll = [&](u32 n) {   // 0 to n - 1 (its own numbers: the same every time)
            seed = seed * 1664525u + 1013904223u;
            return (seed >> 8) % n;
        };
        std::vector<ItemID> gear, plates, shields, weapons;   // what changes a stat or keeps a spell on (the rest does nothing here)
        for (u32 i = 0; i < gItemDBp->total; i++)
            if (gItemDBp->Gear[i].stat != -1 || gItemDBp->Gear[i].magic != -1) gear.push_back(gItemDBp->Gear[i].ID);
        for (u32 i = 0; i < gArmorDBp->total; i++) (i < gArmorDBp->armors ? plates : shields).push_back(gArmorDBp->Armor[i].ID);
        for (u32 i = 0; i < gWeaponsDB->Total; i++)
            if (gWeaponsDB->weapons[i].stat != -1) weapons.push_back(gWeaponsDB->weapons[i].ID);
        const u8 spells[] = {SpellInd_Endurance, SpellInd_Weakness, SpellInd_Exhaustion, SpellInd_Stamina, SpellInd_tapStamina, SpellInd_Strength,
                             SpellInd_debilitation, SpellInd_Dexterity, SpellInd_Clumsiness, SpellInd_Brilliance, SpellInd_Stupidity,
                             SpellInd_AirShield, SpellInd_Stealth, SpellInd_WraithTouch};
        const u8 potions[] = {POTION_STRENGTH, POTION_DEXTERITY, POTION_CLARITY, POTION_CHARISMA, POTION_STEALTH};
        const char* const stats[STATCOUNT] = {"INT", "WIL", "DEX", "END", "STR", "STA", "LEV"};
        u32 during = 0, after = 0, steps = 0;
        char first[2][120] = {"", ""};
        for (u32 run = 0; run < 2000; run++) {
            CharSheet* c;
            ALLOC(c, __LINE__);
            Entity::Init(c, IDEnt(entityList[EntInd_Alaron]), 3);
            Entity::UnequipAll(c);
            if (!c->potionEffects) {   // (kind 3 makes none)
                ALLOCS(c->potionEffects, sizeof(PotionEffect*) * POTION_FXMAX, __LINE__);
                N64memset(c->potionEffects, 0, sizeof(PotionEffect*) * POTION_FXMAX);
            }
            const u8 trained[STATCOUNT] = {30, (u8)(5 + roll(26)), (u8)(5 + roll(26)), (u8)(3 + roll(38)), 30, (u8)(3 + roll(88)), (u8)(1 + roll(40))};
            for (u32 s = 0; s < STATCOUNT; s++) c->Stats->Base[s] = c->Stats->health[s] = c->Stats->magicMod[s] = c->Stats->Modded[s] = trained[s];
            for (u32 s = 0; s < 12; s++) c->Skills->SkillBase[s] = c->Skills->SkillModded[s] = 5;
            c->Skills->ShieldBase = c->Skills->ShieldModded = 5;
            for (u32 s = 0; s < 11; s++) c->Skills->WeaponBase[s] = c->Skills->WeaponModded[s] = 5;
            const u8 protection = c->EXP->protection, damage = c->EXP->damage;
            for (u32 step = 0; step < 40; step++, steps++) {
                const u32 what = roll(16), hp = Entity::getHPCurrent(c);
                if (what < 3) Entity::EquipGear(c, gear[roll((u32)gear.size())], NULL);
                else if (what == 3) Entity::UnequipGear(c, (u8)roll(GEARTOTAL));
                else if (what == 4) {
                    const u32 slot = roll(2);
                    if (c->armor[slot]) Entity::RemoveArmorOrShield(c, (int)slot);
                    else if (slot) Entity::EquipSheild(c, shields[roll((u32)shields.size())], NULL);
                    else Entity::EquipArmor(c, plates[roll((u32)plates.size())], NULL);
                } else if (what == 5) {
                    if (c->weapons) Entity::UnequipWeapons(c);
                    else Entity::EquipWeapon(c, weapons[roll((u32)weapons.size())], NULL);
                } else if (what < 9) Entity::ApplySpellEffect(c, spells[roll(sizeof spells)], (u8)(1 + roll(10)), 30 * 60, 5, NULL);
                else if (what == 9) Entity::ClearSpellEffect(c, (u8)roll(MAGIC_FXMAX), NULL);
                else if (what == 10) {
                    const u8 pot = potions[roll(sizeof potions)];
                    if (!Entity::HasPotionEffect(c, pot)) Entity::ApplyPotionEffect(c, pot, 0, HOURS(3));
                } else if (what == 11) {
                    if (roll(3)) Entity::RemovePotion(c, (u8)roll(POTION_FXMAX));
                    else Entity::StaminaPotion(c);
                } else if (what == 12) {   // a poison's bite: Endurance alone, down to nothing (if he lives)
                    s32 bite = CharStats::getModded(c->Stats, STAT_END);
                    if (bite > 5) bite = 5;
                    if (bite < (s32)hp) CharStats::addModdedHealth(c->Stats, STAT_END, -bite);
                } else if (what == 13) {
                    if (hp > 1) Entity::DamageToLevel(c, (u16)(1 + roll(hp - 1)), NULL);
                } else Entity::addHP(c, (u16)(1 + roll(what == 14 ? 10 : 200)));
                // what his maximum should be now
                s32 end = trained[STAT_END], stam = trained[STAT_STAM];
                auto worn = [&](ItemInstance* item) { if (item && item->statMod && item->statMod->stat == STAT_END) end += item->statMod->mod; };
                worn((ItemInstance*)c->weapons);
                for (u32 i = 0; i < 2; i++) worn((ItemInstance*)c->armor[i]);
                for (u32 i = 0; i < c->pItemList->maxItems; i++) worn((ItemInstance*)c->pItemList->pItem[i]);
                for (u32 i = 0; i < MAGIC_FXMAX; i++) {
                    const Temp_enchant* e = c->effects[i];
                    if (!e) continue;
                    if (e->index == SpellInd_Endurance) end += e->lv * 2;
                    if (e->index == SpellInd_Weakness) end += (s8)e->unkc;   // (what it took: Endurance stops at 1)
                    if (e->index == SpellInd_Stamina) stam += e->lv * 2;
                    if (e->index == SpellInd_Exhaustion) stam -= e->lv * 2;
                }
                end = end < 0 ? 0 : end > base_stat_cap[STAT_END] ? base_stat_cap[STAT_END] : end;
                stam = stam < 0 ? 0 : stam > base_stat_cap[STAT_STAM] ? base_stat_cap[STAT_STAM] : stam;
                const s32 isEnd = CharStats::getBase(c->Stats, STAT_END), isStam = CharStats::getBase(c->Stats, STAT_STAM);
                if ((isEnd != end || isStam != stam) && during++ == 0)
                    snprintf(first[0], sizeof first[0], "; the first: END %d of %d, Stamina %d of %d (member %u, step %u, %u)", isEnd, end, isStam, stam, run, step, what);
            }
            Entity::UnequipAll(c);
            Entity::ClearAllPotionEffects(c);
            for (u32 i = 0; i < MAGIC_FXMAX; i++) Entity::ClearSpellEffect(c, (u8)i, NULL);
            // (healed over and over: a Stamina spell that ends on one who has spent it leaves his Stamina below 0, and each healing gives no more than his whole)
            for (int i = 0; i < 100 && Entity::getHPCurrent(c) < Entity::getHPMax(c); i++) Entity::addHP(c, 500);
            bool same = c->EXP->protection == protection && c->EXP->damage == damage;
            u32 off = STATCOUNT;
            for (u32 s = 0; s < STATCOUNT; s++)
                if (c->Stats->Base[s] != trained[s] || c->Stats->health[s] != trained[s] || c->Stats->magicMod[s] != trained[s] || c->Stats->Modded[s] != trained[s])
                    same = false, off = s;
            for (u32 s = 0; s < 12; s++) same = same && c->Skills->SkillModded[s] == 5;
            if (!same && after++ == 0)
                snprintf(first[1], sizeof first[1], "; the first: %s (member %u: %d, saved %d, most %d of %u)", off < STATCOUNT ? stats[off] : "a skill or his protection",
                         run, off < STATCOUNT ? c->Stats->Modded[off] : 0, off < STATCOUNT ? c->Stats->health[off] : 0, off < STATCOUNT ? c->Stats->magicMod[off] : 0,
                         off < STATCOUNT ? trained[off] : 0);
            Entity::Free(c);
            HFREE(c, __LINE__);
        }
        Check(during == 0, "maximum hit points: right after each of %u things that befall 2,000 made-up members (wrong %u times%s)", steps, during, first[0]);
        Check(after == 0 && get_memUsed() == before, "with everything off again each member is as he was (%u are not%s); freed again", after, first[1]);
        clear_gamestatefunnel();
    });
}

// The sweep of December 22, 2026: the game's fixed lists with no room left. Random play filled three of them; the fourth, the
// wandering parties, never was (37 of 39 seen): here each is full on purpose. The original wrote past its list, or stopped.
void CheckFullLists() {
    // B150: 16 one-shot sounds and 82 sounds in all. A map's music is handed to a one-shot as the map goes (a door, a load):
    // with all 16 busy there was none, and it was written to anyway. More sound spots than there is room for: past the list.
    Guarded("B150: every sound in use", [] {
        const u32 before = get_memUsed();
        SFX_Struct sfx;
        init_sfx_struct(&sfx);
        static voxelObject spots[SoundObjCount + 8];
        memset(spots, 0, sizeof spots);
        for (voxelObject& v : spots) {
            v.header.type = VOXEL_Audio;
            v.header.size = 10.0f;
            v.audio.borg12Index = 7;
            v.audio.soundFlag = VoxAudio_BGM;
        }
        Borg9Data map;
        memset(&map, 0, sizeof map);
        map.voxelObjs = spots;
        map.voxelObjCount = 1;
        audio_ref_objs(&sfx, &map, 5, 0x11);                                          // one map with one song
        int shots = 0;
        for (int i = 0; i < 20; i++) shots += PlayAudioSound(&sfx, 8, 0, 0.5f, 60, 0) != NULL;
        clear_sfx_on_map(&sfx, 5);                                                    // that map goes, 16 one-shots busy
        const int left = sfx.pointerAIndex;
        map.voxelObjCount = SoundObjCount + 8;
        audio_ref_objs(&sfx, &map, 6, 0x11);                                          // a map with more spots than there is room for
        const int most = sfx.pointerAIndex;
        FreeAudioSound(&sfx, &sfx.pointerB[0]);                                       // one one-shot free, and its room taken again
        audio_ref_objs(&sfx, &map, 6, 0x11);
        const bool none = PlayAudioSound(&sfx, 8, 0, 0.5f, 60, 0) == NULL;            // no room for its sound: none
        clear_sfx_substruct_2(&sfx, 0);
        for (int i = 0; i < SoundObjCount; i++) {
            sfx.pointerA[i].mapTally = 0;                                             // (freed without a one-shot to carry the song)
            SoundStructA_remove(&sfx, &sfx.pointerA[i]);
        }
        const int end = sfx.pointerAIndex;
        sfx_struct_free(&sfx);
        Check(shots == 16 && left == 16 && most == SoundObjCount && none && end == 0 && get_memUsed() == before,
              "B150: %d one-shot sounds at once, and a map's song that finds none free ends with it (%d sounds left); a map with %d "
              "sound spots gets %d; no one-shot without room for its sound; all given back", shots, left, SoundObjCount + 8, most);
    });
    // B151: what a door, a load or a rescue leaves to be freed at the next frame: with DRAW DISTANCE on over the ROM's 256
    Guarded("B151: thousands of things to free at once", [] {
        const u32 before = get_memUsed();
        static QueueStructA queue;
        queue.items = 0;
        bool taken = true;
        for (int i = 0; i < 8000; i++) {
            void* p = HALLOC(8, __LINE__);
            AllocFreeQueueItem(&queue, &p, QueueType_Other, (u16)(i % 3));
            taken = taken && p == NULL;
        }
        const int most = queue.items;
        int frames = 0;
        while (queue.items && frames < 10) ProcessFreeQueue(&queue), frames++;
        Check(taken && most == 8000 && frames == 3 && get_memUsed() == before,
              "B151: %d things waiting to be freed at once, all freed in %d frames (the ROM had room for 256, and stopped)", most, frames);
    });
    // B155: a map cell's monster parties with no room left for one more: in the wanderers' list (39), then among the actors.
    // (The rooms: made-up lists, both full; the actors' list is empty here, so its count is as large as its room.)
    Guarded("B155: one wandering party too many", [] {
        const u32 before = get_memUsed();
        static voxelObject party[2];
        memset(party, 0, sizeof party);
        for (voxelObject& v : party) {
            v.header.type = VOXEL_MonsterParty;
            v.header.Bitfeild = VOXEL_Active;
            v.monster.entityID = IDEnt(entityList[EntInd_Wolf]);
        }
        Borg9Data map;
        memset(&map, 0, sizeof map);
        map.voxelObjs = party;
        map.voxelObjCount = 2;
        WanderManager wander;
        memset(&wander, 0, sizeof wander);
        WanderHead(&wander, 2);
        const s16 actors = PHANDLE.max_player;
        look_for_monsterparties(&wander, &map, 3, 0x11);   // room for two wanderers, none for an actor
        const int noActor = wander.wanderers;
        wander.wanderers = 2;
        PHANDLE.max_player = PHANDLE.playerCount + 1;
        look_for_monsterparties(&wander, &map, 3, 0x11);   // and room for an actor, none for a wanderer
        PHANDLE.max_player = actors;
        const int noWanderer = wander.wanderers;
        wander.wanderers = 0;
        FreeWanderHead(&wander);
        Check(noActor == 0 && noWanderer == 2 && get_memUsed() == before,
              "B155: a monster party there is no room for doesn't appear (no actor left: %d of 2; the list full: %d of 2)", noActor, noWanderer);
    });
}

// B154: what a member wore when the game was saved he wears when it is loaded, even if he could no longer put it on: his Strength
// below the sword's and no Shield skill (the original went on with the sword and the shield he then didn't have, and crashed).
void CheckWornStaysWorn() {
    Guarded("B154: gear he could no longer put on", [] {
        load_gamestateFunnel();   // (Entity::Init reads event flags)
        const u32 before = get_memUsed();
        ItemID sword = 0, shield = 0;
        for (u32 i = 0; i < gWeaponsDB->Total && !sword; i++)
            if (gWeaponsDB->weapons[i].wepClass == WEAPON_Sword && gWeaponsDB->weapons[i].ReqSTR > 5) sword = gWeaponsDB->weapons[i].ID;
        shield = gArmorDBp->Armor[gArmorDBp->armors].ID;
        CharSheet* c;
        ALLOC(c, __LINE__);
        Entity::Init(c, IDEnt(entityList[EntInd_Alaron]), 3);
        Entity::UnequipAll(c);
        c->Stats->Base[STAT_STR] = c->Stats->health[STAT_STR] = c->Stats->magicMod[STAT_STR] = c->Stats->Modded[STAT_STR] = 30;
        const bool on = sword && !Entity::EquipWeapon(c, sword, NULL) && !Entity::EquipSheild(c, shield, NULL);
        c->Stats->Base[STAT_STR] = c->Stats->health[STAT_STR] = c->Stats->magicMod[STAT_STR] = c->Stats->Modded[STAT_STR] = 1;
        c->Skills->ShieldBase = c->Skills->ShieldModded = 0;
        static u8 buf[4096];
        memset(buf, 0, sizeof buf);
        SaveFile sav;
        SaveParty::Init(&sav, buf);
        SaveParty::SaveCharSheet(&sav, c);
        SaveParty::Init(&sav, buf);
        CharSheet* l = SaveParty::LoadCharSheet(&sav);
        const ItemID swordNow = l->weapons ? l->weapons->base.id : 0, shieldNow = l->armor[1] ? l->armor[1]->base.id : 0;
        Entity::Free(l);
        HFREE(l, __LINE__);
        Entity::Free(c);
        HFREE(c, __LINE__);
        Check(on && swordNow == sword && shieldNow == shield && get_memUsed() == before,
              "B154: a sword (%04X) and a shield (%04X) he could no longer put on are worn again after a save and a load (%04X, %04X)", sword, shield,
              swordNow, shieldNow);
        clear_gamestatefunnel();
    });
}

void CheckCampAmbushes() {
    Guarded("camp ambushes", [] {
        // read as load_camp_ambush does: per terrain 80 bytes, per level tier 2 entries
        u32 terrains = (cheatstrings_ROM_START_OFFSET - campAmbushTable_OFFSET) / 80;
        bool ok = terrains > 0;
        u32 entries = 0;
        for (u32 t = 0; t < terrains; t++)
            for (u32 tier = 0; tier < 5; tier++) {
                monsterpartyEntry e[2];
                RomCopy::Copy(e, ROM_PTR(u8, campAmbushTable_OFFSET + t * 80 + tier * sizeof e), sizeof e, 1, FILENAME,
                              __LINE__);
                for (auto& x : e) {
                    x.enemyID = Port_Swap16(x.enemyID);
                    if (x.enemyID == 0) continue;
                    entries++;
                    if (!EntityExists(x.enemyID) || x.min > x.max) ok = false;
                }
            }
        monsterpartyEntry e0;
        memcpy(&e0, Rom::Data() + campAmbushTable_OFFSET, sizeof e0);
        e0.enemyID = Port_Swap16(e0.enemyID);
        Check(ok && entries > 0, "camp ambushes: %u terrains, %u monster entries, each a known monster (first: %s, %u-%u)",
              terrains, entries, EntityName(e0.enemyID), e0.min, e0.max);
    });
}

// The journal and the theatre titles are read byte by byte (lengths and text), so they need no conversion.
// The journal's 2-byte length is built from two `char`s, which only works with unsigned char (as on the N64).
void CheckJournal() {
    Check((char)-1 > 0, "char is unsigned in this build, as on the N64 (/J, -funsigned-char)");
    const u8* j = Rom::Data() + journal_ROM_START_OFFSET;
    size_t size = journal_ROM_END_OFFSET - journal_ROM_START_OFFSET;
    size_t end = 0;
    while (end + 5 <= size && memcmp(j + end, "*****", 5) != 0) end++;
    u32 entries = 0;
    bool lengthsOk = end + 5 <= size, sameAsSigned = true;
    for (size_t pos = 0; pos < end && lengthsOk; entries++) {
        char hi = (char)j[pos], lo = (char)j[pos + 1];
        u16 len = (hi << 8) & ~0xFF;   // as Journal::Load builds it
        len |= lo;
        u16 truth = (u16)(j[pos] << 8 | j[pos + 1]);
        if (len != truth) sameAsSigned = false;
        pos += 2 + truth;
        if (pos > end) lengthsOk = false;
    }
    Check(lengthsOk, "journal: %u entries end exactly at its \"*****\" marker", entries);
    Check(sameAsSigned, "journal: every length reads right through the game's char arithmetic");

    const u8* t = Rom::Data() + cinematic_titles_OFFSET;
    size = cinematic_titles_end_OFFSET - cinematic_titles_OFFSET;
    end = 0;
    while (end + 5 <= size && memcmp(t + end, "*****", 5) != 0) end++;
    u32 titles = 0;
    bool titlesOk = end + 5 <= size;
    for (size_t pos = 0; pos < end && titlesOk; titles++) {
        pos += 1 + t[pos];
        if (pos > end) titlesOk = false;
    }
    Check(titlesOk && titles > 0, "theatre: %u cinematic titles end exactly at its \"*****\" marker", titles);

    // K4 (B06): the titles name the four cinematic flags, and the port's unlock list beside the pak round-trips
    {
        u16 flags[8] = {0};
        u32 n = 0;
        char text[256];
        for (size_t pos = 0; pos < end && n < 8;) {
            u8 length = t[pos++];
            memset(text, 0, sizeof text);
            memcpy(text, t + pos, length);
            pos += length;
            decrypt_string(text, 0, 0, length);
            char* sp = strchr(text, ' ');
            if (sp) *sp = 0;
            flags[n] = (u16)atoi(text);
            Line("    theatre %u: flag %u \"%s\"", n, flags[n], sp ? sp + 1 : "");
            n++;
        }
        bool named = n == 4 && flags[0] == FLAG_Cinematic0 && flags[1] == FLAG_Cinematic1 && flags[2] == FLAG_Cinematic2 && flags[3] == FLAG_Cinematic3;
        Check(named, "theatre: the four titles name the flags Cinematic0-3 (%u, %u, %u, %u)", flags[0], flags[1], flags[2], flags[3]);
        std::filesystem::path dir = std::filesystem::temp_directory_path() / "amann-theatre-check";
        std::error_code ec;
        std::filesystem::remove_all(dir, ec);
        std::string pak = (dir / "pak.mpk").string();
        Port_TheatreInit(pak);
        bool none = !Port_TheatreUnlocked(FLAG_Cinematic3) && !std::filesystem::exists(Port_TheatrePath(pak));
        load_gamestateFunnel();                // (setEventFlag needs the flag table)
        setEventFlag(FLAG_Cinematic3, true);   // as Cinematic::EndCase does for the ending
        setEventFlag(1234, true);              // an ordinary flag: not noted
        bool inGame = getEventFlag(FLAG_Cinematic3);
        clear_gamestatefunnel();
        bool noted = Port_TheatreUnlocked(FLAG_Cinematic3) && std::filesystem::exists(Port_TheatrePath(pak));
        Port_TheatreInit(pak);                 // a new run: read back
        bool kept = Port_TheatreUnlocked(FLAG_Cinematic3) && !Port_TheatreUnlocked(FLAG_Cinematic2) && !Port_TheatreUnlocked(1234);
        Port_TheatreInit("");
        none = none && inGame;
        std::filesystem::remove_all(dir, ec);
        Check(none && noted && kept, "theatre: the ending's flag set (setEventFlag 601) is noted in <pak>.theatre and read back by a new run; other flags aren't");
    }
}

// U36 (Q38): the entity names for BATTLE TEXT's fit check (check_borg.cpp CheckBattleText: the font needs the Borg
// files, the names the databases, which are freed before those load)
void CollectBattleTextNames() {
    gBattleTextNames.clear();
    for (u32 i = 0; i < gEntityDB->total; i++) gBattleTextNames.push_back(gEntityDB->entities[i].Name);
}

void CheckTables() {
    Section("D5 text and tables");
    CheckStringTables();
    CheckSweepDataFixes();
    if (gEntityDB && gItemDBp) CheckSweep3Fixes();   // U13
    CheckGuide();                                     // V1 (Q34)
    CheckGuideClears();                               // U14 (sweep 4, B4-01 to B4-05)
    if (gEntityDB) CollectBattleTextNames();          // U36 (Q38): measured in check_borg.cpp
    CheckCinematicText();
    CheckEventFlags();
    CheckAudioKeys();
    if (gEntityDB) CheckCampAmbushes();
    CheckBarter();   // K5 (E02)
    if (gItemDBp) CheckEnhancements();   // L0 (E01)
    if (gEntityDB && gWeaponsDB) CheckEquipRequirement();   // K6 (E07)
    if (gEntityDB && gItemDBp) CheckGearCharges();          // K10 (B17/E04)
    if (gItemDBp) CheckInventoryCharges();                 // K10a
    if (gEntityDB) CheckEntityLeak();                       // K11c (B24)
    if (gEntityDB) CheckCheatDeath();                       // K11i (B28)
    if (gEntityDB) CheckSpellEnds();                        // K11n (B29, B32)
    if (gEntityDB && gItemDBp && gArmorDBp && gWeaponsDB) CheckMaximums();   // the sweep of December 22 (B157)
    if (gEntityDB) CheckFullLists();                        // the same (B150, B151, B155)
    if (gEntityDB && gArmorDBp && gWeaponsDB) CheckWornStaysWorn();   // the same (B154)
    if (gEntityDB) CheckAuditFixes();                       // the test audit (B39, B56)
    CheckJournal();
}

// M25 (docs/SCREENSHOTS.md; from Eternal Chaos): a script's shot against its approved copy. Made-up pictures, through
// the same save a real shot goes through.
std::string gCheckExeDir;
void CheckScreenshotCompare() {
    Section("M25 screenshots compared with approved copies");
    Guarded("screenshot compare", [] {
        namespace fs = std::filesystem;
        std::error_code ec;
        fs::path dir = fs::path(gCheckExeDir) / "logs" / "screens-test";
        fs::remove_all(dir, ec);
        const u32 w = 64, h = 48;
        std::vector<u16> frame(w * h);
        for (u32 i = 0; i < w * h; i++) frame[i] = (u16)((((i % w) / 2) << 11) | (((i / w) / 2) << 6) | (10 << 1) | 1);
        auto shot = [&](const char* name) {
            Port_ScreenshotRequest(name);
            return Port_ScreenshotSave(frame.data(), w, h);
        };
        auto line = [&](const std::string& name) {
            std::ifstream in(dir / "compare.txt");
            std::string row;
            while (std::getline(in, row))
                if (row.find(" " + name + " ") != std::string::npos) return row;
            return std::string();
        };
        Port_ScreenshotSetFolder(dir.string());
        Port_ScreenshotSetAvailable(true);
        int before = Port_ScreenshotChanged();

        // a PNG the port wrote reads back the same
        bool ok = shot("made-up");
        std::vector<u8> back;
        u32 bw = 0, bh = 0;
        ok = ok && Port_ReadPng((dir / "made-up.png").string(), &back, &bw, &bh) && bw == w && bh == h && back.size() == (size_t)w * h * 3 &&
             back[0] == 0 && back[2] == 82 && back[(w - 1) * 3] == 255;
        Check(ok && line("made-up").rfind("new ", 0) == 0, "a shot's PNG reads back pixel for pixel; with no approved copy its line says new");

        std::string why;
        int n = Port_ScreenshotApprove({"made-up"}, &why);
        ok = n == 1 && why.empty() && fs::exists(dir / "approved" / "made-up.png") && shot("made-up") && line("made-up").rfind("same ", 0) == 0 &&
             Port_ScreenshotChanged() == before;
        Check(ok, "approved, the same picture again is the same");

        frame[5] ^= 1 << 11;   // one colour step on one pixel: within the tolerance
        ok = shot("made-up") && line("made-up").rfind("same ", 0) == 0;
        for (u32 y = 10; y < 20; y++)
            for (u32 x = 10; x < 30; x++) frame[y * w + x] = 0xFFFF;   // a white block: 200 of 3,072 pixels
        ok = ok && shot("made-up") && line("made-up").rfind("CHANGED made-up 6.", 0) == 0 && Port_ScreenshotChanged() == before + 1;
        std::vector<u8> diff;
        ok = ok && Port_ReadPng((dir / "changed" / "made-up.png").string(), &diff, &bw, &bh) && diff[(10 * w + 10) * 3] == 255 &&
             diff[(10 * w + 10) * 3 + 1] == 0 && diff[0] == 0 && diff[2] == 82 / 3;
        Check(ok, "one colour step on a pixel is still the same; a changed block is CHANGED (%s), its difference picture red there",
              line("made-up").c_str());

        std::vector<u16> small(32 * 24, 0x0001);
        Port_ScreenshotRequest("made-up");
        ok = Port_ScreenshotSave(small.data(), 32, 24) && line("made-up").rfind("size ", 0) == 0;
        n = Port_ScreenshotApprove({"all"}, &why);
        ok = ok && n == 1 && line("made-up").rfind("same ", 0) == 0 && !fs::exists(dir / "changed" / "made-up.png");
        Port_ScreenshotRequest("");   // (F12's: its own name, never compared)
        ok = ok && Port_ScreenshotSave(small.data(), 32, 24) && line("shot-").empty();
        n = Port_ScreenshotApprove({"no-such-shot"}, &why);
        Check(ok && n == 0 && !why.empty(), "another size is said so; approving all takes it; F12's shots aren't compared; a missing shot is refused");

        Port_ScreenshotSetAvailable(false);
        Port_ScreenshotSetFolder((fs::path(gCheckExeDir) / "screens").string());
        fs::remove_all(dir, ec);
    });
}

void FreeDatabases(u32 usedBefore) {
    Guarded("freeing the databases", [&] {
#define FREEDB(db) if (db) { db->Free(); HFREE(db, __LINE__); db = nullptr; }
        FREEDB(gDialogEntityDBp);
        FREEDB(gShopDBP);
        FREEDB(gChestDBp);
        FREEDB(gArmorDBp);
        FREEDB(gEntityDB);
        FREEDB(gItemDBp);
        FREEDB(gWeaponsDB);
        FREEDB(gSpellDBp);
#undef FREEDB
        Check(get_memUsed() == usedBefore, "the databases freed again: heap used %u (was %u)", get_memUsed(), usedBefore);
    });
}

// ---- A4 M2: the memory layout at boot ----

// M5: the mods' load order, in a folder of empty files made for it under the system's temp folder (removed after).
// U45 (Q48): the mouse in menus: the window's pixel to the game's screen (a 16:9 window: the 4:3 centre, the screen's
// 240 lines its height), and the pick among the frame's targets (the topmost containing the point; while a modal
// widget is drawn only the last one's)
// U50 (Q61): BUTTON ICONS: the label each icon gets from a binding text ("<pad> / <keys>", the first binding, long
// key names shortened, at most three letters but MENU), the D-pad's icon kept, nothing for an unbound device; the
// pad's face buttons' colours; every letter a label can use is in the font.
static void CheckButtonIcons() {
    struct Case { u8 chara; const char* text; int device; const char* want; };
    static const Case kCases[] = {
        { 0x84, "X / K", 1, "X" }, { 0x84, "X / K", 0, "K" }, { 0x87, "LT / Z", 1, "LT" }, { 0x87, "LT / Z", 0, "Z" },
        { 0x85, "MENU / SPACE", 1, "MENU" }, { 0x85, "MENU / SPACE", 0, "SPC" }, { 0x7F, "A,X / X,ENTER", 1, "A" },
        { 0x7F, "A,X / X,ENTER", 0, "X" }, { 0x80, "- / -", 1, "" }, { 0x86, "DPAD / UP", 1, "" },
        { 0x88, "LB / Q", 1, "LB" }, { 0x89, "RB / LEFT SHIFT", 0, "SHF" }, { 0x83, "Y / BACKSPACE", 0, "BKS" },
        { 0x81, "RIGHT STICK LEFT / J", 1, "RS" }, { 0x80, "(no pad on Linux)", 1, "" } };
    int bad = 0;
    std::string why;
    for (const Case& c : kCases) {
        char out[8];
        Port_ButtonIconLabelFrom(c.chara, c.text, c.device, out);
        if (strcmp(out, c.want) != 0) {
            bad++;
            if (why.empty()) why = std::string(c.text) + " -> \"" + out + "\", wanted \"" + c.want + "\"";
        }
    }
    u8 r = 0, g = 0, b = 0;
    bool faces = Port_ButtonIconFaceColour("X", &r, &g, &b) && b > r && Port_ButtonIconFaceColour("A", &r, &g, &b) &&
                 g > r && !Port_ButtonIconFaceColour("LT", &r, &g, &b);
    int missing = 0;
    for (char ch = 'A'; ch <= 'Z'; ch++) missing += Port_FontCellOf((u8)ch) == PORT_FONT_NO_CELL;
    Check(bad == 0 && faces && missing == 0, "U50 (Q61) button icons: %d labels from binding texts as meant%s%s; the face "
          "buttons' colours %s; the letters A-Z in the font (%d missing)", (int)(sizeof kCases / sizeof kCases[0]) - bad,
          why.empty() ? "" : ": ", why.c_str(), faces ? "right" : "wrong", missing);
}

// U58: the save's sharp picture: a made-up capture written for a made-up small picture, found again for the same
// bytes (exactly: 5 bits a channel survive the PNG's 8), none for other bytes, nothing written without a capture
// (as on Linux, which draws no frames). In a folder of its own under the system's temp folder (removed after).
static void CheckSavePicture() {
    std::filesystem::path dir = std::filesystem::temp_directory_path() / "amann-check-save-pictures";
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    std::string folder = Port_SavePictureFolder();
    Port_SavePictureSetFolder(dir.string());
    std::vector<u16> capture((size_t)kSavePictureW * kSavePictureH), back(capture.size());
    for (size_t i = 0; i < capture.size(); i++) capture[i] = (u16)((i * 2654435761u) >> 7) | 1;
    u8 thumbA[4096], other[4096];
    for (int i = 0; i < 4096; i++) { thumbA[i] = (u8)(i * 7); other[i] = (u8)(i * 7 + 1); }
    Port_SavePictureClear();
    bool noneWithout = !Port_SavePictureStore(thumbA, sizeof thumbA);
    Port_SavePictureSetCaptureForCheck(capture.data());
    bool written = Port_SavePictureStore(thumbA, sizeof thumbA);
    bool found = Port_SavePictureFind(thumbA, sizeof thumbA, back.data());
    bool same = found;
    for (size_t i = 0; same && i < back.size(); i++) same = Port_Swap16(back[i]) == capture[i];
    bool otherNone = !Port_SavePictureFind(other, sizeof other, back.data());
    Port_SavePictureClear();
    std::filesystem::remove_all(dir, ec);
    Port_SavePictureSetFolder(folder);   // (the program's own again)
    Check(noneWithout && written && same && otherNone, "U58 the save's sharp picture: nothing written without a capture "
          "(%s); written (%s) and read back the same (%s) for its thumbA picture; none for another's (%s)",
          noneWithout ? "yes" : "no", written ? "yes" : "no", same ? "yes" : "no", otherNone ? "yes" : "no");
}

// U107 (sweep 5 S5-E2; Jeremy: option 2): a save's picture goes when its save is written over or deleted, unless the
// new save or another save shows the same small picture. Made-up pictures A and B in a folder of their own (removed
// after): A goes when only B is elsewhere; A stays when the new save is A, or another save is A; B goes with no others.
static void CheckSavePictureForget() {
    std::filesystem::path dir = std::filesystem::temp_directory_path() / "amann-check-save-pictures-forget";
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    std::string folder = Port_SavePictureFolder();
    Port_SavePictureSetFolder(dir.string());
    std::vector<u16> capture((size_t)kSavePictureW * kSavePictureH);
    for (size_t i = 0; i < capture.size(); i++) capture[i] = (u16)(i * 40503u) | 1;
    static u8 a[4096], b[4096], aCopy[4096];
    for (int i = 0; i < 4096; i++) { a[i] = (u8)(i * 3); b[i] = (u8)(i * 3 + 1); aCopy[i] = a[i]; }
    Port_SavePictureSetCaptureForCheck(capture.data());
    auto has = [](const u8* t) {
        std::error_code e;
        return std::filesystem::exists(Port_SavePicturePath(t, 4096), e);
    };
    bool made = Port_SavePictureStore(a, 4096) && Port_SavePictureStore(b, 4096) && has(a) && has(b);
    const void* onlyB[1] = {b};
    bool goneA = Port_SavePictureForget(a, 4096, nullptr, onlyB, 1) && !has(a) && has(b);
    Port_SavePictureStore(a, 4096);
    bool keptNew = !Port_SavePictureForget(a, 4096, aCopy, onlyB, 1) && has(a);
    const void* withA[2] = {b, aCopy};
    bool keptShared = !Port_SavePictureForget(a, 4096, nullptr, withA, 2) && has(a);
    bool goneB = Port_SavePictureForget(b, 4096, nullptr, nullptr, 0) && !has(b) && has(a);
    Port_SavePictureClear();
    std::filesystem::remove_all(dir, ec);
    Port_SavePictureSetFolder(folder);
    Check(made && goneA && keptNew && keptShared && goneB, "U107 a save's picture goes with its save (S5-E2): made %s; "
          "A gone with only B elsewhere %s; kept for a new save of the same picture %s; kept while another save shows "
          "it %s; B gone with no other saves %s", made ? "yes" : "no", goneA ? "yes" : "no", keptNew ? "yes" : "no",
          keptShared ? "yes" : "no", goneB ? "yes" : "no");
}

// U107 (sweep 5 S5-E1): F11 while the "What happened?" box is open is ignored (it made a second report, and the note
// being typed went to it); with the box closed it asks a report as before (taken back: the check writes none).
static void CheckReportNoteBox() {
    Port_ReportPendingClearForCheck();
    Port_ReportNoteBoxForCheck(true, "reports/check-box");
    Port_ReportRequest();
    bool ignored = !Port_ReportPending();
    Port_ReportNoteBoxForCheck(false, "");
    Port_ReportRequest();
    bool asked = Port_ReportPending();
    Port_ReportPendingClearForCheck();
    Check(ignored && asked, "U107 F11 with the note box open: ignored (%s); with it closed: a report (%s)",
          ignored ? "yes" : "no", asked ? "yes" : "no");
}

// PORT (U76): TURN ORDER's row: the round's turns from the one acting now, then the round again until 5 (a fighter's
// second turn shows twice), the fallen left out; a made-up round (fighters 0 and 1, 1 with two turns).
static void CheckTurnOrderList() {
    const u8 round[3] = { 1, 0, 1 };
    bool standing[256] = {};
    standing[0] = standing[1] = true;
    std::vector<u8> row;
    Port_TurnOrderList(round, 3, 0, standing, 5, &row);
    bool full = row == std::vector<u8>{ 1, 0, 1, 1, 0 };
    Port_TurnOrderList(round, 3, 2, standing, 5, &row);
    bool late = row == std::vector<u8>{ 1, 1, 0, 1, 1 };
    const std::vector<u8> next = { 0, 1, 1 };   // (U76e) the next round as drawn: 1's turn at this round's end, then
    Port_TurnOrderList(round, 3, 2, standing, 6, &row, &next);   // 1 again two turns on: shown
    bool ahead = row == std::vector<u8>{ 1, 0, 1, 1, 0, 1 };
    standing[0] = false;
    Port_TurnOrderList(round, 3, 1, standing, 5, &row);
    bool fallen = row == std::vector<u8>{ 1, 1, 1, 1, 1 };
    standing[1] = false;
    Port_TurnOrderList(round, 3, 0, standing, 5, &row);
    bool none = row.empty();
    Check(full && late && ahead && fallen && none, "U76 TURN ORDER's row: from the round's start 1 0 1 then again to 5 (%s); "
          "from its last turn 1, then the round (%s); U76e: with the next round kept, that round and again (%s); a fallen "
          "fighter left out (%s); no one standing: empty (%s)", full ? "yes" : "no", late ? "yes" : "no",
          ahead ? "yes" : "no", fallen ? "yes" : "no", none ? "yes" : "no");
}

// PORT (U68): the narrow face made from a redrawn main sheet: a made-up HD sheet (k 4, IA16, two cells 8 x 10, the
// first letter 6 wide, solid), shrunk by half into cells 6 x 5: the letter half as big (3 wide, marked to its width
// with see-through white), the empty cell empty.
static void CheckFontSlim() {
    const int k = 4, cw = 8, ch = 10;
    std::vector<u8> px((size_t)cw * k * ch * 2 * k * 2, 0);
    for (int y = 0; y < ch * k; y++)
        for (int x = 0; x < cw * k; x++) {
            u8* p = &px[((size_t)y * cw * k + x) * 2];
            if (x < 6 * k) p[0] = 255, p[1] = 255;   // the letter: white, solid, to its width
        }
    Borg8Header main;
    memset(&main, 0, sizeof main);
    main.dat.format = BORG8_IA16;
    main.dat.Width = cw;
    main.dat.Height = ch * 2;
    main.dat.unk06 = k;
    main.dat.offset = px.data();
    u16 widths[2] = {6, 0};
    Port_FontSlimSheet slim;
    bool built = Port_FontSlimBuild(&main, widths, 2, 1, 6, 5, 2, 1, 0.5f, &slim);
    bool header = built && slim.header.dat.Width == 6 && slim.header.dat.Height == 10 && slim.header.dat.unk06 == k &&
                  slim.header.dat.format == BORG8_IA16 && slim.header.dat.offset == slim.pixels.data();
    int W = 6 * k, widest = 0, solid = 0, inSecond = 0;
    for (int y = 0; built && y < 5 * k; y++)
        for (int x = 0; x < W; x++) {
            const u8* p = &slim.pixels[((size_t)y * W + x) * 2];
            if (p[0] || p[1]) widest = x + 1 > widest ? x + 1 : widest;
            if (p[1] == 255) solid++;
        }
    for (int y = 5 * k; built && y < 10 * k; y++)
        for (int x = 0; x < W; x++) inSecond += slim.pixels[((size_t)y * W + x) * 2] | slim.pixels[((size_t)y * W + x) * 2 + 1];
    Borg8Header plain = main;
    plain.dat.unk06 = 0;
    bool refused = !Port_FontSlimBuild(&plain, widths, 2, 1, 6, 5, 2, 1, 0.5f, &slim) &&
                   !Port_FontSlimBuild(&main, widths, 2, 1, 6, 5, 2, 1, 1.5f, &slim);
    Check(header && widest == 3 * k && solid == 3 * k * 5 * k && inSecond == 0 && refused,
          "the narrow face from a redrawn main one (U68): a 6-wide letter shrunk by half is %d wide (12), %d solid "
          "pixels (240), the empty cell empty (%s), an ordinary picture and a scale past 1 refused (%s)", widest, solid,
          inSecond ? "no" : "yes", refused ? "yes" : "no");
}

static void CheckMouseMenus() {
    float x, y, lx, ly;
    Port_MouseWindowToGame(960, 540, 1920, 1080, &x, &y);
    Port_MouseWindowToGame(0, 0, 1920, 1080, &lx, &ly);
    bool mapOk = x > 159.9f && x < 160.1f && y > 119.9f && y < 120.1f && lx < -53.0f && lx > -53.7f && ly == 0.0f;
    const Port_MouseTestTarget plain[] = {{0, 0, 100, 20, 0}, {50, 10, 150, 30, 0}};
    const Port_MouseTestTarget boxed[] = {{0, 0, 100, 20, 0}, {120, 100, 200, 120, 1}, {130, 105, 140, 110, 2}};
    int topmost = Port_MouseTestPick(plain, 2, 60, 15), none = Port_MouseTestPick(plain, 2, 200, 200);
    int behind = Port_MouseTestPick(boxed, 3, 10, 10), lastBox = Port_MouseTestPick(boxed, 3, 135, 107),
        olderBox = Port_MouseTestPick(boxed, 3, 125, 115);
    // the window's left button, as port/main.cpp hands it over each frame: one press counted per press (U45's first
    // build read the button's new state before comparing, so no press was ever counted: clicks did nothing on Windows)
    auto leftButton = [](bool down) {   // the button, then what the controller read gets from it
        Port_PadSetMouse(down, false, false, 0, 0);
        return Port_PadMouseButtons();
    };
    auto pointer = [](bool up) {   // a frame's end: the pointer up (something to click on the screen) or hidden
        if (up) Port_MouseTarget(PORT_MOUSE_BUTTON, nullptr, 0x2000, 0.0f, 0.0f, 10.0f, 10.0f);
        Port_MouseFrameDone();
    };
    pointer(true);
    u32 before = Port_MouseLeftPresses();
    leftButton(false);
    leftButton(true);
    leftButton(true);
    leftButton(false);
    leftButton(true);
    leftButton(false);
    u32 counted = Port_MouseLeftPresses() - before;
    Check(counted == 2, "mouse in menus (U45): two presses of the window's left button count as two clicks (%u)", counted);
    // (2026-12-22) a press is a click with the pointer up and A with it hidden, never both: A brings a menu up while the
    // button is down (no click there, and A let go), a click closes one while it is down (no A)
    pointer(false);
    before = Port_MouseLeftPresses();
    u16 hiddenPress = leftButton(true);
    pointer(true);
    u16 thenUp = leftButton(true);
    leftButton(false);
    u32 clicksHidden = Port_MouseLeftPresses() - before;
    u16 upPress = leftButton(true);
    pointer(false);
    u16 thenHidden = leftButton(true);
    leftButton(false);
    u32 clicksUp = Port_MouseLeftPresses() - before;
    Check(hiddenPress == 0x8000 && thenUp == 0 && clicksHidden == 0 && upPress == 0 && thenHidden == 0 && clicksUp == 1,
          "the left button (2026-12-22): pressed with the pointer hidden it is A (0x%04X), let go as a menu comes up "
          "(0x%04X) and no click there (%u); pressed with it up a click (%u), and no A when the menu goes (0x%04X, 0x%04X)",
          hiddenPress, thenUp, clicksHidden, clicksUp, upPress, thenHidden);
    // (2026-12-22) after picking in a battle's held menu a double click's second press is neither, with the pointer up or
    // hidden; a third of a second later the button works again
    before = Port_MouseLeftPresses();
    Port_PadMouseLeftRest();
    u16 second = leftButton(true);
    leftButton(false);
    pointer(true);
    leftButton(true);
    leftButton(false);
    u32 clicksRest = Port_MouseLeftPresses() - before;
    for (int i = 0; i < 20; i++) leftButton(false);
    leftButton(true);
    leftButton(false);
    u32 clicksAfter = Port_MouseLeftPresses() - before;
    pointer(false);
    u16 later = leftButton(true);
    leftButton(false);
    Check(second == 0 && clicksRest == 0 && clicksAfter == 1 && later == 0x8000,
          "the left button after a pick in a battle's held menu: a double click's second press 0x%04X and %u click(s); a "
          "third of a second later a click (%u) or A (0x%04X)", second, clicksRest, clicksAfter, later);
    // (B133) Windows' count of ShowCursor calls: hidden 240 times over (a minute in a battle, as libultraship did it), one
    // call shows the pointer again; shown or hidden again it never crosses over (no blink) and doesn't pile up; with no
    // mouse (-1 whatever is asked) it gives up
    static int count, low, high;
    count = 0;
    auto show = [](bool on) -> int {
        count += on ? 1 : -1;
        low = count < low ? count : low;
        high = count > high ? count : high;
        return count;
    };
    for (int i = 0; i < 240; i++) show(false);
    int under = count, back = Port_CursorCount(show, true);
    low = high = count;
    for (int i = 0; i < 100; i++) Port_CursorCount(show, true);
    int lowShown = low, shownCount = count;
    Port_CursorCount(show, false);
    low = high = count;
    for (int i = 0; i < 240; i++) Port_CursorCount(show, false);
    int highHidden = high, hiddenCount = count, again = Port_CursorCount(show, true);
    int noMouse = Port_CursorCount([](bool) -> int { return -1; }, true);
    Check(under == -240 && back == 0 && lowShown == 0 && shownCount == 0 && highHidden == -1 && hiddenCount == -1 && again == 0 &&
              noMouse == -1,
          "the pointer's count (B133): %d after a minute hidden the old way, one call brings it to %d; kept shown it stays at %d "
          "(never under %d), hidden 240 times over at %d (never over %d), then %d; with no mouse %d", under, back, shownCount,
          lowShown, hiddenCount, highHidden, again, noMouse);
    int wx = 0, wy = 0;
    float rx = 0, ry = 0;
    Port_MouseGameToWindow(131.0f, 97.5f, 2560, 1369, &wx, &wy);
    Port_MouseWindowToGame(wx, wy, 2560, 1369, &rx, &ry);
    int mx = 0, my = 0;
    Port_MouseGameToWindow(160.0f, 120.0f, 2560, 1369, &mx, &my);
    Check(mx == 1280 && my == 684 && rx > 130.7f && rx < 131.1f && ry > 97.2f && ry < 97.6f,
          "the pointer put somewhere (B133): the screen's middle is the window's (%d, %d) of 2560 x 1369; (131, 97.5) and back "
          "(%.1f, %.1f)", mx, my, rx, ry);
    Check(mapOk && topmost == 1 && none == -1 && behind == -1 && lastBox == 2 && olderBox == -1,
          "mouse in menus (U45): the window's (960, 540) of 1920 x 1080 is the screen's (%.1f, %.1f), its corner (%.1f, %.1f); "
          "the topmost target under the pointer (%d), none on empty space (%d); while a box is up the menu behind it (%d) "
          "and an older box (%d) aren't targets, the last box's entry is (%d)", x, y, lx, ly, topmost, none, behind,
          olderBox, lastBox);
    // (U46a) a volume bar 152 wide from x 64: its left end 0, a quarter along 0.25, past either end held at 0 / 1
    float v0 = Port_MouseSliderValue(64, 152, 64), vq = Port_MouseSliderValue(64, 152, 102),
          vlo = Port_MouseSliderValue(64, 152, 10), vhi = Port_MouseSliderValue(64, 152, 300);
    Check(v0 == 0.0f && vq > 0.2499f && vq < 0.2501f && vlo == 0.0f && vhi == 1.0f,
          "mouse in menus (U46a): a slider's value at the pointer: the bar's left end %.2f, a quarter along %.2f, "
          "left of it %.2f, right of it %.2f", v0, vq, vlo, vhi);
    // (U46e) the battle's projection: the camera's aim is the screen's middle; a point on the ground projected and the
    // ground found again under it give the point back (the camera 6 up and 8 back, 45 degrees, 4:3)
    vec3f eye = {10.0f, 6.0f, 18.0f}, aim = {10.0f, 1.0f, 10.0f};
    Port_MouseBattleCamera(nullptr, &eye, &aim);
    float ax = 0, ay = 0, px = 0, py = 0, gx = 0, gz = 0;
    bool projected = Port_MouseProject(aim.x, aim.y, aim.z, &ax, &ay) && Port_MouseProject(12.5f, 0.0f, 7.0f, &px, &py) &&
                     Port_MouseGroundAt(px, py, 0.0f, &gx, &gz);
    float behindX = 0, behindY = 0;
    bool backSide = Port_MouseProject(10.0f, 6.0f, 25.0f, &behindX, &behindY);
    Check(projected && ax > 159.9f && ax < 160.1f && ay > 119.9f && ay < 120.1f && gx > 12.49f && gx < 12.51f &&
              gz > 6.99f && gz < 7.01f && !backSide,
          "mouse in menus (U46e): the battle camera's aim at the screen's middle (%.1f, %.1f); the ground at (12.5, 7) on "
          "the screen at (%.1f, %.1f) and found again under it (%.2f, %.2f); a point behind the camera not on it",
          ax, ay, px, py, gx, gz);
    // (U46f) the pointer's picture at the game's pixel size: a 2 x 1 picture made 3 times bigger keeps its pixels in
    // 3 x 3 blocks; a 1440-line window is 6 times the 240 lines, 1080 rounds to 5, a tiny one stays 1
    const u8 tiny[8] = {255, 0, 0, 255, 0, 0, 255, 128};
    std::vector<u8> big;
    bool scaled = Port_CursorScale(tiny, 2, 1, 3, &big) && big.size() == 6 * 3 * 4;
    bool blocks = scaled && big[0] == 255 && big[(2 * 6 + 2) * 4] == 255 && big[(2 * 6 + 3) * 4 + 2] == 255 &&
                  big[(1 * 6 + 5) * 4 + 3] == 128 && big[(0 * 6 + 3) * 4] == 0;
    bool refused = !Port_CursorScale(tiny, 0, 1, 3, &big) && !Port_CursorScale(tiny, 2, 1, 0, &big);
    int f1440 = Port_CursorFactor(1440), f1080 = Port_CursorFactor(1080), f100 = Port_CursorFactor(100);
    Check(blocks && refused && f1440 == 3 && f1080 == 2 && f100 == 1,
          "mouse in menus (U46f, U62): the pointer's picture in hard blocks at half the game's pixel size (%s); a window 1440 high: "
          "%d, 1080: %d, 100: %d", blocks ? "yes" : "no", f1440, f1080, f100);
}

static void CheckModOrder() {
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::path dir = fs::temp_directory_path(ec) / "amann-check-mod-order";
    fs::remove_all(dir, ec);
    fs::create_directories(dir / "e.o2r", ec);   // (a folder named like a mod: skipped)
    for (const char* name : {"b.o2r", "A.O2R", "d.o2r", "c.zip", "notes.txt"}) std::ofstream(dir / name) << "x";
    auto names = [](const std::vector<std::string>& paths) {
        std::string out;
        for (const std::string& p : paths) out += (out.empty() ? "" : " ") + fs::path(p).filename().string();
        return out;
    };
    std::string empty = names(Port_ModLoadOrder((dir / "none").string()));
    std::string byName = names(Port_ModLoadOrder(dir.string()));
    Check(empty.empty() && byName == "A.O2R b.o2r d.o2r",
          "mods order: .o2r files only (any case; not folders), by name with case ignored (\"%s\"); no folder: none",
          byName.c_str());
    std::ofstream(dir / kPortModOrderFile) << "# a comment\r\n\r\nD.o2r\r\nmissing.o2r\r\n  b.o2r  \r\n";
    std::vector<std::string> missing;
    std::vector<std::string> ordered = Port_ModLoadOrder(dir.string(), &missing);
    Check(names(ordered) == "d.o2r b.o2r A.O2R" && missing.size() == 1 && missing[0] == "missing.o2r",
          "mods order: load-order.txt first (case and spaces ignored, comments skipped, a missing name listed), the rest "
          "by name (\"%s\")", names(ordered).c_str());
    std::vector<Port_Mod> mods;
    for (const std::string& path : ordered) {
        Port_Mod m;
        m.path = path;
        mods.push_back(m);
    }
    Port_SetMods(mods, dir.string());
    bool moved = !Port_ModMove("d.o2r", -1) && Port_ModMove("A.O2R", -1) && Port_ModOrderChanged() &&
                 !Port_ModMove("A.O2R", +5);
    std::string after = names(Port_ModLoadOrder(dir.string()));
    Check(moved && after == "d.o2r A.O2R b.o2r" && Port_Mods().size() == 3 && Port_Mods()[0].file == "d.o2r",
          "mods order: Up writes load-order.txt for the next start (\"%s\"), the loaded list unchanged; past an end: "
          "nothing", after.c_str());
    Port_SetMods({}, "");
    fs::remove_all(dir, ec);
}

// The test audit (2026-11-23; docs/CHECK_EVERYTHING.md): check everything's lists, read where check everything finds
// them (the working folder, beside the exe, two folders up). Every script in tools/port/scripts is on everything.txt
// and every one it names is there (the dialogue tour's screenshot runs are tours: tools/port/tours); the quick list's
// scripts are on the full list and its sound lines are the full list's. Not checked when the tools folder isn't found.
void CheckEverythingLists() {
    Section("M18 check everything's lists");
    Guarded("check everything's lists", [] {
        namespace fs = std::filesystem;
        std::error_code ec;
        fs::path root;
        for (const fs::path& r : {fs::path("."), fs::path(gCheckExeDir), fs::path(gCheckExeDir) / ".." / ".."})
            if (root.empty() && fs::exists(r / "tools" / "port" / "check" / "everything.txt", ec)) root = r;
        if (root.empty()) {
            Line("  (no tools/port/check/everything.txt here, beside the exe or two folders up: not checked)");
            return;
        }
        auto read = [&](const char* name, std::vector<std::string>* scripts, std::vector<std::string>* sounds) {
            std::ifstream in(root / "tools" / "port" / "check" / name);
            std::string l;
            while (std::getline(in, l)) {
                size_t hash = l.find('#');
                if (hash != std::string::npos) l.erase(hash);
                std::istringstream w(l);
                std::string kind, name1, sha1;
                if (!(w >> kind)) continue;
                if (kind == "script" && (w >> name1)) scripts->push_back(name1);
                else if (kind == "sound" && (w >> name1 >> sha1)) sounds->push_back(name1 + " " + sha1);
            }
        };
        std::vector<std::string> all, allSounds, quick, quickSounds;
        read("everything.txt", &all, &allSounds);
        read("quick.txt", &quick, &quickSounds);
        std::set<std::string> listed(all.begin(), all.end());
        std::string missing, unlisted, notOnAll;
        const fs::path scripts = root / "tools" / "port" / "scripts";
        for (const std::string& n : all)
            if (!fs::exists(scripts / (n + ".txt"), ec)) missing += " " + n;
        int files = 0;
        for (const fs::directory_entry& e : fs::directory_iterator(scripts, ec)) {
            if (e.path().extension() != ".txt") continue;
            files++;
            if (!listed.count(e.path().stem().string())) unlisted += " " + e.path().stem().string();
        }
        for (const std::string& n : quick)
            if (!listed.count(n)) notOnAll += " " + n;
        Check(!all.empty() && missing.empty() && unlisted.empty(), "check everything's list: %d scripts in "
              "tools/port/scripts, %d on the list%s%s%s%s", files, (int)all.size(), missing.empty() ? "" : "; no file:",
              missing.c_str(), unlisted.empty() ? "" : "; not on it:", unlisted.c_str());
        Check(!quick.empty() && notOnAll.empty() && !quickSounds.empty() && quickSounds == allSounds, "the quick list: %d "
              "scripts, each on the full list%s%s; its %d sound lines the full list's (%s)", (int)quick.size(),
              notOnAll.empty() ? "" : " (not:", notOnAll.empty() ? "" : (notOnAll + ")").c_str(), (int)quickSounds.size(),
              quickSounds == allSounds ? "the same" : "they differ");
    });
}

// The test audit's item 6 (2026-11-24): what each switch starts (port/launch.h), as the program and the Linux check
// both build it: each lead-in's lines and name, the throwaway paks, the start-up box, --load-save's file and
// --story-run's script. Three of the four bugs of 2026-11-23 were in this part of port/main.cpp, which nothing ran.
void CheckLaunch() {
    Section("the way in (the switches' runs)");
    Guarded("the way in", [] {
        namespace fs = std::filesystem;
        std::error_code ec;
        fs::path dir = fs::path(gCheckExeDir) / "logs";
        fs::create_directories(dir, ec);
        fs::path tryFile = dir / "launch-test-try.txt", emptyTry = dir / "launch-test-empty.txt";
        std::ofstream(tryFile, std::ios::binary) << "give 0119\r\nquit\r\nwait 30\r\nquit now\r\n";   // (a Windows file)
        std::ofstream(emptyTry, std::ios::binary) << "quit\n";
        PortLaunch none, script, point, record, tryRun, here, save, missing, empty;
        script.script = "tools/port/scripts/new-game.txt";
        point.storyPoint = "M05 profile example";
        record.storyPoint = "M05";
        record.recordSteps = true;
        tryRun.tryPath = tryFile.string();
        here.playHere = "0 3 4 10.5 20";
        save.loadSave = "b01";
        missing.tryPath = (dir / "launch-test-no-such-file.txt").string();
        empty.tryPath = emptyTry.string();
        struct Case { const char* what; const PortLaunch* l; bool lead; std::vector<std::string> lines; std::string name; bool whyEmpty; };
        const std::vector<Case> cases = {
            {"no switch", &none, false, {}, "", true},
            {"--script", &script, false, {}, "", true},
            {"--story-point", &point, true, {"story-point M05 profile example"}, "story point M05 profile example", true},
            {"--story-point --record-steps", &record, true, {"story-point M05", "record-steps start"}, "story point M05", true},
            {"--try", &tryRun, true, {"give 0119", "wait 30"}, "try " + tryRun.tryPath, true},
            {"--play-here", &here, true, Port_PlayHereLines("0 3 4 10.5 20"), "play here: warp 0 3 4 10.5 20", true},
            {"--load-save", &save, true, {"start-game", "load b01"}, "load save b01", true},
            {"--try, no file", &missing, false, {}, "", false},
            {"--try, only quit", &empty, false, {}, "", false},
        };
        std::string bad;
        for (const Case& c : cases) {
            std::vector<std::string> lines = {"(not cleared)"};
            std::string name, why = "(not cleared)";
            bool lead = Port_LaunchLeadIn(*c.l, &lines, &name, &why);
            if (lead != c.lead || (lead && (lines != c.lines || name != c.name)) || (!lead && !lines.empty()) ||
                why.empty() != c.whyEmpty)
                bad += std::string(" ") + c.what + " (" + std::to_string(lines.size()) + " lines, \"" + name + "\", \"" + why + "\")";
        }
        fs::remove(tryFile, ec);
        fs::remove(emptyTry, ec);
        Check(bad.empty() && Port_PlayHereLines("0 3 4 10.5 20").size() == 3, "the way in: each switch's lead-in (story "
              "point, with its recording, try, play here, load save; none for a script or no switch; a try file missing "
              "or with only quit lines refused)%s%s", bad.empty() ? "" : ", wrong:", bad.c_str());
        // the paks and the box: the throwaway paks for a script and every lead-in, the player's only with no switch; a box
        // where a player is there to read it (no switch, or --load-save)
        std::string paks, boxes;
        for (const Case& c : cases) {
            if (c.l == &missing || c.l == &empty) continue;
            bool throwaway = c.l != &none, box = c.l == &none || c.l == &save;
            if (Port_LaunchThrowawayPaks(*c.l) != throwaway) paks += std::string(" ") + c.what;
            if (Port_LaunchBox(*c.l) != box) boxes += std::string(" ") + c.what;
        }
        std::string own = Port_ContPakPath("X", false), thrown = Port_ContPakPath("X", true);
        std::string ownAuto = Port_ContPakAutoPath("X", false), thrownAuto = Port_ContPakAutoPath("X", true);
        bool pakFiles = own != thrown && ownAuto != thrownAuto && own != ownAuto && thrown != thrownAuto;
        Check(paks.empty() && boxes.empty() && pakFiles, "the way in: the throwaway Controller Paks for a script and every "
              "lead-in, the player's with no switch (%s, %s); a start-up box with no switch or --load-save%s%s%s%s",
              fs::path(own).filename().string().c_str(), fs::path(thrown).filename().string().c_str(),
              paks.empty() ? "" : "; paks wrong:", paks.c_str(), boxes.empty() ? "" : "; box wrong:", boxes.c_str());
        // the developer's keys (F2, F4 to F7, F9, F10): never for a player's start; for --dev and a developer's lead-in
        std::string keys;
        PortLaunch dev;
        dev.dev = true;
        for (const Case& c : cases)
            if (Port_LaunchDevKeys(*c.l) != (c.l != &none && c.l != &script)) keys += std::string(" ") + c.what;
        if (!Port_LaunchDevKeys(dev)) keys += " --dev";
        Check(keys.empty(), "the way in: the developer's keys for --dev and a lead-in, not for a player's start%s%s", keys.empty() ? "" : "; wrong:", keys.c_str());
        std::string named = Port_LaunchSaveFile("X", "b01"), given = Port_LaunchSaveFile("X", "reports/r1/save.sav");
        std::string story = Port_LaunchStoryRunText(" from M05 slow"), plain = Port_LaunchStoryRunText("");
        Check(fs::path(named) == fs::path("X") / "saves" / "library" / "b01.sav" && given == "reports/r1/save.sav" &&
              story == "skip-splash\nstory-run from M05 slow\n" && plain == "skip-splash\nstory-run\n",
              "the way in: --load-save's file (a name: %s; a .sav path as given) and --story-run's script (%zu lines)",
              named.c_str(), (size_t)std::count(story.begin(), story.end(), '\n'));
    });
}

// M4: the mods list (port/mods.h) with a fake source: two mods sharing a map, a file loaded twice, the summary.
// (The data check runs without mods; the fake source and list are taken away again at the end.)
void CheckModList() {
    Section("M4 mods list");
    Port_Mod a, b, c;   // (T0c: a says nothing (Ship Of Amann's), b says Ship Of Amann; c is made for Eternal Chaos)
    a.path = "mods/a.o2r";
    a.name = "A";
    a.romSha1 = Rom::Sha1();
    a.files = {{4059, 9, false}, {100, 1, true}};
    b.path = "mods/b.o2r";
    b.name = "B";
    b.romSha1 = "0000000000000000000000000000000000000000";
    b.files = {{4059, 9, true}};
    b.game = "Ship-Of-Amann";
    c.path = "mods/c.o2r";
    c.name = "C";
    c.game = "eternal-chaos";
    c.files = {{4059, 9, false}};
    Port_SetMods({a, b, c}, "mods");
    Port_SetModFileSource([](const char* path, std::vector<u8>* bytes, std::string* archive) {
        bytes->assign(4, 1);
        *archive = std::string(path) == "borg/4059.b9" ? "mods/b.o2r" : "mods/a.o2r";
        return true;
    });
    std::vector<u8> bytes;
    bool got = Port_ModBorgFile(4059, 9, &bytes) && Port_ModBorgFile(4059, 9, &bytes) && Port_ModBorgFile(100, 1, &bytes);
    const std::vector<Port_Mod>& mods = Port_Mods();
    std::vector<Port_ModConflict> conflicts = Port_ModConflicts();
    s32 n = -1, t = -1;
    bool paths = Port_ModBorgPath("borg/4059.b9", &n, &t) && n == 4059 && t == 9 && !Port_ModBorgPath("borg/4059.b9x", &n, &t) &&
                 !Port_ModBorgPath("amann/mod.json", &n, &t);
    std::vector<std::string> summary = Port_ModSummary();
    Check(got && mods.size() == 3 && mods[0].loaded == 1 && mods[1].loaded == 1 && mods[2].loaded == 0,
          "mods list: each file counted once for the mod it came from (A %u, B %u)", mods.size() == 3 ? mods[0].loaded : 0,
          mods.size() == 3 ? mods[1].loaded : 0);
    Check(conflicts.size() == 1 && conflicts[0].borg == 4059 && conflicts[0].mods.size() == 2 && conflicts[0].used == 1,
          "mods list: the map both mods replace is found, the later mod's copy used (%zu conflicts)", conflicts.size());
    Check(paths && Port_ModMatchesRom(mods[0]) && !Port_ModMatchesRom(mods[1]) && Port_ModFileKinds(mods[0]) == "1 texture, 1 map",
          "mods list: file names read, the ROM's SHA-1 compared, the kinds counted (\"%s\")", Port_ModFileKinds(mods[0]).c_str());
    Check(summary.size() == 5 && summary[2].find("MADE FOR ANOTHER ROM") != std::string::npos,
          "mods list: the summary for the log and reports (%zu lines)", summary.size());
    // T0c (brought over from Eternal Chaos): each game loads only its own mods: C (made for Eternal Chaos) is listed as
    // not loaded and is in no conflict; A says nothing (every mod made before the field): Ship Of Amann's
    Port_Mod e;
    e.game = "something-else";
    bool games = Port_ModForThisGame(mods[0]) && Port_ModForThisGame(mods[1]) && !Port_ModForThisGame(mods[2]) &&
                 Port_ModGameName(mods[0]) == "Ship Of Amann" && Port_ModGameName(mods[2]) == "Eternal Chaos" &&
                 !Port_ModForThisGame(e) && Port_ModGameName(e) == "something-else" && std::string(kPortModGame) == "ship-of-amann";
    Check(games && summary.size() == 5 && summary[3].find("MADE FOR Eternal Chaos, NOT LOADED") != std::string::npos &&
              conflicts.size() == 1 && conflicts[0].mods.size() == 2,
          "T0c mods kept apart: only Ship Of Amann's load (a mod without \"made_for\" is ours); Eternal Chaos's listed \"%s\"",
          summary.size() == 5 ? summary[3].c_str() : "?");
    Port_SetModFileSource(nullptr);
    Port_SetMods({}, "");
    Check(!Port_ModsOn() && Port_ModSummary().size() == 1, "mods list: off again for the rest of the check");
    CheckModOrder();
    CheckMouseMenus();   // U45 (Q48)
    CheckButtonIcons();   // U50 (Q61)
    CheckSavePicture();   // U58
    CheckSavePictureForget();   // U107 (S5-E2)
    CheckReportNoteBox();   // U107 (S5-E1)
    CheckFontSlim();      // U68
    CheckTurnOrderList();   // U76
}

void CheckMemoryLayout() {
    Section("A4 M2 memory layout");
    Guarded("MemoryCheck", [] {
        u32 usedBefore = get_memUsed();
        MemoryCheck(0, 0);   // the arguments only placed the N64's depth buffer; unused on PC
        const MemCheck_struct& m = gMemCheckStruct;
        Check(m.RamSize == 0x800000 && gExpPakFlag, "the game sees 8 MB, an Expansion Pak (RamSize 0x%X)", m.RamSize);
        Check(m.frameBufferSize0 == 320 * 240 * 4 && m.frameBufferSize1 == 320 * 240 * 4,
              "depth and frame buffers sized for 320x240 at 32 bits (%u, %u bytes)", m.frameBufferSize0,
              m.frameBufferSize1);
        Check(((uintptr_t)m.DepthBuffer & 0x3F) == 0, "the depth buffer is 64-byte aligned");
        Check((u8*)m.frameBuffers[0] == (u8*)m.DepthBuffer + m.frameBufferSize0 &&
                  (u8*)m.frameBuffers[1] == (u8*)m.frameBuffers[0] + m.frameBufferSize1,
              "the two frame buffers follow the depth buffer, one after the other");
        // video_settings clears both frame buffers with one memset; the lens flare reads the depth buffer
        memset(m.frameBuffers[0], 0xAB, m.frameBufferSize1 * 2);
        m.DepthBuffer[512 * 240 - 1] = 0xFFFC;   // the last pixel the lens-flare test can read (512x240)
        Check(((u8*)m.frameBuffers[1])[m.frameBufferSize1 - 1] == 0xAB, "the buffers are real, writable memory");
        Check(m.heapStart == Port_GameHeapStart() && m.mem_free_allocated == Port_GameHeapSize(),
              "the heap is the game arena (%u MB)", m.mem_free_allocated >> 20);
        Check(get_memUsed() == usedBefore, "MemoryCheck allocates nothing from the game heap");
        MemoryCheck(0, 0);
        Check((u8*)gMemCheckStruct.DepthBuffer == (u8*)m.DepthBuffer, "a second MemoryCheck reuses the same block");
    });
}

// ---- A4 M3: controllers ----

void CheckControllers() {
    Section("A4 M3 controllers");
    Guarded("controller queries", [] {
        OSContStatus status[MAXCONTROLLERS];
        osContSetCh(1);
        Check(__osMaxControllers == 1, "osContSetCh sets how many ports are read (%u)", __osMaxControllers);
        osContGetQuery(status);
        bool othersEmpty = true;
        for (int p = 1; p < MAXCONTROLLERS; p++) othersEmpty &= (status[p].err_no & CONT_NO_RESPONSE_ERROR) != 0;
        Check(status[0].err_no == 0 && (status[0].type & CONT_TYPE_MASK) == CONT_TYPE_NORMAL && othersEmpty,
              "osContGetQuery: a standard controller in port 1, nothing in the others");
        Check(!(status[0].status & CONT_CARD_ON), "nothing in the controller's slot yet (the Controller Pak is M6)");

        // The game's own queries, with the queues Controller::InitBuffer would make (it needs the window).
        ContManageStruct saved = gContManager;
        static controllerBuffer buffers[1];
        memset(buffers, 0, sizeof(buffers));
        static OSMesg siMesg, lockMesg;
        osCreateMesgQueue(&gContManager.SIMesgQ, &siMesg, 1);
        osCreateMesgQueue(&gContManager.contMesgQ, &lockMesg, 1);
        gContManager.BufferPointer = buffers;
        gContManager.ports = 1;
        u8 slot = 0xFF;
        Check(Controller::CheckStatus(0) && !Controller::CheckStatus(1),
              "Controller::CheckStatus: port 1 works, port 2 doesn't (the app leaves \"no controller\")");
        Check(Controller::GetQuerey(0) && !Controller::GetQuerey(1), "Controller::GetQuerey: the same");
        bool works = Controller::GetStatus(0, &slot);
        Check(works && slot == 0, "Controller::GetStatus: works, slot byte %u", slot);
        u8 pfs = Controller::GetPFSERR(0);
        Check(pfs == PFS_ERR_NOPACK, "Controller::GetPFSERR: no Controller Pak (%u) until M6", pfs);
        Check(gContManager.contMesgQ.validCount == 0, "the controller lock is free after each query");
        gContManager = saved;
        osContSetCh(MAXCONTROLLERS);
    });
}

// ---- A4 M5: the sky tables A3 D4 missed ----

void CheckSkyTables() {
    Section("A4 M5 sky tables");
    int count = 0, suns = 0, moons = 0;
    while (count < 94 && skyobjectStructs[count].index != SkyObjEND) {
        suns += skyobjectStructs[count].index == SkyObj_Sun;
        moons += skyobjectStructs[count].index == SkyObj_Moon;
        count++;
    }
    Check(count < 94 && suns == 1 && moons == 1, "the sky objects end with their marker: %d objects, one sun, one moon",
          count);
    Check(skyobjectStructs[0].index == SkyObj_Star && skyobjectStructs[0].scale == 0.2f &&
              skyobjectStructs[0].col.R == 250,
          "the first sky object is a star of scale 0.2, colour 250");
    int clouds = 0;
    while (clouds < 56 && gCloudData[clouds].index != CloudTypeEND) clouds++;
    Check(clouds < 56, "the clouds end with their marker (%d clouds)", clouds);
    Check(gLensFlareData[0].f0 == 1.0f && gLensFlareData[0].col.R == 250, "the lens flare's first ring is filled");
    Check(moon_phase == 3, "the moon starts full (moon_phase %u)", moon_phase);
}

// ---- A4 M5: freeing with the wrong heap ----

void CheckHeapGuard() {
    Section("A4 M5 heap guard");
    auto crashes = [](void* p, const char* why) {
        try {
            HFREE(p, 0);
        } catch (const GameCrash& c) {
            return strstr(c.cause, why) != nullptr && strstr(c.cause, "check_data.cpp") != nullptr;
        }
        return false;
    };
    int* fromNew = new int[4];
    Check(crashes(fromNew, "not a game-heap pointer"), "HFREE of a new'd block CRASHes, naming the caller");
    delete[] fromNew;
    void* p = HALLOC(64, 0);
    HFREE(p, 0);
    Check(crashes(p, "already freed"), "freeing a game-heap block twice CRASHes, naming the caller");
    // The test audit (B83): `heap-poison` fills a freed block with 0xA5 (bug-b83.txt counts on it to crash the old
    // code). The bytes read are past the free list's two pointers, which the heap then writes at the block's start.
    Port_SetHeapPoison(true);
    u8* q = (u8*)HALLOC(64, 0);
    memset(q, 0x11, 64);
    HFREE(q, 0);
    bool poisoned = q[24] == 0xA5 && q[40] == 0xA5 && q[59] == 0xA5;
    Port_SetHeapPoison(false);
    u8* r = (u8*)HALLOC(64, 0);
    memset(r, 0x11, 64);
    HFREE(r, 0);
    bool kept = r[24] == 0x11 && r[40] == 0x11;
    Check(poisoned && kept, "heap-poison on: a freed block reads 0xA5 (%s); off: it keeps its bytes (%s)",
          poisoned ? "yes" : "no", kept ? "yes" : "no");
}

// ---- D3: CRASH ----

void CheckCrash() {
    Section("D3 CRASH");
    bool caught = false;
    try {
        CRASH("check_data.cpp", "a deliberate test crash");
    } catch (const GameCrash& c) {
        caught = strcmp(c.cause, "a deliberate test crash") == 0;
    }
    Check(caught, "CRASH stops the code that called it and reports its message");
}

} // namespace

int RunCheckData(const std::string& romPath, const std::string& exeDir) {
    namespace fs = std::filesystem;
    fs::path logDir = fs::path(exeDir) / "logs";
    std::error_code ec;
    fs::create_directories(logDir, ec);
    fs::path reportPath = logDir / "check-data.txt";
    gReport = fopen(reportPath.string().c_str(), "w");
    Port_SetCrashHandler(ThrowingCrashHandler);

    Line("Ship Of Amann data check");
    gCheckExeDir = exeDir;
    auto start = std::chrono::steady_clock::now();

    CheckSchedAndThreads();   // A4: doesn't need the ROM

    std::string error;
    if (!Port_RomFind(romPath, exeDir, {}, nullptr, &error)) {
        Section("D1 ROM");
        Check(false, "%s", error.c_str());
    } else {
        CheckRom();
        CheckSetup(exeDir);
        CheckRomCopy();
        CheckHeap();
        CheckMemoryLayout();
        CheckControllers();
        CheckCrash();
        CheckDataBlock();
        CheckSkyTables();
        CheckAudio();
        CheckHeapGuard();
        CheckGfx((std::filesystem::path(exeDir) / "logs").string());
        CheckContPak((std::filesystem::path(exeDir) / "logs").string());
        u32 heapBeforeDatabases = CheckDatabases();
        CheckTables();
        FreeDatabases(heapBeforeDatabases);
        CheckBorgAssets();
        CheckGfxWithAssets();
        CheckScreenshotCompare();   // M25
        CheckEverythingLists();     // the test audit (M18's lists)
        CheckLaunch();              // the test audit's item 6 (the switches' runs)
        CheckModList();   // M4 (last: it sets a fake mod source for a moment)
    }

    double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    Line("");
    Line("%d passed, %d failed (%.1f s)", gPassed, gFailed, secs);
    if (gReport) fclose(gReport);
    printf("\n%d passed, %d failed. Report: %s\n", gPassed, gFailed, reportPath.string().c_str());
    Port_SetCrashHandler(nullptr);
    return gFailed == 0 ? 0 : 1;
}
