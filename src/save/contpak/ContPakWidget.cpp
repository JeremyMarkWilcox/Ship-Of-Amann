// =============================================================================
// UI widgets: Controller Pak message boxes and the Controller Pak manager
//
// Small helpers that open the Controller Pak message boxes (a choice dialog
// with text buttons), used by the save/load menu (ContPakData.cpp) and the
// manager. ContPakWidget is the Controller Pak manager (open with Start at
// boot, or from the menu): it lists all files on the pak and can delete them.
//
// Used by: WidgetContPakData, the boot checks, the game state that runs the
// manager.
//
// ROM: 0x7FEF0-0x81DD0 (Rev 1)
// All 59 functions match.
// =============================================================================
// BUILD: contPakWidget 7fef0

#include "globals.h"
#include "port/contpak.h"   // PORT (N10): the free pages past a byte
#include "port/save_picture.h"   // PORT (U107, S5-E2): a save's picture goes with it
#include "ui/widgets/ContPakData.h"
#include "save/contpak/ContPakInit.h"
#include "ui/widgets/widgetGroup.h"

// Fill a colour and return its address (used inside argument lists).
static inline Color32* SetColor32(Color32* c, u8 r, u8 g, u8 b, u8 a) {
    c->R = r;
    c->G = g;
    c->B = b;
    c->A = a;
    return c;
}

// ---- small helpers for message boxes ----

// Make a text button with A function `aFunc`.
WidgetText* ContPakTextWidget(char* txt, BaseWidget* (*aFunc)(BaseWidget*, BaseWidget*), u16 length) {
    WidgetText* w = new WidgetText(txt, length);
    w->AButtonFunc = aFunc;
    return w;
}

// Make a text button that remembers `value` in varU16.
WidgetText* ContPakTextWidget2(u16 value, char* txt, BaseWidget* (*aFunc)(BaseWidget*, BaseWidget*)) {
    WidgetText* w = ContPakTextWidget(txt, aFunc, 0x80);
    w->varU16 = value;
    return w;
}

// Open a message box in the game's main widget handler.
WidgetChoiceDia* ContPak_OpenMessageBox(u16 choices, char* title) {
    return OpenChoiceBox(FreeChoiceWidget, gGlobals.scene.widgetHandler, choices, title, 0);
}

// Open a message box with `choices` buttons in `handler`; `onFree` runs when it closes.
WidgetChoiceDia* OpenChoiceBox(void (*onFree)(BaseWidget*), WidgetHandler* handler, u16 choices, char* title,
                              u16 value) {
    Color32 boxColor;
    STACK_PAD(boxColor);
    Color32 shadowColor;
    STACK_PAD(shadowColor);
    SetColor32(&boxColor, COLOR_OFFWHITE);
    SetColor32(&shadowColor, COLOR_OFFWHITE);
    u16 width = 200;
    if (gGlobals.pause.BigAssMenu) width = 150;
    WidgetChoiceDia* box = new WidgetChoiceDia(choices, title, width, &boxColor, &shadowColor, 0, 10, 0);
    if (gGlobals.pause.BigAssMenu) Utilities::MoveWidget(box, 25, 0);
    handler->AddWidget(box);
    freeWidgetFunc = onFree;
    box->varU16 = value;
    return box;
}

// ---- the Controller Pak manager (ContPakWidget) ----

// Globals of this file (their data is still in the ROM's data block):
char* sContPakBlank;   // " " (the free page count before it is known)  // PORT: was extern (N64 data block). initial values from ROM 0xE3D30, filled at start-up (port/data_image.h)
u32 gContPakReturnState;   // game state to go back to when the manager closes  // PORT: was extern (N64 data block). initial values from ROM 0xE3D34, filled at start-up (port/data_image.h)
u32 gContPakGameState;   // game state while the manager runs  // PORT: was extern (N64 data block). zero in the ROM too (0xE3D38)
void (*gContPakPrevFreeFunc)(BaseWidget*);   // freeWidgetFunc before the manager opened  // PORT: was extern (N64 data block). set at run time before use; NULL at start
ContPakWidget* contpak_widget;   // the open manager (NULL when there is none)  // PORT: was extern (N64 data block). zero in the ROM too (0xE3D40)
u32 gContPakNoSave;   // 1 when the player chose "continue without saving"  // PORT: was extern (N64 data block). zero in the ROM too (0xE3D44)

