// =============================================================================
// Menus: the credits (WidgetCredits)
//
// Shows the game's credits, from the main menu or after the end of the game.
// The 132 credit lines come from a string table in the ROM. They are grouped:
// the first line of each group is a yellow title, the next lines (white) are
// its children. Each group fades in at the middle of the screen, stays for a
// while and fades out; from the group of line 29 on, the rest scrolls up the
// screen. After the end of the game, "THE END" fades in and out at the end.
// The credits music plays while the menu is open; the game's own music and
// sound volumes are put back when it closes. Any of A, B or Start ends the
// credits early (not after the end of the game).
//
// States (creditState): 0 start, 1 groups fading in and out, 2 scrolling,
// 3 "THE END", 4 done.
//
// Used by: the main menu and the end of the game.
//
// ROM: 0x2CBE0-0x2D940 (Rev 1)
// Data: the line break table and float constants at 0x800CF050-0x800CF0AC,
//   then WidgetCredits' vtable (0x800CF0B0). The credit strings are at ROM
//   0x1FEEA20-0x1FEF140.
// =============================================================================
// BUILD: widget/credits 2cbe0   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "game/romstring.h"
#include "world/sky.h"
#include "audio/SFX.h"
#include "borg/borg12.h"
#include "ui/widgets/credits.h"
#include "ui/widgets/WidgetClipText.h"
#include "port/rom_offsets.h"   // PORT: ROM positions as offsets

static u8* const credits_ROM_START = ROM_PTR(u8, credits_ROM_START_OFFSET);   // the credit strings  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC
static u8* const credits_ROM_END = ROM_PTR(u8, credits_ROM_END_OFFSET);  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC
extern u32 creditsTheEndShown;   // "THE END" was linked (its definition waits in src/pending_globals/credits.cpp)

#define CREDIT_LINES 132    // lines in the credits; string 132 is "THE END"
#define CREDITS_SPEED 2     // fade speed (the debug build uses 5)

// Set up the credits: make the line widgets, mute the game's music and start
// the credits music.
WidgetCredits::WidgetCredits() : WidgetMenu() {
    creditState = 0;
    THEEND = NULL;
    scrollSpeed = 1;
    timer = 1;
    // The number of the first line of each group (a title).
    u8 lineBreaks[] = {
        0, 1, 4, 6, 8, 10, 12, 14, 16, 18, 20, 22, 24, 29, 36, 38, 44, 52, 58,
        60, 68, 76, 77, 79, 82, 84, 86, 89, 92, 96, 111, 112, 116};
    STACK_PAD(lineBreaks);
    u8 group = 0;
    u16 count = 0;
    char** lines = RomString::Load(credits_ROM_START, credits_ROM_END - credits_ROM_START);
    while (count < CREDIT_LINES) {
        // the group's title: yellow, below the bottom of the screen
        WidgetClipText* title = WClipTXT(lines[count]);
        Link(title);
        title->SetColor(225, 225, 0, 255);
        title->SetCoords((SCREEN_WIDTH - title->GetWidth()) / 2, SCREEN_HEIGHT);
        title->SetBounds(title->posY, 0, SCREEN_WIDTH, title->posY + title->GetHeight());
        count++;
        group++;
        u16 y = title->posY + title->GetHeight();
        // the group's other lines: white, below the title
        // PORT FIX: the last group has no line after it in the list (the original read the byte past it)
        while (count < CREDIT_LINES && (group >= sizeof(lineBreaks) || count != lineBreaks[group])) {
            WidgetClipText* line = WClipTXT(lines[count]);
            line->SetColor(225, 225, 225, 255);
            line->SetCoords((SCREEN_WIDTH - line->GetWidth()) / 2, y);
            title->Link(line);
            y += line->GetHeight();
            count++;
            line->SetBounds(line->posY, 0, SCREEN_WIDTH, y);
        }
        title->varU8 = count;                // the number of the next group's first line
        title->varU16 = y - title->posY;     // the group's height
    }
    THEEND = WClipTXT(lines[CREDIT_LINES]);
    THEEND->SetColor(255, 255, 255, 0);
    THEEND->SetCoords((SCREEN_WIDTH - THEEND->GetWidth()) / 2, (SCREEN_HEIGHT - THEEND->GetHeight()) / 2);
    RomString::Free(lines);
    BGMVol = gGlobals.VolBGM;
    currChild = child;
    SFXVol = gGlobals.VolSFX;
    gGlobals.VolBGM = 0.0f;
    gGlobals.VolSFX = 0.0f;
    if (gGlobals.gameVars.BGM) DCM::Start(gGlobals.gameVars.BGMIndex, gGlobals.gameVars.BGMID, 0);
    bgm = loadBorg12(BORG12_Intro_NoExp);
    DCM::Add(&bgmIndex, &bgmID, &bgm->dat->sub, BGMVol * 255.0f, 0x80, 1, -1, 0);
}

