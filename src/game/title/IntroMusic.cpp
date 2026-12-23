// =============================================================================
// Game state 0: intro music and title splash screens
//
// The first game state after boot. It starts the intro music (a longer
// version with the Expansion Pak), then shows the splash screens (logos,
// copyright, Expansion Pak note) until they are finished.
// (The original file name was ./src/introMusic.cpp.)
//
// Used by: the app's game-state loop (state 0).
//
// ROM: 0x1BBB0-0x1BD50 (Rev 1), 0x1BC80-0x1BE20 (v1.0)
// =============================================================================
// BUILD: introMusic 1bbb0

#include "globals.h"
#include "game/title/titlesplash.h"
#include "port/autosave.h"   // PORT

// Load the intro music and start playing it.
void load_intro_music() {
    u8 channel;
    s32 voice;

    gGlobals.titleSplashVars.flag = 1;
    // a longer version of the music with the Expansion Pak
    if (gExpPakFlag) {
        gGlobals.titleSplashVars.introMusic = loadBorg12(BORG12_Intro_Exp);
    } else {
        gGlobals.titleSplashVars.introMusic = loadBorg12(BORG12_Intro_NoExp);
    }
    DCM::Add(&channel, &voice, &gGlobals.titleSplashVars.introMusic->dat->sub, 0xA5, 0x80, 1, -1, 0);
    gGlobals.titleSplashVars.introMusicDatA = channel;
    gGlobals.titleSplashVars.introMusicDatB = voice;
}

// One frame of game state 0. Returns true when the splash screens are done.
s32 appState_0(Gfx** gfx) {
    s32 done = false;
    Port_AutosaveForget();   // PORT: an autosave still waiting is the ended game's, not the next one's
    // let all open widgets finish first
    // PORT FIX: one that waits for a button is told to close, or this never ended: a message box still up when a battle was
    // lost stood in the way of the title (only the test tools have managed that so far)
    for (BaseWidget* w = gGlobals.scene.widgetHandler->GetTail(); w; w = w->siblingL)
        if (w->state < WidgetS_Closing) w->SetState(WidgetS_Closing);
    while (gGlobals.scene.widgetHandler->GetTail()) {
        gGlobals.scene.widgetHandler->Tick(1);
    }
    if (intro_music_flag) {
        load_intro_music();
        intro_music_flag = false;
    }
    if (gGlobals.titleSplashVars.flag == 1) {
        gGlobals.titleSplashVars.flag = TitleSplash::Show(gfx);
        done = false;  // already false; the original code sets it again here
    }
    if (gGlobals.titleSplashVars.flag == 0) {
        intro_noop_flag = true;
        done = true;
    }
    if (intro_noop_flag) {
        noop_intromusic();
        intro_music_flag = true;
        intro_noop_flag = false;
    }
    return done;
}

// Does nothing (in the retail game).
void noop_intromusic() {
}