// Open the manager as its own game state; `returnState` is used when it closes.
void open_mempak_menu(u32 returnState, u32 state, s32 x, s32 y, u32 shadow) {
    gContPakReturnState = returnState;
    gContPakGameState = state;
    make_mempak_menu(x, y, shadow);
}

// Game state function: read the controller, tick and draw the manager.
u32 ContPak_GameState(Gfx** gg) {
    appState2_Tick(gg, ContPakState_Control());
    return gContPakGameState;
}

// Send all waiting controller input to the widgets. Returns the frames passed (1 to 6).
u8 ContPakState_Control() {
    controller_aidyn* input = NULL;
    u8 delta = 0;
    while (Controller::GetInput(&input, 0)) {
        delta++;
        N64Print::Toggle(&gGlobals.DebugQueue, input);
        BaseWidget* w = WHANDLE->Control((ControllerFull*)input);
        if (w && freeWidgetFunc) freeWidgetFunc(w);
    }
    DeltaCap(delta);
    return delta;
}

// Draw one frame of the manager's game state.
void appState2_Tick(Gfx** gg, u8 delta) {
    gGlobals.delta = (s32)delta;
    Gfx* g = *gg;
    g = Graphics::StartDisplay(g, FULL_SCREENSPACE);
    g = Graphics::SomeOtherInit(g, FULL_SCREENSPACE, 0, 0, 0, 0);
    g = tick_and_render_widgets(g);
    *gg = N64Print::Draw(g, delta);
}

// The game state while the manager runs.
u32 ContPakManager_GetState() {
    return gContPakGameState;
}

// Open the manager at (x, y), if it is not open yet.
void make_mempak_menu(s32 x, s32 y, u32 shadow) {
    if (contpak_widget) return;
    contpak_widget = new ContPakWidget(shadow);
    contpak_widget->SetCoords(x, y);
    gContPakPrevFreeFunc = freeWidgetFunc;
    freeWidgetFunc = ContPakManager_FreeWidget;
    WHANDLE->AddWidget(contpak_widget);
}

// True when the player chose "continue without saving".
u32 ContPak_ContinueWithoutSaving() {
    return gContPakNoSave;
}

// Make the manager (`shadow`: draw a shadow under the window).
ContPakWidget::ContPakWidget(u32 shadow) : WidgetMenu() {
    menuState = 0;
    pfserr = 0;
    fileNum = 0;
    windowLoaded = false;
    contStat = 0;
    freePagesText = NULL;
    fileList = NULL;
    BgShadow = shadow;
    gContPakNoSave = 0;
    handler.Init(font_pointer);
    Controller::GetStatus(0, &contStat);
}

// Free the manager and its message boxes.
ContPakWidget::~ContPakWidget() {
    // (handler, a member with its own destructor, is destroyed here by the compiler)
}

// True when `w` is the manager itself; otherwise press A on `w`.
u8 ContPakWidget::IsSelfElsePressA(BaseWidget* w) {
    if (w == this) return true;
    w->AFunc();
    return false;
}

// Check the pak again.
void ContPakWidget::CheckAgainAfterNo() {
    menuState = 0;
}

// A: the chosen file row (it opens "delete?").
BaseWidget* ContPakWidget::AFunc() {
    if (!windowLoaded) return NULL;
    return Utilities::GetHighlightedEntry(fileList);
}

// B: close the manager.
BaseWidget* ContPakWidget::BFunc() {
    return this;
}

// Up: move the file list.
BaseWidget* ContPakWidget::UpFunc() {
    if (!windowLoaded) return NULL;
    fileList->UpFunc();
    return NULL;
}

