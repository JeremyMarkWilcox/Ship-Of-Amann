// =============================================================================
// Dialogue: running a conversation script (Borg 13) line by line
//
// A conversation is a tree of lines. Each line has up to 4 script commands, a
// text, and up to 8 child lines. A line's type (bits 0-2 of its bitmask) says
// how the next line is picked:
//   0  a plain line: show it and go on to its first child
//   1  a yes/no check: a "check" command gives a value; child 0 or 1 follows
//   2  a case: a check gives a value; the children whose value range holds it
//      follow (if several fit, they are offered as choices)
//   3  a tree: show the line, then offer every child as a choice
// Script commands are handed to three callbacks that the dialogue mode sets:
// camera and actor commands (A), checks that give a value (B) and actions
// such as flags, gold, items or starting a shop (C).
// The lines to show are collected in dialougeInstance::diags.
// (The debug build names this file "./src/dialog.cpp".)
//
// Used by: the dialogue mode (dialoug.cpp, DialougeClass).
//
// ROM: 0xAC690-0xADC50 (Rev 1); yaml name "dialoug"
// =============================================================================
// BUILD: dialoug ac690

#include "globals.h"
#include "include_rom.h"
#include "dialogue/dialoug.h"
#include "engine/crash.h"
#include "port/port_log.h"   // PORT (the dialogue tour)

// Set the camera and actor command handler.
void set_dialougprecallback(DialogCallback f) {
    d_func_A_pointer = f;
}

// Set the handler for checks that give a value.
void set_dialoug_func_b(DialogCallback2 f) {
    d_func_B_pointer = f;
}

// Set the action command handler.
void set_dialoug_func_c(DialogCallback f) {
    d_func_C_pointer = f;
}

// The type of a line: 0 plain, 1 yes/no check, 2 case, 3 tree.
u8 check_command_bitmask(Borg13Data* dat, u8 line) {
    u8 bits = dat->commands_pointer[line].bitmask;
    u8 test = bits & 1;   // (written this way to match the original: one test variable for all three bits)
    if (test) return 0;
    test = bits & 2;
    if (test) return 1;
    test = bits & 4;
    if (test) return 2;
    return 3;
}

// The text of a line.
char* get_borg_13_text(Borg13Data* dat, u8 line) {
    return dat->text + dat->commands_pointer[line].text_marker;
}

// Mark a line as shown; returns its bitmask.
u8 command_bitmask_6(Borg13Data* dat, u8 line) {
    Port_Log("dialogue %u line %u", dat->ID, line);   // PORT (the dialogue tour): every line a conversation reaches
    dat->commands_pointer[line].bitmask |= 0x80;
    return dat->commands_pointer[line].bitmask;
}

// Was a line shown already?
u8 command_bitmask_7(Borg13Data* dat, u8 line) {
    return dat->commands_pointer[line].bitmask >> 7;
}

// PORT FIX: run a line's action command; true if the conversation must stop here: the command waits (nextNode), or it ended
// the conversation. Ending one (a shop, a fight, a goodbye) frees the dialogue mode, and `inst` with it: the original then
// read the freed instance, which only still held its marks because nothing had taken the memory yet.
static bool ActionStops(dialougeInstance* inst, Borg13Data* dat, u8 line) {
    dialougemode_struct* mode = dialougemode_pointer;
    dialoug_func_c_check(inst, dat, line);
    if (mode && dialougemode_pointer != mode) return true;   // ended, and freed
    return inst->nextNode != 0xFF;
}

// Run a line's action commands if no action is waiting (else clear the
// waiting one). True if the conversation must stop here: an action is now
// waiting, or the conversation ended.
bool DialogRunLineActions(dialougeInstance* inst, Borg13Data* dat, u8 line) {
    if (inst->nextNode == 0xFF) {
        if (ActionStops(inst, dat, line)) return true;
    }
    else inst->nextNode = 0xFF;
    return inst->borg13End == 1;
}

// Mark every line as not shown.
void DialogClearShownFlags(Borg13Data* dat) {
    for (int i = 0; i < dat->CmdCount; i++)
        dat->commands_pointer[i].bitmask &= ~0x80;
}

