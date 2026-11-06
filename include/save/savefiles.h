// Save files: the bit stream and the party save format.
// Code: src/save/SaveParty.cpp, src/save/SaveFile.cpp

#pragma once

#include "typedefs.h"
#include "lib/stringN64.h"
#include "gameclasses/itemID.h"
#include "engine/mathN64.h"

// Cursor for reading/writing the save data bit by bit (src/save/SaveFile.cpp).
struct SaveFile {
    u8* dat; // the save data buffer
    u32 pos; // position of the next bit, counted in bits
};

// Game types used by the save/load functions below (defined in their own headers).
class PotionEffect; struct CharSheet; struct Temp_enchant; struct StatMod;
class ItemInstance; class CharExp; struct CharStats_s; class SpellBook;

// The save system. A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct SaveParty {
    // Bit stream (src/save/SaveFile.cpp)
    static SaveFile* Init(SaveFile* sav, u8* dat);
    static void SaveBits(SaveFile* sav, u32 dat, u32 bits);
    static u32 LoadBits(SaveFile* sav, u32 bits);
    static void Advance(SaveFile* sav, u32 bits);
    static u32 RShift(u32 x, u32 shift);
    static u32 GetBit(u8* buffer, u32 pos);
    static void WriteData(u8* buffer, u32 pos, u32 bit);
    static void GetData(u32* value, u32 shift, int bit);

    // Save and load game objects (the ROM's saveParty file)
    static void SavePotionEffect(SaveFile *sav,PotionEffect *pot);
    static u8 LoadPotionEffect(SaveFile *sav,CharSheet *chara);
    static void SaveSpellEffect(SaveFile *sav,Temp_enchant* ench);
    static Temp_enchant* LoadSpellEffect(SaveFile* sav);
    static void SaveStatMod(SaveFile* sav,StatMod* mod);
    static StatMod* LoadStatMod(SaveFile* sav);
    static void SaveItem(SaveFile* sav, ItemInstance* item);
    static void LoadItem(SaveFile* sav, ItemInstance* item);
    static void SaveCharEXP(SaveFile* sav, CharExp* exp);
    static void LoadCharEXP(SaveFile* sav, CharExp* exp);
    static void SaveCharStats(SaveFile *sav,CharSheet *chara);
    static void LoadCharStats(SaveFile *sav,CharStats_s* chara);
    static void SaveSpell(SaveFile *sav,SpellBook *spellbook,u8 school);
    static void LoadSpell(SaveFile *sav,SpellBook *spellbook,u8 school);
    static void SaveSpellsFromSchool(SaveFile *sav,SpellBook *spellbook,u8 school);
    static void LoadSpellsFromSchool(SaveFile *sav,SpellBook *spellbook,u8 school);
    static void SaveInGameTime(SaveFile *sav);
    static void LoadInGameTime(SaveFile *sav);
    static void SaveGold(SaveFile *sav);
    static u32 LoadGold(SaveFile *sav);
    static void SaveTimer(SaveFile *sav,u32 t);
    static s32 LoadTimer(SaveFile *sav);
    static void SaveAlaron(SaveFile *sav,CharSheet *alaron);
    static void LoadAlaron(SaveFile *sav,CharSheet *alaron);
    static void SaveCharSheet(SaveFile *sav,CharSheet *chara);
    static CharSheet* LoadCharSheet(SaveFile *sav);
    static void SaveCharSheetEffects(SaveFile *sav,CharSheet *chara);
    static CharSheet * LoadCharSheetEffects(SaveFile *sav);
    static void LoadShield(SaveFile *sav,CharSheet *chara);
    static void LoadWeapon(SaveFile *sav,CharSheet *chara);
    static void LoadArmor(SaveFile *sav,CharSheet *chara);
    static void LoadGear(SaveFile *sav,CharSheet *chara);
};
void Port_LoadSheetEffects(SaveFile* sav, CharSheet* chara);   // PORT (U13): LoadCharSheetEffects' effects part
// PORT (U29, SV-02): SaveCharSheetEffects with the sheet from `sheet` (the bench copy, as the ROM) and the effects from
// `live` (the party member: the copy has none); the gear's own effects (no end) are left out (the gear rebuilds them)
void Port_SaveSheetEffects(SaveFile* sav, CharSheet* sheet, CharSheet* live);