// Down: move the file list.
BaseWidget* ContPakWidget::DownFunc() {
    if (!windowLoaded) return NULL;
    fileList->DownFunc();
    return NULL;
}

// One frame: run the open message box, or the manager's current step.
u8 ContPakWidget::Tick() {
    if (handler.GetTail()) {
        handler.Tick(1);
        WatchPakWhileBoxOpen();
        return false;
    }
    switch (menuState) {
        case 0:
            GetPfsErr();
            break;
        case 1:
            ErrSwitch();
            break;
        case 2:
            LoadWindowCheck();
            break;
        case 3:
            PrintMemcardFiles();
            break;
        case 4:
            WatchPak();
            break;
        case 5:
            WaitForController();
            break;
    }
    SlimFont;
    u8 ret = WidgetMenu::Tick();
    NormalFont;
    return ret;
}

// Draw the window (in the slim font), then the message boxes.
Gfx* ContPakWidget::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    SlimFont;
    g = RenderChildren(g, x0, y0, x1, y1);
    NormalFont;
    return handler.Render(g, x0, y0, x1, y1);
}

// Controller input goes to the open message box, if there is one.
BaseWidget* ContPakWidget::Control(controller_aidyn* input) {
    if (handler.GetTail()) return handler.Control((ControllerFull*)input);
    return BaseWidget::Control(input);
}

// Ask "delete this game note?" for the row `w`.
void ContPakWidget::ConfirmDelete(BaseWidget* w) {
    // 0xCD: "Delete this game note?", 0xCE: "Yes"
    WidgetChoiceDia* box = OpenChoiceBox(ContPakManager_FreeMessageBox, &handler, 2, gGlobals.CommonStrings[0xCD], 0);
    BaseWidget* yes = ContPakTextWidget(gGlobals.CommonStrings[0xCE], ContPak_EraseMenu, 0x80);
    yes->varU16 = w->varU16;
    box->AppendScrollMenu(yes);
    box->AppendScrollMenu(ContPakTextWidget(Cstring(No00), ContPakManager_NoCheckAgain, 0x80));
    box->Update();
}

// Delete the file in the button's varU16, then list the files again.
void ContPakWidget::ErasePakSave(BaseWidget* w) {
    menuState = 2;
    Port_SavePictureForgetFile((u8)w->varU16, NULL);   // PORT (U107, S5-E2): a deleted save's picture goes with it
    pfserr = Controller::ErasePakSave(w->varU16, 0);
    if (pfserr) {
        if (pfserr == PFS_ERR_BAD_DATA) {
            pfserr = Controller::ErasePakSave(w->varU16, 0);
            if (pfserr == 0) return;
        }
        menuState = 1;
    }
}

// Check the pak again.
void ContPakWidget::CheckAgain() {
    menuState = 0;
}

// Repair the pak and say how it went.
void ContPakWidget::RepairAndReport(BaseWidget* w) {
    if (Controller::RepairPak(0)) ShowRepairFailedBox(w->varU16);
    else ShowRepairOkBox(w->varU16);
}

// Step 0: read the pak's state.
void ContPakWidget::GetPfsErr() {
    pfserr = Controller::GetPFSERR(0);
    menuState = 1;
    if (pfserr == PFS_ERR_BAD_DATA) pfserr = Controller::GetPFSERR(0);
}

// Step 1: act on the pak's state (list the files, or show a message box).
void ContPakWidget::ErrSwitch() {
    menuState = 4;
    switch (pfserr) {
        case 0:
            PfsOK();
            break;
        case PFS_ERR_NOPACK:
            PfsNoPak();
            break;
        case PFS_ERR_DEVICE:
            DeviceErr();
            break;
        case PFS_ERR_NEW_PACK:
            PfsNewPak();
            break;
        case PFS_ERR_INCONSISTENT:
        case PFS_ERR_ID_FATAL:
            FatalErr();
            break;
        case PFS_ERR_CONTRFAIL:
        case PFS_ERR_INVALID:
        case PFS_ERR_BAD_DATA:
        case PFS_DATA_FULL:
        case PFS_DIR_FULL:
        case PFS_ERR_EXIST:
            PfsErr();
            break;
        default:
            PfsErr();
    }
}

