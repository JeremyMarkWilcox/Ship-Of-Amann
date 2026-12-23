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

//
// The sweep of December 22, 2026: dialogue 1040 (Keelin at the Port Saiid inn, where she can join). Lines 5-26 ask in
// turn who is in the party; each "yes" line places that member in the scene and goes on to the next question. Dougal's
// (line 24) goes nowhere in the ROM: with Dougal in the party the talk stopped there for good, before its first word.
// The fix: on to line 25 (Niesen's question), as the others do. (Every other path of the 892 conversations ends: the
// data check follows them all.)
//
// U15 (sweep 4, B4-07; Jeremy 2026-11-03: "fix it and write that line"), two 1-gold payments that went through with
// no gold: B13Com_TakeGold does nothing when the party has less, and neither conversation checks first.
//   dialogue 1054 (the sailor's legend, Port Saiid): "Tell the legend. I'll give the coin." -> "Pay the money and
//     you'll have the tale." -> "All right." (line 43) -> the payment (44) -> the tale (45). Now "All right." goes to a
//     new check line (64: the sailor, "Let's see that coin first, lad.", the party's gold): with none, a new line (65:
//     "No coin, no tale. Move along, boy!", the end); with any, the payment (44, its range 1 and up) and the tale.
//   dialogue 913 (Pogerol's Spice, Edur and Yuli on the forest road): Yuli's "Indeed we do. Suppose we shall that
//     this one time a single gold piece will do." (line 77) -> the camera lines (78-80) -> the payment (81) -> the
//     spice (82). Line 77 itself becomes the gold check (its text and speaker as they were): with any gold, on to 78
//     (its range 1 and up) as shipped; with none, a new line (98: Yuli, "Not a single coin? Then the Pogerol stays with
//     us, pup.") and on to their farewell (85, past Alaron's "Thank you!"). (The scene plays on every new game: the
//     paying path is the ROM's to the line, so the fight script's recorded sound stays the same.)
// A check line picks the next line whose range holds the value (as the inn's "Let me see your gold" in 903). The new
// lines live in a copy of the file's line table and text, kept by the port for the run (the file's own block, which
// the dialogue cache frees, is untouched); a file loaded again is patched again from the ROM's lines.

#include "port/dialogue_patch.h"

#include "borg/borg13.h"
#include <cstring>
#include <map>
#include <string>
#include <vector>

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
    {1040, 24, 3, 0, 0, kB13Jump, 25, 25, 0xFF},       // Keelin's first talk: after Dougal is placed, Niesen's check
};

// U15 (B4-07): lines added to a file, and the links and ranges of its own lines that lead to them.
constexpr u8 kTypePlain = 1;   // (a line's bitmask: plain, as the ROM's)
constexpr u8 kTypeCheck = 4;   // (a "case": the next line whose range holds the check's value)

struct NewLine {
    u8 type;
    u16 speaker;                  // B13Com_SetEnt's value
    u8 com2;                      // a second command (0: none) and its value
    u16 val2;
    const char* text;
    u16 minValue, maxValue;       // its range under a check line
    u8 children[3];               // 0xFF: none
};
struct LinkPatch { u8 line; u8 oldChild; u8 newChild; };
struct RangePatch { u8 line; u16 minValue, maxValue; };
struct AddPatch {
    u32 file;
    u8 romCount;                  // the ROM's line count (the new lines go after)
    u8 checkLine; u8 checkCom; u16 checkVal;   // a line that must hold this command first (the ROM's file)
    std::vector<NewLine> lines;
    std::vector<LinkPatch> links;
    std::vector<RangePatch> ranges;
    u8 toCheck = 0xFF;            // a plain line of the ROM's made a gold check (its text kept): its next lines
    u8 toCheckChildren[2] = {0xFF, 0xFF};
};

