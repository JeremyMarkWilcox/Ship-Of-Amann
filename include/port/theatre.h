// PORT (stage K4, B06): the Theatre's unlocks, kept beside the Controller Pak. Code: src/port/theatre.cpp.
//
// The game unlocks a Theatre entry by an event flag set when its cinematic ends (Cinematic::EndCase); the flag
// reaches a save only when the player saves afterwards. The ending's flag (FLAG_Cinematic3) never does: the credits
// and the title follow it, so on the N64 the fourth entry stays dashes for ever (B06). The port notes every
// cinematic flag the moment it is set (setEventFlag) in "<pak>.theatre" (one flag number per line, next to the pak
// file, the script pak's deleted with it) and the Theatre shows an entry when the save's flag or the file says so.
// Additive: saves and their flags work as before.

#pragma once

#include <string>
#include "typedefs.h"

// Read the list for this pak file (none: nothing unlocked). Called when the pak is opened.
void Port_TheatreInit(const std::string& pakPath);
// A flag was set: note it if it's a cinematic flag (writes the file when new). Harmless for other flags.
void Port_TheatreFlagSet(u16 flag);
// Is this cinematic unlocked by the list?
bool Port_TheatreUnlocked(u16 flag);
// The list's file for a pak path ("<pak>.theatre"); test code.
std::string Port_TheatrePath(const std::string& pakPath);