// Step 2: make the window (or empty the file list), then list the files.
void ContPakWidget::LoadWindowCheck() {
    fileNum = 0;
    menuState = 3;
    if (!windowLoaded) LoadWindow();
    else Utilities::ClearScrollMenu2(fileList);
}

// Step 3: add the next file's row (one per tick); after the last, show the free pages.
void ContPakWidget::PrintMemcardFiles() {
    fileState_aidyn file;
    STACK_PAD(file);
    u8 fileno = fileNum++;
    if (fileNum > SaveFileMax) {
        PrintFreeSpace();
    } else {
        Pfs2xCheck(pfserr, Controller::GetPakSaveState(&file, fileno, 0));
        if (pfserr) PrintBlankFile(fileno);
        else PrintFile(fileno, file.game_name, file.ext_name, file.filesize);
    }
}

// Step 4: watch for the pak being pulled out or changed.
void ContPakWidget::WatchPak() {
    CheckContStatus2();
}

// Step 5 (the controller was unplugged): wait for it, then check the pak again.
void ContPakWidget::WaitForController() {
    if (!Controller::CheckStatus(0)) return;
    BaseWidget* w = handler.GetTail();
    if (w && w->varU16 == 2 && Controller::GetPFSERR(0) == 0) {
        menuState = 4;
        return;
    }
    menuState = 0;
    RunHandlerBFuncs();
}

// While a message box is open (and not closing), watch the pak.
void ContPakWidget::WatchPakWhileBoxOpen() {
    BaseWidget* w = handler.GetTail();
    if (w && w->state != WidgetS_Closing && w->state != WidgetS_Closed) CheckContStatus2();
}

// The pak is fine: make the window (step 2).
void ContPakWidget::PfsOK() {
    menuState = 2;
}

// Message box: no Controller Pak.
void ContPakWidget::PfsNoPak() {
    WidgetChoiceDia* box = OpenChoiceBox(ContPakManager_FreeMessageBox, &handler, 1, Cstring(ContPakNoDetect), pfserr);
    box->AppendScrollMenu(ContPakTextWidget(Cstring(ContPakNoSave01), ContPakManager_ContinueNoSave, 0x80));
    box->Update();
    box->SetHighlight(1);
}

// Message box: a new Controller Pak was put in.
void ContPakWidget::PfsNewPak() {
    u8 err;
    Pfs2xCheck(err, Controller::GetPFSERR(0));
    if (err) {
        pfserr = err;
        ErrSwitch();
    } else {
        WidgetChoiceDia* box = OpenChoiceBox(ContPakManager_FreeMessageBox, &handler, 1, Cstring(ContPakNew2), pfserr);
        box->AppendScrollMenu(ContPakTextWidget(Cstring(ContPakContinue01), ContPakManager_CheckAgain, 0x80));
        box->Update();
    }
}

// Message box: the pak could not be read.
void ContPakWidget::PfsErr() {
    WidgetChoiceDia* box = OpenChoiceBox(ContPakManager_FreeMessageBox, &handler, 2, Cstring(ContPakError02), pfserr);
    box->AppendScrollMenu(ContPakTextWidget(Cstring(ContPakNoSave01), ContPakManager_ContinueNoSave, 0x80));
    box->AppendScrollMenu(ContPakTextWidget(Cstring(ContPakTryNewPak01), ContPakManager_CheckAgain, 0x80));
    box->Update();
}

// Message box: something else than a Controller Pak is plugged in.
void ContPakWidget::DeviceErr() {
    WidgetChoiceDia* box = OpenChoiceBox(ContPakManager_FreeMessageBox, &handler, 1, Cstring(NotContPak01), pfserr);
    box->AppendScrollMenu(ContPakTextWidget(Cstring(ContPakNoSave01), ContPakManager_ContinueNoSave, 0x80));
    box->Update();
}

