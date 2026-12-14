// PORT (stage L0): the enhancements, the tracker's `enhanced` rows as settings a player picks (Jeremy, 2026-10-27).
// One table (src/port/enhance.cpp): each row the tracker's ID, its flag name, a script name, a CVar and its settings,
// the first always ORIGINAL ("as the game shipped", the default). A row with two settings is a plain toggle; one with
// more is a scale (E01's potion prices: ORIGINAL, GENEROUS, FAIR, STRICT). The game's code asks Port_EnhanceLevel(row)
// (0 ORIGINAL) or Port_Enhanced(row) (not ORIGINAL), so a change sits behind one `if`.
// The settings: the options page's ENHANCEMENTS group (one line a row, Left/Right/A step through its settings, saved
// at once through the saver, port/main.cpp); the F2 window; scripts `enhance <name> <setting>` and
// `expect enhance <name> <setting>`. A script starts with every row ORIGINAL and never saves (the player's settings
// can't change a script's result). The settings are not kept in the save: a save made with a row on loads with it off.
#pragma once

#include "typedefs.h"

enum PortEnhance : u8 {
    PORT_ENH_POTION_PRICES,   // E01: a potion sells for at most a multiple of its ingredients' list price
    PORT_ENH_REVIVAL,         // B07: a member who fell gets up after the battle with 1 HP (Party::BringOutYourDead)
    PORT_ENH_ALARON_FALL,     // Q21: Alaron's fall doesn't end the battle while others stand (CombatTurn::NextTurn)
    PORT_ENH_SAPPHIRE_GEM,    // Q22: a Sapphire Gem in the pack saves a member from a fatal blow (Entity::DamageToLevel)
    PORT_ENH_ENEMY_TURNS,     // Q23 (L7): computer-controlled turns and the waits between turns at x1.5 / x2 (Combat_GameState)
    PORT_ENH_BATTLE_FADES,    // Q24 (L7): the fades into and out of a battle at x3
    PORT_ENH_CUTSCENE_SPEED,  // Q25 (L8): a conversation's locked moments (pans, gestures, walks) at x1.5 / x2 (Dialog_GameState)
    PORT_ENH_NO_RETURN,       // Q18 (N2): a question before a trip that can't be undone (port/no_return.h, teleporter_func)
    PORT_ENH_PRICE_DETAILS,   // Q13 (N3): the shop's value line says what the Merchant skill did (WidgetBarter::UpdateGoldText)
    PORT_ENH_SKILL_DETAILS,   // Q14 (N4): the skills' descriptions with the numbers (port/skill_details.h, WidgetItemDetail)
    PORT_ENH_THIEF_HIT,       // N4: the Thief's +10 to hit per level only from behind, as described (TheifBackstabMod)
    PORT_ENH_RANGER_HARVEST,  // N4: a plant gives its amount x (1 + Ranger / 10) (Party::HarvestSkill; as shipped the skill changed nothing)
    PORT_ENH_SPELL_DETAILS,   // Q16 (N5): the battle's spell messages with the rolls' numbers (port/spell_details.h, CombatEntity.cpp)
    PORT_ENH_BATTLE_INFO,     // Q06 (N6): stamina as a slice of the health bars, spell costs in the battle's spell menu and the spell panel (port/battle_info.h)
    PORT_ENH_MOVE_EDGE,       // Q17 (N8): the ring of movement markers all the way round, and a line at the true edge (port/move_edge.h, CombatMarkers)
    PORT_ENH_QUEST_GUIDE,     // Q34 (V1): what to do next, from the story's flags (port/guide.h): the journal, a line on the map
    PORT_ENH_GEAR_COMPARE,    // Q35: the item panel compares with what the member wears, and says who can equip it (port/gear_compare.h)
    PORT_ENH_CART_TRAVEL,     // Q36 (U33): a carter by each town reached drives the party to another for gold (port/cart_travel.h)
    PORT_ENH_BATTLE_TEXT,     // Q38 (U36): an attack's second line says why it missed or what the hit did (port/battle_text.h)
    PORT_ENH_AIM_INFO,        // Q56 (U48): while aiming, the box names the target, how hurt, its HP and the chance (port/aim_info.h)
    PORT_ENH_TURN_ORDER,      // Q57 (U51, U76): the coming turns as portraits along the top (port/turn_order.h)
    PORT_ENH_STAMINA_COSTS,   // Q94 (U104): "-N Stamina" by shops, locks, traps, the Healer menu, armour crafting (port/battle_info.h)
    // Rows from here on are shown in the options' GRAPHICS group, not ENHANCEMENTS (presentation, not rules):
    // OptionsConfig.cpp lists each by hand; PORT_ENH_FIRST_GRAPHICS is the ENHANCEMENTS group's count.
    PORT_ENH_DRAW_DISTANCE,   // Q08 (N1): scenery reach, the far plane and the cells drawn outside the 3 x 3 (port/draw_distance.h)
    PORT_ENH_COUNT,
    PORT_ENH_FIRST_GRAPHICS = PORT_ENH_DRAW_DISTANCE
};