// Go on from `line` (after the player picked it): run it and collect the next
// lines to show. Returns the line the conversation is at.
u8 dialogNode_func_2(dialougeInstance* inst, Borg13Data* dat, u8 line) {
    char* text;
    u8 child;
    int i;
    if (DialogRunLineActions(inst, dat, line)) return 0;
    command_bitmask_6(dat, line);
    // a value from an earlier check picks the child whose range holds it
    if (inst->checkValue != 0xFFFF) {
        child = dat->commands_pointer[line].children[0];
        i = 0;
        while (child != 0xFF) {
            if (dat->commands_pointer[child].minValue <= inst->checkValue &&
                (inst->checkValue <= dat->commands_pointer[child].maxValue || dat->commands_pointer[child].maxValue == 65000) &&
                (!command_bitmask_7(dat, child) || dat->start_func == 2 || dat->start_func == 4)) {
                inst->checkValue = 0xFFFF;
                Dialoug_commands(inst, dat, child);
                text = get_borg_13_text(dat, child);
                if (*text == '\0') return dialogNode_func_2(inst, dat, child);
                DialogAddLine(inst, dat, child, text);
                return child;
            }
            if (++i >= 8) break;
            child = dat->commands_pointer[line].children[i];
        }
    }
    u8 type = check_command_bitmask(dat, line);
    switch (type) {
    case 0: {
        line = dat->commands_pointer[line].children[0];
        if (line == 0xFF && inst->treeLine != 0xFF) line = inst->treeLine;
        type = check_command_bitmask(dat, line);
        if (type == 3) {
            // a tree: show it, then every child as a choice
            inst->treeLine = line;
            text = get_borg_13_text(dat, line);
            if (*text == '\0') {
                CRASH("./src/dialog.cpp", "Need text in top node of Tree");
                inst->borg13End = 1;
                return 0;
            }
            Dialoug_commands(inst, dat, line);
            if (ActionStops(inst, dat, line)) return 0;   // PORT FIX: (was the check, then nextNode)
            DialogAddLine(inst, dat, line, text);
            child = dat->commands_pointer[line].children[0];
            i = 0;
            while (child != 0xFF) {
                if (!command_bitmask_7(dat, child) || dat->start_func == 2 || dat->start_func == 4) {
                    Dialoug_commands(inst, dat, child);
                    text = get_borg_13_text(dat, child);
                    if (text == NULL) return dialogNode_func_2(inst, dat, child);
                    DialogAddLine(inst, dat, child, text);
                }
                if (++i >= 8) break;
                child = dat->commands_pointer[line].children[i];
            }
            return child;
        }
        if (type == 2) {
            // a case: show it, then the children whose range holds the value
            inst->treeLine = line;
            text = get_borg_13_text(dat, line);
            if (*text == '\0') {
                CRASH("./src/dialog.cpp", "Need text in top node of Case");
                inst->borg13End = 1;
                return 0;
            }
            Dialoug_commands(inst, dat, line);
            if (ActionStops(inst, dat, line)) return 0;   // PORT FIX: (was the check, then nextNode)
            DialogAddLine(inst, dat, line, text);
            int value = dialoug_func_b_check(inst, dat, line);
            int fits = 0;
            child = dat->commands_pointer[line].children[0];
            i = 0;
            while (child != 0xFF) {
                if (dat->commands_pointer[child].minValue <= value &&
                    (value <= dat->commands_pointer[child].maxValue || dat->commands_pointer[child].maxValue == 65000))
                    fits++;
                if (++i >= 8) break;
                child = dat->commands_pointer[line].children[i];
            }
            if (fits >= 2) {
                child = dat->commands_pointer[line].children[0];
                i = 0;
                while (child != 0xFF) {
                    if (dat->commands_pointer[child].minValue <= value &&
                        (value <= dat->commands_pointer[child].maxValue || dat->commands_pointer[child].maxValue == 65000) &&
                        (!command_bitmask_7(dat, child) || dat->start_func == 2 || dat->start_func == 4)) {
                        Dialoug_commands(inst, dat, child);
                        text = get_borg_13_text(dat, child);
                        if (text == NULL) return dialogNode_func_2(inst, dat, child);
                        DialogAddLine(inst, dat, child, text);
                    }
                    if (++i >= 8) break;
                    child = dat->commands_pointer[line].children[i];
                }
            }
            else inst->checkValue = value;   // one (or no) child: keep the value for the next call
            return child;
        }
        // any other line: run it; an empty one goes straight on
        Dialoug_commands(inst, dat, line);
        text = get_borg_13_text(dat, line);
        if (*text == '\0') return dialogNode_func_2(inst, dat, line);
        DialogAddLine(inst, dat, line, text);
        return line;
    }
    case 1: {
        // a yes/no check: child 0 for 1, else child 1
        if (dialoug_func_b_check(inst, dat, line) == 1) child = dat->commands_pointer[line].children[0];
        else child = dat->commands_pointer[line].children[1];
        Dialoug_commands(inst, dat, child);
        text = get_borg_13_text(dat, child);
        if (*text == '\0') return dialogNode_func_2(inst, dat, child);
        DialogAddLine(inst, dat, child, text);
        return line;
    }
    case 2:
    case 3:
        CRASH("./src/dialog.cpp", "Invalid node to evaluate");
        inst->borg13End = 1;
        return 0;
    default:
        return 0;
    }
}

