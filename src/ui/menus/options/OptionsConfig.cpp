// =============================================================================
// UI menus: WidgetOptionsConfig, the "Options" screen
//
// The settings screen of the options menu: sound effect and music volume
// (with slider bars), the screen resolution and, from the pause menu, renaming
// the hero. The highlighted line pulses between two colours. The menu and the
// name entry box fade in and out (60 alpha a frame). Its button functions
// (options_func_*) are in another file.
//
// Used by: the options menu (title screen and pause menu).
//
// ROM: 0x41C80-0x42BD0 (Rev 1); yaml name "unk_41c80" (the debug build's
//   WidgetOptionsConfig)
// =============================================================================
// BUILD: unk_41c80 41c80

#include "globals.h"
#include "ui/widgets/optionsMenu.h"
#include "ui/widgets/WidgetBorg8.h"
#include "ui/widgets/WidgetClipText.h"
#include "ui/widgets/InputMenu.h"
#include "ui/widgets/Utilities.h"
#include "engine/graphics.h"
#include "engine/Controller.h"
#include "port/image2d.h"   // PORT (stage G): the 2D filter line
#include "port/picture.h"   // PORT (stage H): the picture line (in place of the resolution)

#include "port/sprint.h"    // PORT (stage I3): the sprint line
#include "port/pad.h"       // PORT (stage I4): the bindings
#include <cstdio>
#include "audio/SFX.h"

