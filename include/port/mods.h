// PORT (E4): Borg files replaced by mods. Code: src/port/mods.cpp.
//
// A mod is a libultraship archive (.o2r, a zip file) in the mods folder next to the exe (port/main.cpp). It holds
// files named borg/<index>.b<type>: Borg file <index> in the game's N64 layout, unpacked (what decompressBorg gives).
// Port_LoadBorgFile (borg_convert.cpp) uses one instead of the ROM's file and converts it the same way. Mods are
// made with the N64 Editor (its plan: claude/EDITOR_PLAN.md in the claude.ai project; the change: E4_PORT_CHANGE.md).
//
// Off in the data check and in scripts (port/main.cpp sets no source): their results must not depend on the mods.

#pragma once

#include <string>
#include <vector>
#include "typedefs.h"

// Where mod files come from (libultraship's archives: set by port/main.cpp; none: no mods).
typedef bool (*Port_ModFileSource)(const char* path, std::vector<u8>* bytes, std::string* archive);
void Port_SetModFileSource(Port_ModFileSource source);

// The mods' version of Borg file `index` (of type `type`), or false: the ROM's is used.
bool Port_ModBorgFile(s32 index, s32 type, std::vector<u8>* bytes);
