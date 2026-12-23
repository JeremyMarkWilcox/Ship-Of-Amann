// PORT (stage L0): the enhancements' table and settings. See include/port/enhance.h.

#include "port/enhance.h"
#include "save/savefiles.h"   // N10: the save's bit stream
#include "port/port_log.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cctype>
#include <chrono>
#include "globals.h"
#include "gameclasses/itemID.h"
#include "gameclasses/potion.h"
#include "data/itemDB.h"
#include "ui/menus/crafting/potion.h"
#include "gameclasses/party.h"
#include "combat/CombatStruct.h"
#include "port/battle_info.h"   // PORT (U103): gPortBarterCost
#include "port/shadow_plate.h"   // (the haggle's note)
#include "ui/font.h"

namespace {

// The table: one row per tracker row (the order is the options page's). Setting 0 is ORIGINAL on every row. A help
// line fits the page's foot (B92: the data check measures it in pixels against the page's 272, CheckHelpLines; a
// line's text is held to 30 characters).
const PortEnhanceDef kRows[PORT_ENH_COUNT] = {
    { "E01", "FIX_POTION_PRICES", "potion-prices", "gAmannEnhPotionPrices", "POTION PRICES", 0, 4,
      { "ORIGINAL", "GENEROUS", "FAIR", "STRICT" },
      { "A BUG: BREWED POTIONS PAY UP TO 8X",   // (as shipped: Restore's ingredients cost 150, it sells for 1250)
        "SELLS FOR 2X ITS INGREDIENTS AT MOST",
        "SELLS FOR WHAT ITS INGREDIENTS COST",
        "NO PROFIT: WHAT ITS INGREDIENTS SELL" } },
    { "B07", "QOL_REVIVE", "revival", "gAmannEnhRevival", "REVIVAL", 0, 2,
      { "ORIGINAL", "AFTER BATTLE" },
      { "AS SHIPPED: THE FALLEN ARE GONE",   // (Party::BringOutYourDead erases them; the revival was cut. B92: was
        // "CUT FROM THE GAME: THE FALLEN ARE GONE", 274 pixels on the page's 272: its last letter cut)
        "THE FALLEN GET UP AFTER WITH 1 HP" } },
    { "Q21", "QOL_ALARON_FALL", "alaron-fall", "gAmannEnhAlaronFall", "IF ALARON FALLS", 0, 2,
      { "ORIGINAL", "FIGHT ON" },
      { "THE BATTLE ENDS: THE GAME IS OVER",
        "THE REST FIGHT ON; HE GETS UP AFTER" } },   // (not in the goblin ambush or a fight with the Shadow)
    { "Q22", "QOL_SAPPHIRE_REVIVE", "sapphire-gem", "gAmannEnhSapphireGem", "SAPPHIRE GEM", 0, 2,
      { "ORIGINAL", "LIFE CRYSTAL" },
      { "AS SHIPPED: A RARE GEM, NOTHING MORE",
        "BREAKS TO SAVE ONE FROM A FATAL BLOW" } },   // (each member once per battle; the gem is used up)
    { "Q23", "QOL_FAST_ENEMY_TURNS", "enemy-turns", "gAmannEnhEnemyTurns", "ENEMY TURNS", 0, 3,
      { "ORIGINAL", "FAST", "FASTER" },
      { "AS SHIPPED: THE ORIGINAL PACE",
        "1.5X: QUICKER, STILL EASY TO FOLLOW",
        "2X: QUICKEST, EASY TO MISS AN ATTACK" } },   // (your choosing, walking and attacks stay as shipped)
    { "Q24", "QOL_SHORT_BATTLE_FADES", "battle-fades", "gAmannEnhBattleFades", "BATTLE FADES", 0, 2,
      { "ORIGINAL", "SHORT" },
      { "BATTLE FADES IN AND OUT AS SHIPPED",
        "BATTLE FADES IN AND OUT 3X FASTER" } },
    { "Q25", "QOL_FAST_CUTSCENES", "cutscene-speed", "gAmannEnhCutsceneSpeed", "CUTSCENE SPEED", 0, 3,
      { "ORIGINAL", "FAST", "FASTER" },
      { "AS SHIPPED: THE ORIGINAL PACE",
        "1.5X: QUICKER, STILL EASY TO FOLLOW",
        "2X: QUICKEST, PANS GO BY FAST" } },   // (only while the menu is hidden: pans, gestures, walks; reading time as shipped)
    { "Q18", "QOL_POINT_OF_NO_RETURN", "no-return", "gAmannEnhNoReturn", "ONE-WAY WARNING", 0, 2,
      { "ORIGINAL", "WARN" },
      { "AS SHIPPED: NO WARNING AT A ONE-WAY",   // (Shamsuk's Tower, the ships to Chaos Island and Cradawgh's Isle)
        "ASKS BEFORE A TRIP YOU CAN'T UNDO" } },
    { "Q13", "QOL_SHOW_DISCOUNT", "price-details", "gAmannEnhPriceDetails", "PRICE DETAILS", 0, 2,
      { "ORIGINAL", "SHOWN" },
      { "AS SHIPPED: THE PRICE ALONE",   // (the Merchant skill's haggle is never shown)
        "VALUE LINE: WHAT YOUR MERCHANT DID" } },
    { "Q14", "QOL_SKILL_DESCRIPTIONS", "skill-details", "gAmannEnhSkillDetails", "SKILL DETAILS", 0, 2,
      { "ORIGINAL", "WITH NUMBERS" },
      { "AS SHIPPED: WHAT A SKILL IS FOR",
        "WHAT EACH SKILL DOES, IN NUMBERS" } },
    { "N4a", "FIX_THIEF_HIT", "thief-hit", "gAmannEnhThiefHit", "THIEF HIT BONUS", 0, 2,
      { "ORIGINAL", "FROM BEHIND" },
      { "A BUG: +10 PER LEVEL FROM ANY SIDE",   // (TheifBackstabMod adds the skill outside the backstab factor)
        "ONLY FROM BEHIND, AS DESCRIBED" } },
    { "N4b", "FIX_RANGER_HARVEST", "ranger-harvest", "gAmannEnhRangerHarvest", "RANGER HARVEST", 0, 2,
      { "ORIGINAL", "SCALED" },
      { "A BUG: THE SKILL CHANGES NOTHING",   // (HarvestSkill is clamped to 1.0, which any Intelligence above 10 reaches)
        "A PLANT GIVES X(1 + SKILL/10)" } },
    { "Q16", "QOL_RESIST_REASON", "spell-details", "gAmannEnhSpellDetails", "SPELL DETAILS", 0, 2,
      { "ORIGINAL", "WITH NUMBERS" },
      { "AS SHIPPED: FAILS OR RESISTS, NO WHY",
        "THE ROLLS BEHIND EACH SPELL MESSAGE" } },
    { "Q06", "QOL_HUD_STAMINA", "battle-info", "gAmannEnhBattleInfo", "BATTLE INFO", 0, 2,
      { "ORIGINAL", "SHOWN" },
      { "AS SHIPPED: STAMINA ONLY IN THE STATS",   // (HP = Endurance + Stamina + level; damage drains Stamina first)
        "STAMINA IN THE BARS, BATTLE COSTS" } },   // (U103/U104: the battle menu's costs; STAMINA COSTS the rest)
    { "Q17", "QOL_MOVE_EDGE", "move-edge", "gAmannEnhMoveEdge", "MOVEMENT EDGE", 0, 3,
      { "ORIGINAL", "DENSE", "RING" },
      { "AS SHIPPED: 6, 16 OR 20 MARKERS",   // (CombatMarkers::SetCount; the ring sits a body's radius outside the real edge)
        "MARKERS ALL THE WAY ROUND",
        "MARKERS AND A LINE AT THE TRUE EDGE" } },
    { "Q34", "QOL_QUEST_GUIDE", "quest-guide", "gAmannEnhQuestGuide", "QUEST GUIDE", 0, 4,   // (V1 NEXT STEP, V2 + COMPASS, V3 + MAPS)
      { "ORIGINAL", "NEXT STEP", "+ COMPASS", "+ MAPS" },
      { "AS SHIPPED: NO GUIDE",
        "NEXT STEP: JOURNAL, D-PAD UP",
        "AND A MARK ON THE COMPASS",
        "AND MARKS ON THE WORLD MAP" } },
    { "Q35", "QOL_GEAR_COMPARE", "gear-compare", "gAmannEnhGearCompare", "GEAR COMPARE", 0, 2,
      { "ORIGINAL", "SHOWN" },
      { "AS SHIPPED: ARMOR AND SHIELDS ONLY",   // (the panel's "Armor Protection" and "Shield Defense" lines)
        "EVERY ITEM AGAINST WHAT IS WORN" } },
    { "Q36", "QOL_CART_TRAVEL", "cart-travel", "gAmannEnhCartTravel", "CART TRAVEL", 0, 2,
      { "ORIGINAL", "ON" },
      { "AS SHIPPED: NO CARTS",
        "A CARTER BY EACH TOWN, FOR GOLD" } },   // (the cells' carts appear at their next load)
    { "Q38", "QOL_BATTLE_TEXT", "battle-text", "gAmannEnhBattleText", "BATTLE TEXT", 0, 3,
      { "ORIGINAL", "DESCRIBED", "WITH NUMBERS" },
      { "AS SHIPPED: AVOIDS / LOSES N HP",   // (the rolls stay as shipped: the line describes them; port/battle_text.h)
        "WHY A BLOW MISSED, WHAT A HIT DID",
        "THE SAME, AND THE ROLL VS THE CHANCE" } },
    { "Q56", "QOL_AIM_INFO", "aim-info", "gAmannEnhAimInfo", "AIM INFO", 0, 3,
      { "ORIGINAL", "NAME", "FULL" },
      { "AS SHIPPED: THE BOX SAYS WHOSE TURN",   // (port/aim_info.h: an area spell lists who it would hit)
        "THE TARGET'S NAME AND HOW HURT",
        "THE SAME, ITS HP AND YOUR CHANCE" } },
    { "Q57", "QOL_TURN_ORDER", "turn-order", "gAmannEnhTurnOrder", "TURN ORDER", 0, 2,
      { "ORIGINAL", "PORTRAITS" },
      { "AS SHIPPED: THE PORTRAITS AT THE SIDES",   // (port/turn_order.h: the game's own order, only shown)
        "THE NEXT TURNS AS PORTRAITS UP TOP" } },
    { "Q94", "QOL_STAMINA_COSTS", "stamina-costs", "gAmannEnhStaminaCosts", "STAMINA COSTS", 0, 2,
      { "ORIGINAL", "SHOWN" },
      { "AS SHIPPED: SKILLS COST STAMINA UNSAID",   // (U104: the skills' descriptions say so whatever this is)
        "SHOPS, LOCKS, TRAPS, HEALS: -N STAMINA" } },
    { "Q08", "QOL_DRAW_DISTANCE", "draw-distance", "gAmannEnhDrawDistance", "DRAW DISTANCE", 0, 3,   // (the GRAPHICS group)
      { "ORIGINAL", "FAR", "FARTHER" },
      { "THE N64'S: TREES APPEAR 20-50 AWAY",   // (scenery median 40 units; fog from ~105 to 180 on a clear day)
        "TREES 2X AS FAR, LAND TO 240",
        "TREES 3X AS FAR, LAND TO 330" } },
};

u8 sLevel[PORT_ENH_COUNT];      // this game's
u8 sTemplate[PORT_ENH_COUNT];   // N10: the new-game choices (the config's)
bool sScripted = false;
void (*sSaver)(const char* cvar, int level) = nullptr;
bool sQuiet = false;                       // Q65: the ALL switch logs one line, not one a row
u8 sMix[2][PORT_ENH_COUNT];                // Q65: the mix the ALL switch left (0: this game's, 1: the new-game choices)
bool sMixKept[2] = { false, false };

// Names match in any case, a '-' or '_' standing for a space (a script's `after-battle` is AFTER BATTLE).
int Fold(char c) { return c == '-' || c == '_' ? ' ' : tolower((unsigned char)c); }
bool SameText(const char* a, const char* b) {
    for (; *a && *b; a++, b++)
        if (Fold(*a) != Fold(*b)) return false;
    return *a == *b;
}

} // namespace

