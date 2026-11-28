// Q57 (U51, the art audit; from Eternal Chaos's T4d): TURN ORDER (ORIGINAL / PORTRAITS). U76 (Jeremy 2026-11-28: "make
// turns scroll with the icons of the heros and enemies across the top ... the text is just ugly"): the coming turns as
// the fighters' portraits along the top, the one acting now leftmost (a little bigger), each with the side portraits'
// health bar (and stamina, a darker blue) at its right (U76c), on its side's ragged plate, blue or red (U76d), centred along the top with half a portrait between them (U76b). When a turn
// ends the row slides left. A round's turns, at least 5, at most what fits across the window: past the round's
// last turn the next round's order, drawn ahead (U76e: Turn.cpp keeps it and uses it when that round starts), then
// last turn the round's order repeats (so a fighter's second turn shows), though the game draws the next round's order
// at random when it starts. With it on the game's own portraits at the sides (and their health bars) are hidden; the
// fallen are left out. The order is the game's own (CombatTurn's): the row only shows it.
// Code: src/port/turn_order.cpp; called from Combat_Render (src/combat/GameCombat.cpp) after the battle's HUD;
// combatgui_render (src/combat/ui/Gui.cpp) asks Port_TurnOrderHidesSides.
#pragma once
#include "typedefs.h"
#include <vector>

Gfx* Port_TurnOrderDraw(Gfx* g);
bool Port_TurnOrderHidesSides();   // TURN ORDER is on: the side portraits and their bars are not drawn
// The row's fighters (combat entity indexes): order[current..count) whose `standing` is true, then the round's
// order from its start again until there are at least `atLeast` (stops if no one in the round stands). The data check
// tests it.
// (U76e) then the next round's order (`next`, if kept) and that again, until `atLeast`.
void Port_TurnOrderList(const u8* order, int count, int current, const bool* standing, int atLeast, std::vector<u8>* out,
                        const std::vector<u8>* next = nullptr);
// (U76e) The next round's order, drawn when a round's is (CombatTurn::Init, Turn.cpp), for the round whose oddness is
// `oddRound`; taken (and forgotten) when that round starts. Reset at a battle's start (Encounter.cpp).
void Port_TurnOrderSetNext(const std::vector<u8>& order, u32 oddRound);
bool Port_TurnOrderTakeNext(std::vector<u8>* order, u32 oddRound);
void Port_TurnOrderReset();
