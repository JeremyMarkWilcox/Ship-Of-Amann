// =============================================================================
// Debug system: on-screen debug text ("N64Print")
//
// In the debug build this shows a box of debug messages on screen. Press L to
// fade it, and R+Start to switch it on or off. In the retail game (this ROM)
// almost all of it was compiled out with `#if DEBUGVER`, so most functions
// here are empty or return a fixed value.
// The debug-build code is kept below so the original behaviour stays readable.
//
// Used by: the main loop and many menus (through the N64PRINT() macro).
//
// ROM: 0x278D0-0x27950 (Rev 1), 0x279A0-0x27A20 (v1.0)
// =============================================================================
// BUILD: n64print 278d0   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "debug/N64Print.h"
#include "port/controls_help.h"

// Turn the debug text on or off and remember the old setting (UnkB restores it).
void N64Print::UnkA(s32 unused, u16 show) {
    ofunc_value = show_debug_queue;
    show_debug_queue = show & 1;
}

// Restore the setting that UnkA saved.
void N64Print::UnkB(void) {
    show_debug_queue = ofunc_value;
}

// Controller shortcuts for the debug text (debug build only).
void N64Print::Toggle(N64PrintStruct* print, controller_aidyn* cont) {
#if DEBUGVER
    if (cont->pressed & L_BUTTON) {   // L: toggle the text alpha (color.w)
        if (print->color.w <= 0.0) print->color.w = 60.0f;
        else print->color.w = 1.0f;
    }
    if ((cont->held & R_BUTTON) && (cont->pressed & START_BUTTON)) {
        cont->pressed &= ~START_BUTTON;
        show_debug_queue ^= 1;
    }
#endif
}

// Empty the debug text (debug build only).
void N64Print::Clear(void) {
#if DEBUGVER
    char* text = gN64PrintP->text;
    for (s16 i = 0; i < 10; i++) *text++ = '\n';
#endif
}

// Set up the debug text box. The retail game has none.
void N64Print::Init(N64PrintStruct* print) {
#if DEBUGVER
    gN64PrintP = print;
    ALLOCS(gN64PrintP->text, 370, 141);
    // the text colour: x, y, z, w = red, green, blue, alpha
    gN64PrintP->color.x = 1.0f;
    gN64PrintP->color.y = 1.0f;
    gN64PrintP->color.z = 1.0f;
    gN64PrintP->color.w = 0.0;
    gN64PrintP->ShortA = 0;
    Clear();
#else
    gN64PrintP = NULL;
#endif
}

// Free the debug text box (debug build only).
void N64Print::Free(void) {
#if DEBUGVER
    if (gN64PrintP) {
        HFREE(gN64PrintP->text, 160);
        N64PrintStruct* print = gN64PrintP;
        gN64PrintP = NULL;
        print->text = NULL;
    }
#endif
}

// Find where the `count`-th `stop` character ends in `text` (debug build only).
// The retail game always returns NULL.
char* N64Print::CleanText(char* text, char stop, s16 count) {
#if DEBUGVER
    s16 left = count;
    if (left < 1) return text;
    for (s32 i = 0; ; i++) {
        char c = text[i];
        if (c == 0) return text + i;
        if (c == stop) {
            left--;
            if (left < 1) return text + i + 1;
        }
    }
#else
    return NULL;
#endif
}

// Check a message before printing it (debug build only).
void N64Print::PrintCheck(char* text) {
}

// Add a message to the debug text. In the retail game the macro N64PRINT()
// calls this without the text, and it does nothing.
#if DEBUGVER
void N64Print::Print(char* text) {
}
#else
void N64Print::Print() {
}
#endif

// Draw the debug text into the display list `gfx` and return the new end.
// The retail game draws nothing and returns `gfx` unchanged.
Gfx* N64Print::Draw(Gfx* gfx, s16 delta) {
    return Port_ControlsDraw(gfx);   // PORT (S11): the controls pop-up, over every screen (every state ends here)
}
