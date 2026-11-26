// Q57 (U51, the art audit; from Eternal Chaos's T4d): TURN ORDER (ORIGINAL / SHOWN). The round's coming turns drawn as
// name tags along the top of the battle screen, from the fighter acting now (highlighted) to the round's last turn;
// the party's names in blue, the enemies' in orange; the fallen left out. The order is the game's own (CombatTurn's,
// drawn at the round's start): the strip only shows it. A text stand-in for a portrait strip (Jeremy's art, later).
// Code: src/port/turn_order.cpp; called from Combat_Render (src/combat/GameCombat.cpp) after the battle's HUD.
#pragma once
#include "typedefs.h"

Gfx* Port_TurnOrderDraw(Gfx* g);
