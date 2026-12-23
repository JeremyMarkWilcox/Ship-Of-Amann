// PORT: test tools (stage T): debug-only switches the keys, the F2 panel and scripts set; never in the options menu.
// Code: src/port/tools.cpp. Each tool's own code lives where it acts (the main loop, the draw, the audio output, the
// game's input); this is the shared state.
#pragma once

#include <string>
#include "typedefs.h"

// The developer's keys (Jeremy, 2026-12-22: a player needs none but F11, the report; and F12, the screenshot): F2 the panel, F4 a
// story step recorded, F5 turbo, F6 skip, F7 / Shift+F7 the battle won / lost, F9 / F10 quick save / load (port/debug_window.cpp).
// On in a debug build; in a release build with --dev or a developer's lead-in (port/launch.h: Port_LaunchDevKeys). Scripts use
// no keys.
void Port_ToolsSetDevKeys(bool on);
bool Port_ToolsDevKeys();

// T1 Turbo: game retraces per drawn frame (1 normal; F5 held: 4; `turbo <n>`). The main loop runs that many
// retraces, the draw skips all but the last (port/gfx_draw.cpp), the audio output drops its samples meanwhile
// (src/port/audio_out.cpp), so the game runs n times as fast, silently.
void Port_ToolsSetTurbo(int retracesPerFrame);
int Port_ToolsTurbo();

// T2 Skip: while on (F6 held; `skip on|off`), presses are fed to port 1 every few reads as the game's state asks:
// Start in a cinematic, A in a dialogue and in the after-battle screens, so the game's own paths run through
// them. Called with the pad each controller read (src/engine/Controller.cpp), after a script's pad.
void Port_ToolsSetSkip(bool on);
bool Port_ToolsSkip();
void Port_ToolsSkipPad(u16* buttons);

// T3 Win / lose the battle (F7 / Shift+F7 in combat; `win-battle`, `lose-battle`): every fighter of the other side
// dies through the game's own death (CombatEntity::Death: the counts, the crossbones, the loot and experience), the
// waiting reinforcements are given up, and a Z press ends the turn so the game's own ending runs (the victory text,
// the results, the loot). Asked for from the keys; done at the next controller read, in combat only.
void Port_ToolsRequestBattle(bool win);
// Q21: a party member falls in the battle as from a blow (`fall <member>`): the game's finishing blow, its death
// (CombatEntity::Death: the counts, the death flags) and the death on the field (Combat_ActorDeath: the figure gone,
// crossbones); then one Z ends the turn being taken. At the next controller read, in a battle only.
void Port_ToolsRequestFall(int member);
void Port_ToolsBattleTick(u16* buttons);   // (Controller.cpp, after the skip tool)

// T4 Warp (F2: map, cell, position; `warp <map> <cellX> <cellY> [<x> <z>]`): the player is teleported the way a
// loaded game places him (set_teleport_obj_loadgame: the map loaded, the player at (x, z) of the cell, snapped to
// the ground), with the screen's fade. Verification only: the walk's story flags are skipped. Only while walking.
// (K11c: cell -1 -1: the region's first) (E5: y, when given, the height to look for the ground from: the player keeps
// his own height otherwise, and a spot whose ground is far above or below it isn't found)
constexpr float kPortWarpNoY = -1e30f;
void Port_ToolsRequestWarp(int map, int cellX, int cellY, float x, float z, float y = kPortWarpNoY);
void Port_ToolsWarpTick();                 // (Controller.cpp)
bool Port_ToolsWarpPending();              // a warp asked for and not yet done (the autosave waits)
// The current map's cells (its table, gLoadedMapIndecies: 21 x 29, from 1): does the cell exist? (The panel's grid;
// a warp on the current map to a missing cell is refused: the game crashes on one.)
bool Port_ToolsCellExists(int cellX, int cellY);

