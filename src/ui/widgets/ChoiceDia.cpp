// =============================================================================
// UI widgets: small widget helpers and WidgetChoiceDia, the choice box
//
// The helpers build common widgets in one call (an item icon or portrait, a
// Borg8 image filling a box, a plain background) and free them again.
// WidgetChoiceDia is a dark framed box with an optional text above a scroll
// menu of choices, centered on the screen. A picks the highlighted choice
// (varU8 = 0xFF; the destructor then runs that entry's A function), B
// cancels when canCancel is set. While a box is open it replaces
// freeWidgetFunc, so closed widgets are deleted at once.
//
// Used by: dialogue choices, the trap menu, Controller Pak messages, combat.
//
// ROM: 0x45DD0-0x472A0 (Rev 1); yaml name "widget/ChoiceDia" (one unnamed
//   segment in the debug build, 0x4D830-0x4ED00)
// =============================================================================
// BUILD: widget/ChoiceDia 45dd0

#include "globals.h"
#include "engine/heapN64.h"
#include "ui/widgets/Utilities.h"
#include "ui/widgets/WidgetChoiceDia.h"
#include "ui/widgets/WidgetScrollMenu.h"
#include "ui/widgets/CombatScrollMenu.h"
#include "ui/menuImages.h"
#include "engine/graphics.h"
#include "borg/borg8.h"   // PORT (Q44): DrawRectangle
#include "port/mouse_menu.h"   // PORT (U45): a question box is modal for the mouse
#include "port/shadow_plate.h"   // PORT (U73)

// A Borg8 widget showing an item's icon (type 0) or an entity's portrait
// (type 1), w x h, linked to `parent` if given. ID 0 gives an empty one.
BaseWidget* ofunc_icon_or_portrait(BaseWidget* parent, ItemID ID, u16 w, u16 h, u8 type) {
    u32 index;
    Borg8Header* b8 = NULL;
    if (ID) {
        switch (type) {
            case 0:
                GetItemImage(ID, &index);
                break;
            case 1:
                index = gEntityDB->GetPortrait(ID);
                break;
        }
        b8 = loadBorg8(index);
    }
    BaseWidget* widget = new WidgetBorg8(b8);
    widget->varU16 = ID;
    widget->SetWidth(w);
    widget->SetHeight(h);
    if (parent) parent->Link(widget);
    return widget;
}

// A Borg8 widget with image `index` (0: none) filling x0,y0-x1,y1, linked to
// `parent` if given.
WidgetBorg8* WidgetBorg8At(BaseWidget* parent, u16 index, u16 x0, u16 y0, u16 x1, u16 y1) {
    Borg8Header* b8 = NULL;
    if (index) b8 = loadBorg8(index);
    WidgetBorg8* widget = new WidgetBorg8(b8);
    if (widget == NULL) return NULL;
    widget->SetCoords(x0, y0);
    u16 w = x1 - x0 + 1;
    u16 h = y1 - y0 + 1;
    widget->SetWidth(w);
    widget->SetHeight(h);
    if (parent) parent->Link(widget);
    return widget;
}

// A plain coloured background filling x0,y0-x1,y1 (and clipped to it).
BaseWidget* AddColorBackground(BaseWidget* parent, u16 x0, u16 y0, u16 x1, u16 y1, u8 r, u8 g, u8 b, u8 a) {
    BaseWidget* bg = Utilities::DebugBackground(parent, x0, y0, x1 - x0, y1 - y0, r, g, b, a);
    bg->SetBounds(y0, x0, x1, y1);
    return bg;
}

// Give a scroll menu its highlight colours: it pulses from `from` to `to` in
// `steps` steps.
void Ofunc_SetScrollMenuPulse(BaseWidget* w, Color32* from, Color32* to, u16 steps) {
    if (w->GetNumber() == WidgetN_ScrollMenu) {
        WSMSub* sub = (WSMSub*)w->substruct;
        sub->blendSign = 1;
        sub->reds[0] = from->R;
        sub->greens[0] = from->G;
        sub->blues[0] = from->B;
        sub->alphas[0] = from->A;
        sub->reds[1] = to->R;
        sub->greens[1] = to->G;
        sub->blues[1] = to->B;
        sub->alphas[1] = to->A;
        sub->col.R = from->R;
        sub->col.G = from->G;
        sub->col.B = from->B;
        sub->col.A = from->A;
        sub->blendA = steps;
        sub->blendB = 0;
    }
}

