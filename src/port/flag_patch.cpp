// PORT (stage K11h): fixes to the game's computed event flags (include/port/flag_patch.h).
//
// B21, Tamberlain (the Staggering Ogre's innkeeper, Terminor). Three map objects at the inn (Terminor cell (3,5)) are
// shown by three computed flags:
//   5397  the first meeting (dialogue 1113; also in the town square, cell (7,1)): none of 372 (the Ardra talk), 400
//         (the trolls' rumour), 399 (the troll bridge fought), 402 (set by nothing), 3149 (a trigger that needs 402)
//   5398  the innkeeper afterwards (dialogue 1122): 372, and not 481 (into the desert)
//   5399  the reunion later (dialogue 901): 548 and 551
// After the troll bridge fight (399) without the Ardra talk, 5397 hides him and 5398 never shows him: no innkeeper
// until the reunion, only the Pome cutscene (1137). The fix: 5397 reads 5398's inputs (372, 481) with its own test
// (neither set), so he is met at the inn until the Ardra talk, and is away while the party is in the desert, as 5398
// has it. (The input lists are shared and read only: 5606 reads one of 5397's own, so they can't be changed in
// place; 5397 is pointed at 5398's instead.)

#include "port/flag_patch.h"

#include "game/eventFlag.h"

namespace {

struct RulePatch {
    u16 flag;
    u8 type, command;     // the ROM's rule
    u16 value;
    u8 length;
    u16 inputs[8];        // the ROM's inputs
    u16 useInputsOf;      // the flag whose input list it reads from now
    u8 newLength;
    u16 newInputs[8];     // what that list must hold
};

const RulePatch kPatches[] = {
    {5397, FLAG_LOG, FLAG_MSK, 0, 5, {372, 400, 399, 402, 3149}, 5398, 2, {372, 481}},   // B21
};

bool InputsAre(const GameStateFunnel* g, u16 at, u8 length, const u16* want) {
    if (at + length > 1372) return false;
    for (u8 i = 0; i < length; i++)
        if (g->unklist[at + i] != want[i]) return false;
    return true;
}

} // namespace

int Port_PatchFlagRules(GameStateFunnel* g) {
    if (!g) return 0;
    int changed = 0;
    for (const RulePatch& p : kPatches) {
        if (p.flag >= g->flagTotal || p.useInputsOf >= g->flagTotal) continue;
        Struct_State& s = g->states[p.flag];
        const Struct_State& from = g->states[p.useInputsOf];
        if (s.type != p.type || s.command != p.command || s.shortA != p.value || s.length != p.length ||
            !InputsAre(g, s.shortB, s.length, p.inputs))
            continue;   // not the ROM's rule (or fixed already)
        if (from.length < p.newLength || !InputsAre(g, from.shortB, p.newLength, p.newInputs)) continue;
        s.shortB = from.shortB;
        s.length = p.newLength;
        changed++;
    }
    return changed;
}
