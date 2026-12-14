// =============================================================================
// Dialogue: the dialogue box (DialougeClass) and its widgets (DiaMenuSub)
//
// DialougeClass runs one conversation from a Borg13 script: it builds the box
// (a portrait with a frame, a dark background with a gradient edge, the line
// of text and a scroll menu of answers), fills it with each new line, and
// lays it out. Types 2 and 4 are the big full-screen boxes (books, parchments,
// plaques) set up by BigBGDialoug. look_for_dialouge_v_Num strips the "V1234"
// line numbers the script texts start with.
//
// Used by: dialogue mode, cinematics, signs and books.
//
// ROM: 0x47450-0x48CE0 (Rev 1); yaml name "dialougfuncs" (the debug build's
//   "dialougfuncs")
// =============================================================================
// BUILD: dialougfuncs 47450

#include "globals.h"
#include "dialogue/dialoug.h"
#include "ui/widgets/Utilities.h"
#include "engine/Controller.h"
#include "borg/borg13.h"
#include "port/port_log.h"

// PORT (Jeremy, 2026-12-14, report 2026-12-14-181420): a shopkeeper's or trainer's "buy or train?" answers had no
// way out (B does nothing in a conversation; the BACK on screen did nothing): a last answer, PORT_ANSWER_LEAVE, ends
// the conversation as the script's own "end" command does. Only where an answer leads to a shop or lessons.
#define PORT_ANSWER_LEAVE 0xFFFE   // (an answer's line is a u8: never this)
static const char* const kPortLeaveText = "Nothing for now.";

// Does line `line` end the conversation itself (an answer that is already a way out)?
static bool PortEndsTalk(Borg13Data* dat, u32 line) {
    if (!dat || !dat->commands_pointer || line >= dat->CmdCount) return false;
    const borg13command& c = dat->commands_pointer[line];
    for (int k = 0; k < 4; k++)
        if (c.ops[k].com == B13Com_EndDialoug) return true;
    return false;
}

// Does line `line` (or a line under it, `depth` deep) open a shop or lessons?
static bool PortLeadsToShop(Borg13Data* dat, u32 line, int depth) {
    if (!dat || !dat->commands_pointer || line >= dat->CmdCount) return false;
    const borg13command& c = dat->commands_pointer[line];
    for (int k = 0; k < 4; k++)
        if (c.ops[k].com == B13Com_Shop || c.ops[k].com == B13Com_Train) return true;
    if (depth <= 0) return false;
    for (int i = 0; i < 8 && c.children[i] != 0xFF; i++)
        if (PortLeadsToShop(dat, c.children[i], depth - 1)) return true;
    return false;
}

// Make the box's widgets for dialogue type `type` (2 and 4: big boxes with
// background `bg`).
DiaMenuSub::DiaMenuSub(WidgetHandler* handler, u8 type, u8 bg) {
    SuperMenuClasses::Set();
    unused4 = NULL;
    switch (type) {
        case 2:
        case 4:   // the big boxes
            Init24(bg);
            return;
        case 0:
        case 1:
        case 3:
        default:
            break;
    }
    Portrait = WigetB8Blank;
    PortraitBorder = WigetB8Blank;
    Background = WigetB8Blank;
    Gradient = WigetB8Blank;
    text = new WidgetText("", 500);
    scrollMenu = new WidgetScrollMenu(9);
    Utilities::SetBorg8Dims(PortraitBorder, SuperMenuClasses::Add(BORG8_PortraitHighlight), false);
    Utilities::SetBorg8Dims(Background, SuperMenuClasses::Add(BORG8_Pixel), false);
    Utilities::SetBorg8Dims(Gradient, SuperMenuClasses::Add(BORG8_GradientD), false);
    Background->SetColor(COLOR_BLACK);
    Gradient->SetColor(COLOR_BLACK);
    Gradient->SetHeight(10);
    PortraitBorder->SetCoords(20, 180);
    Portrait->SetCoords(26, 186);
    // PORT (stage H5): at the window's left side when wide (the box's band and gradient span the window)
    PortraitBorder->portSide = Portrait->portSide = text->portSide = scrollMenu->portSide = -1;
    InitDefault(type);
}

