// =============================================================================
// Menus: a one-line prompt in the side panel (WidgetMenuPrompt)
//
// A left-side popup that shows one coloured text, e.g. the hint the first time
// the party finds a potion or a spell. A, B or Start close it.
//
// Used by: the "first potion / first spell" hints.
//
// ROM: 0x357D0-0x35980 (Rev 1), yaml piece FirstPotionSpell.
// =============================================================================
// BUILD: FirstPotionSpell 357d0   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "ui/widgets/menuPrompt.h"
#include "ui/widgets/ItemDetails.h"
#include "ui/widgets/WidgetClipText.h"
#include "ui/widgets/Utilities.h"
#include "lib/stringN64.h"

#define PROMPT_RIGHT 149           // the right edge of the side panel's text

// The text at (x, y) in the given colour.
WidgetMenuPrompt::WidgetMenuPrompt(char* str, s32 x, s32 y, u8 r, u8 g, u8 b, u8 a) : WidgetMenu() {
    WidgetMenuPopup(this);
    WidgetClipText* txt = WClipTXTSafe(str);
    txt->SetColor(r, g, b, a);
    txt->SetCoords(x, y);
    Utilities::SetTextWidgetBoundsX(txt, x, PROMPT_RIGHT);
    this->Link(txt);
}

// A: close the prompt.
BaseWidget* WidgetMenuPrompt::AFunc() {
    return Close();
}

// B: close the prompt.
BaseWidget* WidgetMenuPrompt::BFunc() {
    return Close();
}

// Start: close the prompt.
BaseWidget* WidgetMenuPrompt::StartFunc() {
    return Close();
}

// Starts closing.
BaseWidget* WidgetMenuPrompt::Close() {
    this->SetState(WidgetS_Closing);
    return NULL;
}

// (The destructor is the compiler-made one.)