const PortEnhanceDef* Port_EnhanceDef(u8 row) { return row < PORT_ENH_COUNT ? &kRows[row] : nullptr; }

u8 Port_EnhanceLevel(u8 row) { return row < PORT_ENH_COUNT ? sLevel[row] : 0; }
u8 Port_EnhanceTemplateLevel(u8 row) { return row < PORT_ENH_COUNT ? sTemplate[row] : 0; }

// N10: a Graphics row (presentation) has one setting, kept in the config whichever page changes it.
static bool GraphicsRow(u8 row) { return row >= PORT_ENH_FIRST_GRAPHICS; }

void Port_EnhanceSet(u8 row, u8 level, bool newGame) {
    if (row >= PORT_ENH_COUNT) return;
    if (level >= kRows[row].settings) level = 0;   // (a config value past the row's settings: ORIGINAL)
    bool toConfig = newGame || GraphicsRow(row);
    if (toConfig || sScripted) sTemplate[row] = level;   // (a script's `enhance`: both sets, so a new game keeps it)
    if (!newGame || GraphicsRow(row) || sScripted) sLevel[row] = level;
    if (!sQuiet) Port_Log("enhancement %s (%s): %s%s", kRows[row].id, kRows[row].name, kRows[row].settingNames[level],
             toConfig && !sScripted ? (GraphicsRow(row) ? " (saved)" : " (for a new game, saved)") : " (this game)");
    if (toConfig && !sScripted && sSaver) sSaver(kRows[row].cvar, level);
}

