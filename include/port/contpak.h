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

// The pak file to use (A5 G8): saves/controller-pak-1.mpk next to the exe; in a scripted run
// saves/script-pak-1.mpk instead, emptied (deleted) first, so a script starts from an empty pak every time and never
// touches the player's saves.
std::string Port_ContPakPath(const std::string& exeDir, bool script);
void Port_ContPakClose();
bool Port_ContPakPresent();           // a pak is plugged into port 1
const u8* Port_ContPakImage();        // its 32 KB (check mode)
u8* Port_ContPakImageForCheck();      // the same, writable (check mode: to damage it on purpose)
int Port_ContPakWrites();
int Port_ContPakFreePages();          // N10: the free pages (up to 492; the game's u8 counters stop at 255)             // how many times the file has been written (check mode)