// Put the game's volumes back, delete "THE END" and stop the credits music.
WidgetCredits::~WidgetCredits() {
    gGlobals.VolBGM = BGMVol;
    gGlobals.VolSFX = SFXVol;
    if (gGlobals.gameVars.BGM)
        DCM::Start(gGlobals.gameVars.BGMIndex, gGlobals.gameVars.BGMID, gGlobals.VolBGM * 255.0f);
    if (THEEND) {
        Unlink(THEEND);
        delete THEEND;
    }
    DCM::Remove(bgmIndex, bgmID);
    free_borg_12(bgm);
}

// Draw the lines.
Gfx* WidgetCredits::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    return RenderChildren(g, x0, y0, x1, y1);
}

// Run the current state, keep the 3D sounds around the player going, and
// update the lines.
u8 WidgetCredits::Tick() {
    switch (creditState) {
        case 0: State0(); break;
        case 1: State1(); break;
        case 2: State2(); break;
        case 3: State3(); break;
    }
    if (gPlayer) ProcessAudioBubbles(&gGlobals.SFXStruct, &gPlayer->collision.pos, gGlobals.delta);
    return TickChildren();
}

// State 0: start right away.
void WidgetCredits::State0() {
    creditState++;
}

// How much the alpha changes per frame in State1.
#define GROUP_FADE_STEP ((u8)(gGlobals.delta * CREDITS_SPEED) * 2)

// State 1: show the groups one by one in the middle of the screen: fade in,
// wait 2 seconds, fade out. At the group of line 29, go on to scrolling.
void WidgetCredits::State1() {
    col.A = currChild->col.A;
    if (currChild->posY >= SCREEN_HEIGHT) {   // a new group: move it up to the middle of the screen, invisible
        Utilities::MoveWidget(currChild, 0, -((currChild->varU16 + SCREEN_HEIGHT) >> 1));
        col.A = 0;
        fadingIn = true;
        timer = 120.0f / gGlobals.delta;
    }
    else if (fadingIn) {   // fading in
        if (col.A < 255 - GROUP_FADE_STEP) col.A += GROUP_FADE_STEP;
        else {
            col.A = 255;
            if (timer) timer--;
            else fadingIn = false;
        }
    }
    else {              // fading out
        if (col.A > GROUP_FADE_STEP) col.A -= GROUP_FADE_STEP;
        else col.A = 0;
    }
    Utilities::SetAlpha(currChild, col.A);
    if (col.A == 0 && !fadingIn) currChild = currChild->siblingR;
    if (currChild->varU8 == 29) {
        timer = 1;
        creditState++;
    }
}

// State 2: scroll the remaining lines up; a line starts moving when the one
// before it is 32 pixels above the bottom of the screen.
void WidgetCredits::State2() {
    if (timer == 0) {
        BaseWidget* first = currChild;
        if (first->posY + first->varU16 < 0) currChild = first->siblingR;   // gone off the top
        if (currChild != NULL) {
            for (BaseWidget* w = currChild; w != NULL; w = w->siblingR) {
                BaseWidget* prev = w->siblingL;
                if (prev != NULL && prev->posY + prev->varU16 + 32 >= SCREEN_HEIGHT) break;
                Utilities::MoveWidget(w, 0, -scrollSpeed);
            }
        }
        else creditState++;
        timer = 1;
    }
    else timer--;
}

// How much THE END's alpha changes per frame.
#define THE_END_FADE_STEP ((u8)(gGlobals.delta * CREDITS_SPEED))
#define THE_END_FRAMES 240   // how long "THE END" stays before the credits end (frames)

// State 3: after the end of the game, fade "THE END" in, wait 4 seconds and
// fade it out.
void WidgetCredits::State3() {
    if (gGlobals.pause.creditsByte != 2) {
        creditState++;
        return;
    }
    if (!creditsTheEndShown) {
        Link(THEEND);
        timer = THE_END_FRAMES;
        fadingIn = true;
        creditsTheEndShown = true;
    }
    if (fadingIn) {   // fading in
        if (THEEND->col.A < 255 - THE_END_FADE_STEP) THEEND->col.A += THE_END_FADE_STEP;
        else {
            THEEND->col.A = 255;
            fadingIn = false;
        }
    }
    else if (timer) timer--;
    else {         // fading out
        if (THEEND->col.A > THE_END_FADE_STEP) THEEND->col.A -= THE_END_FADE_STEP;
        else {
            THEEND->col.A = 0;
            creditState++;
            Sky::ResetColors();
            creditsTheEndShown = false;
        }
    }
}

// B: end the credits (not after the end of the game).
BaseWidget* WidgetCredits::BFunc() {
    if (gGlobals.pause.creditsByte != 2) creditState = 4;
    return NULL;
}

// A: same as B.
BaseWidget* WidgetCredits::AFunc() {
    return BFunc();
}

// Start: same as B.
BaseWidget* WidgetCredits::StartFunc() {
    return BFunc();
}

// Widget type number.
u32 WidgetCredits::GetNumber() {
    return WidgetN_Other;
}