void Port_EnhanceStep(u8 row, int dir, bool newGame) {
    if (row >= PORT_ENH_COUNT) return;
    int n = kRows[row].settings;
    u8 from = newGame && !GraphicsRow(row) ? sTemplate[row] : sLevel[row];
    Port_EnhanceSet(row, (u8)(((from + dir) % n + n) % n), newGame);
}

void Port_EnhanceResetAll() {
    for (u8 i = 0; i < PORT_ENH_COUNT; i++) sLevel[i] = sTemplate[i] = 0;
}

void Port_EnhanceLoaded(u8 row, u8 level) {
    if (row >= PORT_ENH_COUNT) return;
    if (level >= kRows[row].settings) level = 0;
    sLevel[row] = sTemplate[row] = level;
}

void Port_EnhanceNewGame() {
    char list[256] = "";
    for (u8 i = 0; i < PORT_ENH_FIRST_GRAPHICS; i++) {
        sLevel[i] = sTemplate[i];
        if (sLevel[i] && strlen(list) < 200) snprintf(list + strlen(list), sizeof list - strlen(list), " %s=%s", kRows[i].name, kRows[i].settingNames[sLevel[i]]);
    }
    sMixKept[0] = false;   // (Q65: the mix the ALL switch kept was the last game's)
    Port_Log("enhancements: new game: from the title's choices:%s", list[0] ? list : " all ORIGINAL");
}

