// =============================================================================
// UI widgets: text popups (a message in a dark box, closed with A/B/C)
//
// TextPopup_New builds a centered box with a shaded background and one text,
// which fades in, closes on A, B, C-up or C-down, and fades out.
// TextBox_Centered sizes the box to the text first. ErrPopup (textPopup.h)
// is the usual way to show one.
//
// Used by: shops, crafting, the trap menu, cheat codes and other menus.
//
// ROM: 0x456B0-0x45A40 (Rev 1); yaml name "textPopup" (the debug build's "widget/textbox")
// =============================================================================
// BUILD: textPopup 456b0

#include "globals.h"
#include "ui/widgets/textPopup.h"
#include "ui/widgets/WidgetMenu.h"
#include "ui/widgets/Utilities.h"
#include "game/title/titleScreen.h"
#include "port/mouse_menu.h"   // PORT (2026-12-13): a click anywhere closes a message box

// Fade in (90 a frame) up to the box's alpha. Returns the new state.
u8 TextPopup_FadeIn(BaseWidget* w) {
    u8 done = false;
    if (w->col.A < textbox_alpha - 90) w->col.A += 90;
    else {
        w->col.A = textbox_alpha;
        done = true;
    }
    Utilities::SetAlpha(w, w->col.A);
    if (done) w->state = WidgetS_FadedIn;
    return w->state;
}

// Fade out (90 a frame). Returns the new state.
u8 TextPopup_FadeOut(BaseWidget* w) {
    u8 done = false;
    if (w->col.A > 90) w->col.A -= 90;
    else {
        w->col.A = 0;
        done = true;
    }
    Utilities::SetAlpha(w, w->col.A);
    if (done) w->state = WidgetS_Closed;
    return w->state;
}

// A, B, C-up or C-down: close the popup.
BaseWidget* TextPopup_Close(BaseWidget* caller, BaseWidget* popup) {
    popup->SetState(WidgetS_Closing);
    return NULL;
}

// Make a w x h popup in the middle of the screen showing `txt` in the first
// colour, on a box with the second colour's alpha. Adds it to the widget
// handler if `addToHandler`.
// PORT (Jeremy's report 2026-12-13-172813: "you should just be able to click anywhere"): the message box is the
// mouse's only target while it's up, the whole screen, and a click is A (which closes it)
namespace {
class PortTextPopup : public WidgetMenu {
public:
    Gfx* Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) override {
        Port_MouseModalBegin();
        Port_MouseTarget(PORT_MOUSE_BUTTON, this, 0x8000, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
        Port_MouseModalEnd();
        return WidgetMenu::Render(g, x0, y0, x1, y1);
    }
};
} // namespace

WidgetMenu* TextPopup_New(const char* txt, u16 w, u16 h, u8 red0, u8 green0, u8 blue0, u8 alpha0,
                          u8 red1, u8 green1, u8 blue1, u8 alpha1, u32 addToHandler) {
    u16 x = (SCREEN_WIDTH - w) / 2;
    u16 y = (SCREEN_HEIGHT - h) / 2;
    WidgetMenu* popup = new PortTextPopup();   // PORT: was a plain WidgetMenu (the mouse's target above)
    popup->fadeIn = TextPopup_FadeIn;
    popup->fadeOut = TextPopup_FadeOut;
    textbox_bgAlpha = alpha1;
    popup->Link(IntroMenu_ShadowBG(x, y, x + w + 8, y + h));
    textbox_alpha = alpha0;
    WidgetText* text = Utilities::AddTextWidget(popup, txt, x + 4, y + 4, red0, green0, blue0, 0);
    text->boundX1 = w + (x + 4);
    text->boundY1 = h + (y + 4);
    popup->BButtonFunc = TextPopup_Close;
    popup->AButtonFunc = TextPopup_Close;
    popup->CDownButtonFunc = TextPopup_Close;
    popup->CUpButtonFunc = TextPopup_Close;
    Utilities::SetAlpha(popup, 0);
    if (addToHandler) WHANDLE->AddWidget(popup);
    return popup;
}

// A popup as wide as `txt` (at most `widthMax`) and as tall as it needs.
WidgetMenu* TextBox_Centered(const char* txt, u16 widthMax, Color32* txtCol, Color32* bgCol, u32 addToHandler) {
    u16 width = Font::GetWidth(gGlobals.scene.font, txt);
    if (width < widthMax) widthMax = width;
    return TextPopup_New(txt, widthMax, Font::GetHeight(gGlobals.scene.font, txt, 0, widthMax) + 5,
                         txtCol->R, txtCol->G, txtCol->B, txtCol->A,
                         bgCol->R, bgCol->G, bgCol->B, bgCol->A, addToHandler);
}
