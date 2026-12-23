// PORT (stage U34, Q37): HUNT, a second way to make camp. Code: src/port/hunt.cpp.
//
// The calendar page (pause menu) has CAMP and JOURNAL; HUNT stands under CAMP, JOURNAL a line lower (the game's font:
// the ROM has no HUNT picture; Up / Down: CAMP, HUNT, JOURNAL). CAMP is as shipped. HUNT goes looking for a fight (Jeremy, 2026-11-06: "you are looking for a fight and
// not at a disadvantage"):
//   - where the party can camp at all (camp_float_array above 0: never in towns or dungeons), and once the game's camp
//     ambushes have begun (flag 5004, two companions chosen at Gwernia); else a message says why;
//   - always a battle, from the camp ambush table (ROM CampEncounters, 27 terrains x 10 tiers of two enemy entries):
//     the terrain's row and the level band as an ambush (the party's average level above 5, 10, 15, 20: tier 0-4),
//     then at random that tier or its twin 5 further on, a second set the game never reads (the same levels: tier 5
//     the Bat and Rat filler as tier 0, 6-9 as 1-4 with other monsters; read from the ROM 2026-11-06). No band past level 20 (as shipped);
//   - met as a normal battle, not an ambush, and the party can flee. (U106, Jeremy 2026-12-08: "not guaranteed but
//     using the roll ... a nice bonus for farming") The best Ranger who can pay 5 - Ranger Stamina (at least 1) rolls
//     the ambush's check (Intelligence x 3 + Ranger x 10 against 1d100): on success, paid, the party has crept up on
//     them: the enemies start facing away, as a monster party caught from behind on the map (collisionByte 0); else
//     face to face (1). The battle's first line says so: "Brenna leads the party in unseen." (with STAMINA COSTS:
//     "(-2 Stamina)");
//   - won: the camp goes on as one without an ambush (Party::CampAmbushCheck's rest, then the camp scene: the full
//     heal and 8 hours); fled or lost: no rest.
// CAMP is untouched, so a player who never picks HUNT plays the game as shipped; there is no setting (Jeremy).
// Nothing is saved.
#pragma once
#include "typedefs.h"
#include <cstddef>

class BaseWidget;
class WidgetCalendar;

// WidgetCalendar::Init: add the HUNT label under CAMP (and move JOURNAL down). Port_HuntLabel: it (null when no calendar page was made).
void Port_HuntAddLabel(WidgetCalendar* page, BaseWidget* campLabel, BaseWidget* journalLabel);
BaseWidget* Port_HuntLabel();
// campMenuController: A on HUNT. True: camp as a hunt (the page closes as for CAMP); false: refused (a message).
bool Port_HuntChoose();
// campMenuController: A on CAMP (a plain camp).
void Port_HuntChooseCamp();
// checking_camping_safety: a chosen hunt starts its battle (true), or a won hunt's rest is due (Port_HuntRest).
bool Port_HuntStart();
bool Port_HuntTakeRest();
// CombatStateFunc_12 (the victory) and the battle's end (GameCombat.cpp, after Port_EnhanceBattleEnded).
void Port_HuntVictory();
void Port_HuntBattleEnded();
// GameTrek, walking: a won hunt's rest starts (true: the camp state was set).
bool Port_HuntRestDue();
// (U106) A turn's first message (combat_start_turn_, "X begins action" in `text`): a hunt's Ranger line put before it,
// on the battle's first turn.
void Port_HuntOpeningText(char* text, size_t size);
// PORT FIX (2026-12-22): the camp ambush table's row for a terrain, for CAMP's ambushes too (load_camp_ambush). The table has 27
// rows, but the land where the desert begins (terrain 27: Overworld (14, 25), (15, 24) to (15, 26), (16, 24), (16, 25), on the
// way to Ugarit) can be camped in, with an ambush up to one night in five: the game read past the table's end, a battle against
// nobody, and stopped (HUNT there every time). It takes the desert's row (terrain 3, whose battlefields it already has).
u32 Port_CampTableRow(u32 terrain);
// For the data check and tests: the tier a hunt at average level `level` takes, with `twin` (the second set).
int Port_HuntTier(u32 level, bool twin);