constexpr u32 kSaveBitsCount = 6, kSaveBitsLevel = 3;   // (a row has at most 6 settings)
static_assert(PORT_ENH_MAX_SETTINGS <= (1 << kSaveBitsLevel), "a setting fits 3 bits");
static_assert(PORT_ENH_FIRST_GRAPHICS < (1 << kSaveBitsCount), "the row count fits 6 bits");

void Port_EnhanceSaveBits(SaveFile* sav) {
    SaveParty::SaveBits(sav, PORT_ENH_FIRST_GRAPHICS, kSaveBitsCount);
    for (u8 i = 0; i < PORT_ENH_FIRST_GRAPHICS; i++) SaveParty::SaveBits(sav, sLevel[i], kSaveBitsLevel);
}

void Port_EnhanceLoadBits(SaveFile* sav) {
    u32 count = SaveParty::LoadBits(sav, kSaveBitsCount);
    char list[256] = "";
    for (u32 i = 0; i < count; i++) {
        u32 v = SaveParty::LoadBits(sav, kSaveBitsLevel);
        if (i >= PORT_ENH_FIRST_GRAPHICS) continue;   // (a row a newer build added: skipped)
        sLevel[i] = v < kRows[i].settings ? (u8)v : 0;
        if (sLevel[i] && strlen(list) < 200) snprintf(list + strlen(list), sizeof list - strlen(list), " %s=%s", kRows[i].name, kRows[i].settingNames[sLevel[i]]);
    }
    for (u32 i = count; i < PORT_ENH_FIRST_GRAPHICS; i++) sLevel[i] = sTemplate[i];   // (a row this build added since the save: the new-game choice)
    sMixKept[0] = false;
    Port_Log("enhancements: from the save (%u rows):%s", count, list[0] ? list : " all ORIGINAL");
}