const AddPatch kAdds[] = {
    {1054, 64, 44, B13Com_TakeGold, 1,
     {{kTypeCheck, 517, B13Com_CheckPartyGoldU16, 0, "Let's see that coin first, lad.", 0, 0, {65, 44, 0xFF}},
      {kTypePlain, 517, B13Com_EndDialoug, 0, "No coin, no tale. Move along, boy!", 0, 0, {0xFF, 0xFF, 0xFF}}},
     {{43, 44, 64}},
     {{44, 1, 65000}}},
    {913, 98, 81, B13Com_TakeGold, 1,
     {{kTypePlain, 523, 0, 0, "Not a single coin? Then the Pogerol stays with us, pup.", 0, 0, {85, 0xFF, 0xFF}}},
     {},
     {{78, 1, 65000}},
     77, {98, 78}},
};

struct Added {
    std::vector<borg13command> lines;
    std::vector<char> text;
};
std::map<u32, Added> sAdded;   // (per file: the copies the loaded file points at)

int AddLines(u32 index, Borg13Data* dat) {
    int changed = 0;
    for (const AddPatch& a : kAdds) {
        if (a.file != index || dat->CmdCount != a.romCount || a.checkLine >= dat->CmdCount) continue;
        if (dat->commands_pointer[a.checkLine].ops[0].com != a.checkCom ||
            dat->commands_pointer[a.checkLine].ops[0].val != a.checkVal)
            continue;   // not the ROM's file (or patched already)
        bool linksOk = true;
        for (const LinkPatch& l : a.links)
            if (l.line >= dat->CmdCount || dat->commands_pointer[l.line].children[0] != l.oldChild) linksOk = false;
        if (a.toCheck != 0xFF) {   // (a plain line with one next line, the second of its two, and no second command)
            const borg13command& c = dat->commands_pointer[a.toCheck];
            if (a.toCheck >= dat->CmdCount || (c.bitmask & 7) != kTypePlain || c.children[0] != a.toCheckChildren[1] ||
                c.children[1] != 0xFF || c.ops[1].com != 0)
                linksOk = false;
        }
        if (!linksOk || a.romCount + a.lines.size() > 0xFE) continue;
        Added& out = sAdded[index];
        out.lines.assign(dat->commands_pointer, dat->commands_pointer + dat->CmdCount);
        out.text.assign(dat->text, dat->text + dat->baseTextSize);
        for (const NewLine& n : a.lines) {
            borg13command c;
            memset(&c, 0, sizeof c);
            c.ops[0].com = B13Com_SetEnt;
            c.ops[0].val = n.speaker;
            if (n.com2) {
                c.ops[1].com = n.com2;
                c.ops[1].val = n.val2;
            }
            c.text_marker = (s16)out.text.size();
            out.text.insert(out.text.end(), n.text, n.text + strlen(n.text) + 1);
            c.minValue = n.minValue;
            c.maxValue = n.maxValue;
            memset(c.children, 0xFF, sizeof c.children);
            for (int k = 0; k < 3; k++) c.children[k] = n.children[k];
            c.bitmask = n.type;
            out.lines.push_back(c);
        }
        for (const LinkPatch& l : a.links) out.lines[l.line].children[0] = l.newChild;
        if (a.toCheck != 0xFF) {
            borg13command& c = out.lines[a.toCheck];
            c.ops[1].com = B13Com_CheckPartyGoldU16;
            c.ops[1].val = 0;
            c.bitmask = (u8)((c.bitmask & ~7) | kTypeCheck);
            c.children[0] = a.toCheckChildren[0];
            c.children[1] = a.toCheckChildren[1];
            changed++;
        }
        for (const RangePatch& r : a.ranges) {
            out.lines[r.line].minValue = r.minValue;
            out.lines[r.line].maxValue = r.maxValue;
        }
        dat->commands_pointer = out.lines.data();
        dat->text = out.text.data();
        dat->CmdCount = (u8)out.lines.size();
        changed += (int)(a.lines.size() + a.links.size() + a.ranges.size());
    }
    return changed;
}

} // namespace

int Port_PatchDialogue(u32 index, Borg13Data* dat) {
    if (!dat || !dat->commands_pointer) return 0;
    int changed = AddLines(index, dat);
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