// Start a conversation at line 0: run it and collect the first lines to show.
// Returns the line the conversation is at.
u8 DialogNode_func(dialougeInstance* inst, Borg13Data* dat) {
    u8 line = 0;   // the conversation starts at line 0
    char* text;
    u8 child;
    int i;
    inst->borg13End = 0;
    command_bitmask_6(dat, line);
    Dialoug_commands(inst, dat, line);
    switch (check_command_bitmask(dat, line)) {
    case 0:
        text = get_borg_13_text(dat, line);
        if (*text == '\0') return dialogNode_func_2(inst, dat, line);
        DialogAddLine(inst, dat, line, text);
        return 0;
    case 3:
        // a tree: show it, then every child as a choice
        inst->treeLine = 0;
        text = get_borg_13_text(dat, line);
        if (*text == '\0') CRASH("./src/dialog.cpp", "Need text in top node of Case");
        if (ActionStops(inst, dat, line)) return 0;   // PORT FIX: (was the check, then nextNode)
        DialogAddLine(inst, dat, line, text);
        child = dat->commands_pointer[line].children[0];
        i = 0;
        while (child != 0xFF) {
            if (!command_bitmask_7(dat, child) || dat->start_func == 2 || dat->start_func == 4) {
                Dialoug_commands(inst, dat, child);
                text = get_borg_13_text(dat, child);
                if (text == NULL) return dialogNode_func_2(inst, dat, child);
                DialogAddLine(inst, dat, child, text);
            }
            if (++i >= 8) break;
            child = dat->commands_pointer[line].children[i];
        }
        return child;
    case 1:
        // a yes/no check: child 0 for 1, else child 1
        if (dialoug_func_b_check(inst, dat, line) == 1) child = dat->commands_pointer[line].children[0];
        else child = dat->commands_pointer[line].children[1];
        Dialoug_commands(inst, dat, child);
        text = get_borg_13_text(dat, child);
        if (*text == '\0') return dialogNode_func_2(inst, dat, child);
        DialogAddLine(inst, dat, child, text);
        return child;
    case 2: {
        // a case: show it, then the children whose range holds the value
        inst->treeLine = 0;
        text = get_borg_13_text(dat, line);
        if (*text == '\0') CRASH("./src/dialog.cpp", "Need text in top node of Case");
        if (ActionStops(inst, dat, line)) return 0;   // PORT FIX: (was the check, then nextNode)
        DialogAddLine(inst, dat, line, text);
        int value = dialoug_func_b_check(inst, dat, line);
        int fits = 0;
        child = dat->commands_pointer[line].children[0];
        i = 0;
        while (child != 0xFF) {
            if (dat->commands_pointer[child].minValue <= value &&
                (value <= dat->commands_pointer[child].maxValue || dat->commands_pointer[child].maxValue == 65000))
                fits++;
            if (++i >= 8) break;
            child = dat->commands_pointer[line].children[i];
        }
        if (fits >= 2) {
            child = dat->commands_pointer[line].children[0];
            i = 0;
            while (child != 0xFF) {
                if (dat->commands_pointer[child].minValue <= value &&
                    (value <= dat->commands_pointer[child].maxValue || dat->commands_pointer[child].maxValue == 65000) &&
                    (!command_bitmask_7(dat, child) || dat->start_func == 2 || dat->start_func == 4)) {
                    Dialoug_commands(inst, dat, child);
                    text = get_borg_13_text(dat, child);
                    if (text == NULL) return dialogNode_func_2(inst, dat, child);
                    DialogAddLine(inst, dat, child, text);
                }
                if (++i >= 8) break;
                child = dat->commands_pointer[line].children[i];
            }
        }
        else inst->checkValue = value;
        return child;
    }
    default:
        return 0;
    }
}