void Port_EnhanceLoadDefaults() {
    for (u8 i = 0; i < PORT_ENH_FIRST_GRAPHICS; i++) sLevel[i] = sTemplate[i];
    sMixKept[0] = false;
    Port_Log("enhancements: a save from before N10 (no settings in it): the title's new-game choices");
}

void Port_EnhanceScripted() {
    sScripted = true;
    Port_EnhanceResetAll();
}
bool Port_EnhanceIsScripted() { return sScripted; }

void Port_EnhanceSetSaver(void (*saver)(const char* cvar, int level)) { sSaver = saver; }

int Port_EnhanceFind(const char* name) {
    for (u8 i = 0; i < PORT_ENH_COUNT; i++)
        if (SameText(name, kRows[i].name) || SameText(name, kRows[i].id) || SameText(name, kRows[i].flag)) return i;
    return -1;
}

int Port_EnhanceParseSetting(u8 row, const char* text) {
    if (row >= PORT_ENH_COUNT) return -1;
    const PortEnhanceDef& d = kRows[row];
    if (SameText(text, "off")) return 0;
    if (SameText(text, "on")) return d.settings == 2 ? 1 : -1;   // (a scale names its setting)
    for (u8 i = 0; i < d.settings; i++)
        if (SameText(text, d.settingNames[i])) return i;
    char* end = nullptr;
    long n = strtol(text, &end, 10);
    if (end != text && *end == 0 && n >= 0 && n < d.settings) return (int)n;
    return -1;
}

const char* Port_EnhanceOptionText(u8 row, bool newGame) {
    static char buf[64];
    if (row >= PORT_ENH_COUNT) return "";
    u8 level = newGame && !GraphicsRow(row) ? sTemplate[row] : sLevel[row];
    snprintf(buf, sizeof buf, "%s: %s", kRows[row].label, kRows[row].settingNames[level]);
    return buf;
}

const char* Port_EnhanceOptionHelp(u8 row, bool fromPause) {
    if (row >= PORT_ENH_COUNT) return "";
    if (fromPause && kRows[row].titleOnly) return "CHANGE THIS ONE FROM THE TITLE SCREEN";
    u8 level = !fromPause && !GraphicsRow(row) ? sTemplate[row] : sLevel[row];
    return kRows[row].help[level];
}

// ---- Q65: the ALL switch ----

static const char* const kAllHints[4] = { "\x83: ALL ORIGINAL", "\x83: ALL ON", "\x83: YOUR CHOICES",
                                          "STARTS AS THE 2001 GAME. \x83: ALL ON" };   // (0x83: the C-up icon; the last on a new game's page)

u8 Port_EnhanceAllOnLevel(u8 row) {
    if (row >= PORT_ENH_COUNT) return 0;
    if (row == PORT_ENH_POTION_PRICES) return 2;   // FAIR (Jeremy: STRICT is for a hard mode, chosen by hand)
    return kRows[row].settings - 1;
}

static bool AllRow(u8 row, bool newGame) { return row < PORT_ENH_FIRST_GRAPHICS && (newGame || !kRows[row].titleOnly); }
static u8 AllShown(u8 row, bool newGame) { return newGame ? sTemplate[row] : sLevel[row]; }

u8 Port_EnhanceAllState(bool newGame) {
    bool original = true, on = true;
    for (u8 i = 0; i < PORT_ENH_FIRST_GRAPHICS; i++) {
        if (!AllRow(i, newGame)) continue;
        u8 l = AllShown(i, newGame);
        if (l != 0) original = false;
        if (l != Port_EnhanceAllOnLevel(i)) on = false;
    }
    return original ? PORT_ENH_ALL_ORIGINAL : on ? PORT_ENH_ALL_ON : PORT_ENH_ALL_MIX;
}

