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
//
// B27, Becan (Erromon). His shop (Erromon cell (5,3), dialogue 964) is shown by 5551: neither 71 nor 194; his table at
// the inn (MiscInteriors (9,7), dialogue 927) by 5003: 131 (met at the shop, dialogue 963) and neither 194 nor 375.
// Flag 71 is set by the inn talk itself ("...you can stop by the shop whenever you like") and otherwise only keeps
// his healing potion a one-time gift (927 line 219); in the shop's rule it took him out of his shop for good once the
// player had talked to him at the inn. The fix: 5551 reads only the second slot of its own list, 194.

#include "port/flag_patch.h"

#include "game/eventFlag.h"
#include "port/port_log.h"

namespace {

struct RulePatch {
    u16 flag;
    u8 type, command;     // the ROM's rule
    u16 value;
    u8 length;
    u16 inputs[8];        // the ROM's inputs
    u16 useInputsOf;      // the flag whose input list it reads from now
    u8 skip;              // from that list's slot `skip` on
    u8 newLength;
    u16 newInputs[8];     // what those slots must hold
};

const RulePatch kPatches[] = {
    {5397, FLAG_LOG, FLAG_MSK, 0, 5, {372, 400, 399, 402, 3149}, 5398, 0, 2, {372, 481}},   // B21
    {5551, FLAG_LOG, FLAG_MSK, 0, 2, {71, 194}, 5551, 1, 1, {194}},                      // B27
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
        if (from.length < p.skip + p.newLength || !InputsAre(g, from.shortB + p.skip, p.newLength, p.newInputs)) continue;
        s.shortB = from.shortB + p.skip;
        s.length = p.newLength;
        changed++;
    }
    return changed;
}

// B11, the Jundar Gate (Overworld (15,24)-(16,24)). Pandara's scene on the beach (dialogue 1188, "I have to answer a
// riddle at the Jundar gate") is shown by 5158: 458 (Shamsuk killed), 4239 (the gate tried, set by its scene 1187)
// and not 479 (her scene's own flag, set when it ends). It doesn't check 480 (the riddle solved, the gate passed:
// 1187 line 116), so a party that skirted the beach and solved the riddle met her later as if still on the way to
// the gate. Passing the gate (480) now marks her scene done (479).
namespace {
struct Implication { u16 flag, implies; };
const Implication kImplications[] = {
    {480, 479},   // B11
};
} // namespace

void Port_FlagSetImplies(unsigned short flag) {
    for (const Implication& i : kImplications)
        if (i.flag == flag && !getEventFlag(i.implies)) setEventFlag(i.implies, true);
}

void Port_ApplyFlagImplications(GameStateFunnel* g) {
    if (!g) return;
    for (const Implication& i : kImplications)
        if (i.flag < g->bitFlags && i.implies < g->bitFlags && g->States_pointer[i.flag].Flag && !g->States_pointer[i.implies].Flag) {
            g->States_pointer[i.implies].Flag = 1;
            Port_Log("flags: %u follows from %u (a save from before the fix)", i.implies, i.flag);
        }
}

