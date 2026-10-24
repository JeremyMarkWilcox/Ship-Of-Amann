// =============================================================================
// Game: game state flags (event flags) and their rules
//
// The game remembers story progress in thousands of flags (GameStateFunnel).
// The first ones are plain bits. The others are computed from other flags by
// a rule, for example "set when at least 3 of these flags are set" or "set
// when all of these flags are set". ProcessGameStates() re-checks every
// computed flag whenever something changed, until nothing changes any more.
// Turning on a journal flag also marks "new journal entry".
//
// Used by: gameStateFunnel.cpp (setEventFlag/getEventFlag), the save code
// (gamestatefilehandler.cpp), dialogue and quest code.
//
// The two tables gamestateShortBitfeild / gamestateShortANDfeild belong to
// this file, but stay in the data block for now (declared extern in
// eventFlag.h).
//
// ROM: 0xCBA30-0xCC020 (Rev 1); yaml name "gamestatelib"
// =============================================================================
// BUILD: gamestatelib cba30   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "game/game.h" // PORT: declares SetNewJounalEntry (used here)

// Does nothing.
void Ofunc_NOOP(void) {}

// Unused: look `key` up in the sorted (value, key) pairs at sortedPairs (binary
// search). Returns the value, or 0xFFFF if not found.
u16 FindSortedPairValue(GameStateFunnel* states, u16 key) {
    u16* pairs = states->sortedPairs;
    if (pairs == NULL) return 0xFFFF;
    u16 low = 0;
    u16 high = states->flagTotal - 1;
    if (key == 0xFFFF) return 0xFFFF;
    do {
        u32 middle = (u32)(low + high) >> 1;
        if (key < pairs[middle * 2 + 1]) high = middle - 1;
        else if (key > pairs[middle * 2 + 1]) low = middle + 1;
        else return pairs[middle * 2];
    } while (low <= high);
    return 0xFFFF;
}

// After loading: the pointers in the struct are stored as offsets from its
// start; turn them into real pointers, then compute all flags.
void setGSF_pointers(GameStateFunnel* states) {
    states->other_pointer = (u16*)((uintptr_t)states->other_pointer + (uintptr_t)states);
    states->States_pointer = (Struct_State*)((uintptr_t)states->States_pointer + (uintptr_t)states);
    set_gamestateFunnel_f(states);
}

// The input value of a computed flag: its list of input flags turned into
// a count (FLAG_CNT) or a bit mask (one bit per input flag that is set).
u16 gameStateBitmask(GameStateFunnel* states, Struct_State* state) {
    if (state->type >= FLAG_BIT) return 0;
    u16 value = 0;
    EventFlag* inputs = states->other_pointer + state->shortB;
    for (u16 i = 0; i < state->length; i++) {
        EventFlag input = *inputs++;
        if (input != 0xFFFF && get_EventFlag(states, input)) {
            if (state->type == FLAG_CNT) value++;
            else value |= gamestateShortBitfeild[i];
        }
    }
    return value;
}

// Count the bits that are set in `bits`.
u16 gamestate_func_with_ANDgate(u16 bits) {
    u16 count = 0;
    for (u16 i = 0; i < 16; i++) {
        if (bits & 1) count++;
        bits >>= 1;
    }
    return count;
}

// Report a bad rule (only the debug build shows it). The retail calls still
// pass the rule's command and input value (they decide the registers).
void GameStateCrash(const char* text, u8 command, u16 value) {
#if DEBUGVER
    CRASH("gamestatelib.cpp::\nProcessGameStates", text);
#endif
}

// Re-compute every computed flag (from bitFlags on) until nothing changes.
void ProcessGameStates(GameStateFunnel* states) {
    while (states->flag) {
        states->flag = 0;
        for (EventFlag flag = states->bitFlags; flag < states->flagTotal; flag++) {
            Struct_State* state = get_struct_state(states, flag);
            u16 value = gameStateBitmask(states, state);
            u16 bit = 0;
            switch (state->type) {
                case FLAG_LOG:   // logic on the input bits (only the first `length` bits count)
                    switch (state->command) {
                        default: GameStateCrash("ERROR:  Invalid LOG Command:", state->command, value); break;
                        case FLAG_AND: if ((gamestateShortANDfeild[state->length] & value) == gamestateShortANDfeild[state->length]) bit = 1; break;  // all set
                        case FLAG_IOR: if (gamestateShortANDfeild[state->length] & value) bit = 1; break;  // any set
                        case FLAG_EOR: if (gamestate_func_with_ANDgate(gamestateShortANDfeild[state->length] & value) == 1) bit = 1; break;  // exactly one set
                        case FLAG_NOT: if ((gamestateShortANDfeild[state->length] & value) == 0) bit = 1; break;  // none set
                        case FLAG_MSK: if ((gamestateShortANDfeild[state->length] & value) == state->shortA) bit = 1; break;  // exactly the bits in shortA
                    }
                    break;
                case FLAG_VAL:   // compare the input value with shortA
                    switch (state->command) {
                        default: GameStateCrash("ERROR:  Invalid VAL Command:", state->command, value); break;
                        case FLAG_EQU: if (value == state->shortA) bit = 1; break;
                        case FLAG_GRT: if (value > state->shortA) bit = 1; break;
                        case FLAG_LST: if (value < state->shortA) bit = 1; break;
                        case FLAG_NEQ: if (value != state->shortA) bit = 1; break;
                    }
                    break;
                case FLAG_CNT:   // compare the number of set inputs with shortA
                    switch (state->command) {
                        default: GameStateCrash("ERROR:  Invalid CNT Command:", state->command, value); break;
                        case FLAG_EQU: if (value == state->shortA) bit = 1; break;
                        case FLAG_GRT: if (value > state->shortA) bit = 1; break;
                        case FLAG_LST: if (value < state->shortA) bit = 1; break;
                        case FLAG_NEQ: if (value != state->shortA) bit = 1; break;
                    }
                    break;
                default:
                    CRASH("gamestatelib.cpp::\nProcessGameStates", "Unknown Game State Type");
            }
            set_journalentry_flag(states, flag, bit);
        }
    }
}

// Something changed: compute all flags again.
void set_gamestateFunnel_f(GameStateFunnel* states) {
    states->flag = 1;
    ProcessGameStates(states);
}

// Set or clear a flag. If it changed, the computed flags must be re-checked;
// a journal flag turning on also adds a new journal entry. Returns the old value.
u8 set_journalentry_flag(GameStateFunnel* states, EventFlag flag, u16 bit) {
    Struct_State* state = &states->States_pointer[flag];
    u8 old = state->Flag;
    if (old != bit) {
        state->Flag = bit;
        states->flag = 1;
        if (flag >= FLAG_JournalFlag && bit) {
            states->States_pointer[FLAG_NewJournalEntry].Flag = true;
            SetNewJounalEntry((s16)(flag - FLAG_JournalFlag));
        }
    }
    return old;
}

// Read a flag; computed flags are brought up to date first.
u8 get_eventFlag_(GameStateFunnel* states, EventFlag flag) {
    Struct_State* state = &states->States_pointer[flag];
    if (state->type != FLAG_BIT && states->flag) ProcessGameStates(states);
    return state->Flag;
}

// Read a flag as it is.
u8 get_EventFlag(GameStateFunnel* states, EventFlag flag) {
    Struct_State* state = &states->States_pointer[flag];
    return state->Flag;
}

// The rule of a flag.
Struct_State* get_struct_state(GameStateFunnel* states, EventFlag flag) {
    return &states->States_pointer[flag];
}