void Port_EnhanceAllNext(bool newGame) {
    int k = newGame ? 1 : 0;
    u8 state = Port_EnhanceAllState(newGame);
    if (state == PORT_ENH_ALL_MIX) {
        for (u8 i = 0; i < PORT_ENH_FIRST_GRAPHICS; i++) sMix[k][i] = AllShown(i, newGame);
        sMixKept[k] = true;
    }
    sQuiet = true;
    for (u8 i = 0; i < PORT_ENH_FIRST_GRAPHICS; i++) {
        if (!AllRow(i, newGame)) continue;
        u8 to = state == PORT_ENH_ALL_MIX ? 0
              : state == PORT_ENH_ALL_ORIGINAL ? Port_EnhanceAllOnLevel(i)
              : sMixKept[k] ? sMix[k][i] : 0;
        Port_EnhanceSet(i, to, newGame);
    }
    sQuiet = false;
    char list[800] = "";
    for (u8 i = 0; i < PORT_ENH_FIRST_GRAPHICS; i++) {
        u8 l = AllShown(i, newGame);
        if (l && strlen(list) < 740) snprintf(list + strlen(list), sizeof list - strlen(list), " %s=%s", kRows[i].name, kRows[i].settingNames[l]);
    }
    static const char* const kNames[3] = { "your choices", "all ORIGINAL", "all ON" };
    Port_Log("enhancements: ALL (%s): %s:%s", newGame ? "the new-game choices" : "this game",
             kNames[Port_EnhanceAllState(newGame)], list[0] ? list : " every row ORIGINAL");
}

const char* Port_EnhanceAllHint(bool newGame) {
    switch (Port_EnhanceAllState(newGame)) {
        case PORT_ENH_ALL_ORIGINAL: return newGame ? kAllHints[3] : kAllHints[1];   // (a new game: says what ORIGINAL means)
        case PORT_ENH_ALL_ON: return sMixKept[newGame ? 1 : 0] ? kAllHints[2] : kAllHints[0];
        default: return kAllHints[0];
    }
}

const char* Port_EnhanceAllHintText(int i) { return i >= 0 && i < 4 ? kAllHints[i] : nullptr; }

// ---- E01: potion prices ----

u32 Port_EnhanceIngredientCost(u8 potion) {
    potionRecipie* r = get_potion_recipie(potion);
    if (!r || !gItemDBp || !gItemDBp->Gear) return 0;
    const u8 counts[3] = { r->spice, r->herb, r->gemstone };
    const u8 kinds[3] = { ItemInd_Spice, ItemInd_Herb, ItemInd_Gemstone };
    u32 cost = 0;
    for (int k = 0; k < 3; k++) {
        if (!counts[k]) continue;
        u16 index = search_item_array(itemID_array[kinds[k]]);
        if (index >= gItemDBp->total) return 0;   // (not found: leave the price alone)
        cost += counts[k] * gItemDBp->Gear[index].price;
    }
    return cost;
}

u32 Port_EnhancePotionSellBase(u16 item, u32 price, u8 level) {
    if (level == 0 || ITEMIDTYPE(item) != DB_POTION) return price;
    u32 cost = Port_EnhanceIngredientCost((u8)(item & 0xFF));
    if (cost == 0) return price;
    // the shop pays half the base (less the barter): the base capped at 4x, 2x or 1x the ingredients' list price
    // sells for at most 2x, 1x or 0.5x of it
    u32 cap = level == 1 ? cost * 4 : level == 2 ? cost * 2 : cost;
    return price < cap ? price : cap;
}

// ---- L7 state (used by the battle end below too) ----

namespace {
bool sBattleReturn = false;
int sHalfCarry = 0;   // (1.5x: the half frame owed to the next frame)
int sCutsceneCarry = 0;   // (the same for CUTSCENE SPEED)
std::chrono::steady_clock::time_point sMark;
bool sMarked = false;
} // namespace

// ---- Q22: the Sapphire Gem as a life crystal ----

namespace {
ItemID sSaved[MAXPARTY];   // the members a gem saved in this battle
u8 sSavedCount = 0;
char sGemText[96];
} // namespace

