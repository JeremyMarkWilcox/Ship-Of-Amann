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

// Build the screen: the title picture, the section titles (audio, graphics,
// game) and the option lines below them.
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
    s16 y = 40;
    sub->blendStep = 0;
    sub->blendDir = 1;
    sub->blendSteps = 20;
    if (fromTitle) y = 50;
    sub->selected = 0;
    sub->nameEntry = NULL;
    sub->renameOpen = 0;
    sub->TitleImage = WidgetB8(BORG8_TitleOptions);
    sub->TitleImage->SetCoords(SCREEN_CENTERW - (sub->TitleImage->GetWidth() >> 1), y);
    Link(sub->TitleImage);
    SFXSlider = WidgetB8(BORG8_Spacer);
    BGMSlider = WidgetB8(BORG8_Spacer);
    BGMSlider->SetColor(sub->red0, sub->green0, sub->blue0, sub->alpha0);
    SFXSlider->SetColor(sub->red0, sub->green0, sub->blue0, sub->alpha0);
    y += sub->TitleImage->GetHeight() + 10;
    sub->AudioTitle = WClipTXT(gGlobals.CommonStrings[0xA3]);
    sub->AudioTitle->SetCoords(72, y);
    sub->AudioTitle->SetColor(sub->red1, sub->green1, sub->blue1, sub->alpha0);
    y += sub->AudioTitle->GetHeight() + 4;
    sub->optionTitles[0] = WClipTXT(gGlobals.CommonStrings[0xA4]);   // sound effects
    sub->optionTitles[0]->SetCoords(88, y);
    sub->optionTitles[0]->SetColor(sub->red0, sub->green0, sub->blue0, sub->alpha0);
    y += 4 + (sub->optionTitles[0]->GetHeight() + SFXSlider->GetHeight());
    sub->optionTitles[1] = WClipTXT(gGlobals.CommonStrings[0xA5]);   // music
    sub->optionTitles[1]->SetCoords(88, y);
    sub->optionTitles[1]->SetColor(sub->red0, sub->green0, sub->blue0, sub->alpha0);
    y += 4 + (sub->optionTitles[1]->GetHeight() + BGMSlider->GetHeight());
    sub->GraphicsTitle = WClipTXT(gGlobals.CommonStrings[0xA6]);
    sub->GraphicsTitle->SetCoords(72, y);
    sub->GraphicsTitle->SetColor(sub->red1, sub->green1, sub->blue1, sub->alpha0);
    y += sub->GraphicsTitle->GetHeight() + 2;
    // PORT (stage H): the picture's shape (4:3 or wide) in place of the N64's resolution modes, which change nothing
    // on PC (Fast3D draws every mode at the window's size in 32-bit colour; they stay reachable from F2 and scripts)
    sub->optionTitles[2] = WClipTXTSafe((char*)Port_PictureOptionText());
    sub->optionTitles[2]->SetColor(sub->red0, sub->green0, sub->blue0, sub->alpha0);
    sub->optionTitles[2]->SetCoords(88, y);
    y += sub->optionTitles[2]->GetHeight() + 4;
    // PORT (stage G): the 2D texture filter, a PC setting saved to the config (port/image2d.h); its text is a
    // copy (WClipTXTSafe), as ChangeWidgetText reallocates it
    sub->optionTitles[3] = WClipTXTSafe((char*)Port_Image2DOptionText());
    sub->optionTitles[3]->SetCoords(88, y);
    sub->optionTitles[3]->SetColor(sub->red0, sub->green0, sub->blue0, sub->alpha0);
    y += sub->optionTitles[3]->GetHeight() + 4;
    if (!fromTitle) {   // from the pause menu: the game section, with renaming
        sub->GameTitle = WClipTXT(gGlobals.CommonStrings[0xAA]);
        sub->GameTitle->SetCoords(72, y);
        sub->GameTitle->SetColor(sub->red1, sub->green1, sub->blue1, sub->alpha0);
        y += sub->GameTitle->GetHeight() + 2;
        sub->optionTitles[4] = WClipTXT(gGlobals.CommonStrings[0xAB]);   // rename (PORT: index 4, after the filter)
        sub->optionTitles[4]->SetCoords(88, y);
        sub->optionTitles[4]->SetColor(sub->red0, sub->green0, sub->blue0, sub->alpha0);
    }
    else {
        sub->GameTitle = NULL;
        sub->optionTitles[4] = NULL;
    }
    LeftButtonFunc = options_func_Left;
    RightButtonFunc = options_func_Right;
    UpButtonFunc = options_func_Up;
    DownButtonFunc = options_func_Down;
    AButtonFunc = options_func_AButton;
    BButtonFunc = options_func_BButton;
    StartButtonFunc = options_func_StartButton;
    Link(sub->AudioTitle);
    if (sub->GameTitle) Link(sub->GameTitle);
    Link(sub->GraphicsTitle);
    for (u8 i = 0; i < 5; i++) {   // PORT (stage G): 5 lines
        if (sub->optionTitles[i]) Link(sub->optionTitles[i]);
    }
    Controller::GetDelay(0);
}