// Lay out the normal box at the bottom of the screen: background, text right
// of the portrait, answers over the text.
void DiaMenuSub::InitDefault(u8 type) {
    switch (type) {
        case 2:
        case 4:   // the big boxes
            NOOP_8004e97c();
            return;
        case 0:
        case 1:
        case 3:
        default:
            break;
    }
    Background->boundX1 = SCREEN_WIDTH;
    Background->boundY0 = 180;
    Background->boundX0 = 0;
    Background->boundY1 = PortraitBorder->GetHeight() + 180;
    Background->SetCoords(Background->boundX0, Background->boundY0);
    Background->SetWidth(Background->boundX1 - Background->boundX0);
    Background->SetHeight(Background->boundY1 - Background->boundY0);
    text->boundX0 = PortraitBorder->GetWidth() + 26;
    text->boundX1 = Background->boundX1 - 26;
    text->boundY0 = Background->boundY0 + 4;
    text->boundY1 = Background->boundY1 - 4;
    text->SetCoords(text->boundX0, text->boundY0);
    text->SetColor(200, 200, 200, 255);
    scrollMenu->boundX0 = text->boundX0;
    scrollMenu->boundX1 = text->boundX1;
    scrollMenu->boundY0 = text->boundY0;
    scrollMenu->boundY1 = text->boundY1;
    scrollMenu->SetCoords(scrollMenu->boundX0, scrollMenu->boundY0);
    scrollMenu->SetWidth(scrollMenu->boundX1 - scrollMenu->boundX0);
    scrollMenu->SetColor(COLOR_TAN);
    Utilities::SetScrollMenuColors(scrollMenu, COLOR_TAN, 50, 45, 25, 63, 24);
    ((WSMSub*)scrollMenu->substruct)->vSpace = 4;
}

// Free the images (the widgets themselves belong to the menu).
DiaMenuSub::~DiaMenuSub() {
    SuperMenuClasses::Free();
    if (PortraitBorder) PortraitBorder->borg8 = NULL;
    if (Background) Background->borg8 = NULL;
    if (Gradient) Gradient->borg8 = NULL;
    if (Portrait) Portrait->borg8 = NULL;
}

// Make the big box's widgets: a full-screen background, a text (with a shadow
// for the plaques, 10-12) and the answers.
void DiaMenuSub::Init24(u8 bg) {
    Background = WidgetBorg8At(NULL, 0, FULL_SCREENSPACE);
    bool plaque = false;
    if (bg == 12 || bg == 10 || bg == 11) plaque = true;
    if (!plaque) {
        text = new WidgetText(" ", 512);
        text->SetColor(COLOR_BROWN1);
        SetWidgetBounds(text, 64, 30, 256, 205);
        text->SetCoords(64, 30);
        text->boundX0 = 64;
        if (bg == 4) text->boundX1 -= 16;
        shadText = NULL;
    }
    else {
        text = NULL;
        shadText = new WidgetShadowText(" ", 512);
        SetWidgetBounds(shadText, 64, 30, 256, 205);
        Utilities::SetTextWidgetBoundsX(shadText, shadText->boundX0, shadText->boundX1);
        shadText->SetColor(COLOR_BROWN1);
        shadText->SetCoords(64, 30);
        shadText->boundX0 = 64;
    }
    scrollMenu = Utilities::AddScrollMenu(NULL, 9, 75, 55, 75, 55, 256, 205, COLOR_BROWN1, 0);
    PortraitBorder = NULL;
    Portrait = NULL;
    Gradient = NULL;
    ((WSMSub*)scrollMenu->substruct)->vSpace = 4;
}

// (Nothing to lay out for the big box.)
void DiaMenuSub::NOOP_8004e97c() {
}

// A dialogue box whose menu goes to `h`.
DialougeClass::DialougeClass(WidgetHandler* h) {
    handler = h;
    unused0 = 0;
    sameSpeakerNext = 0;
    inst = NULL;
    paused = 0;
    menu = NULL;
    menuShown = 0;
    borg_13_dat = NULL;
}

