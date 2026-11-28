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
#include "port/picture.h"   // PORT (stage H): the picture line
#include "port/pad.h"       // PORT (stage I4): the bindings
#include "port/enhance.h"   // PORT (stage L0): the enhancements
#include "port/port_log.h"  // PORT (U62): the name entry opened and closed, in the log
#include "port/mouse_menu.h"  // PORT (U63): BACK presses B

// The options page's own data (w1 is the options page).
#define OptionsSub ((OptionsConfigSubstruct*)w1->substruct)

// PORT (stage I3): the lines come from the shown group's table (optionsMenu.h); the selected line's kind says
// what Left, Right and A do.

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
    Port_Log("options: the name entry closed");   // PORT (U62)
}

// Open the name entry for the hero's name.
u8 Options_RenameMenu(BaseWidget* w) {
    OptionsConfigSubstruct* sub = (OptionsConfigSubstruct*)w->substruct;
    sub->renameOpen = true;
    Port_Log("options: the name entry opened");   // PORT (U62)
    if (sub->nameEntry == NULL) {
        sub->nameEntry = new InputMenu(PARTY->Members[0]->name);
        Utilities::MoveWidget2(sub->nameEntry, w->posX, w->posY);
    } else {
        sub->nameEntry->SetCurrentName(PARTY->Members[0]->name);
    }
    Utilities::SetAlpha(sub->nameEntry, 0);
    return sub->nameEntry->Tick();
}

// A toggle line flips and shows its new value (PORT, stage I3).
static void OptionsFlipLine(OptionsConfigSubstruct* sub, const OptionsLineDef* line, int dir) {
    Port_Image2DOptionDir(dir);   // (the 2D FILTER line has three choices: Left goes back through them)
    line->flip();
    Utilities::ChangeWidgetText(sub->optionTitles[sub->selected], (char*)line->text(), true);
    PlayAudioSound(&gGlobals.SFXStruct, BORG12_CursorChirp, 0, 1.0, 30, 0);
}

// An enhancement's line steps to its next (dir 1) or previous setting, saved at once, unless it can be changed only
// from the title screen and the page was opened from the pause menu (PORT, stage L0).
static void OptionsStepEnhance(BaseWidget* w1, OptionsConfigSubstruct* sub, const OptionsLineDef* line, int dir) {
    const PortEnhanceDef* row = Port_EnhanceDef(line->action);
    if (!row || (row->titleOnly && !sub->fromTitle)) return;
    Port_EnhanceStep(line->action, dir, sub->fromTitle);   // (N10: the title's page sets the new-game choices, the pause menu this game's)
    ((WidgetOptionsConfig*)w1)->RefreshLine(sub->selected);
    ((WidgetOptionsConfig*)w1)->RefreshHelp();   // (the help explains the setting shown)
    OptionsConfig_RefreshAllHint(sub);           // (Q65: the ALL line follows the rows)
    PlayAudioSound(&gGlobals.SFXStruct, BORG12_CursorChirp, 0, 1.0, 30, 0);
}

// Left: lower the chosen volume, or flip the chosen toggle.
BaseWidget* options_func_Left(BaseWidget* w0, BaseWidget* w1) {
    OptionsConfigSubstruct* sub = OptionsSub;
    if (sub->renameOpen) return sub->nameEntry->LeftFunc();
    if (sub->selected >= sub->lineCount) return NULL;
    const OptionsLineDef* line = &OptionsConfig_Group(sub)->lines[sub->selected];
    if (line->kind == OptionsLine_Slider) {
        if (0.01f < *line->volume) *line->volume -= 0.01f;
        else *line->volume = 0.0;
    }
    else if (line->kind == OptionsLine_Toggle) OptionsFlipLine(sub, line, -1);
    else if (line->kind == OptionsLine_Enhance) OptionsStepEnhance(w1, sub, line, -1);
    return NULL;
}

// Right: raise the chosen volume, or flip the chosen toggle.
BaseWidget* options_func_Right(BaseWidget* w0, BaseWidget* w1) {
    OptionsConfigSubstruct* sub = OptionsSub;
    if (sub->renameOpen) return sub->nameEntry->RightFunc();
    if (sub->selected >= sub->lineCount) return NULL;
    const OptionsLineDef* line = &OptionsConfig_Group(sub)->lines[sub->selected];
    if (line->kind == OptionsLine_Slider) {
        if (0.99f > *line->volume) *line->volume += 0.01f;
        else *line->volume = 1.0;
    }
    else if (line->kind == OptionsLine_Toggle) OptionsFlipLine(sub, line, 1);
    else if (line->kind == OptionsLine_Enhance) OptionsStepEnhance(w1, sub, line, 1);
    return NULL;
}