// T6 Flags and party (F2; `flag <n|name> on|off`, `recruit <name>`, `stat <member> <stat> <n>`): the event flags
// read and set (getEventFlag / setEventFlag; the named ones from Flagindecies.h, src/port/flag_names.inc); the party
// listed with each member's stats; a recruit added through Party::AddMember; a member's base stat set (no cap: the
// bug pass wants values the game's caps forbid, B01). Changes are done at once (the panel runs between retraces).
int Port_ToolsFlagCount();                 // the named flags
int Port_ToolsFlagNumber(int i);
const char* Port_ToolsFlagName(int i);
int Port_ToolsFlagFind(const char* name);  // -1 if unknown (a number parses as itself)
bool Port_ToolsFlagGet(int flag);
void Port_ToolsFlagSet(int flag, bool on);   // a computed flag (5001 up) is set through the flags its rule reads (the dialogue tour)
// K11c (B24) `dismiss <name>`: the member leaves as a dialogue sends one away (Party::removeAliveMemberByID).
bool Port_ToolsDismiss(const char* name);
int Port_ToolsRecruitCount();              // the recruitable characters
const char* Port_ToolsRecruitName(int i);
bool Port_ToolsRecruit(const char* name);  // added to the party (false: unknown, no room, in it already (K11f), or no game)
int Port_ToolsPartyCount();               // the party's slots (MAXPARTY)
int Port_ToolsPartySize();
// K11j: the party's gold (`expect gold <n>`; -1: no game), and `gold <n>` sets it (B22: wrapped values).
int Port_ToolsGold();
// N3: `skill <member 0-3> <skill 0-11 | name> <n>`: the member's skill (base and modded) set to n (0-15).
bool Port_ToolsPartySetSkill(int member, int skill, int value);
int Port_ToolsSkillByName(const char* name);   // -1 if none (Alchemist, Diplomat, Healer, Loremaster, Mechanic, Merchant, Ranger, Stealth, Thief, Troubadour, Warrior, Wizard)
bool Port_ToolsPartyTeachSpell(int member, int spellIndex, int level);   // N5: `spell <member> <0-58> <level>`: into the spell book (the SpellInd order)
const char* Port_ToolsCombatText();   // N5: `expect text <words>`: the battle text box's text ("" when there is none)
const char* Port_ToolsPopupText();    // the test audit (B62): `expect popup-text <words>`: the walking message popup's
                                      // text (a trap's damage, a lock, a sign; "" when none is shown)
// N5: `roll <n>` / `roll off`: while set, every die the game rolls (RollD, Globals.cpp) shows n (a die with fewer sides
// shows its highest), so a script can ask for a failed cast, a resisted spell or a weakened one by name.
void Port_ToolsForceRoll(int value);   // 0: off
int Port_ToolsForcedRoll();
int Port_ToolsRegion();   // N2: `expect region <n>` (mapDatA; -1 no game)
int Port_ToolsSenseAuraOpen();   // U12: `aura` for wait-until / press-until / expect (1 open, 0 not, -1 no battle)
int Port_ToolsCell();     // N2: `expect cell <x * 100 + y>` (-1 no game)
bool Port_ToolsSetGold(u32 gold);                // K11f: its members (`expect party <n>`; 0: no game)
const char* Port_ToolsPartyName(int member);
int Port_ToolsPartyStat(int member, int stat, bool base);   // stat: STAT_INT.. STAT_LV (0..6); base, or modded
bool Port_ToolsPartySetStat(int member, int stat, int value);
const char* Port_ToolsStatName(int stat);
// B07: a member's hit points (`expect hp <member> <n>`; -1: no such member) and `hp <member> <n>` sets them: down
// through the game's damage (Level points, then Stamina, then Endurance; 0 is a fall, Cheat Death still saves), up
// through its healing. Clamped to the member's maximum.
int Port_ToolsPartyHP(int member);
int Port_ToolsPartyEffects(int member);   // (U108) `expect active-effects`: potions and spells running on a member (-1: none)
bool Port_ToolsPartySetHP(int member, int hp);
// Q22: items in the party's pack: `give <hex item> [<n>]` adds n (default 1), `expect item <hex item> <n>` checks the
// count (every slot of the pack; 0 when none; -1 no game).
bool Port_ToolsGive(u16 item, int count);
// U28 (the save tour): member drinks a potion from the pack on the map, through the pause menu's own call
// (Entity::UsePotion: the effect, the pack's count); false where the game refuses (its reason logged) or none is held.
bool Port_ToolsDrink(int member, u16 potion);
int Port_ToolsItemCount(u16 item);
// K10b (B17): equipped items. `equip <member> <hex item>` puts the pack's first one on as the party menu does
// (Party::GetEquipError: the item kind's function, with its own charges); `unequip <member> <hex item>` takes it off
// into the pack as the menu does (Party::Remove*From: its charges kept); `charges <member> <hex item> <n>` sets the
// worn one's spell charges; `expect charges <member> <hex item> <n>` checks them (-1: not worn, or no spell).
bool Port_ToolsEquip(int member, u16 item);
bool Port_ToolsUnequip(int member, u16 item);
bool Port_ToolsSetCharges(int member, u16 item, int charges);
int Port_ToolsCharges(int member, u16 item);
// E05: `doors <n>`: the voxel chart (the short memory of used map objects: taken piles and plants, beaten packs, held
// for a number of door trips) counted down as n trips through doors would (TeleportPlayer); in the save too.
bool Port_ToolsDoors(int trips);