// PORT (stage I3): the groups and their lines. The texts are the game's strings where it has them (upper case, as
// its font shows them); the port's lines carry their value in the text (ChangeWidgetText refreshes it).
static const char* OptionsText_Audio() { return gGlobals.CommonStrings[0xA3]; }
static const char* OptionsText_Sound() { return gGlobals.CommonStrings[0xA4]; }
static const char* OptionsText_Music() { return gGlobals.CommonStrings[0xA5]; }
static const char* OptionsText_Graphics() { return gGlobals.CommonStrings[0xA6]; }
static const char* OptionsText_Game() { return gGlobals.CommonStrings[0xAA]; }
static const char* OptionsText_Rename() { return gGlobals.CommonStrings[0xAB]; }
static const char* OptionsText_Controls() { return "CONTROLS"; }
static const OptionsLineDef kAudioLines[] = {
    { OptionsLine_Slider, OptionsText_Sound, NULL, &gGlobals.VolSFX, 0, "THE SOUND EFFECTS' VOLUME" },
    { OptionsLine_Slider, OptionsText_Music, NULL, &gGlobals.VolBGM, 0, "THE MUSIC'S VOLUME" },
};
static const OptionsLineDef kGraphicsLines[] = {
    { OptionsLine_Toggle, Port_PictureOptionText, Port_PictureOptionFlip, NULL, 0, "4:3 AS ON THE N64, OR THE WHOLE WINDOW" },
    { OptionsLine_Toggle, Port_Image2DOptionText, Port_Image2DOptionFlip, NULL, 0, "CRISP PIXELS, OR THE N64'S SMOOTHING" },
};
static const char* OptionsText_Defaults() { return "DEFAULTS"; }
static const char* OptionsText_Bind() { return ""; }   // (a bind line's text is made in ShowGroup: action and binding)
static const OptionsLineDef kControlsLines[] = {
    { OptionsLine_Toggle, Port_SprintOptionText, Port_SprintOptionFlip, NULL, 0, "THE SPRINT BUTTON RUNS TWICE AS FAST" },
    { OptionsLine_Bind, OptionsText_Bind, NULL, NULL, 0, NULL },  { OptionsLine_Bind, OptionsText_Bind, NULL, NULL, 1, NULL },
    { OptionsLine_Bind, OptionsText_Bind, NULL, NULL, 2, NULL },  { OptionsLine_Bind, OptionsText_Bind, NULL, NULL, 3, NULL },
    { OptionsLine_Bind, OptionsText_Bind, NULL, NULL, 4, NULL },  { OptionsLine_Bind, OptionsText_Bind, NULL, NULL, 5, NULL },
    { OptionsLine_Bind, OptionsText_Bind, NULL, NULL, 6, NULL },  { OptionsLine_Bind, OptionsText_Bind, NULL, NULL, 7, NULL },
    { OptionsLine_Bind, OptionsText_Bind, NULL, NULL, 8, NULL },  { OptionsLine_Bind, OptionsText_Bind, NULL, NULL, 9, NULL },
    { OptionsLine_Bind, OptionsText_Bind, NULL, NULL, 10, NULL }, { OptionsLine_Bind, OptionsText_Bind, NULL, NULL, 11, NULL },
    { OptionsLine_Bind, OptionsText_Bind, NULL, NULL, 12, NULL }, { OptionsLine_Bind, OptionsText_Bind, NULL, NULL, 13, NULL },
    { OptionsLine_Bind, OptionsText_Bind, NULL, NULL, 14, NULL },
    { OptionsLine_Action, OptionsText_Defaults, NULL, NULL, Options_DefaultsAction, "THE PAD AND THE KEYS AS SHIPPED" },
};
// What each action does (the bind lines' help), by pad action (port/pad.h's order).
static const char* const kBindHelp[PORT_PAD_ACTIONS] = {
    "CONFIRM. TALK. ATTACK",            "BACK. CANCEL",                     "SNEAK (HOLD). COMBAT: END TURN",
    "THE PAUSE MENU",                   "MENUS: THE PAGE BEFORE",           "MENUS: THE PAGE AFTER. TURN THE CAMERA",
    "THE N64'S C-UP",                   "THE N64'S C-DOWN",                 "OPTIONS: THE GROUP BEFORE",
    "OPTIONS: THE GROUP AFTER",         "THE N64'S D-PAD UP",               "THE N64'S D-PAD DOWN",
    "THE N64'S D-PAD LEFT",             "THE N64'S D-PAD RIGHT",            "RUN TWICE AS FAST (PRESS AGAIN TO STOP)",
};
static const char* OptionsHelpFor(const OptionsLineDef* line, bool listening) {
    if (listening) return "PRESS A BUTTON OR A KEY. VIEW OR ESC CANCELS";
    if (line->kind == OptionsLine_Bind) return line->action < PORT_PAD_ACTIONS ? kBindHelp[line->action] : "";
    return line->help ? line->help : "";
}
// A bind line's text: "A: SOUTH / X", or "A: PRESS A BUTTON" while listening.
static char sBindLineText[96];
static const char* OptionsBindText(const OptionsLineDef* line, bool listening) {
    snprintf(sBindLineText, sizeof(sBindLineText), "%s: %s", Port_PadActionName(line->action),
             listening ? "PRESS A BUTTON" : Port_PadActionBinding(line->action));
    return sBindLineText;
}
static const OptionsLineDef kGameLines[] = {
    { OptionsLine_Action, OptionsText_Rename, NULL, NULL, Options_RenameAction, "A NEW NAME FOR THE HERO" },
};
static const OptionsGroupDef kGroups[] = {
    { OptionsText_Audio, kAudioLines, 2, 0 },
    { OptionsText_Graphics, kGraphicsLines, 2, 0 },
    { OptionsText_Controls, kControlsLines, 17, 0 },
    { OptionsText_Game, kGameLines, 1, 1 },
};
#define OPTIONS_GROUPS ((u8)(sizeof(kGroups) / sizeof(kGroups[0])))
#define OPTIONS_LEFT 56      // the header's x (the lines 16 further in); was 72 / 88
#define OPTIONS_HELP_Y 222   // the help line's y: a gap under the eighth row

// The groups the page offers (the Game group only from the pause menu), by index.
static const OptionsGroupDef* OptionsGroupAt(const OptionsConfigSubstruct* sub, u8 index) {
    u8 n = 0;
    for (u8 g = 0; g < OPTIONS_GROUPS; g++) {
        if (kGroups[g].pauseOnly && sub->fromTitle) continue;
        if (n == index) return &kGroups[g];
        n++;
    }
    return &kGroups[0];
}
const OptionsGroupDef* OptionsConfig_Group(const OptionsConfigSubstruct* sub) {
    return OptionsGroupAt(sub, sub->group);
}
bool OptionsConfig_SliderSelected(const OptionsConfigSubstruct* sub) {
    const OptionsGroupDef* g = OptionsConfig_Group(sub);
    return sub->selected < g->count && g->lines[sub->selected].kind == OptionsLine_Slider;
}

