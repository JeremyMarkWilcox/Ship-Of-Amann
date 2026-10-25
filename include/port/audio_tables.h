// PORT (A6 S1): the two tables the N64's synthesizer worked with, read from the player's ROM at run time (no game
// data in the repo). Used by the native synthesizer (A6 S2), which does the work of libultra's synthesizer and of
// the RSP audio microcode (aspMain).
//   - The resampler's coefficients: 64 phases x 4 taps (s16, Q15), in the microcode's data (aspMain data + 0xC0,
//     ROM 0xD7F10). The RSP's 4-tap interpolation picks a row from the top 6 bits of the position's fraction.
//   - libultra's equal-power pan table (eqpower, 128 x s16, ROM 0xE5C50, RAM 0x800E5050): the envelope mixer's
//     left gain is eqpower[pan], the right eqpower[127 - pan]; the dry and effect sends use it the same way with
//     the voice's fxMix (eqpower[127] is 0, so the game's fxMix 0 sends nothing to the reverb).

#pragma once

#include <cstdint>

constexpr uint32_t kAudioResampleTableRom = 0xD7F10;
constexpr uint32_t kAudioPanTableRom = 0xE5C50;
// SHA-1 of the tables as stored in the ROM (big-endian), US Rev 1.
constexpr const char* kAudioResampleTableSha1 = "578b5528f8a8c8f4c938e0c77f69b1add5256c7c";
constexpr const char* kAudioPanTableSha1 = "6fb73c35507117ea26e2fcc6ed3eab80325be573";

// Read both tables from the loaded ROM (once; later calls just return). False if the ROM isn't loaded or a table's
// checksum is wrong (logged; the tables are then zero and the synthesizer stays silent).
bool Port_AudioLoadTables();
bool Port_AudioTablesLoaded();
// The resampler's row for a phase (0..63): four taps, Q15.
const int16_t* Port_AudioResampleRow(int phase);
// eqpower[i], i = 0..127.
int16_t Port_AudioPan(int i);
