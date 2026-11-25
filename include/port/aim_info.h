// Q56 (U48, the art audit's pick 5): AIM INFO. While the player chooses whom an attack or a one-target spell is for
// (combat states 9, 10, 18), the battle's text box names the fighter under the cursor and how hurt it is; FULL adds
// its hit points and, for a weapon or a flask, the chance to hit (the same calculation the attack then rolls against:
// AttackCalc1, CalculateAttackAccuracy, PotionAccuracy, which only read the fighters and the terrain). While an area
// spell is aimed (state 11) the box lists who the marker would hit, the player's own side marked. The pad and the
// mouse move the same cursor, so both are followed. Settings: ORIGINAL (the box keeps "<name> begins action"), NAME,
// FULL. When the choice is left the box shows its own line again (unless something else was printed meanwhile).
// Code: src/port/aim_info.cpp; the hook in src/combat/GameCombat.cpp (Combat_Render, each frame).
#pragma once
#include "typedefs.h"

void Port_AimInfoFrame();

// For the data check: the health word for `hp` of `max` ("unhurt", "hurt", "badly hurt", "near death").
const char* Port_AimInfoHealthWord(int hp, int max);
