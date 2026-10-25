// =============================================================================
// UI menus: the options page's button functions
//
// The "Options" page of the pause and title menus (WidgetOptionsConfig) lets
// the player set the sound and music volume, the screen resolution (with an
// Expansion Pak) and rename the hero. These are its controller button
// functions; while the name entry is open, they pass the button on to it.
//
// Used by: WidgetOptionsConfig (it sets these as its button functions).
//
// ROM: 0x42BD0-0x432E0 (Rev 1); yaml name "optionsConfigControl"
// All 10 functions match.
// =============================================================================
// BUILD: optionsConfigControl 42bd0

#include "globals.h"
#include "ui/widgets/optionsMenu.h"
#include "ui/widgets/InputMenu.h"
#include "engine/graphics.h"
#include "audio/SFX.h"
#include "port/image2d.h"   // PORT (stage G): the 2D filter line

// The options page's own data (w1 is the options page).
#define OptionsSub ((OptionsConfigSubstruct*)w1->substruct)

// The options in the list, from the top.
enum OptionsEntry { Options_Sound, Options_Music, Options_Resolution, Options_Filter2D, Options_Name };   // PORT (stage G): Filter2D

// Change the screen resolution (the high ones need the Expansion Pak).
void selectResMode(u8 mode) {
    if (mode != gGlobals.scene.ResolutionSelect && (mode == 0 || gExpPakFlag)) {
        gGlobals.scene.ResolutionSelect = mode;
        u8 sel = gGlobals.scene.ResolutionSelect;
        // written this way to match the original: colorDepth read as byte 5 of the entry
        Graphics::SetGfxMode(res_colormode[sel].Hres, res_colormode[sel].Vres, ((u8*)&res_colormode[sel])[5]);
    }
}

// The name entry was closed.
void OptionsConfig_NameEntryClosed(BaseWidget* w) {
    ((OptionsConfigSubstruct*)w->substruct)->renameOpen = false;
}

// Open the name entry for the hero's name.
u8 Options_RenameMenu(BaseWidget* w) {
    OptionsConfigSubstruct* sub = (OptionsConfigSubstruct*)w->substruct;
    sub->renameOpen = true;
    if (sub->nameEntry == NULL) {
        sub->nameEntry = new InputMenu(PARTY->Members[0]->name);
        Utilities::MoveWidget2(sub->nameEntry, w->posX, w->posY);
    } else {
        sub->nameEntry->SetCurrentName(PARTY->Members[0]->name);
    }
    Utilities::SetAlpha(sub->nameEntry, 0);
    return sub->nameEntry->Tick();
}

// Left: lower the chosen volume, or the resolution.
BaseWidget* options_func_Left(BaseWidget* w0, BaseWidget* w1) {
    OptionsConfigSubstruct* sub = OptionsSub;
    if (sub->renameOpen) return sub->nameEntry->LeftFunc();
    switch (sub->selected) {
        case Options_Sound:
            if (0.01f < gGlobals.VolSFX) gGlobals.VolSFX -= 0.01f;
            else gGlobals.VolSFX = 0.0;
            break;
        case Options_Music:
            if (0.01f < gGlobals.VolBGM) gGlobals.VolBGM -= 0.01f;
            else gGlobals.VolBGM = 0.0;
            break;
        case Options_Resolution: {   // (PORT: braces, for the case after it)
            u8 current = gGlobals.scene.ResolutionSelect;
            if (current != 0) {
                if (gExpPakFlag) {
                    u8 mode = current - 1;
                    Utilities::ChangeWidgetText(sub->optionTitles[Options_Resolution], res_mode_string[mode], true);
                    selectResMode(mode);
                    PlayAudioSound(&gGlobals.SFXStruct, BORG12_CursorChirp, 0, 1.0, 30, 0);
                }
            }
            break;
        }
        case Options_Filter2D:   // PORT (stage G)
            Port_Image2DOptionFlip();
            Utilities::ChangeWidgetText(sub->optionTitles[Options_Filter2D], (char*)Port_Image2DOptionText(), true);
            PlayAudioSound(&gGlobals.SFXStruct, BORG12_CursorChirp, 0, 1.0, 30, 0);
            break;
    }
    return NULL;
}

