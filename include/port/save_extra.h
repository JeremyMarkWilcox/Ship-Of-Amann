// PORT (U29, the save tour's SV-01 and SV-03): what layout version 3 adds at the end of the save's bit stream, after
// the enhancements' settings (N10): the weather's wind byte (clear / fog / storm: the ROM saved the rain, fog and
// thunder but not it) and each party member's spell list in its order (a load rebuilt it school by school).
// Code: src/port/save_extra.cpp. Older saves: Port_SaveExtraDefaults (the wind from the saved weather; the save's order).

#pragma once

#include "typedefs.h"

struct SaveFile;

void Port_SaveExtraBits(SaveFile* sav);   // QuestData::Save, last
void Port_LoadExtraBits(SaveFile* sav);   // QuestData::Load, last (a layout 3 save)
void Port_SaveExtraDefaults();            // QuestData::Load, last (an older save)
// QuestData::SetWeather: the game applies a loaded save's weather again once the map is back (the clock's jump back
// can re-roll it on the first tick); the wind with it.
void Port_SaveExtraWeatherAgain();
// (The stream has 1984 bytes, 15872 bits: a member's order is written only where it fits, with room kept for the
// counts after it; one that doesn't fit is written as none, and its load keeps the save's order, logged.)