// Message box: the pak is corrupt or damaged.
void ContPakWidget::FatalErr() {
    if (Controller::GetStatus2(0)) ShowCorruptBox();
    else ShowDamagedBox();
}

// Message box `title` with "Repair" and "Continue without saving".
void ContPakWidget::ShowRepairBox(char* title) {
    WidgetChoiceDia* box = OpenChoiceBox(ContPakManager_FreeMessageBox, &handler, 2, title, pfserr);
    box->AppendScrollMenu(ContPakTextWidget2(pfserr, Cstring(ContPakRepair), ContPakManager_Repair));
    box->AppendScrollMenu(ContPakTextWidget(Cstring(ContPakNoSave01), ContPakManager_ContinueNoSave, 0x80));
    box->Update();
}

// Message box: the pak is corrupt.
void ContPakWidget::ShowCorruptBox() {
    ShowRepairBox(Cstring(ContPakCorrupt));
}

// Message box: the pak is damaged.
void ContPakWidget::ShowDamagedBox() {
    ShowRepairBox(Cstring(ContPakDamaged3));
}

// Message box: the repair failed ("Retry" or "Continue without saving").
void ContPakWidget::ShowRepairFailedBox(u8 value) {
    WidgetChoiceDia* box = OpenChoiceBox(ContPakManager_FreeMessageBox, &handler, 2, Cstring(ContPakRepairFail01), value);
    box->AppendScrollMenu(ContPakTextWidget2(value, Cstring(ContPakRetry01), ContPakManager_RetryRepair));
    box->AppendScrollMenu(ContPakTextWidget(Cstring(ContPakNoSave01), ContPakManager_ContinueNoSave, 0x80));
    box->Update();
}

// Message box: the repair worked.
void ContPakWidget::ShowRepairOkBox(u8 value) {
    WidgetChoiceDia* box = OpenChoiceBox(ContPakManager_FreeMessageBox, &handler, 1, Cstring(ContPakRepairOK01), value);
    box->AppendScrollMenu(ContPakTextWidget2(value, Cstring(ContPakContinue01), ContPakManager_CheckAgain));
    box->Update();
    menuState = 0;
}

// Repair again after a short wait.
void ContPakWidget::RepairAfterWait(u8 value) {
    WidgetTimed* wait = new WidgetTimed(60, ContPakManager_Repair);
    wait->varU16 = value;
    wait->BButtonFunc = ContPak_RepairBButton;
    handler.AddWidget(wait);
}

