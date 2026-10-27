// Character stats (strength, dexterity...).
// Code: src/gameclasses/Stats.cpp

#pragma once

#include "gameclasses/itemID.h"
#include "save/savefiles.h"

enum StatEnum {
    STAT_INT,
    STAT_WIL,
    STAT_DEX,
    STAT_END,
    STAT_STR,
    STAT_STAM,
    STAT_LV,
	STAT_TOTAL,
    STAT_NONE=255
};

#define STATCOUNT STAT_TOTAL
struct CharStats_s { /* Stat Arrays of Party Members */
    u8 Base[STATCOUNT]; /* init'd or purchased stat points */
    s8 health[STATCOUNT];
    u8 magicMod[STATCOUNT]; /* added/subbed by magic */
    s8 Modded[STATCOUNT]; /* modded by equipment, spells, ect. (s8: the ROM reads it with lb) */
};
//TODO(?): combine into class
// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct CharStats {
    static void Init(CharStats_s *stats, ItemID id);
    static void Save(CharStats_s *stats, SaveFile *save);
    static void Load(CharStats_s *stats, SaveFile *save);
    static void Copy(CharStats_s* to, CharStats_s* from);
    static void AddBase(CharStats_s* stats, u8 type, u32 mod);  // u32: the ROM compares the sum unsigned
    static void addModdedHealth(CharStats_s* stats, u8 type, s32 mod); // s32: callers pass the amount without narrowing it
    static void AddModdedMagic(CharStats_s* stats, u8 type, s32 mod);  // s32 (also below): the amount is used unnarrowed
    static void SubModdedMagic(CharStats_s* stats, u8 type, s32 mod);
    static void AddModded(CharStats_s* stats, u8 type, s32 mod);
    static void SubModded(CharStats_s* stats, u8 type, s32 mod);
    static s32 getBase(CharStats_s* stats, u8 type);
    static s32 getTrained(CharStats_s* stats, u8 type);   // PORT (K6, E07): the trained value alone (no spell or potion buff), capped
    static s32 getModded(CharStats_s* stats, u8 type);
    static s32 GetTraningPrice(CharStats_s* stats, u8 type);
    static u8 isStatCapped(CharStats_s* stats, u8 type);
    static s32 GetBase2(CharStats_s* stats, u8 type);
    static s32 getBaseModDiff(CharStats_s* stats, u8 type);
    static s32 capStatMax(CharStats_s* stats, u8 type, s32 value, s32 *caps);
    static u8 someStatCheck(CharStats_s* stats, u8 type);
};

extern char** Stat_labels;
extern s32 base_stat_cap[STATCOUNT];
extern s32 modded_stat_cap[STATCOUNT];
extern s32 stat_multiplier[STATCOUNT]; //by (stat+1)^2*stat_multiplier