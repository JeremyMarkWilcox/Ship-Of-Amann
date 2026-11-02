// PORT: Quit Game (stage S9): see port/quit.h.
#include "port/quit.h"
#include "port/port_log.h"
#include "port/script.h"
#include "globals.h"
#include "ui/widgets/handler.h"
#include "ui/widgets/WidgetChoiceDia.h"
#include "ui/widgets/WidgetClipText.h"
#include "ui/widgets/textPopup.h"
#include "ui/widgets/debugBG.h"

namespace {
bool sPending = false;
bool sJustAsked = false;
int sCount = 0;

BaseWidget* Quit(BaseWidget*, BaseWidget*) {
    sCount++;
    if (Port_ScriptActive()) {
        Port_Log("quit: Quit chosen (a script: counted, not closing; %d so far)", sCount);
    } else {
        Port_Log("quit: Quit chosen: closing");
        sPending = true;
    }
    return NULL;
}
// The choice box's own fill (a stretched pixel picture) shows as a light veil over a busy menu (Jeremy, 2026-11-02:
// "should be darker so it doesn't look like an overlap"): a near-opaque dark rectangle goes over it, under the text
// and the choices (put in the box's children right after the fill, so it draws in that order).
void Darken(WidgetChoiceDia* box) {
    BaseWidget* a = box->borg8WidgetA;
    if (!a) return;
    WidgetDebugBG* fill = new WidgetDebugBG(10, 8, 6, 225);
    fill->SetCoords(a->posX, a->posY);
    fill->SetWidth(a->GetWidth());
    fill->SetHeight(a->GetHeight());
    fill->SetBounds(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);   // (Y0, X0, X1, Y1)
    fill->parent = box;
    fill->siblingL = a;
    fill->siblingR = a->siblingR;
    if (a->siblingR) a->siblingR->siblingL = fill;
    else box->link4 = fill;
    a->siblingR = fill;
}

BaseWidget* Stay(BaseWidget*, BaseWidget*) {
    Port_Log("quit: Stay");
    return NULL;
}
}   // namespace

void Port_QuitAsk(bool inGame) {
    Port_Log("quit: asking (%s)", inGame ? "the pause menu" : "the title");
    sJustAsked = !inGame;   // (only the title's handlers take it)
    Color32 textColor;
    Color32 backColor;
    Color32_Set(&textColor, COLOR_WHITE);
    Color32_Set(&backColor, COLOR_TAN);   // (the shops' and trainers' question boxes)
    const char* text = inGame ? "Quit the game? Anything since your last save is lost." : "Quit the game?";
    WidgetChoiceDia* box = new WidgetChoiceDia(2, text, 150, &textColor, &backColor, 1, 0, 0);   // (B: Stay)
    BaseWidget* quit = WClipTXTSafe("Quit");
    quit->AButtonFunc = Quit;
    box->AppendScrollMenu(quit);
    BaseWidget* stay = WClipTXTSafe("Stay");
    stay->AButtonFunc = Stay;
    box->AppendScrollMenu(stay);
    box->Update();
    Darken(box);
    WHANDLE->AddWidget(box);
}

bool Port_QuitJustAsked() {
    bool j = sJustAsked;
    sJustAsked = false;
    return j;
}

bool Port_QuitTake() {
    bool p = sPending;
    sPending = false;
    return p;
}

int Port_QuitCount() {
    return sCount;
}