// Make the window: background, title picture, column names, file list, free pages, button help.
void ContPakWidget::LoadWindow() {
    Borg8Header* b8;
    windowLoaded = true;
    // the window's shadow and background
    if (BgShadow) {
        b8 = loadBorg8(BORG8_ContPakBGShad);
        Utilities::AddBorg8Widget2(this, b8, posX - 12, posY - 7, b8->dat.Width - 12, b8->dat.Height - 7);
    }
    b8 = loadBorg8(BORG8_ContPakBG);
    Utilities::AddBorg8Widget2(this, b8, posX, posY, posX + b8->dat.Width, posY + b8->dat.Height);
    u16 bottom = posY + b8->dat.Height;
    // the Controller Pak picture, centred at the top
    b8 = loadBorg8(BORG8_CONTROLLER_PAK);
    u16 half = b8->dat.Width >> 1;
    Utilities::AddBorg8Widget2(this, b8, (posX + 103) - half, posY + 13, half + (posX + 103),
                               b8->dat.Height + (posY + 13));
    // column names
    u16 y = b8->dat.Height + posY + 22;
    Utilities::AddTextWidget(this, Cstring(ContPakNote), posX + 10, y, COLOR_BROWN1);
    Utilities::AddTextWidget(this, Cstring(ContPakName), posX + 38, y, COLOR_BROWN1);
    Utilities::AddTextWidget(this, Cstring(ContPakExt), posX + 146, y, COLOR_BROWN1);
    Utilities::AddTextWidget(this, Cstring(ContPakPages), posX + 165, y, COLOR_BROWN1);
    // "Unused Pages:" and the number after it
    u16 freeY = bottom - 20;
    // (pin, last resort: the ROM keeps label in $fp; without it GCC numbers all the
    // saved registers one off)
    WidgetText* label IN_REG("$30") = Utilities::AddTextWidget(this, Cstring(ContPakPagesFree), 0, freeY, COLOR_BROWN1);
    s16 labelWidth = label->GetWidth();
    label->posX = posX - labelWidth + 179;
    freePagesText = Utilities::AddTextWidget(this, sContPakBlank, label->posX + label->GetWidth() - 5, freeY,
                                           COLOR_BROWN1);
    // the file list
    u16 listY0 = y + freePagesText->GetHeight() + 2;
    u16 listY1 = y + freePagesText->GetHeight() + 2;
    u16 listX = posX + 5;
    fileList = Utilities::AddScrollMenu(this, SaveFileMax, listX, listY0, listX, listY1, posX + 199,
                                   freePagesText->posY - 7, COLOR_BROWN1, 0);
    Utilities::SetScrollMenuColors(fileList, COLOR_BROWN2, COLOR_PORT_SELECT, 20);
    // button help: "(A) Delete", "(B) Exit"
    s16 helpY = bottom - 27;
    s16 helpX = posX + 10;
    WidgetText* button = Utilities::AddTextWidget(this, "{ ", helpX, helpY, 0, 0, 164, 255);
    Utilities::AddTextWidget(this, " Delete", button->GetWidth() + helpX, helpY, COLOR_BROWN1);
    u16 exitY = button->GetHeight() + helpY;
    button = Utilities::AddTextWidget(this, "} ", helpX, exitY, 0, 164, 0, 255);
    Utilities::AddTextWidget(this, " Exit", button->GetWidth() + helpX, exitY, COLOR_BROWN1);
}

// After the last row: show the free pages, then watch the pak (step 4).
void ContPakWidget::PrintFreeSpace() {
    u8 freePages;
    menuState = 4;
    fileNum = 0;
    freePages = 0;
    Pfs2xCheck(pfserr, Controller::GetPakFreeBlocks8(&freePages, 0));
    if (pfserr) menuState = 1;
    else sprintf(Utilities::GetWidgetText(freePagesText), "%d", Port_ContPakFreePages());   // PORT (N10): the real count (a byte stops at 255)
}

// Add a row for file `fileno`: number, name, extension, pages. A on it asks "delete?".
void ContPakWidget::PrintFile(u8 fileno, char* name, char* ext, u16 size) {
    WidgetGroup* row = new WidgetGroup(4);
    Gsprintf("%d", fileno + 1);
    row->AddToGroup(WText(gGlobals.text), 15, 0, true);
    row->AddToGroup(WText(name), 33, 0, true);
    row->AddToGroup(WText(ext), 150, 0, true);
    Gsprintf("%d", size >> 8);
    row->AddToGroup(WText(gGlobals.text), 169, 0, true);
    fileList->Append(row);
    row->varU16 = fileno;
    row->AButtonFunc = ContPak_DeleteMenu;
}

// Add an "Empty" row for file slot `fileno`.
void ContPakWidget::PrintBlankFile(u8 fileno) {
    WidgetGroup* row = new WidgetGroup(4);
    Gsprintf("%d", fileno + 1);
    row->AddToGroup(WText(gGlobals.text), 15, 0, true);
    row->AddToGroup(WTextSafe(Cstring(ContPakEmpty)), 33, 0, true);
    row->AddToGroup(WText(sContPakBlank), 150, 0, true);
    row->AddToGroup(WText("0"), 169, 0, true);
    fileList->Append(row);
    row->varU16 = fileno;
}

// Close all message boxes (press B on each).
void ContPakWidget::RunHandlerBFuncs() {
    BaseWidget* w;
    for (w = handler.RemoveWidget(); w; w = handler.RemoveWidget()) {
        w->BFunc();
        delete w;
    }
}