// Up: move to the line above.
BaseWidget* options_func_Up(BaseWidget* w0, BaseWidget* w1) {
    OptionsConfigSubstruct* sub = OptionsSub;
    if (sub->renameOpen) return sub->nameEntry->UpFunc();
    if (sub->selected != 0) {
        sub->optionTitles[sub->selected]->SetColor(sub->red0, sub->green0, sub->blue0, w1->col.A);
        sub->selected--;
        ((WidgetOptionsConfig*)w1)->LayoutRows();   // PORT (stage I4): the rows scroll
        ((WidgetOptionsConfig*)w1)->RefreshHelp();
    }
    return NULL;
}

// Down: move to the line below.
BaseWidget* options_func_Down(BaseWidget* w0, BaseWidget* w1) {
    OptionsConfigSubstruct* sub = OptionsSub;
    if (sub->renameOpen) return sub->nameEntry->DownFunc();
    if (sub->selected + 1 < sub->lineCount) {
        sub->optionTitles[sub->selected]->SetColor(sub->red0, sub->green0, sub->blue0, w1->col.A);
        sub->selected++;
        ((WidgetOptionsConfig*)w1)->LayoutRows();   // PORT (stage I4): the rows scroll
        ((WidgetOptionsConfig*)w1)->RefreshHelp();
    }
    return NULL;
}

// C-left / C-right (PORT, stage I3): the group before / after.
BaseWidget* options_func_CLeft(BaseWidget* w0, BaseWidget* w1) {
    OptionsConfigSubstruct* sub = OptionsSub;
    if (sub->renameOpen) return NULL;
    if (sub->group > 0) {
        ((WidgetOptionsConfig*)w1)->ShowGroup(sub->group - 1);
        PlayAudioSound(&gGlobals.SFXStruct, BORG12_CursorChirp, 0, 1.0, 30, 0);
    }
    return NULL;
}
BaseWidget* options_func_CRight(BaseWidget* w0, BaseWidget* w1) {
    OptionsConfigSubstruct* sub = OptionsSub;
    if (sub->renameOpen) return NULL;
    if (sub->group + 1 < sub->groupCount) {
        ((WidgetOptionsConfig*)w1)->ShowGroup(sub->group + 1);
        PlayAudioSound(&gGlobals.SFXStruct, BORG12_CursorChirp, 0, 1.0, 30, 0);
    }
    return NULL;
}

// PORT (Q65): C-UP on BATTLE, RULES or HELPERS: every game rule at once (port/enhance.h Port_EnhanceAllNext), the
// lines and the help shown again. Elsewhere (no ALL line) nothing.
BaseWidget* options_func_CUp(BaseWidget* w0, BaseWidget* w1) {
    OptionsConfigSubstruct* sub = OptionsSub;
    if (sub->renameOpen || sub->listening || !sub->AllHint) return NULL;
    Port_EnhanceAllNext(sub->fromTitle);
    for (u8 i = 0; i < sub->lineCount; i++) ((WidgetOptionsConfig*)w1)->RefreshLine(i);
    ((WidgetOptionsConfig*)w1)->RefreshHelp();
    OptionsConfig_RefreshAllHint(sub);
    PlayAudioSound(&gGlobals.SFXStruct, BORG12_CursorChirp, 0, 1.0, 30, 0);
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
    if (sub->selected < sub->lineCount) {   // PORT (stage I3): the line's action
        const OptionsLineDef* line = &OptionsConfig_Group(sub)->lines[sub->selected];
        if (line->kind == OptionsLine_Action && line->action == Options_BackAction) Port_MousePressButton(0x4000);   // (U63: as B)
        else if (line->kind == OptionsLine_Action && line->action == Options_RenameAction) Options_RenameMenu(w1);
        else if (line->kind == OptionsLine_Action && line->action == Options_BeginAction) {   // (N10: the new-game page)
            w1->varU16 = 1;
            return w1;   // (closed: the title menu starts the game)
        }
        else if (line->kind == OptionsLine_Action && line->action == Options_DefaultsAction) {   // (stage I4)
            sub->listening = 1;   // (the page's Tick drives the steps and refreshes the lines when done)
            Port_PadBindDefaults();
        }
        else if (line->kind == OptionsLine_Enhance) OptionsStepEnhance(w1, sub, line, 1);   // (stage L0)
        else if (line->kind == OptionsLine_Bind) {   // (stage I4): listen for the press
            sub->listening = 1;
            Port_PadBindBegin(line->action);
            ((WidgetOptionsConfig*)w1)->RefreshLine(sub->selected);
            ((WidgetOptionsConfig*)w1)->RefreshHelp();
        }
    }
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