// Run a line's first "check" command (through callback B) and return its
// value (0 if the line has none).
int dialoug_func_b_check(dialougeInstance* inst, Borg13Data* dat, u8 line) {
    int done = false;
    int value = 0;
    u8 i = 0;   // (set here and again in the loop: the ROM copies this zero from value's register)
    for (i = 0; i < 4; i++) {
        switch (dat->commands_pointer[line].ops[i].com) {
        case 0:
            done = true;
            break;
        default:
            // PORT: an if (was a GCC case range, "case B13Com_CheckMemberInParty ... B13Com_CheckPartyGoldU16:")
            if (dat->commands_pointer[line].ops[i].com >= B13Com_CheckMemberInParty &&
                dat->commands_pointer[line].ops[i].com <= B13Com_CheckPartyGoldU16) {
                value = d_func_B_pointer(inst, dat, dat->commands_pointer[line].ops[i].com, dat->commands_pointer[line].ops[i].val);
                done = true;
            }
            break;
        }
        if (done) break;
    }
    return value;
}

// Run a line's setup commands: who speaks, monsters for a fight, battle
// settings, and the camera and actor commands (through callback A).
void Dialoug_commands(dialougeInstance* inst, Borg13Data* dat, u8 line) {
    int done = false;
    u8 i;
    if (line == 0xFF) return;
    for (i = 0; i < 4; i++) {
        if (dat->commands_pointer[line].ops[i].com == 0) break;
        if (dat->commands_pointer[line].ops[i].com == B13Com_SetEnt) {
            inst->Entid = dat->commands_pointer[line].ops[i].val;
            break;
        }
    }
    for (i = 0; i < 4; i++) {
        switch (dat->commands_pointer[line].ops[i].com) {
        case 0:
            done = true;
            break;
        case B13Com_15:
            inst->cameraTime = dat->commands_pointer[line].ops[i].val;
            break;
        case B13Com_LoadMonster: {
            u8 k = 0;
            int found = false;
            for (; !found; k++) {
                if (k == 12) {
                    CRASH("./src/dialog.cpp", "Dialog LoadMonster command: Too many monsters");
                    found = true;
                    break;   // PORT: (CRASH doesn't return) don't read past encounterEnemies' 12 entries
                }
                if (inst->encounterEnemies[k] == 0) {
                    found = true;
                    inst->encounterEnemies[k] = dat->commands_pointer[line].ops[i].val;
                }
            }
            break;
        }
        case B13Com_SetCollideByte:
            inst->collisionByte = dat->commands_pointer[line].ops[i].val;
            break;
        case B13Com_SetBattlefield:
            inst->battlefeild = dat->commands_pointer[line].ops[i].val;
            break;
        case B13Com_setAniByte:
            inst->aniByte = dat->commands_pointer[line].ops[i].val;
            break;
        case B13Com_60:
            DialogClearShownFlags(dat);
            break;
        }
        if (done) break;
    }
    done = false;
    for (i = 0; i < 4; i++) {
        switch (dat->commands_pointer[line].ops[i].com) {
        case 0:
            done = true;
            break;
        // these take a reference point of the scene
        case B13Com_CameraCutTo:
        case B13Com_CameraOn:
        case B13Com_CameraAngleTo:
        case B13Com_CameraPanTo:
        case B13Com_CameraSineTo:
        case B13Com_SetActorFacing:
        case B13Com_CreateActor:
            d_func_A_pointer(inst, dat, dat->commands_pointer[line].ops[i].com,
                             dat->commands_pointer[line].ops[i].val + inst->RefpointID);
            break;
        // these take an actor
        case B13Com_CutToPOV:
        case B13Com_CameraOnPOV:
        case B13Com_CameraAngleToPOV:
        case B13Com_CameraPanToPOV:
        case B13Com_CameraSineToPOV:
        case B13Com_CameraTrackOn:
            d_func_A_pointer(inst, dat, dat->commands_pointer[line].ops[i].com, dat->commands_pointer[line].ops[i].val);
            break;
        }
        if (done) break;
    }
}