bool Port_EnhanceLifeCrystal(CharSheet* chara) {
    if (!Port_Enhanced(PORT_ENH_SAPPHIRE_GEM) || !chara || !PARTY || !PARTY->Inventory) return false;
    if (gGlobals.gameStateA != GameStateA_Combat || !gCombatP) return false;   // (in a battle only)
    bool member = false;
    for (u32 i = 0; i < MAXPARTY; i++)
        if (PARTY->Members[i] == chara) member = true;
    if (!member) return false;
    for (u8 i = 0; i < sSavedCount; i++)
        if (sSaved[i] == chara->ID) return false;   // (once per battle each)
    if (!PARTY->Inventory->HasItem(Item_Sapphire)) return false;
    PARTY->Inventory->TakeItem(Item_Sapphire, 1);
    if (sSavedCount < MAXPARTY) sSaved[sSavedCount++] = chara->ID;
    Entity::addHP(chara, 1);
    snprintf(sGemText, sizeof sGemText, "The Sapphire Gem shatters: %s stands!", chara->name);
    copy_string_to_combat_textbox(gCombatP, sGemText, 0);
    Port_Log("life crystal: a Sapphire Gem saves %s (%u HP)", chara->name, Entity::getHPCurrent(chara));
    return true;
}

void Port_EnhanceBattleEnded() {
    sSavedCount = 0;
    sBattleReturn = true;   // (L7: the map's fade-in that follows)
}

// ---- L7: combat speed ----

int Port_EnhanceCombatTimeHalves(u8 state, bool aiTurn) {
    // the fades: 31 the battle fading in, 12 the victory fading out (the game over, 13, stays as shipped)
    if (state == 31 || state == 12) return Port_Enhanced(PORT_ENH_BATTLE_FADES) ? 6 : 2;
    u8 level = Port_EnhanceLevel(PORT_ENH_ENEMY_TURNS);
    if (level == 0) return 2;
    int scale = level == 1 ? 3 : 4;   // (FAST 1.5x, FASTER 2x; L7 first had 2x and 3x: Jeremy, 3x "might as well auto decide")
    // the waits anyone's turn ends with: 4 the hit animations, 24 and 26 the pause before the next turn
    if (state == 4 || state == 24 || state == 26) return scale;
    // a computer-controlled fighter's whole turn: 8 deciding, 5-7 walking and turning, 2-3 attacking, 19 ending
    if (aiTurn && ((state >= 2 && state <= 8) || state == 19)) return scale;
    return 2;
}

int Port_EnhanceCutsceneDelta(int delta, bool locked) {
    u8 level = Port_EnhanceLevel(PORT_ENH_CUTSCENE_SPEED);
    if (level == 0 || !locked) {   // (as shipped: nothing owed)
        sCutsceneCarry = 0;
        return delta;
    }
    int total = delta * (level == 1 ? 3 : 4) + sCutsceneCarry;   // (in half frames)
    sCutsceneCarry = total & 1;
    return total >> 1;
}

int Port_EnhanceCombatDelta(int delta, u8 state, bool aiTurn) {
    int halves = Port_EnhanceCombatTimeHalves(state, aiTurn);
    if (halves == 2) {   // (as shipped: nothing owed)
        sHalfCarry = 0;
        return delta;
    }
    int total = delta * halves + sHalfCarry;   // (in half frames)
    sHalfCarry = total & 1;
    return total >> 1;
}

float Port_EnhanceBattleFadeSpeed(float shipped) {
    return Port_Enhanced(PORT_ENH_BATTLE_FADES) ? shipped * 3.0f : shipped;
}

bool Port_EnhanceTakeBattleReturn() {
    bool r = sBattleReturn;
    sBattleReturn = false;
    return r;
}

void Port_BattleTimeMark(const char* what) {
    auto now = std::chrono::steady_clock::now();
    if (sMarked && strcmp(what, "encounter") != 0)
        Port_Log("battle: %s after %.0f ms", what, std::chrono::duration<double, std::milli>(now - sMark).count());
    else Port_Log("battle: %s", what);
    sMark = now;
    sMarked = true;
}