// Watch the controller and the pak: start again when the pak is pulled out or changed.
void ContPakWidget::CheckContStatus2() {
    if (menuState == 5) {
        WaitForController();
        return;
    }
    u8 before = contStat;
    if (!Controller::GetStatus(0, &contStat) && !Controller::GetStatus(0, &contStat)) {
        // the controller is gone
        ControllerUnplugged();
        return;
    }
    if ((contStat != CONT_CARD_ON || before != CONT_CARD_ON) && contStat != before) {
        if (contStat == (CONT_CARD_PULL | CONT_CARD_ON) && before == CONT_CARD_PULL) {
            // a pak was put in
            u8 err;
            Pfs2xCheck(err, Controller::GetPFSERR(0));
            RunHandlerBFuncs();
            if (err == PFS_ERR_NEW_PACK || err == 0) {
                pfserr = PFS_ERR_NEW_PACK;
                menuState = 1;
            } else {
                pfserr = err;
                menuState = 1;
            }
        } else if (contStat == CONT_CARD_PULL && (before == CONT_CARD_ON || before != contStat)) {
            // the pak was pulled out
            RunHandlerBFuncs();
            menuState = 0;
        }
    }
}

// Close and free message box `w`.
void ContPakWidget::RemoveWidget(BaseWidget* w) {
    handler.FreeWidget(w);
    delete w;
}

// The controller was unplugged: wait for it (step 5).
void ContPakWidget::ControllerUnplugged() {
    menuState = 5;
}

// ---- button functions of the manager (w1 is the pressed button) ----

// Ask "delete this game note?".
BaseWidget* ContPak_DeleteMenu(BaseWidget* w0, BaseWidget* w1) {
    contpak_widget->ConfirmDelete(w1);
    return NULL;
}

// Delete the game note.
BaseWidget* ContPak_EraseMenu(BaseWidget* w0, BaseWidget* w1) {
    contpak_widget->ErasePakSave(w1);
    return NULL;
}

// "Continue without saving": close the manager.
BaseWidget* ContPakManager_ContinueNoSave(BaseWidget* w0, BaseWidget* w1) {
    gContPakNoSave = 1;
    ContPakManager_FreeWidget(contpak_widget);
    return NULL;
}

// Check the pak again.
BaseWidget* ContPakManager_CheckAgain(BaseWidget* w0, BaseWidget* w1) {
    contpak_widget->CheckAgain();
    return NULL;
}

// Repair the pak.
BaseWidget* ContPakManager_Repair(BaseWidget* w0, BaseWidget* w1) {
    contpak_widget->RepairAndReport(w1);
    return NULL;
}

// freeWidgetFunc while the manager is open: closes the manager when `w` is the manager.
void ContPakManager_FreeWidget(BaseWidget* w) {
    if (contpak_widget->IsSelfElsePressA(w)) {
        void (*prev)(BaseWidget*) = gContPakPrevFreeFunc;
        gContPakPrevFreeFunc = NULL;
        freeWidgetFunc = prev;
        WHANDLE->FreeWidget(contpak_widget);
        ContPakWidget* old = contpak_widget;
        FREEQW(old);
        contpak_widget = NULL;
        gContPakGameState = gContPakReturnState;
    }
}

// freeWidgetFunc of the manager's message boxes: free the box.
void ContPakManager_FreeMessageBox(BaseWidget* w) {
    if (w && contpak_widget) contpak_widget->RemoveWidget(w);
}

// "No": check the pak again.
BaseWidget* ContPakManager_NoCheckAgain(BaseWidget* w0, BaseWidget* w1) {
    contpak_widget->CheckAgainAfterNo();
    return NULL;
}

// "Retry": repair again after a short wait.
BaseWidget* ContPakManager_RetryRepair(BaseWidget* w0, BaseWidget* w1) {
    contpak_widget->RepairAfterWait(w1->varU16);
    return NULL;
}

// PORT: fills this file's data-block globals at start-up (generated; see port/data_image.h).
#include "port/data/save_contpak_ContPakWidget.inc"
