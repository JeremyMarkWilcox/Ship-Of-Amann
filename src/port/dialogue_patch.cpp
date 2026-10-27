// PORT (stage K11f): fixes to the game's dialogue data (include/port/dialogue_patch.h).
//
// B10, dialogue 1220 (Sholeh at the Ugarit inn). A flag-check line goes to its first next line when the flag is set,
// the second when not. Line 5 checks flag 522 (she has told you something): the first visit takes the "questions"
// branch (line 23), where "Will you join me in my quest?" -> "Then join." adds her (line 36: 47 589; line 37 sets 523,
// joined). With a full party that branch has only her tales instead (line 48), and those set 522. From then on every
// visit takes the other branch (line 6), where "Will you join me?" -> "I am honored..." -> line 12 "You don't owe me
// anything, Sholeh. I'm glad to have your help though." ends the talk without adding her: she can never join. The fix:
// line 12 adds her in place of ending, then goes on to line 37 (523, then the end at 38), as the first branch does.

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
};

const OpPatch kPatches[] = {
    {1220, 12, 1, B13Com_EndDialoug, 0, B13Com_AddMember, 0x024D, 37},   // B10: Sholeh joins at the inn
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
        if (p.newChild != 0xFF && (p.newChild >= dat->CmdCount || c.children[0] != 0xFF)) continue;
        op.com = p.newCom;
        op.val = p.newVal;
        if (p.newChild != 0xFF) c.children[0] = p.newChild;
        changed++;
    }
    return changed;
}