// Start the conversation in `b13` (box type `boxType`, background `bg`).
// Returns false if there is nothing to show.
bool DialougeClass::StartDialoug(Borg13Data* b13, dialougeInstance* dialogue, u8 boxType, u8 bg) {
    borg_13_dat = b13;
    menuShown = 0;
    if (b13 == NULL) return false;
    type = boxType;
    sameSpeakerNext = 0;
    paused = 0;
    inst = dialogue;
    NextDialogStep(inst, borg_13_dat, 0);
    if (inst == NULL) return false;
    if (inst->borg13End) return false;
    LoadMenuSubstruct(bg);
    if (paused) {
        menuShown = 0;
        return false;
    }
    if (menuShown == 0) {
        menuShown = 1;
        handler->AddWidget(menu);
    }
    Controller::GetDelay(0);
    return Setup();
}

// Go on with answer `w` chosen: run the script to the next line and show it.
bool DialougeClass::ChooseAnswer(BaseWidget* w) {
    if (paused) {
        if (gDebugFlag) some_debug_func_3();
        return false;
    }
    if (inst == NULL) return false;
    // PORT (K11f): the chosen answer's line is read before ClearScrollMenu deletes the answers, `w` among them (the
    // ROM read it from the freed widget: still intact on the N64; on Windows the freed memory was already reused, the
    // line came out as 92 of Sholeh's 61 and its "text" overran the text box, over her animation: a crash)
    u16 chosen = w ? w->varU16 : 0;
    ClearScrollMenu();
    if (chosen == PORT_ANSWER_LEAVE) {   // PORT: "Nothing for now.": the conversation ends (the box is freed)
        Port_Log("dialogue: left with the added answer");
        dialougemode_0x90_funcs3(GameStateA_1, inst, borg_13_dat);
        return false;
    }
    if (sameSpeakerNext == 0) {
        if (inst->nextNode != 0xFF) NextDialogStep(inst, borg_13_dat, inst->nextNode);   // a script jump
        else NextDialogStep(inst, borg_13_dat, chosen);   // the chosen answer's line
    }
    if (inst == NULL) return false;
    if (menuShown == 0 && paused == 0) {
        menuShown = 1;
        handler->AddWidget(menu);
    }
    return Setup();
}

// Make the box's menu and widgets and link them.
void DialougeClass::LoadMenuSubstruct(u8 bg) {
    menu = new WidgetMenu();
    DiaMenuSub* sub = new DiaMenuSub(handler, type, bg);
    menu->substruct = sub;
    switch (type) {
        case 2:
        case 4:   // the big boxes
            BigBGDialoug(bg);
            return;
        case 0:
        case 1:
        case 3:
        default:
            break;
    }
    menu->Link(sub->Background);
    menu->Link(sub->Gradient);
    menu->Link(sub->PortraitBorder);
    menu->Link(sub->Portrait);
    menu->Link(sub->text);
    menu->Link(sub->scrollMenu);
}

