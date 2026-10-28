// =============================================================================
// Save: event flags in the save file
//
// The game remembers story progress in thousands of yes/no "event flags"
// (GameStateFunnel). In the save file each flag takes one bit, 8 per byte.
// SaveGameState packs the flags into that bit array, LoadGameState unpacks
// them again.
//
// Used by: the save/load code.
//
// ROM: 0xCC020-0xCC260 (Rev 1; splat name gamestatefilehandler)
// =============================================================================
// BUILD: gamestatefilehandler cc020   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "port/flag_patch.h"
#include "game/eventFlag.h"
#include "engine/crash.h"
#include "lib/stringN64.h"

// Set (set != 0) or clear bit <bit> of the bit array <bits>.
//   setMasks[n] has only bit n set, clearMasks[n] all bits but n.
void setBit(u8 *bits, u32 bit, bool set, u8 *setMasks, u8 *clearMasks) {
    u32 byte = bit >> 3;
    bit -= byte << 3;
    if (set) bits[byte] |= setMasks[bit];
    else bits[byte] &= clearMasks[bit];
}

// Read bit <bit> of the bit array <bits>. masks[n] has only bit n set.
bool getBit(u8 *bits, u32 bit, u8 *masks) {
    if (bits == NULL) CRASH("Invalid stream passed to GetBit!", "gamestatefilehandler.cpp");
    u32 byte = bit >> 3;
    bit -= byte << 3;
    return (bits[byte] & masks[bit]) != 0;
}

// Read all bit flags back from the save data.
void LoadGameState(GameStateFunnel *states, u8 *bits) {
    u32 i;
    // Only 8 are used. The game's compiler gave every local array a 64-byte
    // stack slot; [64] makes GCC 2.95.2 build the same stack frame.
    u8 masks[64];
    for (i = 0; i < 8; i++) masks[i] = 1 << i;

    for (i = 0; i < states->bitFlags; i++)
        states->States_pointer[i].Flag = getBit(bits, i, masks);
    Port_ApplyFlagImplications(states);   // PORT (K11m): flags that follow from others (port/flag_patch.h)
    set_gamestateFunnel_f(states);
}

// Write all bit flags into the save data (whole 32-bit words, rest cleared).
void SaveGameState(GameStateFunnel *states, u8 *bits) {
    u32 i;
    u8 setMasks[64];    // only 8 used of each (64-byte stack slots, see LoadGameState)
    u8 clearMasks[64];
    for (i = 0; i < 8; i++) {
        setMasks[i] = 1 << i;
        clearMasks[i] = ~setMasks[i];
    }

    // Clear whole 32-bit words: (bitFlags + 31) / 32 of them. Written out by
    // hand: the game's compiler finished this signed division with a logical
    // shift (srl), and GCC 2.95.2 only does that for this form.
    int roundedUp = states->bitFlags + 31;
    if (roundedUp < 0) roundedUp = states->bitFlags + 62;   // (never: bitFlags is a u16)
    N64memset(bits, 0, ((u32)roundedUp >> 5) * sizeof(u32));
    for (i = 0; i < states->bitFlags; i++)
        setBit(bits, i, states->States_pointer[i].Flag != 0, setMasks, clearMasks);
}