// T7 Start an encounter (F2; `encounter <name> [<name>...]`, up to 12): a battle here and now with those enemies
// (the entities of itemIDList.h: GiantRat, Wolf, Goblin, Skeleton...), set up as a camp ambush is (the encounter
// record filled, the terrain of the spot, then the trek's combat state), so the game's own battle runs: flee allowed,
// no map object behind it, no guaranteed loot. Only while walking. Asked for; done at the next controller read.
int Port_ToolsEntityCount();               // the entities by name
const char* Port_ToolsEntityName(int i);
int Port_ToolsEntityFind(const char* name);   // the EntInd index, -1 if unknown
void Port_ToolsRequestEncounter(const int* entIndices, int count);
void Port_ToolsEncounterTick();            // (Controller.cpp)

// The battle tour (sweep 4; script only). `fight <object>`: the battle of the cell's battle party (a monster party
// without a dialogue, shown, its wanderer on the map), started as its touch does when it chases the player (its won
// flag, size roll, battlefield and loot). `camp-ambush <terrain 0-26> <tier 0-9>`: a camp ambush from that entry of the
// ROM's table (load_camp_ambush's steps; tiers 5-9 the game never reads, R31). Both only while walking, not under a
// popup; they log the enemies chosen. `turns <n>`: in a battle, Z for every player-controlled turn for n rounds, so
// the enemies act (with `god on` the party stands); `wait-until turns 0` waits for it. In a battle `where` lists the
// battlefield and each fighter's square on the grid ("OFF THE GRID", "SHARES CELLS WITH").
bool Port_ToolsFight(int object);
// `dialogue <n> [<line>]`: conversation n started where the player stands (dialoug_func with the cell's dialogue object
// for it when there is one: its reference point and map, as the game starts it; else the current map), moved
// to <line> by the game's own step when given (the battle tour's step C: a conversation's battle lines). Only while
// walking, not under a popup.
bool Port_ToolsDialogue(int borg13, int line);
bool Port_ToolsDialogueAt(int borg13, int object, int line = -1);   // the dialogue tour: `dialogue <n> at <object>` (a dialogue object or a talking NPC of the cell); the shop tour: `line <line>` moves there (as `dialogue <n> <line>`)
// The dialogue tour (sweep 5; script only). Condition `answers`: the options the conversation's current answer node
// shows (0 at a line, -1 no conversation). `answer <k>`: picks option k (0 the first) as the player does (D-pad down or up
// until the box's list highlights it, then A; a node whose options are the speaker's own lines shows its text first and the
// list after A, which is pressed too) once the node shows; `wait-until answer 0` waits for the press (-1: refused: fewer
// options, no node in 30 s, no list in 40 presses). The log names the line picked.
int Port_ToolsDialogueAnswers();
int Port_ToolsDialogueHighlight();   // (M20) the option under the highlight at an answer node shown (-1: none shown)
int Port_ToolsDialogueBox();   // condition `box`: the text box is up (the step D shots wait for it)
bool Port_ToolsRequestAnswer(int k);
int Port_ToolsAnswerState();   // 1 pending, 0 picked (or none asked), -1 the last one failed
// (the shop and trainer tour)
int Port_ToolsShopLines();      // condition `shop`: -1 not in a shop; else the lines the shop sells
int Port_ToolsMenuPick();       // (U46b) condition `menu-pick`: the shop's line k (the pack's 100 + k), the lesson's; -1
int Port_ToolsMenuFresh();      // (U46b) condition `menu-fresh`: 1 the value / cost lines show the highlighted line, 0 stale
int Port_ToolsMenuList();       // (U46c) condition `menu-list`: the party page's list shown (0 the first); -1 elsewhere
int Port_ToolsCalendarChoice(); // (U46d) condition `calendar`: CAMP 0, HUNT 1, JOURNAL 2; -1 no pause menu
int Port_ToolsMember();         // (U46c) condition `member`: the party page's member (0-3); -1 elsewhere
int Port_ToolsSkillSection();   // (U102) condition `skill-section`: the member's skills' section (0 ALL, 1 COMBAT, 2 OTHER); -1
int Port_ToolsSellSection();   // (U101) condition `sell-section`: a shop's party list's tab (members, then the pack); -1
int Port_ToolsShopSection();   // (U100) condition `shop-section`: a shop's list's section (0 ALL .. 3 ITEMS); -1 without tabs
int Port_ToolsInvSection();   // (U98d) condition `inv-section`: the inventory's section shown (0 ALL .. 4 KEY); -1 without tabs
int Port_ToolsWeapon();         // (U46c) condition `weapon`: the party page's member's weapon's ID (0 none); -1 elsewhere
int Port_ToolsTrainerLines();   // condition `trainer`: -1 not at a trainer; else the lines of the list shown
void Port_ToolsShopLog();       // `shop-log`: every line of both lists with the game's own price
void Port_ToolsTrainerLog();    // `trainer-log`: every lesson of both lists with its XP and gold price
bool Port_ToolsRequestMenuJob(int kind, int line);   // `buy` 1, `sell` 2, `train spells` 3, `train skills` 4: drives the real menu with button presses (line < 0: `sell item`, -id)
int Port_ToolsMenuJobState();   // condition `menujob`: 1 pending, 0 done (or none asked), -1 failed
bool Port_ToolsCampAmbush(int terrain, int tier);
bool Port_ToolsRequestTurns(int rounds);
int Port_ToolsTurnsLeft();
// The spell and item tour (sweep 7; script only). `cast <spell 0-58> [<target>]`: on the next player-controlled turn
// the fighter casts that spell of its book as the skills menu starts it (StartCasting: its own rolls, effect, visuals
// and text), aimed at <target>: a fighter's number (as `where` lists them), `self`, or for an area spell `<x> <z>`
// (the marker's spot, within the spell's range), else the game's own choice (as A at once). `use <item> [<target>]`:
// a potion of the pack (hex id 10xx) drunk, a flask (1000-1003) thrown, a worn item's spell charge (a wand, an
// amulet...) used, or `hands` / `herbs` (the Healer's entries), the same way. Refused as the menus refuse (the spell
// not in the book or without its ingredient, the potion of no use now, no charges). `wait-until action 0` waits for
// the action to end (its turn moved on); -1: the last one failed. A spell or worn item of another member: the turn is
// passed with Z until that member's comes.
bool Port_ToolsRequestCast(int spell, int target, bool atPoint, float px, float pz);
bool Port_ToolsRequestUse(int item, int target, bool atPoint, float px, float pz);   // item: a hex id, -2 Lay On Hands, -3 Heal With Herbs
int Port_ToolsActionState();   // 2 waiting or aiming, 1 acting, 0 done or none, -1 the last one failed
// `walk <fighter>|<x> <z>`: on the fighter's turn the stick is pushed toward the spot (as the player walks: inside the
// turn's circle of moveRange) until it is reached or the fighter stops getting closer; then it is still choosing
// (`action` 0), so a `cast` can follow (a short-range spell on a fighter 5 away).
bool Port_ToolsRequestWalk(int target, bool atPoint, float px, float pz);
void Port_ToolsBattleStick(s8* stickX, s8* stickY);   // (Controller.cpp, after Port_ToolsBattleTick)