// Show the current line: the speaker's portrait and text, or the answers to
// choose from, and lay the box out around them. Returns false when the
// conversation is over.
bool DialougeClass::Setup() {
    bool sameSpeaker = false;
    DiaMenuSub* sub = (DiaMenuSub*)menu->substruct;
    if (inst->diags[0].next == 0xFF) return false;
    sub->InitDefault(type);
    if (type < 2 || type == 3) {
        u32 portrait;
        // written this way to match the original: sameSpeakerNext is tested twice, and the result is set
        // with an if/else at the end
        if (sameSpeakerNext == 0 && inst->diags[1].next != 0xFF && inst->diags[0].ent_ID == inst->diags[1].ent_ID)
            sameSpeaker = true;
        if (sameSpeakerNext == 0) {
            portrait = gEntityDB->GetPortrait(inst->diags[0].ent_ID);
            widgetTextSubstruct* line = (widgetTextSubstruct*)sub->text->substruct;
            N64strcpy(line->str, inst->diags[0].txt);
            look_for_dialouge_v_Num(line->str);   // (no DebugStatDisplay test in the retail game)
            sub->text->varU16 = inst->diags[0].next;
        }
        else {
            portrait = gEntityDB->GetPortrait(IDEntInd(Alaron));
            N64strcpy(Utilities::GetWidgetText(sub->text), " ");
        }
        Utilities::SetBorg8Dims(sub->Portrait, SuperMenuClasses::Add(portrait), false);
        u16 top = sub->PortraitBorder->GetHeight() + 180;
        if ((inst->diags[1].next != 0xFF && !sameSpeaker) || sameSpeakerNext) {
            // the answers, in a list above the bottom
            sub->scrollMenu->boundX0 = sub->scrollMenu->posX = sub->text->boundX0 + 10;
            bool portShop = false, portOut = false;
            int i = 1;
            for (; inst->diags[i].next != 0xFF && i < 9; i++) {
                BaseWidget* answer = WText(inst->diags[i].txt);
                answer->varU16 = inst->diags[i].next;
                answer->varU8 = i;
                sub->scrollMenu->Append(answer);
                if (!sameSpeakerNext && PortLeadsToShop(borg_13_dat, inst->diags[i].next, 2)) portShop = true;
                if (PortEndsTalk(borg_13_dat, inst->diags[i].next)) portOut = true;
            }
            if (portShop && !portOut && i < 9) {   // PORT: the way out (above)
                BaseWidget* answer = WText(kPortLeaveText);
                answer->varU16 = PORT_ANSWER_LEAVE;
                answer->varU8 = i;
                sub->scrollMenu->Append(answer);
            }
            sub->scrollMenu->Tick();
            int menuBottom = top - 4;   // (written this way to match the original: its own variable)
            sub->scrollMenu->boundY1 = menuBottom;
            top = menuBottom - sub->scrollMenu->GetHeight();
            sub->scrollMenu->boundY0 = top;
            sub->scrollMenu->posY = top;
        }
        if (sameSpeakerNext == 0) {
            // the line of text above them: the box grows upwards to fit it
            sub->text->boundY1 = top - 2;
            u16 textH = sub->text->GetHeight();
            top = sub->text->boundY1 - textH - 4;
            if (top >= 180) top = 180;
            sub->text->boundY0 = top + 4;
            sub->text->SetCoords(sub->text->boundX0, sub->text->boundY0);
            sub->text->SetColor(200, 200, 200, 255);
            sub->PortraitBorder->SetCoords(20, sub->text->boundY0 - 4);
            sub->Portrait->SetCoords(26, sub->PortraitBorder->posY + 6);
        }
        sub->Background->boundY0 = top;
        sub->Background->SetCoords(sub->Background->boundX0, top);
        sub->Background->SetHeight(sub->Background->boundY1 - sub->Background->boundY0);
        sub->Gradient->SetCoords(sub->Background->posX, sub->Background->posY - sub->Gradient->GetHeight());
        sub->Gradient->SetWidth(sub->Background->GetWidth());
        if (sameSpeaker) sameSpeakerNext = true;
        else sameSpeakerNext = false;
    }
    else FillBigBox();
    menu->UpButtonFunc = Dialoug_UpButton;
    menu->DownButtonFunc = Dialoug_DownButton;
    menu->LeftButtonFunc = Dialoug_LeftButton;
    menu->RightButtonFunc = Dialoug_RightButton;
    menu->AButtonFunc = Dialoug_AButton;
    if (type == 4) menu->BButtonFunc = Dialoug_BButton;
    return true;
}

// Close the box.
DialougeClass::~DialougeClass() {
    if (menu) {
        ClearScrollMenu();
        FreeWidgets();
    }
}

// Remove the answers.
void DialougeClass::ClearScrollMenu() {
    Utilities::ClearScrollMenu2(((DiaMenuSub*)menu->substruct)->scrollMenu);
}

// Free the box's menu and widgets.
void DialougeClass::FreeWidgets() {
    if (menu) {
        DiaMenuSub* sub = (DiaMenuSub*)menu->substruct;
        if (sub) delete sub;
        handler->FreeWidget(menu);
        if (menu) delete menu;
        menu = NULL;
        inst = NULL;
        menuShown = 1;
    }
}

// Pause the conversation (a script command is running).
void DialougeClass::SetUnk20() {
    paused = true;
}

// Go on after a pause. Returns true if a line is shown.
bool DialougeClass::ResumeAfterPause() {
    if (paused == 0) return false;
    if (inst == NULL) return false;
    if (borg_13_dat == NULL) return false;
    if (inst->borg13End) return false;
    paused = false;
    if (inst->nextNode == 0xFF) return false;
    NextDialogStep(inst, borg_13_dat, inst->nextNode);
    if (paused) return false;
    if (inst == NULL) return false;
    if (inst->borg13End) return false;
    if (menuShown == 0 && inst->nextNode == 0xFF) {
        menuShown = 1;
        handler->AddWidget(menu);
    }
    return Setup();
}