// Free a Borg8 widget's image (the widget itself stays).
void free_borg8_widget(BaseWidget* w) {
    if (w && w->borg8) FREEQB8(w->borg8);
}

// freeWidgetFunc while a choice box is open: take the widget out of the
// handler and delete it.
void FreeChoiceWidget(BaseWidget* w) {
    if (w) {
        WHANDLE->FreeWidget(w);
        delete w;
    }
}

// Fill in a box (x0, y0, x1, y1).
static inline void SetBox(u16* box, u16 x0, u16 y0, u16 x1, u16 y1) {
    box[0] = x0;
    box[1] = y0;
    box[2] = x1;
    box[3] = y1;
}

// A choice box with the frame, text and menu boxes given (x0, y0, x1, y1 each).
WidgetChoiceDia::WidgetChoiceDia(u16 choices, const char* msg, u16* frameBox, u16* textBox, u16* menuBox,
                                 Color32* textCol, Color32* menuCol, u32 cancel)
    : WidgetMenu() {
    gChoiceDiaPrevFreeFunc = freeWidgetFunc;
    freeWidgetFunc = FreeChoiceWidget;
    SetImages(frameBox, 0);
    TextWidget = Utilities::AddTextWidget3(this, msg, textBox[0], textBox[1], textBox[2], textBox[3],
                                           textCol->R, textCol->G, textCol->B, textCol->A);
    scrollMenu = Utilities::AddScrollMenu(this, choices, menuBox[0], menuBox[1], menuBox[0], menuBox[1],
                                          menuBox[2], menuBox[3], menuCol->R, menuCol->G, menuCol->B,
                                          menuCol->A, 0);
    canCancel = cancel;
}

// A centered choice box `width` wide with a text above the choices
// (Update sets the heights).
WidgetChoiceDia::WidgetChoiceDia(u16 choices, const char* msg, u16 width, Color32* textCol, Color32* menuCol,
                                 u32 cancel, u16 gap, u16 margin)
    : WidgetMenu() {
    gChoiceDiaPrevFreeFunc = freeWidgetFunc;
    u16 half = width >> 1;
    u16 x0 = SCREEN_CENTERW - half;
    u16 x1 = SCREEN_CENTERW + half;
    freeWidgetFunc = FreeChoiceWidget;
    u16 box[4];
    STACK_PAD(box);
    SetBox(box, x0 - margin, 0, x1 + margin, SCREEN_HEIGHT);   // the frame
    SetImages(box, 0);
    box[0] = x0;   // the text box: the same, without the margin
    box[2] = x1;
    TextWidget = Utilities::AddTextWidget3(this, msg, box[0], box[1], box[2], box[3],
                                           textCol->R, textCol->G, textCol->B, textCol->A);
    scrollMenu = Utilities::AddScrollMenu(this, choices, x0 - 1, 0, x0 - 1, 0, x1 + 1, SCREEN_HEIGHT,
                                          menuCol->R, menuCol->G, menuCol->B, menuCol->A, 0);
    textGap = gap;
    border = margin;
    canCancel = cancel;
}