#define PORT_ENH_MAX_SETTINGS 6

struct PortEnhanceDef {
    const char* id;          // the tracker's row (E01)
    const char* flag;        // the tracker's flag name (FIX_POTION_PRICES)
    const char* name;        // the script name (potion-prices)
    const char* cvar;        // gAmannEnh<Name>: 0 ORIGINAL (the default) .. settings - 1
    const char* label;       // the options line's label (POTION PRICES)
    u8 titleOnly;            // changed only from the title screen (a row that can't change mid-game)
    u8 settings;             // how many (2: a toggle)
    const char* settingNames[PORT_ENH_MAX_SETTINGS];   // [0] ORIGINAL
    const char* help[PORT_ENH_MAX_SETTINGS];           // the options page's help line for each setting
};

// N10 (Q20): EACH GAME KEEPS ITS OWN SETTINGS (Jeremy: two play styles must never overwrite each other). Two sets:
//  - THIS GAME (Port_EnhanceLevel: what the game's code asks): the running game's rows, written into every save
//    (QuestData::Save, layout version 2: Port_EnhanceSaveBits) and read back when a save loads
//    (Port_EnhanceLoadBits; a save from before N10 takes the new-game choices once: Port_EnhanceLoadDefaults).
//    The pause menu's ENHANCEMENTS group changes these, and only these.
//  - A NEW GAME (Port_EnhanceTemplateLevel): the choices the title's "FOR THIS GAME" page (after the hero's name)
//    shows and changes, kept in the config (the CVars) so they're offered again next time; a new game starts from
//    them (Port_EnhanceNewGame). Nothing a running game does writes back to them.
// The Graphics rows (from PORT_ENH_FIRST_GRAPHICS) are presentation: one set, in the config, not in the save.

const PortEnhanceDef* Port_EnhanceDef(u8 row);   // NULL past the end
u8 Port_EnhanceLevel(u8 row);                    // 0 ORIGINAL (this game)
u8 Port_EnhanceTemplateLevel(u8 row);            // the new-game choice (N10)
inline bool Port_Enhanced(u8 row) { return Port_EnhanceLevel(row) != 0; }
// Set a row's setting (clamped). `newGame` (N10): the new-game choice, saved through the saver (the title's page);
// else this game's, for this run (the pause menu: the save carries it; a script, a tool).
void Port_EnhanceSet(u8 row, u8 level, bool newGame);
void Port_EnhanceStep(u8 row, int dir, bool newGame);   // the next (+1) or the one before (-1), wrapping round
void Port_EnhanceResetAll();                         // every row ORIGINAL, both sets, not saved
// N10: the program's start: a row's setting from the config (both sets, nothing saved).
void Port_EnhanceLoaded(u8 row, u8 level);
// N10: a new game starts: this game's rows from the new-game choices (a script's `enhance` sets both sets, so its lines hold).
void Port_EnhanceNewGame();
// N10: the save's rows (the ENHANCEMENTS group): a count, then 3 bits each.
struct SaveFile;
void Port_EnhanceSaveBits(SaveFile* sav);
void Port_EnhanceLoadBits(SaveFile* sav);
void Port_EnhanceLoadDefaults();                     // a save from before N10: the new-game choices
// Scripts: no saving from now on (the options page's steps included), every row ORIGINAL; the config isn't read.
void Port_EnhanceScripted();
bool Port_EnhanceIsScripted();
// The program's start: a row's setting from the config (ignored in a script), and the saver for the options page.
void Port_EnhanceSetSaver(void (*saver)(const char* cvar, int level));
// A row by its script name, ID or flag name (any case); -1 if none.
int Port_EnhanceFind(const char* name);
// A setting of a row by name (any case; `-` for a space: after-battle), number, `off` (ORIGINAL) or `on` (a two-setting row's second); -1 if none.
int Port_EnhanceParseSetting(u8 row, const char* text);
// The options line: "POTION PRICES: FAIR" (N10: `newGame`: the new-game choice, else this game's); its help for the
// setting shown (from the pause menu, a title-only row says so).
const char* Port_EnhanceOptionText(u8 row, bool newGame);
const char* Port_EnhanceOptionHelp(u8 row, bool fromPause);
// Q65 (U52, Jeremy 2026-11-26): the enhancement pages' ALL switch (C-UP on BATTLE, RULES and HELPERS, or a click on its
// line): every game rule at once, round three ways: your own mix -> all ORIGINAL -> all ON (each row's last setting;
// POTION PRICES at FAIR, Jeremy: "the new setting should be FAIR", STRICT is a hard mode to pick by hand) -> your mix
// back (kept when the first press left it; none kept: ORIGINAL). The Graphics rows stay; from the pause menu a
// title-only row stays. `newGame`: the new-game choices (saved, as a row's step is), else this game's. One log line.
enum Port_EnhanceAll : u8 { PORT_ENH_ALL_MIX, PORT_ENH_ALL_ORIGINAL, PORT_ENH_ALL_ON };
u8 Port_EnhanceAllState(bool newGame);
u8 Port_EnhanceAllOnLevel(u8 row);                    // a row's setting in ALL ON
void Port_EnhanceAllNext(bool newGame);
const char* Port_EnhanceAllHint(bool newGame);        // what the next press does: "<C-up icon>: ALL ON"
const char* Port_EnhanceAllHintText(int i);           // the hints, 0-3 (the data check measures them); NULL past