struct SavePartyHeader {
    int time;
    ItemID party[4];
    char name[20];
};

struct mapFloatDat {
    vec3f playerVec3;
    vec2f playerVec2;
    vec3f cameraVec3;
    s16 MapShort1; // (the ROM reads these three with lh)
    s16 MapShort2;
    s16 mapDatA;
    s16 mapDatB; //-1: none
    u16 mapDatC;
    u16 unk0x2a;
};

struct SaveDatStruct {
    SavePartyHeader headerDat;
    u8 unk0x20[0x20];
    mapFloatDat mapDat;
    u8 unk0x6c[20];
    u8 flags[640]; 
    u8 screenshot[4096];
    u8 minimap[64];
    u8 gameState[1984];
    u8 voxelChart[256]; /* last 4 bytes for checksum */
};

struct SaveDatPointers {
    SaveDatStruct *datStart;
    SavePartyHeader *savePartyHead;
    mapFloatDat *mapdata;
    u8 *EventFlags;
    u8 *gamestate;
    void *screenshot;
    u8 *minimap;
    u8 *voxelChart;
};

//to save space, only the max changed bits are saved/load into the file
//example: since base skill levels max at 10, you only need to save 4 of the 8 bits.

#define SaveBits_Bool 1 //1 bit's all you need.
#define SaveBits_Nibble 4 //save half a byte
#define SaveBits_Byte 8 //save entire byte
#define SaveBits_Halfword 16 //save entire half
#define SaveBits_Word 32 //save entire word
#define SaveBits_Float 32 //save entire word of float

#define SaveBits_ItemID 13
#define SaveBits_SpellCharge 5
#define SaveBits_StatMod 10
#define SaveBits_Timer 12

#define SaveBits_ItemInstance (SaveBits_ItemID+SaveBits_SpellCharge+SaveBits_StatMod)

#define SaveBits_PotionID SaveBits_Nibble
#define SaveBits_PotionPower SaveBits_Nibble
#define SaveBits_PotionTimer (SaveBits_PotionID+SaveBits_PotionPower+SaveBits_Timer)
#define SaveBits_PotionEffects (SaveBits_PotionTimer*POTION_FXMAX)

#define SaveBits_SpellLV SaveBits_Nibble
#define SaveBits_SpellIndex 6
#define SaveBits_SpellVarA 5
#define SaveBits_SpellVarB SaveBits_Bool
#define SaveBits_SpellEffect (SaveBits_SpellLV+SaveBits_SpellIndex+SaveBits_SpellVarA+SaveBits_SpellVarB+SaveBits_Timer)
#define SaveBits_SpellSkip SaveBits_SpellEffect-SaveBits_SpellLV
#define SaveBits_SpellEffects (SaveBits_SpellEffect*MAGIC_FXMAX)
#define Save_SchoolMax 13
#define SaveBits_SpellSchools (SaveBits_SpellLV*(Save_SchoolMax+10))

#define SaveBits_Experience 24
#define SaveBits_CharExp SaveBits_Experience*2

#define SaveBits_SkillLV SaveBits_Nibble
#define SaveBits_CharSkills (SaveBits_SkillLV*(SKILLCOUNT+6))

#define SaveBits_StatStam SaveBits_Byte
#define SaveBits_StatEndLV 6
// PORT (K1, B01): 5 in the N64's layout, 6 in ours (a stat above 31 wrapped); follows the save's version byte
// (include/port/save_layout.h), so the sizes below that include it follow too.
u32 Port_SaveBitsStatOther();
#define SaveBits_StatOther (Port_SaveBitsStatOther())
#define SaveBits_CharStats (SaveBits_StatStam+(SaveBits_StatEndLV*2)+(SaveBits_StatOther)*4)*2

#define SaveBits_AlaronNameMagic (SaveBits_Byte*20)+(SaveBits_SpellSchools*3)

#define SaveBits_CharSheet SaveBits_Byte+SaveBits_CharExp+SaveBits_CharStats+SaveBits_ItemInstance\
                +(SaveBits_ItemInstance*2)+(SaveBits_ItemInstance*12)+SaveBits_SpellSchools+SaveBits_CharSkills
#define SaveBits_CharSheetEffects (SaveBits_SpellEffects+SaveBits_PotionEffects+SaveBits_CharSheet)
