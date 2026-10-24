// =============================================================================
// Widgets: the caption box of the cinematics
//
// A black box at the bottom of the screen with a gradient strip above it and
// one text widget inside. With `resize` set, the box grows upwards when a
// caption needs more lines.
//
// Used by: the cinematic captions (CinematicText.cpp).
//
// ROM: 0x56330-0x56780 (Rev 1)
// =============================================================================
// BUILD: widget/CinematicText 56330

#include "globals.h"
#include "dialogue/cinematics.h"
#include "ui/widgets/WidgetText.h"
#include "ui/widgets/Utilities.h"
#include "lib/stringN64.h"

// Make the caption box. `box` is x, y, x1, y1; the text sits `padX`/`padY`
// inside it.
WidgetCinematicText::WidgetCinematicText(u16 (*box)[4], u16 padX, u16 padY, Color32 *txtCol, u32 resize)
    : WidgetMenu() {
    textW = NULL;
    background = NULL;
    gradient = NULL;
    memcpy(dimensions, *box, sizeof(dimensions));   // PORT: was GCC's __builtin_memcpy
    this->padX = padX;
    this->padY = padY;
    u16 x = (*box)[0];
    u16 y = (*box)[1];
    u16 x1 = (*box)[2];
    u16 y1 = (*box)[3];
    u16 *dims = dimensions;
    dims[0] = x;
    dims[1] = y;
    dims[2] = x1;
    dims[3] = y1;
    this->resize = resize;
    background = WidgetBorg8At(this, BORG8_Pixel, 0, (*box)[1], SCREEN_WIDTH, (*box)[3]);
    background->SetColor(COLOR_BLACK);
    gradient = Utilities::AddBorg8Widget2(this, loadBorg8(BORG8_GradientD), 0, (*box)[1] - 11, SCREEN_WIDTH,
                                          (*box)[1] - 1);
    gradient->SetColor(COLOR_BLACK);
    textW = new WidgetText(" ", 0x100);
    SetWidgetBounds(textW, padX + (*box)[0], padY + (*box)[1], (*box)[2] - 5, (*box)[3] - padY);
    textW->SetCoords((*box)[0] + padX, (*box)[1] + padY);
    textW->SetColor(txtCol->R, txtCol->G, txtCol->B, txtCol->A);
    Link(textW);
}

// Free the box and the gradient.
WidgetCinematicText::~WidgetCinematicText() {
    free_borg8_widget(gradient);
    free_borg8_widget(background);
}

// Show a new caption (and grow the box if it needs more room).
void WidgetCinematicText::SetText(char *txt) {
    N64strcpy(Utilities::GetWidgetText(textW), txt);
    if (resize) {
        u16 height = dimensions[3] - dimensions[1];
        u16 textHeight = textW->GetHeight();
        u16 box[4];
        STACK_PAD(box);
        u16 need = padY + (padY + textHeight);  // the text plus padding above and below
        u16 *fill = box;
        fill[0] = dimensions[0];
        fill[1] = dimensions[1];
        fill[2] = dimensions[2];
        fill[3] = dimensions[3];
        if (height < need) box[1] = box[3] - need;
        background->SetCoords(box[0], box[1]);
        SetWidgetBounds(background, box[0], box[1], box[2], box[3]);
        background->SetWidth(box[2] - box[0] + 1);
        background->SetHeight(box[3] - box[1] + 1);
        u16 top = box[1] - 11;
        gradient->SetCoords(box[0], top);
        SetWidgetBounds(gradient, box[0], top, box[2], box[1] - 1);
        SetWidgetBounds(textW, box[0] + padX, box[1] + padY, box[2] - 5, box[3] - padY);
        textW->SetCoords(box[0] + padX, box[1] + padY);
    }
}