// T5 Quick save / load and the save library: the game's save record (what the pak menu writes, QuestData::
// InitSaveFile) kept as a file `saves/library/<name>.sav` next to the exe, and loaded back the way the pause menu's
// Load Game does (QuestData::LoadFromMemPak, then the trek's reload state). F9 saves "quick", F10 loads it; the F2
// panel saves and loads by name; `save-as <name>`, `load <name>`. Only while walking on a map. Asked for from the
// keys, done at the next controller read.
void Port_ToolsSetSaveFolder(const char* folder);
void Port_ToolsRequestSave(const char* name);
// M23 (F11's report, port/report.h): can a save be made at this moment (walking on a map, no conversation)? And a
// save asked for as above whose file is also copied to `copyTo` once written (the report's folder).
bool Port_ToolsCanSave();
void Port_ToolsRequestSaveCopy(const char* name, const char* copyTo);
// The set event flags as text, a line each: `flag <n> <name>` (computed ones `computed <n> <name>`); "" before a game.
std::string Port_ToolsSetFlagsText();
void Port_ToolsRequestLoad(const char* name);
void Port_ToolsSaveTick();                 // (Controller.cpp)
int Port_ToolsSaveCount();                 // the library's files, for the panel (read once per call: cheap enough)
const char* Port_ToolsSaveName(int i);

