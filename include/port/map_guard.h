// PORT (stage K11a, B23): map cell checks. Code: src/port/map_guard.cpp.
//
// The game moves the player into the next cell when he leaves his own (ConfirmPlayerWithinZone) and loads a save's
// cell (QuestData::Teleport) without checking the cell exists; a missing one is the game's CRASH ("LoadGameBorgScenes:
// Center scene not in Borg", or "GetMapData Data not Found"). A save made past the world's edge (through a wall, under
// the desert) crashed on every load: B23.

#pragma once

// Is cell (x, y) in map region `region`'s cell list (0-16, mapDataList_*) with a scene and a map?
bool Port_MapCellExists(int region, int x, int y);
// The region's first usable cell (with a scene and a map); false for an unknown region.
bool Port_MapFirstCell(int region, int* x, int* y);
