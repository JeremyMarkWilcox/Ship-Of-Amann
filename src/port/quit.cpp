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
#include "ui/widgets/Utilities.h"
#include "ui/font.h"
#include <string>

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
// (S9b's darker fill, Jeremy 2026-11-02: "should be darker so it doesn't look like an overlap", is every question
// box's since Q44: WidgetChoiceDia::Render.)

// Q43: the question and the choices each centred in the box as a block (the widest line, then the widest choice), the
// box with room around them. `width` is the box's text width.
int WidestLine(const char* text) {
    int widest = 0;
    std::string line;
    for (const char* p = text;; p++) {
        if (*p == '\n' || !*p) {
            int w = Font::GetWidth(gGlobals.scene.font, line.c_str());
            if (w > widest) widest = w;
            line.clear();
            if (!*p) break;
        } else {
            line += *p;
        }
    }
    return widest;
}
void Centre(WidgetChoiceDia* box, const char* text, const char* const* choices, int count, int width) {
    if (box->TextWidget) Utilities::MoveWidget(box->TextWidget, (width - WidestLine(text)) / 2, 0);
    int widest = 0;
    for (int i = 0; i < count; i++) {
        int w = Font::GetWidth(gGlobals.scene.font, choices[i]);
        if (w > widest) widest = w;
    }
    Utilities::MoveWidget(box->scrollMenu, (width - widest) / 2, 0);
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
    // (Q43: the in-game question in two lines of its own, centred, with 6 pixels of room around and 4 above the
    // choices; it was one line wrapped at the box's edge, every line from the box's left)
    const char* text = inGame ? "Quit the game?\nAnything since your last save is lost." : "Quit the game?";
    int width = WidestLine(text) + 8;   // (each line on one row: the box as wide as its widest line, 150 at least)
    if (width < 150) width = 150;
    WidgetChoiceDia* box = new WidgetChoiceDia(2, text, width, &textColor, &backColor, 1, 4, 6);   // (B: Stay)
    BaseWidget* quit = WClipTXTSafe("Quit");
    quit->AButtonFunc = Quit;
    box->AppendScrollMenu(quit);
    BaseWidget* stay = WClipTXTSafe("Stay");
    stay->AButtonFunc = Stay;
    box->AppendScrollMenu(stay);
    box->Update();
    static const char* const kChoices[2] = {"Quit", "Stay"};
    Centre(box, text, kChoices, 2, width);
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
