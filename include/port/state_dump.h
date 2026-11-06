// PORT (U28, the save round-trip tour): a text dump of the game's live state, and a compare against an earlier one.
// Debug-only (script commands `state-dump <name>` and `state-compare <name> [ignore <prefix>...]`, port/script.h).
// Code: src/port/state_dump.cpp

#pragma once

#include <string>
#include <vector>

// The dumps' folder (beside the save library: <exe>/saves/dumps).
void Port_StateSetFolder(const std::string& folder);
// Writes dumps/<name>.txt: one "key = value" line each, read from the running game (never from a save).
// Returns false (with `why`) when no game is running.
bool Port_StateDump(const std::string& name, std::string* why);
// Dumps now and compares with dumps/<name>.txt. Each differing key is logged; those not allowed (the built-in list
// and `ignores`, key prefixes) are counted in `failures`. Returns false (with `why`) when it couldn't compare.
bool Port_StateCompare(const std::string& name, const std::vector<std::string>& ignores, int* failures, int* allowed,
                       std::string* why);