// E01 (PORT_ENH_POTION_PRICES): the list price a potion is sold from (WidgetInvShop::GetGoldPrice halves it, less the
// barter). ORIGINAL: `price`. Else capped by its recipe's ingredients' list price (spice, herb, gemstone from the gear
// table): GENEROUS sells for at most twice that, FAIR for at most that, STRICT for at most half (what the ingredients
// themselves sell for). A potion without a recipe, or not a potion: `price`.
u32 Port_EnhancePotionSellBase(u16 item, u32 price, u8 level);
// Q13 (PORT_ENH_PRICE_DETAILS, N3): the line under the shop's "Value: N": what the haggle did, from the barter factor
// (gBarterFloat: the shop sells at list x (1 + b), buys at list x (1 - b) / 2). "Merchant -10 percent" when the
// party's Merchant won the haggle and is buying ("Merchant +10 percent" selling: over the usual half), "Shop +15
// percent" when the shopkeeper did ("Shop -15 percent" selling), "Too tired to haggle" when the best Merchant lacked
// the Stamina (15 - skill). " " at an even trade or with the row ORIGINAL. (The game's font has no % glyph, and the
// value line's room ends at the panel's edge: hence words, on a line of their own, at most 20 characters.)
const char* Port_PriceDetailsNote(bool selling);
// (Jeremy, 2026-12-14) STAMINA COSTS SHOWN: what a shop's haggle cost, at the top of the screen for a few seconds as
// the shop opens ("Rheda haggled: -14 Stamina"), not in the value line. Set by Party::Barter; drawn once a frame by
// the widget handler (port/mouse_menu.cpp), only while the shop is open.
void Port_HaggleNoteSet(const char* who, int cost, bool tired);
Gfx* Port_HaggleNoteDraw(Gfx* g);
extern bool gPortBarterTired;   // Party::Barter: the best Merchant couldn't pay the Stamina (the shop's full markup)
u32 Port_EnhanceIngredientCost(u8 potion);   // its recipe's ingredients at list price; 0 if it has no recipe

// Q22 (PORT_ENH_SAPPHIRE_GEM, LIFE CRYSTAL): at a fatal blow in a battle (Entity::DamageToLevel, after Cheat Death),
// a party member not yet saved in this battle, with a Sapphire Gem in the pack: the gem is used up, the member stays
// up with 1 HP and the combat box says so. Each member once per battle (Jeremy: one gem each, used up when it saves).
// True if it saved them.
struct CharSheet;
bool Port_EnhanceLifeCrystal(CharSheet* chara);
void Port_EnhanceBattleEnded();   // the battle's "saved" marks cleared (clear_combat_func)

// L7 (PORT_ENH_ENEMY_TURNS, PORT_ENH_BATTLE_FADES): how many frames of the game's time a combat frame counts for. The
// game measures time in elapsed frames (delta; the N64 often ran with 2-3), so walks, animations, timers and fades all
// run faster with a larger delta while every frame is still drawn. `state` is the combat state, `aiTurn` whether the
// fighter acting is computer-controlled (enemies, charmed monsters). The scale in half steps: 2 (as shipped) with every
// row ORIGINAL, 3 (x1.5) / 4 (x2) with ENEMY TURNS, 6 (x3) for SHORT fades.
int Port_EnhanceCombatTimeHalves(u8 state, bool aiTurn);
// The combat frame's delta scaled by that; a half frame left over (x1.5) is carried to the next frame, so the game
// still counts whole frames and none are lost.
int Port_EnhanceCombatDelta(int delta, u8 state, bool aiTurn);
// The trek's fade speed into a battle and back to the map after one (1/30 as shipped; x3 with BATTLE FADES).
float Port_EnhanceBattleFadeSpeed(float shipped);
bool Port_EnhanceTakeBattleReturn();   // true once after a battle ended (the map's fade-in that follows)
// L8 (CUTSCENE SPEED): a conversation frame's delta, scaled (x1.5 / x2, a spare half frame carried) while `locked`:
// the menu is hidden for a script camera, a gesture's timer or actors moving (what A can't skip). As shipped otherwise.
int Port_EnhanceCutsceneDelta(int delta, bool locked);
// L7: timing marks for the port's log ("battle: <what> after N ms"), so a Windows run shows where a battle's time goes.
void Port_BattleTimeMark(const char* what);
