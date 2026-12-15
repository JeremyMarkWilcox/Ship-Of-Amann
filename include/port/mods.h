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

// ── Pictures only a mod has (2026-12-12: the titles in the redrawn font's style) ──
// A mod may hold Borg 8 pictures under numbers past the ROM's (borg/<n>.b8, n from PORT_PICTURE_FIRST): loadBorg8
// loads one as a private copy (getBorgItem, BorgMain.cpp). The game asks first (Port_ModHasPicture) and keeps its own
// way of drawing the thing when no mod has the picture, so with no mods the game is as before.
#define PORT_PICTURE_FIRST 20000
#define PORT_PICTURE_HUNT 20000          // the calendar's HUNT (port/hunt.cpp)
#define PORT_PICTURE_HEADINGS 20001      // the option pages' headings and the Autosaves page's, in kPictureHeadings'
                                         // order (mods.cpp): AUDIO, GRAPHICS, CONTROLS, BATTLE, RULES, HELPERS, GAME,
                                         // AUTOSAVES
#define PORT_PICTURE_QUEST_MAIN 20009   // the quest guide's marks (Jeremy's icons, drawn as they are, 9 game px): a main
#define PORT_PICTURE_QUEST_SIDE 20010   // step's (the crown) and a side step's (the sealed scroll); the map and the journal
#define PORT_PICTURE_ROPE_HP 20011      // the party page's HitPoints rope: the mark at its HitPoints end (Jeremy's red
#define PORT_PICTURE_ROPE_STAM 20012    // potion), at its Stamina end (his green potion), and at the split between
#define PORT_PICTURE_ROPE_RING 20013    // them, in the dark notch's place (his iron ring); with no Stamina left, his
#define PORT_PICTURE_ROPE_RING_BROKEN 20014   // broken ring at the HitPoints' end instead
#define PORT_PICTURE_BATTLE_RING 20015          // the two turned a quarter, across the battle's health bars
#define PORT_PICTURE_BATTLE_RING_BROKEN 20016   // (port/battle_info.h Port_BattleInfoRingDraw)
#define PORT_PICTURE_PAGE_ARROW_L 20017   // the party page's arrows (BORG8_SliderArrowLR) in two halves, each its own
#define PORT_PICTURE_PAGE_ARROW_R 20018   // picture, so the mouse lights only the one it points at (Jeremy, 2026-12-15)
bool Port_ModHasPicture(s32 index);
// A mod's party page (picture 217, BORG8_PauseBGStats) is used: its words were set again (make_titles.py), Details
// among them. Asked once (the mods are chosen at start).
bool Port_PartyPageModded();
// The picture a mod has for the heading `text` (by its words, any case), or -1: none (the text style is used).
s32 Port_ModHeadingPicture(const char* text);

// ── The loaded mods (stage M4): the F2 panel's Mods list, the log at start, the bug and crash reports ──
// port/main.cpp fills the list from libultraship's archives (in their load order); this file keeps plain data only,
// so the data check can test it (CheckModList).
struct Port_ModFile {
    s32 borg = -1, type = -1;   // borg/<borg>.b<type>
    bool used = true;           // the game gets this mod's copy (false: another mod's, loaded later, wins)
};
struct Port_Mod {
    std::string path, name, version, author, description;
    std::string file;           // M5: its file name in the mods folder (load-order.txt names it so)
    bool opened = true;         // M5: false when libultraship couldn't open it (a broken zip): none of its files load
    std::string romSha1;        // the ROM it was made against (its amann/mod.json; empty: it doesn't say)
    std::string madeWith;       // (its amann/mod.json: "N64Editor")
    std::string game;           // T0c: the game it was made for (amann/mod.json "made_for": "ship-of-amann" / "eternal-chaos";
                                // empty: Ship Of Amann's, every mod made before the field. Its "game" key is the ROM's
                                // title, "Aidyn Chronicles: The First Mage (US Rev 1)", written by the editor since E4)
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
// ── T0c: the two games' mods kept apart (agreed 2026-11-07; Eternal Chaos's T0c, brought over 2026-11-23) ──
// Each game loads only its own mods. A mod made for the other game (amann/mod.json "made_for": "eternal-chaos"; a mod
// that doesn't say is Ship Of Amann's, as every mod made before the field) is listed (F2 > Mods, the log, the
// reports) as "made for Eternal Chaos, not loaded": port/main.cpp takes its archive back out of libultraship before
// the game reads a file, so nothing from it reaches the game, and it is in no conflict. The editor's "Save a copy
// for ..." is the one deliberate way across. Eternal Chaos has the same code with its own id.
extern const char* const kPortModGame;          // this game's id: "ship-of-amann"
std::string Port_ModGameId(const Port_Mod& mod);   // its "made_for", lower case; "ship-of-amann" when it doesn't say
std::string Port_ModGameName(const Port_Mod& mod); // "Ship Of Amann", "Eternal Chaos", or the id as given
bool Port_ModForThisGame(const Port_Mod& mod);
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

// ── The load order (M5, Jeremy 2026-11-07) ──
// The mods load in this order and a later mod wins a file both replace. port/main.cpp hands libultraship each file
// itself (not the folder: an empty folder was opened as a folder archive and listed as a mod, M4).
// The mods folder's .o2r files (any case; folders and other files skipped), full paths, in load order: first those
// named in <folder>/load-order.txt, in its order (one file name a line, case ignored; blank lines and lines starting
// with # skipped; a name with no file is skipped and added to *missing), then the rest by file name (case ignored).
// A missing or empty folder: none.
extern const char* const kPortModOrderFile;   // "load-order.txt"
std::vector<std::string> Port_ModLoadOrder(const std::string& folder, std::vector<std::string>* missing = nullptr);
// The order for the next start (file names; starts as the loaded order). Port_ModMove moves a file up (-1) or down
// (+1) in it and writes load-order.txt with every mod in that order. False at an end or if the file can't be written.
const std::vector<std::string>& Port_ModNextOrder();
bool Port_ModMove(const std::string& file, int delta);
bool Port_ModOrderChanged();    // the next start's order differs from this run's
