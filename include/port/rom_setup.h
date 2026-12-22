// PORT (2026-12-22): a first start on a player's PC. The ROM found with as little fuss as possible (Jeremy: "to make it
// easy as possible"): nothing to rename, nothing to unpack.
//
//   1. baserom.us.z64, as before (Rom::Load: the exe's folder, up to three folders above it, the working folder);
//   2. any other .z64, .n64, .v64 or .zip in the exe's folder that holds the right ROM, whatever it is called;
//   3. a box that says what the game needs, with a file picker. The file chosen is checked, and a copy is kept beside
//      the exe as baserom.us.z64, so it asks once. A wrong file is named for what it is (the first US version, the
//      European one, a changed copy, another game...) and the box comes back.
// A ROM dropped on the exe counts as chosen. The program gives the box and the picker (port/main.cpp); with none (a
// script, the checks) a missing ROM is an error, as before.
//
// Before that: the exe started from inside the zip (Windows unpacks it alone, without f3d.o2r) and a folder the game
// can't write to (it couldn't save) are said in plain words. Code: src/port/rom_setup.cpp.
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

enum class PortRomKind {
    Right,        // the US version 1.1 (Rev 1), every byte
    Us10,         // the US version 1.0
    Europe,
    OtherAidyn,   // another version of the game
    Changed,      // the US version 1.1 by its header, not by its bytes (a hack, a damaged or cut file)
    OtherGame,
    NotRom,
    Packed,       // a .7z or .rar, or a zip packed in a way this doesn't read
    EmptyZip,     // a zip with no N64 ROM in it
    Unreadable,
};

struct PortRomFile {
    PortRomKind kind = PortRomKind::Unreadable;
    std::filesystem::path path;
    std::string game;               // OtherGame: the name in the ROM's header
    bool zipped = false;            // it was in a zip
    const char* order = "z64";      // how it was stored: "z64", "v64" or "n64"
    std::vector<uint8_t> image;     // Right: the ROM, in .z64 order
};

// What `file` is. Only a file whose header is the right version's is read whole (or unpacked).
PortRomFile Port_RomIdentify(const std::filesystem::path& file);
// A sentence for the player on a file that isn't the right one: what it is and what the game needs.
std::string Port_RomExplain(const PortRomFile& file);

// The box and the picker. box: `text` with a button to choose the ROM and one to quit; true to choose. pick: the file
// chosen, empty when the picker is closed (the box comes back).
struct PortRomAsk {
    std::function<bool(const std::string& text)> box;
    std::function<std::filesystem::path()> pick;
};
// The ROM found, loaded and checked (Rom::Data()), by the steps above. `explicitPath` (--rom): that file or an error.
// `chosen`: a file dropped on the exe, or empty. `ask`: null when no one is there to answer. False with *error to show;
// *error empty: the player chose to quit.
bool Port_RomFind(const std::string& explicitPath, const std::string& exeDir, const std::filesystem::path& chosen,
                  const PortRomAsk* ask, std::string* error);

// The game's folder fit to play in: f3d.o2r beside the exe, and a file can be made there. False with *why, for the player.
bool Port_GameFolderReady(const std::string& exeDir, std::string* why);

// `text` with its lines broken at a space before `width` characters, for a box (SDL's is as wide as its longest line).
std::string Port_BoxText(const std::string& text, size_t width = 72);

// A zip's packed file, unpacked (RFC 1951): up to `want` bytes of `in` into `out`. False if it isn't valid. (The data
// check calls it directly.)
bool Port_Inflate(const uint8_t* in, size_t size, size_t want, std::vector<uint8_t>* out);
