// PORT (stage K11f): fixes to the game's dialogue data (include/port/dialogue_patch.h).
//
// B10, dialogue 1220 (Sholeh at the Ugarit inn). A flag-check line goes to its first next line when the flag is set,
// the second when not. Line 5 checks flag 522 (she has told you something): the first visit takes the "questions"
// branch (line 23), where "Will you join me in my quest?" -> "Then join." adds her (line 36: 47 589; line 37 sets 523,
// joined). With a full party that branch has only her tales instead (line 48), and those set 522. From then on every
// visit takes the other branch (line 6), where "Will you join me?" -> "I am honored..." -> line 12 "You don't owe me
// anything, Sholeh. I'm glad to have your help though." ends the talk without adding her: she can never join. The fix:
// line 12 adds her in place of ending, then goes on to line 37 (523, then the end at 38), as the first branch does.
//
// U1 (sweep S-15), dialogue 1233 (Lugash in the Barrow). Lines 3-23 ask in turn whether Brenna, Dougal, Sholeh, Baird
// and Donovan are in the party (a "member in party?" line each: 3, 7, 11, 15, 19), the "yes" line placing that member
// in the scene (4, 8, 12, 16, 20). In the ROM both branches of each check jump to the next member's PLACING line
// (5/6 -> 8, 9/10 -> 12, 13/14 -> 16, 17/18 -> 20, 21/22 -> 24) instead of the next CHECK (7, 11, 15, 19, 23): one
// line short, so Dougal, Sholeh, Baird and Donovan stood in the scene whether or not they were with the party, and the
// last check (23, flag 548) never ran. The fix points each jump (its note command 2 and its next line) one line back.

#include "port/dialogue_patch.h"

#include "borg/borg13.h"

namespace {

struct OpPatch {
    u32 file;
    u8 line;
    u8 op;            // which of the line's four commands
    u8 com;           // the ROM's command and value there
    u16 val;
    u8 newCom;        // what it becomes
    u16 newVal;
    u8 newChild;      // the line's next line (0xFF: as it was)
    u8 oldChild;      // the ROM's next line there (0xFF: none, the line ends)
};

constexpr u8 kB13Jump = 2;   // a line's "go to" note (its value repeats the next line; the next line is what counts)

const OpPatch kPatches[] = {
    {1220, 12, 1, B13Com_EndDialoug, 0, B13Com_AddMember, 0x024D, 37, 0xFF},   // B10: Sholeh joins at the inn
    {1233, 5, 0, kB13Jump, 8, kB13Jump, 7, 7, 8},      // U1: after Brenna's check, Dougal's check (not his placing)
    {1233, 6, 0, kB13Jump, 8, kB13Jump, 7, 7, 8},
    {1233, 9, 0, kB13Jump, 12, kB13Jump, 11, 11, 12},  // U1: Sholeh's check
    {1233, 10, 0, kB13Jump, 12, kB13Jump, 11, 11, 12},
    {1233, 13, 0, kB13Jump, 16, kB13Jump, 15, 15, 16}, // U1: Baird's check
    {1233, 14, 0, kB13Jump, 16, kB13Jump, 15, 15, 16},
    {1233, 17, 0, kB13Jump, 20, kB13Jump, 19, 19, 20}, // U1: Donovan's check
    {1233, 18, 0, kB13Jump, 20, kB13Jump, 19, 19, 20},
    {1233, 21, 0, kB13Jump, 24, kB13Jump, 23, 23, 24}, // U1: the flag 548 check
    {1233, 22, 0, kB13Jump, 24, kB13Jump, 23, 23, 24},
};

} // namespace

int Port_PatchDialogue(u32 index, Borg13Data* dat) {
    if (!dat || !dat->commands_pointer) return 0;
    int changed = 0;
    for (const OpPatch& p : kPatches) {
        if (p.file != index || p.line >= dat->CmdCount) continue;
        borg13command& c = dat->commands_pointer[p.line];
        Borg13Op& op = c.ops[p.op];
        if (op.com != p.com || op.val != p.val) continue;   // not the ROM's line (or patched already)
        if (p.newChild != 0xFF && (p.newChild >= dat->CmdCount || c.children[0] != p.oldChild)) continue;
        op.com = p.newCom;
        op.val = p.newVal;
        if (p.newChild != 0xFF) c.children[0] = p.newChild;
        changed++;
    }
    return changed;
}