// Make the screen (`fromPause`: opened from the pause menu, with its colours
// and the rename line).
WidgetOptionsConfig::WidgetOptionsConfig(u8 fromPause) : WidgetMenu() {
    InitMenu(fromPause);
}

// Delete the name entry box, the sliders and the menu.
WidgetOptionsConfig::~WidgetOptionsConfig() {
    OptionsConfigSubstruct* sub = (OptionsConfigSubstruct*)substruct;
    if (sub->nameEntry) {
        delete sub->nameEntry;
        sub->nameEntry = NULL;
    }
    delete sub;
    substruct = NULL;
    if (SFXSlider) {
        delete SFXSlider;
        SFXSlider = NULL;
    }
    if (BGMSlider) {
        delete BGMSlider;
        BGMSlider = NULL;
    }
}

// Build the screen: the title picture, then the first group (PORT, stage I3: a
// page per group; the game laid its three sections out in one column).
void WidgetOptionsConfig::InitMenu(u8 fromPause) {
    OptionsConfigSubstruct* sub = new OptionsConfigSubstruct;
    bool fromTitle = !fromPause;
    substruct = sub;
    // written this way to match the original: alpha1 = 0 set inside each branch
    if (fromTitle) {   // light grey
        sub->red1 = 225;
        sub->red0 = 225;
        col.R = 225;
        sub->green1 = 225;
        sub->green0 = 225;
        col.G = 225;
        sub->blue1 = 225;
        sub->blue0 = 225;
        col.B = 225;
        sub->alpha0 = 255;
        sub->alpha1 = 0;
    }
    else {   // the pause menu's red and brown
        sub->red0 = 130;
        col.R = 130;
        sub->green0 = 80;
        col.G = 80;
        sub->blue0 = 80;
        col.B = 80;
        sub->red1 = 103;
        sub->green1 = 70;
        sub->blue1 = 60;
        sub->alpha0 = 255;
        sub->alpha1 = 0;
    }
    s16 y = 22;   // PORT (stage I4): the page starts higher (was 40, 50 from the title) and reaches wider: Controls
    sub->blendStep = 0;
    sub->blendDir = 1;
    sub->blendSteps = 20;
    if (fromTitle) y = 28;
    sub->selected = 0;
    sub->nameEntry = NULL;
    sub->renameOpen = 0;
    sub->fromTitle = fromTitle;
    sub->group = 0;
    sub->groupCount = 0;
    for (u8 g = 0; g < OPTIONS_GROUPS; g++)
        if (!(kGroups[g].pauseOnly && fromTitle)) sub->groupCount++;
    sub->lineCount = 0;
    sub->firstRow = 0;
    sub->listening = 0;
    sub->GroupTitle = NULL;
    sub->HelpText = NULL;
    sub->arrowL = sub->arrowR = NULL;
    for (u8 i = 0; i < OPTIONS_MAX_LINES; i++) sub->optionTitles[i] = NULL;
    sub->TitleImage = WidgetB8(BORG8_TitleOptions);
    sub->TitleImage->SetCoords(SCREEN_CENTERW - (sub->TitleImage->GetWidth() >> 1), y);
    Link(sub->TitleImage);
    SFXSlider = WidgetB8(BORG8_Spacer);
    BGMSlider = WidgetB8(BORG8_Spacer);
    BGMSlider->SetColor(sub->red0, sub->green0, sub->blue0, sub->alpha0);
    SFXSlider->SetColor(sub->red0, sub->green0, sub->blue0, sub->alpha0);
    LeftButtonFunc = options_func_Left;
    RightButtonFunc = options_func_Right;
    UpButtonFunc = options_func_Up;
    DownButtonFunc = options_func_Down;
    AButtonFunc = options_func_AButton;
    BButtonFunc = options_func_BButton;
    StartButtonFunc = options_func_StartButton;
    CLeftButtonFunc = options_func_CLeft;
    CRightButtonFunc = options_func_CRight;
    ShowGroup(0);
    Controller::GetDelay(0);
}