// Draw the name entry box (if open), the two volume sliders (a dim bar, then
// the set part in colour), the pulsing highlight, and the lines.
Gfx* WidgetOptionsConfig::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    OptionsConfigSubstruct* sub = (OptionsConfigSubstruct*)substruct;
    if (sub->nameEntry) {
        Utilities::MoveWidget2(sub->nameEntry, posX, posY);
        g = sub->nameEntry->Render(g, x0, y0, x1, y1);
    }
    // sound effects slider: a dim full bar, then the set part in colour
    s16 x = sub->optionTitles[0]->posX;
    s16 y = sub->optionTitles[0]->posY + sub->optionTitles[0]->GetHeight();
    SFXSlider->col.A = col.A;
    SFXSlider->SetCoords(x, y);
    SFXSlider->SetColor(100, 100, 100, col.A >> 2);
    g = SFXSlider->Render(g, x0, y0, x1, y1);
    s16 right = SFXSlider->boundX1;
    SFXSlider->boundX1 = SFXSlider->posX + (u32)(SFXSlider->GetWidth() * gGlobals.VolSFX);
    SFXSlider->SetColor(sub->red0, sub->green0, sub->blue0, col.A);
    g = SFXSlider->Render(g, x0, y0, x1, y1);
    SFXSlider->boundX1 = right;
    // music slider (at the same x as the first one)
    s16 y2 = sub->optionTitles[1]->posY + sub->optionTitles[1]->GetHeight();
    BGMSlider->col.A = col.A;
    BGMSlider->SetCoords(x, y2);
    BGMSlider->SetColor(100, 100, 100, col.A >> 2);
    g = BGMSlider->Render(g, x0, y0, x1, y1);
    right = BGMSlider->boundX1;
    BGMSlider->boundX1 = BGMSlider->posX + (u32)(BGMSlider->GetWidth() * gGlobals.VolBGM);
    BGMSlider->SetColor(sub->red0, sub->green0, sub->blue0, col.A);
    g = BGMSlider->Render(g, x0, y0, x1, y1);
    BGMSlider->boundX1 = right;
    // the highlighted line pulses from (red0, green0, blue0, alpha0) to
    // (red1, green1, blue1, alpha1) in blendSteps steps; blendStep is the step, blendDir the direction
    col.R = sub->red0 + ((sub->red1 - sub->red0) / sub->blendSteps) * sub->blendStep;
    col.G = sub->green0 + ((sub->green1 - sub->green0) / sub->blendSteps) * sub->blendStep;
    col.B = sub->blue0 + ((sub->blue1 - sub->blue0) / sub->blendSteps) * sub->blendStep;
    u8 alpha = sub->alpha0 + ((sub->alpha1 - sub->alpha0) / sub->blendSteps) * sub->blendStep;
    sub->blendStep += sub->blendDir;
    if (sub->blendStep == 0 || sub->blendStep == sub->blendSteps) sub->blendDir = -sub->blendDir;
    sub->optionTitles[sub->selected]->SetColor(col.R, col.G, col.B, alpha * (u8)(col.A / 255));
    return RenderChildren(g, x0, y0, x1, y1);
}

// Fade the name entry box and the menu in or out (60 a frame): while the box
// is open the menu fades out and the box in, else the other way round.
u8 WidgetOptionsConfig::Tick() {
    OptionsConfigSubstruct* sub = (OptionsConfigSubstruct*)substruct;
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