// Set up the big box's background `bg` and colours, and link its widgets.
void DialougeClass::BigBGDialoug(u8 bg) {
    DiaMenuSub* sub = (DiaMenuSub*)menu->substruct;
    WSTSub* shadow;
    switch (bg) {
        case 1:   // book leaf
            Utilities::SetBorg8Dims(sub->Background, SuperMenuClasses::Add(BORG8_BGBookLeaf), false);
            sub->text->SetColor(COLOR_GREENDARK);
            sub->scrollMenu->SetColor(COLOR_GREENDARK);
            Utilities::SetScrollMenuColors(sub->scrollMenu, 0, 0, 0, 255, 189, 99, 205, 255, 20);
            break;
        case 2:   // book
            Utilities::SetBorg8Dims(sub->Background, SuperMenuClasses::Add(BORG8_BGBook2), false);
            sub->text->SetColor(0, 41, 68, 255);
            sub->scrollMenu->SetColor(0, 41, 68, 255);
            Utilities::SetScrollMenuColors(sub->scrollMenu, 0, 0, 0, 255, 173, 162, 51, 255, 20);
            break;
        case 3:
            Utilities::SetBorg8Dims(sub->Background, SuperMenuClasses::Add(BORG8_BGParchment), false);
            break;
        case 4:
            Utilities::SetBorg8Dims(sub->Background, SuperMenuClasses::Add(BORG8_BGParchment2), false);
            break;
        case 12:   // plaque
            Utilities::SetBorg8Dims(sub->Background, SuperMenuClasses::Add(BORG8_BGPlaque), false);
            sub->shadText->SetColor(65, 27, 0, 255);
            sub->scrollMenu->SetColor(65, 27, 0, 255);
            shadow = (WSTSub*)sub->shadText->substruct;
            shadow->shadowX = 1;
            shadow->shadowY = 1;
            shadow->shadowCol.R = 255;
            shadow->shadowCol.G = 242;
            shadow->shadowCol.B = 166;
            shadow->shadowCol.A = 204;
            Utilities::SetScrollMenuColors(sub->scrollMenu, 0, 0, 0, 255, 220, 128, 30, 255, 20);
            break;
        case 10:   // spotlight
            Utilities::SetBorg8Dims(sub->Background, SuperMenuClasses::Add(0x3602), false);
            sub->shadText->SetColor(COLOR_BLACK2);
            sub->scrollMenu->SetColor(COLOR_BLACK2);
            shadow = (WSTSub*)sub->shadText->substruct;
            shadow->shadowX = 1;
            shadow->shadowY = -1;
            shadow->shadowCol.R = 217;
            shadow->shadowCol.G = 209;
            shadow->shadowCol.B = 204;
            shadow->shadowCol.A = 177;
            Utilities::SetScrollMenuColors(sub->scrollMenu, 14, 0, 61, 255, 254, 254, 222, 255, 20);
            break;
        case 11:   // blue plaque
            Utilities::SetBorg8Dims(sub->Background, SuperMenuClasses::Add(BORG8_BGBluPlaque), false);
            sub->shadText->SetColor(COLOR_BLACK);
            sub->scrollMenu->SetColor(COLOR_BLACK);
            shadow = (WSTSub*)sub->shadText->substruct;
            shadow->shadowX = 1;
            shadow->shadowY = 1;
            shadow->shadowCol.R = 230;
            shadow->shadowCol.G = 225;
            shadow->shadowCol.B = 221;
            shadow->shadowCol.A = 177;
            Utilities::SetScrollMenuColors(sub->scrollMenu, 133, 13, 13, 255, 226, 144, 63, 255, 20);
            break;
        case 9:
            Utilities::SetBorg8Dims(sub->Background, SuperMenuClasses::Add(BORG8_BGParchment2), false);
            break;
        case 0:
        case 5:
        case 6:
        case 7:
        case 8:   // the journal page
            Utilities::SetBorg8Dims(sub->Background, SuperMenuClasses::Add(BORG8_JournalBG), false);
            break;
        default:
            Utilities::SetBorg8Dims(sub->Background, SuperMenuClasses::Add(BORG8_JournalBG), false);
            break;
    }
    menu->Link(sub->Background);
    if (sub->text) menu->Link(sub->text);
    else menu->Link(sub->shadText);
    menu->Link(sub->scrollMenu);
}