// Show a group: its header (with the arrows to the groups beside it) and its lines, in place of the last group's.
void WidgetOptionsConfig::ShowGroup(u8 group) {
    OptionsConfigSubstruct* sub = (OptionsConfigSubstruct*)substruct;
    for (u8 i = 0; i < OPTIONS_MAX_LINES; i++) {
        if (sub->optionTitles[i]) {
            Unlink(sub->optionTitles[i]);
            delete sub->optionTitles[i];
            sub->optionTitles[i] = NULL;
        }
    }
    if (sub->GroupTitle) {
        Unlink(sub->GroupTitle);
        delete sub->GroupTitle;
        sub->GroupTitle = NULL;
    }
    if (sub->arrowL) { Unlink(sub->arrowL); delete sub->arrowL; sub->arrowL = NULL; }
    if (sub->arrowR) { Unlink(sub->arrowR); delete sub->arrowR; sub->arrowR = NULL; }
    sub->group = group < sub->groupCount ? group : 0;
    sub->selected = 0;
    sub->firstRow = 0;
    sub->listening = 0;
    const OptionsGroupDef* def = OptionsConfig_Group(sub);
    s16 y = sub->TitleImage->posY + sub->TitleImage->GetHeight() + 10;
    sub->GroupTitle = WClipTXTSafe((char*)def->name());
    sub->GroupTitle->SetColor(180, 215, 245, sub->alpha0);   // (stage I4: light blue, Jeremy's pick; was the dim colour)
    ((WidgetSubstruct_ClipText*)sub->GroupTitle->substruct)->scale.x = 1.3f;   // (stage I4: the header stands out)
    ((WidgetSubstruct_ClipText*)sub->GroupTitle->substruct)->scale.y = 1.3f;
    s16 headerX = SCREEN_CENTERW - sub->GroupTitle->GetWidth() / 2;   // (centred, as the title picture)
    sub->GroupTitle->SetCoords(headerX, y);
    Link(sub->GroupTitle);
    // the arrows: the group before and the group after (none at the ends)
    s16 arrowY = y + (sub->GroupTitle->GetHeight() / 2) - 4;
    if (sub->group > 0) {
        sub->arrowL = WidgetB8(BORG8_SliderArrowL);
        sub->arrowL->SetCoords(headerX - sub->arrowL->GetWidth() - 8, arrowY);
        sub->arrowL->SetColor(180, 215, 245, sub->alpha0);
        Link(sub->arrowL);
    }
    if (sub->group + 1 < sub->groupCount) {
        sub->arrowR = WidgetB8(BORG8_SliderArrowR);
        sub->arrowR->SetCoords(headerX + sub->GroupTitle->GetWidth() + 8, arrowY);
        sub->arrowR->SetColor(180, 215, 245, sub->alpha0);
        Link(sub->arrowR);
    }
    y += sub->GroupTitle->GetHeight() + 4;
    sub->lineCount = def->count < OPTIONS_MAX_LINES ? def->count : OPTIONS_MAX_LINES;
    for (u8 i = 0; i < sub->lineCount; i++) {
        const OptionsLineDef* line = &def->lines[i];
        const char* text = line->kind == OptionsLine_Bind ? OptionsBindText(line, false) : line->text();
        sub->optionTitles[i] = WClipTXTSafe((char*)text);
        sub->optionTitles[i]->SetCoords(OPTIONS_LEFT + 16, y);
        sub->optionTitles[i]->boundX1 = SCREEN_WIDTH - 8;   // (a long binding may run to the page's edge)
        sub->optionTitles[i]->SetColor(sub->red0, sub->green0, sub->blue0, sub->alpha0);
        Link(sub->optionTitles[i]);
    }
    LayoutRows();
    if (!sub->HelpText) {   // the help line, at the page's foot (made once)
        sub->HelpText = WClipTXTSafe((char*)"");
        sub->HelpText->SetCoords(OPTIONS_LEFT, OPTIONS_HELP_Y);
        sub->HelpText->SetColor(185, 185, 185, sub->alpha0);   // (stage I4: grey, to catch the eye; Jeremy's pick)
        sub->HelpText->boundX1 = SCREEN_WIDTH - 8;
        ((WidgetSubstruct_ClipText*)sub->HelpText->substruct)->scale.x = 0.85f;
        ((WidgetSubstruct_ClipText*)sub->HelpText->substruct)->scale.y = 0.85f;
        Link(sub->HelpText);
    }
    RefreshHelp();
    Utilities::SetAlpha(this, col.A);
}