// T8 The game's own cheats (F2; `cheat <name>`): the words the name entry takes (src/game/CheatCodes.cpp), run
// without typing them: balloon (big heads), bigw (big weapons), flea (tiny, jumping player: A jumps), slashing and
// darkside (the hidden weapons' flags), crawdaddy / fatboy / tweety (the player's model; again: back to Alaron),
// version (the version box and the position display), and, as the cheater and bingo words give but repeatable and
// without the pause menu they need: exp [n] (experience for every member, 500000) and gold [n] (100000).
int Port_ToolsCheatCount();
const char* Port_ToolsCheatName(int i);
bool Port_ToolsCheat(const char* name, int amount);   // amount: exp / gold (0: the cheat's); false: unknown, or no game

// T9 God mode (F2; `god on|off`): the party takes no damage (Entity::DamageToLevel and DecreaseHP return for a
// party member; src/gameclasses/Entity.cpp). Instant deaths (DoubleTap / Death called directly) are not covered.
void Port_ToolsSetGod(bool on);
bool Port_ToolsGod();
bool Port_ToolsGodProtects(const void* charSheet);   // (Entity.cpp): on, and the sheet is a party member's

// The cell tour's switch (script only: `battles on|off`, on by default): off, the map's monster parties neither
// notice nor chase the player (Wander.cpp) and touching one starts no battle (monsterpary_func,
// ObjectJumpTables.cpp); a party with a dialogue still talks, and a dialogue's own battle (command 45) still runs.
void Port_ToolsSetNoBattles(bool off);
bool Port_ToolsNoBattles();

// T10 Time of day and weather (F2; `time <hour>[:<minute>]`, `weather clear|fog|rain|snow [<scale>]`): the world's
// clock set through its calendar (World::SetTimeFromCalendar: the part of the day, the sky, the time flags, and the
// game's own weather roll when the part changes), and the weather set as the game sets it (World::SetWithWeatherTemp,
// with the wind byte: rain and snow storm, fog fogs); the game rolls new weather at the next part of the day.
bool Port_ToolsSetTime(int hour, int minute);
bool Port_ToolsSetWeather(int kind, float scale);   // kind: 0 clear, 1 fog, 2 rain, 3 snow; scale: precipitation or fog 0..1 (<0: the usual)
const char* Port_ToolsWeatherName(int kind);
bool Port_ToolsWorldStatus(int* hour, int* minute, int* weatherKind);   // false: no world

// T11 Noclip (F2; `noclip on|off`): the player's collision sphere ignores the map's walls and keeps its height
// (src/world/Actor.cpp: CSPHERE_NoVoxels while the sphere moves, the height put back). He walks through walls and
// into hills; the ground's voxels are not touched, so their triggers (teleporters, cameras, dialogues) don't fire.
void Port_ToolsSetNoclip(bool on);
// K11a (B23) `place <x> <y> <z>`: the player put at (x, y, z) of the current cell as it is (no ground snap, the
// velocity stopped): to save in a spot the game would never let him reach. `where`: log the map, cell, position,
// velocity and whether he stands on something. Only while walking.
void Port_ToolsPlace(float x, float y, float z);
void Port_ToolsWhere(const char* why);
// K11b: is the player standing (not falling, above y -50)? `expect-standing` in scripts.
bool Port_ToolsStanding();
// K11f (B25) `expect npc <entity> on|off` (hex ID, 024D Sholeh): is a talking NPC of that character shown in the player's
// cell (the game's own check)? 1 shown, 0 there but hidden, -1 none. `where` lists them.
int Port_ToolsNpc(int entity);
// K11f: the line of the conversation shown now (its number in the dialogue file; -1: none). `line` in scripts' waits.
int Port_ToolsDialogueLine();
// The stage a conversation plays on: the reference point its shots, walks and people count from (0 the map's first one; -1: none).
// `stage` in scripts' waits (B143).
int Port_ToolsDialogueStage();
// U19 (the story tour): what holds the map's game paused, as the game's isPaused() sees it: 0 nothing (also off the
// map: a battle, a scene), 1 a text popup (TrekTextPopup: "A new journal entry has been added.", a lock's or a secret
// door's message; A or B closes it), 2 another popup widget, 3 a conversation's menu, 4 a debug menu; -1 no game.
// While it isn't 0 the pad doesn't reach the player and walk-in objects wait. `popup` in scripts' waits; `where` names
// it; `talk` and `use` refuse under it; `walk-to` fails at once; U20: `warp` and `place` refuse under it.
int Port_ToolsTrekPopup();
const char* Port_ToolsTrekPopupName(int popup);
// K11j `talk <hex entity>`: start the conversation with that talking NPC in the cell, as A next to it does (from anywhere).
bool Port_ToolsTalk(int entity);
// K11k `use <object>`: use map object <object> of the player's cell as A beside it does (open a chest), from anywhere.
bool Port_ToolsUse(int object);
bool Port_ToolsNoclip();
