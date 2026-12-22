// PORT: the player's ROM of Aidyn Chronicles (US Rev 1), loaded into memory at start-up.
// The port ships no game data: everything the game reads from the cartridge comes from this image.
// RomCopy::Copy reads it; ROM positions in the code are plain offsets into it (port/rom_offsets.h).

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace Rom {

// US Rev 1 (v1.1), in big-endian (.z64) byte order.
constexpr const char* kExpectedSha1 = "f80e135e7e962308f51bb9f7600b25213549c688";
constexpr size_t kExpectedSize = 0x2000000;   // 32 MiB

// Find and load the ROM. Looks at, in order: explicitPath (if not empty); baserom.us.z64 in the exe's
// folder and up to three folders above it; baserom.us.z64 in the working folder. Accepts .z64, .v64 and
// .n64 byte orders (converted to .z64 in memory). Fails, with a message for the player in *error, if
// no ROM is found or it isn't the US Rev 1 ROM.
bool Load(const std::string& explicitPath, const std::string& exeDir, std::string* error);
// The same for an image already read (port/rom_setup.h: a ROM under another name, in a zip or chosen by the player), in
// .z64 order. False, and nothing taken, if it isn't the US Rev 1 ROM.
bool Use(std::vector<uint8_t>&& image, const std::string& path, const char* byteOrder);
// Put an image (or its first bytes) in .z64 order. How it was stored ("z64", "v64" or "n64"), or nullptr if it doesn't
// start as an N64 ROM does.
const char* PutInOrder(std::vector<uint8_t>& image);

bool IsLoaded();
const uint8_t* Data();
size_t Size();
const std::string& Path();         // where it was loaded from
const char* ByteOrderName();       // "z64", "v64" or "n64": how the file was stored
std::string Sha1();                // of the loaded image (z64 order), lowercase hex
std::string InternalName();        // the name in the ROM header, trimmed

// Copy len bytes at ROM offset romOffset to dest. False (and nothing copied) if out of range.
bool Read(void* dest, uintptr_t romOffset, size_t len);

// Big-endian reads from the image (no range check beyond the image size; returns 0 past the end).
uint16_t Be16(uintptr_t romOffset);
uint32_t Be32(uintptr_t romOffset);

// SHA-1 of any bytes (lowercase hex): the check mode uses it on tables read from the ROM.
std::string Sha1Of(const void* data, size_t len);

} // namespace Rom