// The selected line's help at the page's foot.
void WidgetOptionsConfig::RefreshHelp() {
    OptionsConfigSubstruct* sub = (OptionsConfigSubstruct*)substruct;
    if (!sub->HelpText) return;
    const char* help = "";
    if (sub->selected < sub->lineCount) help = OptionsHelpFor(&OptionsConfig_Group(sub)->lines[sub->selected], sub->listening);
    Utilities::ChangeWidgetText(sub->HelpText, (char*)help, true);
}

// Place the rows shown (OPTIONS_ROWS from firstRow, which follows the selection); the others go above the screen,
// where the widgets' bounds clip them.
void WidgetOptionsConfig::LayoutRows() {
    OptionsConfigSubstruct* sub = (OptionsConfigSubstruct*)substruct;
    const OptionsGroupDef* def = OptionsConfig_Group(sub);
    if (sub->selected < sub->firstRow) sub->firstRow = sub->selected;
    if (sub->selected >= sub->firstRow + OPTIONS_ROWS) sub->firstRow = sub->selected - OPTIONS_ROWS + 1;
    s16 y = sub->GroupTitle->posY + sub->GroupTitle->GetHeight() + 4;
    for (u8 i = 0; i < sub->lineCount; i++) {
        bool shown = i >= sub->firstRow && i < sub->firstRow + OPTIONS_ROWS;
        sub->optionTitles[i]->SetCoords(OPTIONS_LEFT + 16, shown ? y : -100);
        if (!shown) continue;
        y += 4 + sub->optionTitles[i]->GetHeight();
        if (def->lines[i].kind == OptionsLine_Slider) y += SFXSlider->GetHeight();
    }
    sub->boxBottom = y;
}

// A line's text again (a toggle's value or a binding changed).
void WidgetOptionsConfig::RefreshLine(u8 line) {
    OptionsConfigSubstruct* sub = (OptionsConfigSubstruct*)substruct;
    if (line >= sub->lineCount) return;
    const OptionsLineDef* def = &OptionsConfig_Group(sub)->lines[line];
    const char* text = def->kind == OptionsLine_Bind ? OptionsBindText(def, sub->listening && line == sub->selected)
                                                     : def->text();
    Utilities::ChangeWidgetText(sub->optionTitles[line], (char*)text, true);
}