// Run a line's first action command (through callback C). Walking, running
// and some others make the conversation wait (nextNode); ending commands end
// it.
void dialoug_func_c_check(dialougeInstance* inst, Borg13Data* dat, u8 line) {
    u8 i = 0;
    int done = false;
    if (line != 0xFF) {
    for (i = 0; i < 4; i++) {
        switch (dat->commands_pointer[line].ops[i].com) {
        case 0:
            done = true;
            break;
        case B13Com_ActorWalk:
        case B13Com_ActorRun:
            inst->nextNode = line;
            d_func_C_pointer(inst, dat, dat->commands_pointer[line].ops[i].com,
                             dat->commands_pointer[line].ops[i].val + inst->RefpointID);
            done = true;
            break;
        case B13Com_ApplyStimulus:
        case B13Com_RandDialog:
        case B13Com_57:
        case B13Com_58:
            inst->nextNode = line;
            d_func_C_pointer(inst, dat, dat->commands_pointer[line].ops[i].com, dat->commands_pointer[line].ops[i].val);
            done = true;
            break;
        case B13Com_EndDialoug:
        case B13Com_Shop:
        case B13Com_Battle:
        case B13Com_Train:
        case B13Com_CampHeal:
            inst->borg13End = 1;
            // fall through
        case B13Com_SetFlag:
        case B13Com_UnsetFlag:
        case B13Com_Fade35:
        case B13Com_AddGold:
        case B13Com_TakeGold:
        case B13Com_AddItem:
        case B13Com_TakeItem:
        case B13Com_PlaySFX:
        case B13Com_AddMember:
        case B13Com_RemoveMember:
        case B13Com_Unimplemented49:
        case B13Com_ShowItem:
        case B13Com_HideItem:
        case B13Com_53:
        case B13Com_AddExp:
            d_func_C_pointer(inst, dat, dat->commands_pointer[line].ops[i].com, dat->commands_pointer[line].ops[i].val);
            done = true;
            break;
        }
        if (done) break;
    }
    }
}

// Add a line to show, spoken by the current speaker. Returns its slot, or -1
// if all 9 are taken.
int DialogAddLine(dialougeInstance* inst, Borg13Data* dat, u8 line, char* text) {
    for (int i = 0; i < 9; i++) {
        if (inst->diags[i].next == 0xFF) {
            Port_Log("dialogue %u shows line %u (speaker %04X)", dat->ID, line, inst->Entid);   // PORT (the dialogue tour)
            inst->diags[i].next = line;
            inst->diags[i].txt = text;
            inst->diags[i].ent_ID = inst->Entid;
            return i;
        }
    }
    return -1;
}

// Clear the lines to show.
void DialogClearLines(dialougeInstance* inst) {
    for (int i = 0; i < 9; i++) {
        inst->diags[i].next = 0xFF;
        inst->diags[i].txt = NULL;
        inst->diags[i].ent_ID = 0;
    }
}