// A centered choice box `width` wide without a text.
WidgetChoiceDia::WidgetChoiceDia(u16 choices, u16 width, Color32* menuCol, u32 cancel, u16 margin)
    : WidgetMenu() {
    gChoiceDiaPrevFreeFunc = freeWidgetFunc;
    u16 half = width >> 1;
    u16 x0 = SCREEN_CENTERW - half;
    u16 x1 = SCREEN_CENTERW + half;
    freeWidgetFunc = FreeChoiceWidget;
    u16 box[4];
    STACK_PAD(box);
    SetBox(box, x0 - margin, 0, x1 + margin, SCREEN_HEIGHT);   // the frame
    SetImages(box, 0);
    TextWidget = NULL;
    scrollMenu = Utilities::AddScrollMenu(this, choices, x0 - 1, 0, x0 - 1, 0, x1 + 1, SCREEN_HEIGHT,
                                          menuCol->R, menuCol->G, menuCol->B, menuCol->A, 0);
    canCancel = cancel;
    border = margin;
    textGap = 0;
}

// A centered choice box with a combat scroll menu, width x height.
WidgetChoiceDia::WidgetChoiceDia(u16 choices, u16 width, u16 height, u32 cancel, u16 margin)
    : WidgetMenu() {
    gChoiceDiaPrevFreeFunc = freeWidgetFunc;
    u16 half = (width + 1) >> 1;
    u16 x0 = SCREEN_CENTERW - half;
    u16 x1 = SCREEN_CENTERW + half;
    freeWidgetFunc = FreeChoiceWidget;
    u16 box[4];
    STACK_PAD(box);
    SetBox(box, x0 - margin, 0, x1 + margin, SCREEN_HEIGHT);   // the frame
    SetImages(box, 0);
    TextWidget = NULL;
    scrollMenu = new WidgetCombatScrollMenu(choices);
    scrollMenu->SetHeight(height);
    scrollMenu->SetWidth(width);
    scrollMenu->SetCoords(x0 - 1, 0);
    SetWidgetBounds(scrollMenu, x0 - 1, 0, x1 + 1, height);
    Link(scrollMenu);
    canCancel = cancel;
    border = margin;
    textGap = 0;
}

// Put freeWidgetFunc back, free the frame images and, if a choice was made,
// run the chosen entry's A function.
WidgetChoiceDia::~WidgetChoiceDia() {
    freeWidgetFunc = gChoiceDiaPrevFreeFunc;
    gChoiceDiaPrevFreeFunc = NULL;
    FREEQB8(borg8WidgetB->borg8);
    FREEQB8(borg8WidgetC->borg8);
    FREEQB8(borg8WidgetD->borg8);
    FREEQB8(borg8WidgetE->borg8);
    FREEQB8(borg8WidgetF->borg8);
    FREEQB8(borg8WidgetG->borg8);
    FREEQB8(borg8WidgetH->borg8);
    FREEQB8(borg8WidgetI->borg8);
    FREEQB8(borg8WidgetA->borg8);
    if (varU8 == 0xFF) {
        BaseWidget* chosen = Utilities::GetHighlightedEntry(scrollMenu);
        if (chosen) chosen->AFunc();
    }
}

// Set up the image drawing, then draw the box.
Gfx* WidgetChoiceDia::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    // PORT (Q44, S9b's shade for every question box): the box's own fill (a stretched pixel picture) is a light veil,
    // so over a busy page the page's words showed through behind the box's (the after-battle loot box); a near-opaque
    // dark rectangle under it, the fill's size. Only boxes with a question (a text): the battle's spell, item and
    // skill lists (no text) stay as shipped over the battlefield.
    if (TextWidget && borg8WidgetA) {
        BaseWidget* a = borg8WidgetA;
        // (U73, Jeremy's report 2026-11-28-120244: "make this pop up with the better black png bg": the game's ragged
        // shadow picture in black, as the port's other boxes, U69; was a plain rectangle)
        g = Port_ShadowPlate(g, a->posX, a->posY, a->posX + a->GetWidth(), a->posY + a->GetHeight(), 235);
    }
    RSPFUNC6(g);
    Port_MouseModalBegin();   // PORT (U45, Q48): while a box is up only its choices are the mouse's
    g = WidgetMenu::Render(g, x0, y0, x1, y1);
    Port_MouseModalEnd();
    return g;
}

// A: choose the highlighted entry.
BaseWidget* WidgetChoiceDia::AFunc() {
    varU8 = 0xFF;
    return this;
}