// Draw the name entry box (if open), the volume sliders (a dim bar, then the
// set part in colour), the pulsing highlight, and the lines.
Gfx* WidgetOptionsConfig::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    OptionsConfigSubstruct* sub = (OptionsConfigSubstruct*)substruct;
    if (sub->nameEntry) {
        Utilities::MoveWidget2(sub->nameEntry, posX, posY);
        g = sub->nameEntry->Render(g, x0, y0, x1, y1);
    }
    // PORT (stage I3): a slider under each slider line (the group's table): a dim full bar, then the set part in colour
    const OptionsGroupDef* def = OptionsConfig_Group(sub);
    for (u8 i = 0; i < sub->lineCount; i++) {
        if (def->lines[i].kind != OptionsLine_Slider) continue;
        WidgetBorg8* slider = i == 0 ? SFXSlider : BGMSlider;
        s16 x = sub->optionTitles[i]->posX;
        s16 y = sub->optionTitles[i]->posY + sub->optionTitles[i]->GetHeight();
        slider->col.A = col.A;
        slider->SetCoords(x, y);
        slider->SetColor(100, 100, 100, col.A >> 2);
        g = slider->Render(g, x0, y0, x1, y1);
        s16 right = slider->boundX1;
        slider->boundX1 = slider->posX + (u32)(slider->GetWidth() * *def->lines[i].volume);
        slider->SetColor(sub->red0, sub->green0, sub->blue0, col.A);
        g = slider->Render(g, x0, y0, x1, y1);
        slider->boundX1 = right;
    }
    // PORT (stage I4): a rule above the help line, the page's width, in the help line's grey
    if (sub->HelpText)
        g = DrawRectangle(g, OPTIONS_LEFT - 8, OPTIONS_HELP_Y - 5, SCREEN_WIDTH - 24, OPTIONS_HELP_Y - 4, 185, 185, 185,
                          (u8)(col.A * 3 / 4));
    // the highlighted line pulses from (red0, green0, blue0, alpha0) to
    // (red1, green1, blue1, alpha1) in blendSteps steps; blendStep is the step, blendDir the direction
    col.R = sub->red0 + ((sub->red1 - sub->red0) / sub->blendSteps) * sub->blendStep;
    col.G = sub->green0 + ((sub->green1 - sub->green0) / sub->blendSteps) * sub->blendStep;
    col.B = sub->blue0 + ((sub->blue1 - sub->blue0) / sub->blendSteps) * sub->blendStep;
    u8 alpha = sub->alpha0 + ((sub->alpha1 - sub->alpha0) / sub->blendSteps) * sub->blendStep;
    sub->blendStep += sub->blendDir;
    if (sub->blendStep == 0 || sub->blendStep == sub->blendSteps) sub->blendDir = -sub->blendDir;
    if (sub->selected < sub->lineCount)
        sub->optionTitles[sub->selected]->SetColor(col.R, col.G, col.B, alpha * (u8)(col.A / 255));
    return RenderChildren(g, x0, y0, x1, y1);
}

// Fade the name entry box and the menu in or out (60 a frame): while the box
// is open the menu fades out and the box in, else the other way round.
u8 WidgetOptionsConfig::Tick() {
    OptionsConfigSubstruct* sub = (OptionsConfigSubstruct*)substruct;
    if (sub->listening) {   // PORT (stage I4): a bind line waits for a press, or the defaults are being restored
        Port_PadBindTick();
        if (Port_PadBindFinished()) {
            sub->listening = 0;
            for (u8 i = 0; i < sub->lineCount; i++) RefreshLine(i);
            RefreshHelp();
            PlayAudioSound(&gGlobals.SFXStruct, BORG12_CursorChirp, 0, 1.0, 30, 0);
        }
    }
    if (sub->nameEntry) sub->nameEntry->Tick();
    if (sub->renameOpen) {   // the name entry box fades in, the menu out
        if (sub->nameEntry->col.A < 195) {
            sub->nameEntry->col.A += 60;
            Utilities::SetAlpha(sub->nameEntry, sub->nameEntry->col.A);
        }
        else {
            sub->nameEntry->col.A = 255;
            Utilities::SetAlpha(sub->nameEntry, sub->nameEntry->col.A);
        }
        if (col.A > 60) {
            col.A -= 60;
            Utilities::SetAlpha(this, col.A);
        }
        else {
            col.A = 0;
            Utilities::SetAlpha(this, 0);
        }
    }
    else {   // the box fades out (and closes), the menu in
        if (sub->nameEntry) {
            if (sub->nameEntry->col.A > 60) {
                sub->nameEntry->col.A -= 60;
                Utilities::SetAlpha(sub->nameEntry, sub->nameEntry->col.A);
            }
            else if (sub->nameEntry->col.A != 0) {
                sub->nameEntry->col.A = 0;
                Utilities::SetAlpha(sub->nameEntry, 0);
            }
            else {   // faded out: close it
                Unlink(sub->nameEntry);
                if (sub->nameEntry) delete sub->nameEntry;
                sub->nameEntry = NULL;
            }
        }
        if (col.A < 195) {
            col.A += 60;
            Utilities::SetAlpha(this, col.A);
        }
        else {
            col.A = 255;
            Utilities::SetAlpha(this, 255);
        }
    }
    return TickChildren();
}

// Widget type number.
u32 WidgetOptionsConfig::GetNumber() {
    return WidgetN_Other;
}