// Copy the script's actors (player pointer and ID) into the conversation;
// the other slots of the 16 are cleared.
void get_dialouge_actors(dialougeInstance* inst, Borg13Data* dat) {
    int i;
    for (i = 0; i < dat->ActorCount; i++) {
        // each script actor: playerData* (2 shorts), ID, padding
        inst->actors[i].id = dat->actors[i][2];
        // PORT: the slot is 4 bytes in the file (an N64 pointer); reading a PC pointer there took the ID too
        // (A4 M5: the first conversation crashed). It is 0 in every file (check mode, D11's sweep): the actors
        // start with no player, which the script's CreateActor makes.
        u32 slot = ((u32)dat->actors[i][0] << 16) | dat->actors[i][1];
        if (slot != 0) CRASH("DialogNode.cpp::get_dialouge_actors", "a script actor holds an N64 pointer");
        inst->actors[i].pPlayer = NULL;
    }
    for (i = dat->ActorCount; i < 16; i++) {
        inst->actors[i].id = 0;
        inst->actors[i].pPlayer = NULL;
    }
}

// Reset a conversation at reference point `refPointID`.
void ResetDialogAtRefPoint(dialougeInstance* inst, Borg13Data* dat, u16 refPointID) {
    int i;
    inst->RefpointID = refPointID;
    inst->cameraTime = 60;
    inst->nextNode = 0xFF;
    inst->treeLine = 0xFF;
    inst->Entid = 0;
    inst->borg13End = 0;
    inst->actorsLoaded = false;
    inst->battlefeild = 0;
    inst->collisionByte = 0;
    inst->aniByte = 0;
    inst->checkValue = 0xFFFF;
    for (i = 11; i >= 0; i--) inst->encounterEnemies[i] = 0;
    for (i = 0; i < 9; i++) {
        inst->diags[i].next = 0xFF;
        inst->diags[i].txt = NULL;
        inst->diags[i].ent_ID = 0;
    }
}

// The next step of a conversation: the first call loads the actors and starts
// at line 0, later calls go on from `line`. (No result: the ROM's callers only
// read the lines it collects.)
void NextDialogStep(dialougeInstance* inst, Borg13Data* dat, u8 line) {
    DialogClearLines(inst);
    if (inst->actorsLoaded) dialogNode_func_2(inst, dat, line);
    else {
        dialougemode_struct* mode = dialougemode_pointer;
        get_dialouge_actors(inst, dat);
        DialogNode_func(inst, dat);
        if (mode && dialougemode_pointer != mode) return;   // PORT FIX: it ended at once, `inst` is freed (ActionStops)
        inst->actorsLoaded = true;
    }
}

// (Unused, empty.)
void Ofunc_800b6d30(void) {}

// (Unused) Copy the values of every "unimplemented 49" and "random dialogue"
// command into `out`; returns how many. (It walks the lines as one array of
// 8-byte slots: a line is 7 of them, its 4 commands first.)
int DialogGetCommandValues(Borg13Data* dat, u16* out) {
    int count = 0;
    for (int i = 0; i < dat->CmdCount; i++) {
        for (int j = 0; j < 4; j++) {
            Borg13Op* op = &dat->commands_pointer->ops[i * 7 + j];
            switch (op->com) {
            case B13Com_Unimplemented49:
            case B13Com_RandDialog:
                out[count++] = op->val;
            }
        }
    }
    return count;
}

// (Unused) The reverse: write `values` back into those commands, stopping
// after index `last`; returns how many were written.
int DialogSetCommandValues(Borg13Data* dat, u16* values, int last) {
    int count = 0;
    for (int i = 0; i < dat->CmdCount; i++) {
        for (int j = 0; j < 4; j++) {
            Borg13Op* op = &dat->commands_pointer->ops[i * 7 + j];
            switch (op->com) {
            case B13Com_Unimplemented49:
            case B13Com_RandDialog:
                if (last < count) return count;
                op->val = values[count++];
            }
        }
    }
    return count;
}

// (Debug) Show the line at `fraction` (0 to 1) of the script. False if the
// fraction is out of range or the script is empty.
bool ShowDialogLineAt(dialougeInstance* inst, Borg13Data* dat, float fraction) {
    int line;
    if (fraction < 0.0f) return false;
    if (1.0f < fraction) return false;
    if (dat->CmdCount == 0) return false;
    DialogClearLines(inst);
    if (fraction == 1.0f) line = dat->CmdCount - 1;
    else line = fraction / (1.0f / dat->CmdCount);
    DialogAddLine(inst, dat, inst->nextNode, get_borg_13_text(dat, line));
    return true;
}