// Fill the big box: the answers (as shadowed texts when the box uses them)
// and the line of text, with the answers below the text.
void DialougeClass::FillBigBox() {
    DiaMenuSub* sub = (DiaMenuSub*)menu->substruct;
    bool hasAnswers = false;   // (written this way to match the original: set in its own if)
    if (inst->diags[1].next != 0xFF) hasAnswers = true;
    if (hasAnswers) {
        for (int i = 1; inst->diags[i].next != 0xFF && i < 9; i++) {
            if (sub->text) {
                BaseWidget* answer = WText(inst->diags[i].txt);
                answer->varU16 = inst->diags[i].next;
                answer->varU8 = i;
                sub->scrollMenu->Append(answer);
            }
            else {   // shadowed answers, like the box's text
                WidgetShadowText* answer = new WidgetShadowText(inst->diags[i].txt, 400);
                answer->varU16 = inst->diags[i].next;
                answer->varU8 = i;
                sub->scrollMenu->Append(answer);
                WSTSub* from = (WSTSub*)sub->shadText->substruct;
                WSTSub* to = (WSTSub*)answer->substruct;
                to->shadowX = from->shadowX;
                to->shadowY = from->shadowY;
                to->shadowCol.R = from->shadowCol.R;
                to->shadowCol.G = from->shadowCol.G;
                to->shadowCol.B = from->shadowCol.B;
                to->shadowCol.A = from->shadowCol.A;
            }
        }
    }
    // the line of text, below which the answers go
    if (sub->text) N64strcpy(Utilities::GetWidgetText(sub->text), inst->diags[0].txt);
    else N64strcpy(Utilities::GetWidgetText(sub->shadText), inst->diags[0].txt);
    if (sub->text) look_for_dialouge_v_Num(Utilities::GetWidgetText(sub->text));
    else look_for_dialouge_v_Num(Utilities::GetWidgetText(sub->shadText));
    if (sub->text) {
        sub->text->varU16 = inst->diags[0].next;
        u16 lineH = sub->text->GetHeight();
        sub->scrollMenu->posY = sub->text->posY + lineH + 4;
    }
    else {
        sub->shadText->varU16 = inst->diags[0].next;
        u16 lineH = sub->shadText->GetHeight();
        sub->scrollMenu->posY = sub->shadText->posY + lineH + 4;
    }
}

// Give the dialogue the script (Borg 13 data) to run.
void SetDialogueScript(DialougeClass* dialogue, Borg13Data* b13) {
    dialogue->borg_13_dat = b13;
}

// Remove the spaces at the start of `str` (`size` bytes with the end mark).
static inline void TrimLeadingSpaces(char* str, u32 size) {
    int skip = 0;
    if (str[0] == ' ') {
        do skip++;
        while (str[skip] == ' ');
    }
    int n = size - skip;
    for (int i = 0; i < n; i++) str[i] = str[i + skip];
}

// Remove leading spaces from `str`, then the "V1234" line number the script
// texts start with, then the spaces after it.
void look_for_dialouge_v_Num(char* str) {
    bool found = false;
    u32 size = strlen(str) + 1;
    TrimLeadingSpaces(str, size);
    if (str[0] == 'v' || str[0] == 'V') {
        for (int i = 1; i < 5; i++) {
            if ((u8)(str[i] - '0') > 9) return;
        }
        found = true;
    }
    int left = size - 5;
    // written this way to match the original: the removal loop and the second space trim
    // (TrimLeadingSpaces written out) share one counter
    int i;
    if (found) {   // remove the 5 characters "V1234"
        for (i = 0; i < left; i++) str[i] = str[i + 5];
    }
    int skip = 0;
    if (str[0] == ' ') {
        do skip++;
        while (str[skip] == ' ');
    }
    int n = size - skip;
    for (i = 0; i < n; i++) str[i] = str[i + skip];
}