// Right: raise the chosen volume, or the resolution.
BaseWidget* options_func_Right(BaseWidget* w0, BaseWidget* w1) {
    OptionsConfigSubstruct* sub = OptionsSub;
    if (sub->renameOpen) return sub->nameEntry->RightFunc();
    switch (sub->selected) {
        case Options_Sound:
            if (0.99f > gGlobals.VolSFX) gGlobals.VolSFX += 0.01f;
            else gGlobals.VolSFX = 1.0;
            break;
        case Options_Music:
            if (0.99f > gGlobals.VolBGM) gGlobals.VolBGM += 0.01f;
            else gGlobals.VolBGM = 1.0;
            break;
        case Options_Resolution:
            if (gGlobals.scene.ResolutionSelect == 0 && gExpPakFlag) {
                u8 mode = gGlobals.scene.ResolutionSelect + 1;
                Utilities::ChangeWidgetText(sub->optionTitles[Options_Resolution], res_mode_string[mode], true);
                selectResMode(mode);
                PlayAudioSound(&gGlobals.SFXStruct, BORG12_CursorChirp, 0, 1.0, 30, 0);
            }
            break;
        case Options_Filter2D:   // PORT (stage G): the same flip either way
            Port_Image2DOptionFlip();
            Utilities::ChangeWidgetText(sub->optionTitles[Options_Filter2D], (char*)Port_Image2DOptionText(), true);
            PlayAudioSound(&gGlobals.SFXStruct, BORG12_CursorChirp, 0, 1.0, 30, 0);
            break;
    }
    return NULL;
}

// Up: move to the option above (skipping the resolution without an Expansion Pak).
BaseWidget* options_func_Up(BaseWidget* w0, BaseWidget* w1) {
    OptionsConfigSubstruct* sub = OptionsSub;
    if (sub->renameOpen) return sub->nameEntry->UpFunc();
    if (sub->selected != 0) {
        sub->optionTitles[sub->selected]->SetColor(sub->red0, sub->green0, sub->blue0, w1->col.A);
        sub->selected--;
        if (sub->selected == Options_Resolution && !gExpPakFlag) sub->selected--;
    }
    return NULL;
}

// Down: move to the option below (skipping the resolution without an Expansion Pak).
BaseWidget* options_func_Down(BaseWidget* w0, BaseWidget* w1) {
    OptionsConfigSubstruct* sub = OptionsSub;
    if (sub->renameOpen) return sub->nameEntry->DownFunc();
    if (sub->selected < Options_Name) {
        sub->optionTitles[sub->selected]->SetColor(sub->red0, sub->green0, sub->blue0, w1->col.A);
        if (sub->optionTitles[sub->selected + 1]) sub->selected++;
        if (sub->selected == Options_Resolution && !gExpPakFlag) {
            if (sub->optionTitles[sub->selected + 1]) sub->selected++;
            else sub->selected--;
        }
    }
    return NULL;
}

// B: close the name entry if it is done, else close the options.
BaseWidget* options_func_BButton(BaseWidget* w0, BaseWidget* w1) {
    if (OptionsSub->renameOpen) {
        if (OptionsSub->nameEntry->BFunc()) OptionsConfig_NameEntryClosed(w1);
        return NULL;
    }
    w1->varU16 = 0;
    return w1;
}

// A: open the name entry (on "Name"), or pass A on to it.
BaseWidget* options_func_AButton(BaseWidget* w0, BaseWidget* w1) {
    OptionsConfigSubstruct* sub = OptionsSub;
    if (sub->renameOpen) {
        if (!sub->nameEntry->AFunc()) return NULL;
        OptionsConfig_NameEntryClosed(w1);
        return NULL;
    }
    if (sub->selected == Options_Name) Options_RenameMenu(w1);
    return NULL;
}

// Start: pass it on to the name entry (without it, Start closes the options like B).
BaseWidget* options_func_StartButton(BaseWidget* w0, BaseWidget* w1) {
    OptionsConfigSubstruct* sub = OptionsSub;
    if (sub->renameOpen) {
        if (sub->nameEntry->StartFunc()) OptionsConfig_NameEntryClosed(w1);
        return NULL;
    }
    return w1;
}