// ---- Q13 (N3): the shop's value line ----
bool gPortBarterTired = false;
extern float gBarterFloat;
const char* Port_PriceDetailsNote(bool selling) {
    static char text[48];
    text[0] = ' '; text[1] = 0;
    float b = gBarterFloat;
    // PORT (U104): STAMINA COSTS SHOWN: what the haggle cost the best Merchant as the shop opened ("-12 Stamina"), or
    // what it would have ("Too tired: needs 12 Stamina"), with PRICE DETAILS or without it
    // (Jeremy, 2026-12-14: the Stamina part moved to a note at the top of the screen: Port_HaggleNoteSet)
    bool stamina = false;
    if (!Port_Enhanced(PORT_ENH_PRICE_DETAILS)) {
        if (stamina) {
            if (gPortBarterTired) snprintf(text, sizeof text, "Too tired: needs %d Stamina", gPortBarterCost);
            else snprintf(text, sizeof text, "Haggled: -%d Stamina", gPortBarterCost);
        }
    } else {
        int pct = (int)(b * 100.0f + (b < 0 ? -0.5f : 0.5f));   // the factor in whole percent
        if (pct == 0 && !gPortBarterTired && !stamina) return text;
        // the price's change from the haggle: buying it moves with the factor (the party's Merchant: minus), selling
        // against it (the party's Merchant: plus, over the usual half)
        int shown = selling ? -pct : pct;
        if (gPortBarterTired) {
            if (stamina) snprintf(text, sizeof text, "Too tired: needs %d Stamina", gPortBarterCost);
            else snprintf(text, sizeof text, "Too tired to haggle");
        } else {
            if (pct == 0) snprintf(text, sizeof text, "Haggled");
            else snprintf(text, sizeof text, "%s %+d percent", pct < 0 ? "Merchant" : "Shop", shown);
            if (stamina) {
                size_t n = strlen(text);
                snprintf(text + n, sizeof text - n, pct == 0 ? ": -%d Stamina" : ", -%d Stamina", gPortBarterCost);
            }
        }
    }
    if (text[0] == ' ') return text;
    static char last[48];
    if (strcmp(last, text) != 0) {   // (once per line shown: the scripts' log)
        snprintf(last, sizeof last, "%s", text);
        Port_Log("price details: \"%s\" (%s, factor %.2f)", text, selling ? "selling" : "buying", b);
    }
    return text;
}

// ---- (Jeremy, 2026-12-14) the haggle's note at the top of the screen ----
namespace {
char sHaggleNote[64];
int sHaggleFrames = 0;   // frames still to show (the last 30 fade out)
bool sHaggleShown = false;   // drawn over the shop yet
}

void Port_HaggleNoteSet(const char* who, int cost, bool tired) {
    if (!Port_Enhanced(PORT_ENH_STAMINA_COSTS) || cost <= 0) return;
    if (tired) snprintf(sHaggleNote, sizeof sHaggleNote, "Too tired to haggle: needs %d Stamina", cost);
    else snprintf(sHaggleNote, sizeof sHaggleNote, "%s haggled: -%d Stamina", who ? who : "The party", cost);
    sHaggleFrames = 180;
    sHaggleShown = false;
    Port_Log("haggle note: \"%s\"", sHaggleNote);
}

Gfx* Port_HaggleNoteDraw(Gfx* g) {
    if (sHaggleFrames <= 0) return g;
    if (gGlobals.gameStateA != GameStateA_7) {   // (not yet open: wait; the shop closed: the note goes with it)
        if (sHaggleShown) sHaggleFrames = 0;
        return g;
    }
    sHaggleShown = true;
    if (!font_pointer) return g;
    u8 alpha = sHaggleFrames < 30 ? (u8)(sHaggleFrames * 255 / 30) : 255;
    sHaggleFrames--;
    const float scale = 0.8f;
    int w = Font::GetWidthScaled(font_pointer, sHaggleNote, scale);
    int x0 = 160 - w / 2 - 6, y0 = 6, x1 = 160 + w / 2 + 6, y1 = y0 + 14;
    g = Port_ShadowPlate(g, x0, y0, x1, y1, (u8)(alpha * 220 / 255));
    font_pointer->col.R = 240;
    font_pointer->col.G = 240;
    font_pointer->col.B = 240;
    font_pointer->col.A = alpha;
    Font::PrintMain(font_pointer, &g, sHaggleNote, x0 + 6, y0 + 4, 0, 320, 0, 0, 320, 240, scale, scale);
    return g;
}