// B: close without a choice, if allowed.
BaseWidget* WidgetChoiceDia::BFunc() {
    if (!canCancel) return NULL;
    varU8 = 0;
    return this;
}

// Up: move the highlight up.
BaseWidget* WidgetChoiceDia::UpFunc() {
    scrollMenu->UpFunc();
    return NULL;
}

// Down: move the highlight down.
BaseWidget* WidgetChoiceDia::DownFunc() {
    scrollMenu->DownFunc();
    return NULL;
}

// Add a choice.
void WidgetChoiceDia::AppendScrollMenu(BaseWidget* entry) {
    scrollMenu->Append(entry);
}

// Make the frame around `box` (x0, y0, x1, y1): a black fill (A), the four
// gradient edges (B left, C top, D right, E bottom) and the four rounded
// corners (F, G, H, I clockwise from the top left). `wide` moves the right
// side one pixel out.
void WidgetChoiceDia::SetImages(u16* box, u32 wide) {
    Borg8Header* b8;
    int extra = wide != 0;   // one more pixel on the right
    borg8WidgetA = Utilities::AddBorg8Widget2(this, loadBorg8(BORG8_Pixel), box[0], box[1], box[2], box[3]);
    b8 = loadBorg8(BORG8_GradientD);
    borg8WidgetC = Utilities::AddBorg8Widget2(this, b8, box[0], box[1] - b8->dat.Height, box[2], box[1]);
    b8 = loadBorg8(BORG8_GradientC);
    borg8WidgetE = Utilities::AddBorg8Widget2(this, b8, box[0], box[3], box[2], box[3] + b8->dat.Height);
    b8 = loadBorg8(BORG8_GradientA);
    borg8WidgetB = Utilities::AddBorg8Widget2(this, b8, box[0] - b8->dat.Width - 1, box[1], box[0] - 1, box[3]);
    b8 = loadBorg8(BORG8_GradientB);
    int rightX = extra + 1;
    borg8WidgetD = Utilities::AddBorg8Widget2(this, b8, box[2] + rightX, box[1],
                                              box[2] + b8->dat.Width + 1 + extra, box[3]);
    b8 = loadBorg8(BORG8_GradientRoundA);
    posX = box[0] - b8->dat.Width - 1;
    posY = box[1] - b8->dat.Height;
    borg8WidgetF = Utilities::AddBorg8Widget2(this, b8, box[0] - b8->dat.Width - 1, box[1] - b8->dat.Height,
                                              box[0] - 1, box[1]);
    b8 = loadBorg8(BORG8_GradientRoundB);
    borg8WidgetG = Utilities::AddBorg8Widget2(this, b8, box[2] + rightX, box[1] - b8->dat.Height,
                                              box[2] + b8->dat.Width + 1 + extra, box[1]);
    b8 = loadBorg8(BORG8_GradientRoundC);
    borg8WidgetH = Utilities::AddBorg8Widget2(this, b8, box[2] + rightX, box[3],
                                              box[2] + b8->dat.Width + 1 + extra, box[3] + b8->dat.Height);
    b8 = loadBorg8(BORG8_GradientRoundD);
    borg8WidgetI = Utilities::AddBorg8Widget2(this, b8, box[0] - b8->dat.Width - 1, box[3],
                                              box[0] - 1, box[3] + b8->dat.Height);
    Utilities::SetWidgetColor(this, COLOR_BLACK);
    SetWidgetBounds(borg8WidgetB, FULL_SCREENSPACE);
    SetWidgetBounds(borg8WidgetC, FULL_SCREENSPACE);
    SetWidgetBounds(borg8WidgetD, FULL_SCREENSPACE);
    SetWidgetBounds(borg8WidgetE, FULL_SCREENSPACE);
    SetWidgetBounds(borg8WidgetF, FULL_SCREENSPACE);
    SetWidgetBounds(borg8WidgetG, FULL_SCREENSPACE);
    SetWidgetBounds(borg8WidgetH, FULL_SCREENSPACE);
    SetWidgetBounds(borg8WidgetI, FULL_SCREENSPACE);
}

