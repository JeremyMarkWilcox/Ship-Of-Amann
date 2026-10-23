// =============================================================================
// Game classes: stat modifiers
//
// A StatMod is a small pair: which stat an item changes, and by how much
// (for example +2 Strength). SetStatMod fills one in. (Potion.cpp has an
// identical copy, SetStatMod2.)
//
// Used by: item instances (gear, weapons, armor).
//
// ROM: 0x7BB40-0x7BB50 (Rev 1); yaml name "gameclasses/twoByteArray"
// =============================================================================
// BUILD: gameclasses/twoByteArray 7bb40

#include "gameclasses/itemInstances.h"

// Set a stat change: `mod` points on `stat`.
void SetStatMod(StatMod* statMod, u8 stat, s8 mod) {
    statMod->stat = stat;
    statMod->mod = mod;
}
