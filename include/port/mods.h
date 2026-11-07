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

// ── The loaded mods (stage M4): the F2 panel's Mods list, the log at start, the bug and crash reports ──
// port/main.cpp fills the list from libultraship's archives (in their load order); this file keeps plain data only,
// so the data check can test it (CheckModList).
struct Port_ModFile {
    s32 borg = -1, type = -1;   // borg/<borg>.b<type>
    bool used = true;           // the game gets this mod's copy (false: another mod's, loaded later, wins)
};
struct Port_Mod {
    std::string path, name, version, author, description;
    std::string romSha1;        // the ROM it was made against (its amann/mod.json; empty: it doesn't say)
    std::string madeWith;       // (its amann/mod.json: "N64Editor")
    std::vector<Port_ModFile> files;
    u32 loaded = 0;             // of its files, how many the game has loaded so far this run
};
void Port_SetMods(std::vector<Port_Mod> mods, const std::string& folder);   // (clears the loaded counts)
const std::vector<Port_Mod>& Port_Mods();
const std::string& Port_ModsFolder();
bool Port_ModsOn();             // false in scripts and the data check (no source)
// borg/<n>.b<t> -> n, t. False for any other path.
bool Port_ModBorgPath(const std::string& path, s32* borg, s32* type);
// Did `mod` say it was made against the ROM loaded now? (No SHA-1 given: true.)
bool Port_ModMatchesRom(const Port_Mod& mod);
// A Borg file two or more mods replace: those mods (indexes into Port_Mods) and the one whose copy is used.
struct Port_ModConflict {
    s32 borg = -1, type = -1;
    std::vector<int> mods;
    int used = -1;
};
std::vector<Port_ModConflict> Port_ModConflicts();
const char* Port_BorgKindName(s32 type);   // "map", "texture", "model"...
// "3 maps, 1 texture"
std::string Port_ModFileKinds(const Port_Mod& mod);
// One line per mod (and per conflict, and a ROM mismatch): the log at start and the reports.
std::vector<std::string> Port_ModSummary();