// Make `w` wider by x, half on each side.
void WidgetChoiceDia_moveX(BaseWidget* w, s16 x) {
    w->SetWidth(w->GetWidth() + x);
    x >>= 1;
    w->boundX0 -= x;
    w->posX -= x;
    w->boundX1 += x;
}

// Make the box wider by x (the middle parts grow, the sides move out).
void WidgetChoiceDia::MoveX(s16 x) {
    WidgetChoiceDia_moveX(scrollMenu, x);
    WidgetChoiceDia_moveX(borg8WidgetC, x);
    WidgetChoiceDia_moveX(borg8WidgetE, x);
    WidgetChoiceDia_moveX(borg8WidgetA, x);
    s16 half = x >> 1;
    Utilities::MoveWidget(borg8WidgetB, -half, 0);
    Utilities::MoveWidget(borg8WidgetF, -half, 0);
    Utilities::MoveWidget(borg8WidgetI, -half, 0);
    Utilities::MoveWidget(borg8WidgetD, half, 0);
    Utilities::MoveWidget(borg8WidgetG, half, 0);
    Utilities::MoveWidget(borg8WidgetH, half, 0);
}

// Highlight choice h (the last one if h is past the end).
void WidgetChoiceDia::SetHighlight(u16 h) {
    WSMSub* sub = (WSMSub*)scrollMenu->substruct;
    if (sub) {
        if (h >= sub->numChoices) h = sub->numChoices - 1;
        sub->highlight = h;
    }
}

// Lay the box out: center the text and the choices vertically and fit the
// frame around them, then tick everything.
void WidgetChoiceDia::Update() {
    if (TextWidget) TextWidget->Tick();
    scrollMenu->Tick();
    u16 textH = 0;
    if (TextWidget) textH = TextWidget->GetHeight();
    u16 menuH = scrollMenu->GetHeight();
    if (scrollMenu->boundY1 < menuH) menuH = scrollMenu->boundY1;
    u16 top = (SCREEN_HEIGHT / 2) - (u16)(textH + textGap + menuH + border * 2) / 2;
    u16 frameTop = top - border;
    if (TextWidget) {
        TextWidget->boundY1 = top + textH;
        TextWidget->posY = top;
        TextWidget->boundY0 = top;
    }
    scrollMenu->posY = top;
    scrollMenu->boundY0 = top;
    if (TextWidget) {   // the choices go below the text
        int menuTop = (u16)TextWidget->boundY1 + textGap;
        scrollMenu->posY = menuTop;
        scrollMenu->boundY0 = menuTop;
    }
    // the choices' bottom, then the frame's (written this way to match the original: one running y)
    s32 y = menuH + (u16)scrollMenu->boundY0;
    scrollMenu->boundY1 = y;
    y += border;
    borg8WidgetA->posY = frameTop;
    u16 frameBottom = y;
    u16 frameH = frameBottom - frameTop;
    borg8WidgetA->SetHeight(frameH);
    borg8WidgetB->posY = frameTop;
    borg8WidgetB->SetHeight(frameH);
    borg8WidgetC->posY = frameTop - borg8WidgetC->GetHeight();
    borg8WidgetD->posY = frameTop;
    borg8WidgetD->SetHeight(frameH);
    borg8WidgetE->posY = frameBottom;
    borg8WidgetF->posY = frameTop - borg8WidgetF->GetHeight();
    borg8WidgetG->posY = frameTop - borg8WidgetG->GetHeight();
    borg8WidgetH->posY = frameBottom;
    borg8WidgetI->posY = frameBottom;
    Tick();
}

// Move `w` to x,y and tick it.
void Ofunc_MoveAndTick(BaseWidget* w, s16 x, s16 y) {
    Utilities::MoveWidget(w, x - w->posX, y - w->posY);
    w->Tick();
}

// Colour the box's black fill.
void WidgetChoiceDia::SetFillColor(Color32* c) {
    borg8WidgetA->SetColor(c->R, c->G, c->B, c->A);
}
