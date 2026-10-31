// PORT (stage L0): the enhancements' table and settings. See include/port/enhance.h.

#include "port/enhance.h"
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

namespace {

// The table: one row per tracker row (the order is the options page's). Setting 0 is ORIGINAL on every row. A help
// line fits the page's foot (the data check holds it to 38 characters; a line's text to 30).
const PortEnhanceDef kRows[PORT_ENH_COUNT] = {
    { "E01", "FIX_POTION_PRICES", "potion-prices", "gAmannEnhPotionPrices", "POTION PRICES", 0, 4,
      { "ORIGINAL", "GENEROUS", "FAIR", "STRICT" },
      { "A BUG: BREWED POTIONS PAY UP TO 8X",   // (as shipped: Restore's ingredients cost 150, it sells for 1250)
        "SELLS FOR 2X ITS INGREDIENTS AT MOST",
        "SELLS FOR WHAT ITS INGREDIENTS COST",
        "NO PROFIT: WHAT ITS INGREDIENTS SELL" } },
    { "B07", "QOL_REVIVE", "revival", "gAmannEnhRevival", "REVIVAL", 0, 2,
      { "ORIGINAL", "AFTER BATTLE" },
      { "CUT FROM THE GAME: THE FALLEN ARE GONE",   // (Party::BringOutYourDead erases them; the revival was cut)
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
        "STAMINA IN THE BARS, SPELL COSTS" } },
    { "Q17", "QOL_MOVE_EDGE", "move-edge", "gAmannEnhMoveEdge", "MOVEMENT EDGE", 0, 3,
      { "ORIGINAL", "DENSE", "RING" },
      { "AS SHIPPED: 6, 16 OR 20 MARKERS",   // (CombatMarkers::SetCount; the ring sits a body's radius outside the real edge)
        "MARKERS ALL THE WAY ROUND",
        "MARKERS AND A LINE AT THE TRUE EDGE" } },
    { "Q08", "QOL_DRAW_DISTANCE", "draw-distance", "gAmannEnhDrawDistance", "DRAW DISTANCE", 0, 3,   // (the GRAPHICS group)
      { "ORIGINAL", "FAR", "FARTHER" },
      { "THE N64'S: TREES APPEAR 20-50 AWAY",   // (scenery median 40 units; fog from ~105 to 180 on a clear day)
        "TREES 2X AS FAR, LAND TO 240",
        "TREES 3X AS FAR, LAND TO 330" } },
};

u8 sLevel[PORT_ENH_COUNT];
bool sScripted = false;
void (*sSaver)(const char* cvar, int level) = nullptr;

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

void Port_EnhanceSet(u8 row, u8 level, bool save) {
    if (row >= PORT_ENH_COUNT) return;
    if (level >= kRows[row].settings) level = 0;   // (a config value past the row's settings: ORIGINAL)
    sLevel[row] = level;
    Port_Log("enhancement %s (%s): %s%s", kRows[row].id, kRows[row].name, kRows[row].settingNames[level],
             save && !sScripted ? " (saved)" : "");
    if (save && !sScripted && sSaver) sSaver(kRows[row].cvar, level);
}

void Port_EnhanceStep(u8 row, int dir, bool save) {
    if (row >= PORT_ENH_COUNT) return;
    int n = kRows[row].settings;
    Port_EnhanceSet(row, (u8)(((sLevel[row] + dir) % n + n) % n), save);
}

void Port_EnhanceResetAll() {
    for (u8 i = 0; i < PORT_ENH_COUNT; i++) sLevel[i] = 0;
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

const char* Port_EnhanceOptionText(u8 row) {
    static char buf[64];
    if (row >= PORT_ENH_COUNT) return "";
    snprintf(buf, sizeof buf, "%s: %s", kRows[row].label, kRows[row].settingNames[sLevel[row]]);
    return buf;
}

const char* Port_EnhanceOptionHelp(u8 row, bool fromPause) {
    if (row >= PORT_ENH_COUNT) return "";
    if (fromPause && kRows[row].titleOnly) return "CHANGE THIS ONE FROM THE TITLE SCREEN";
    return kRows[row].help[sLevel[row]];
}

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
    if (!Port_Enhanced(PORT_ENH_PRICE_DETAILS)) return text;
    float b = gBarterFloat;
    int pct = (int)(b * 100.0f + (b < 0 ? -0.5f : 0.5f));   // the factor in whole percent
    if (pct == 0 && !gPortBarterTired) return text;
    // the price's change from the haggle: buying it moves with the factor (the party's Merchant: minus), selling
    // against it (the party's Merchant: plus, over the usual half)
    int shown = selling ? -pct : pct;
    if (gPortBarterTired) snprintf(text, sizeof text, "Too tired to haggle");
    else snprintf(text, sizeof text, "%s %+d percent", pct < 0 ? "Merchant" : "Shop", shown);
    static char last[48];
    if (strcmp(last, text) != 0) {   // (once per line shown: the scripts' log)
        snprintf(last, sizeof last, "%s", text);
        Port_Log("price details: \"%s\" (%s, factor %.2f)", text, selling ? "selling" : "buying", b);
    }
    return text;
}
