// PORT: the Controller Pak on PC (stage A4 M6): a file holding a pak's 32 KB. Code: src/port/contpak.cpp.
//
// The file is a byte-for-byte Controller Pak (the .mpk format emulators use): page 0 the ID area (the label and
// four copies of the ID block), pages 1 and 2 the page table and its backup, pages 3 and 4 the directory (16
// notes), pages 5-127 the data (123 pages of 256 bytes). Since N10 (Q20) the pak has FOUR BANKS (128 KB; the
// format's bank field): 492 data pages, 16 saves. A one-bank (32 KB) pak, or an emulator's 128 KB four-pak file
// (its first pak), is grown to four banks when opened, the previous file kept as <pak>.bak. osPfs* (libultra's
// Controller Pak calls, defined there) work on it with libultra's rules and error codes.
//
// A missing file is a new, empty pak: the file is made the first time the game writes to the pak. A file that
// can't be read as a pak is never written: the game is told no pak is plugged in.

#pragma once

#include <cstddef>
#include <string>
#include "typedefs.h"

constexpr size_t kContPakBytes = 32 * 1024;      // one bank
constexpr int kContPakBanks = 4;                  // N10 (Q20): four banks = 492 data pages = 16 saves (the directory's 16 notes)
constexpr size_t kContPakFileBytes = kContPakBytes * kContPakBanks;

// Use the pak in this file for port 1 (main.cpp: saves/controller-pak-1.mpk next to the exe). It's read now if it
// exists. False (and *why) when the file exists but isn't a pak: then there is no pak.
bool Port_ContPakOpen(const std::string& path, std::string* why);
// O2 (the autosave): a second pak file for the autosaves, and which of the two the game's osPfs* calls work on.
// The Autosaves page selects PORT_PAK_AUTO while it is open; the autosave's write selects it for the write; everything
// else (the Save and Load pages, the title's checks) runs on PORT_PAK_NORMAL. The two files never touch.
enum { PORT_PAK_NORMAL = 0, PORT_PAK_AUTO = 1 };
bool Port_ContPakOpenAuto(const std::string& path, std::string* why);
void Port_ContPakSelect(int which);
int Port_ContPakSelected();
std::string Port_ContPakAutoPath(const std::string& exeDir, bool script);
// The selected pak's label (page 0's first 32 bytes; libultra never reads them): the autosave keeps its ring index there.
u8 Port_ContPakLabelByte(int i);
bool Port_ContPakSetLabelByte(int i, u8 v);   // (writes the file)
// Several changes of the selected pak as one write of its file: on, the changes, off (which writes; false: the write failed, and the
// pak in memory is as it was).
bool Port_ContPakHold(bool on);
// The selected pak read again if another program changed its file since (each save page does it as it opens).
void Port_ContPakRefresh();

// The pak file to use (A5 G8): saves/controller-pak-1.mpk next to the exe; in a scripted run
// saves/script-pak-1.mpk instead, emptied (deleted) first, so a script starts from an empty pak every time and never
// touches the player's saves.
std::string Port_ContPakPath(const std::string& exeDir, bool script);
// U28 (a script's `pak keep`): the script's two paks kept between runs, saves/script-keep-pak-1.mpk and
// saves/script-keep-autosave-pak.mpk beside the emptied ones, opened in their place (`fresh`: emptied first). So one
// run saves and the next, a fresh process, loads. Scripts without the line get their empty paks as before.
bool Port_ContPakUseKept(bool fresh, std::string* why);
void Port_ContPakClose();
bool Port_ContPakPresent();           // a pak is plugged into port 1
const u8* Port_ContPakImage();        // its 32 KB (check mode)
u8* Port_ContPakImageForCheck();      // the same, writable (check mode: to damage it on purpose)
int Port_ContPakWrites();             // how many times the file has been written (check mode)
void Port_ContPakHeldForCheck(bool held);   // the pak's file can't be opened, as when another program holds it (check mode)
int Port_ContPakFreePages();          // N10: the free pages (up to 492; the game's u8 counters stop at 255)
