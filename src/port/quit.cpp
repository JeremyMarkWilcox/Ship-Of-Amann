// PORT: Quit Game (stage S9): see port/quit.h.
#include "port/quit.h"
#include "port/port_log.h"
#include "port/script.h"
#include "globals.h"
#include "ui/widgets/handler.h"
#include "ui/widgets/WidgetChoiceDia.h"
#include "ui/widgets/WidgetClipText.h"
#include "ui/widgets/textPopup.h"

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
