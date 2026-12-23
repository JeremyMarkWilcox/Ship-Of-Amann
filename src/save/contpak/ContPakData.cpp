// =============================================================================
// UI widgets: the Controller Pak save/load menu
//
// WidgetContPakData is the menu that saves or loads a game: it checks the
// Controller Pak, reads the save files, shows them as sliders
// (ControllerPakSliders) and asks the player through small message boxes
// (choice dialogs handled by its own WidgetHandler). It works as a state
// machine (OtherState), one step per Tick. WidgetContPakDataSave and
// WidgetContPakDataLoad are its two versions.
// (The original file name was ./src/controllerpakdata.cpp.) The file ends with
// the compiler-made destructor of WidgetContPakDataLoad; the message box
// helpers and the Controller Pak manager that follow in the ROM are another
// file (ContPakWidget.cpp).
//
// Used by: the save points, the title menu (load game).
//
// ROM: 0x7D120-0x7FEF0 (Rev 1)
// =============================================================================
// BUILD: controllerPakData 7d120

#include "globals.h"
#include "port/contpak.h"   // PORT (N10): the free pages
#include "save/contpak/ContPakInit.h"
#include "ui/widgets/widgetGroup.h"
#include "ui/widgets/WidgetClipText.h"
#include "lib/CRC.h"
#include "audio/SFX.h"
#include "save/QuestData.h"
#include "port/save_order.h"   // PORT: the save's byte order on the pak (A4 M7)
#include "port/autosave.h"     // PORT (O2): the Autosaves page's order
#include "port/save_picture.h"   // PORT (U107, S5-E2): a save's picture goes with it
#include "ui/widgets/optionsMenu.h"   // PORT (O2): the text title

// The save/load menu that is open (NULL when there is none).
// (defined with the other globals of this file, still in the data block)

// Fill a colour and return its address (used inside argument lists).
static inline Color32* SetColor32(Color32* c, u8 r, u8 g, u8 b, u8 a) {
    c->R = r;
    c->G = g;
    c->B = b;
    c->A = a;
    return c;
}

// Fill four bounds (x0, y0, x1, y1) and return their address (used inside argument lists).
static inline s16* SetBounds16(s16* b, u16 x0, u16 y0, u16 x1, u16 y1) {
    b[0] = x0;
    b[1] = y0;
    b[2] = x1;
    b[3] = y1;
    return b;
}

// ---- making the menus ----

// Open the "save game" menu.
WidgetContPakData* WContPakData_Save(u16 x, u16 y, void (*onDone)(), Color32* col0, Color32* col1,
                                     Color32* col2) {
    contPakDat = new WidgetContPakDataSave(x, y, onDone, onDone, col0, col1, col2);
    Controller::GetDelay(0);
    return contPakDat;
}

// Open the "load game" menu.
WidgetContPakData* WContPakData_Load(u16 x, u16 y, void (*onDone)(), void (*onCancel)(), Color32* col0,
                                     Color32* col1, Color32* col2) {
    contPakDat = new WidgetContPakDataLoad(x, y, onDone, onCancel, col0, col1, col2);
    Controller::GetDelay(0);
    return contPakDat;
}

// PORT (O2): open the Autosaves page.
WidgetContPakData* WContPakData_Autosaves(u16 x, u16 y, void (*onDone)(), void (*onCancel)(), Color32* col0,
                                          Color32* col1, Color32* col2) {
    contPakDat = new WidgetContPakDataAuto(x, y, onDone, onCancel, col0, col1, col2);
    Controller::GetDelay(0);
    return contPakDat;
}

// ---- button functions of the message boxes (w1 is the pressed button) ----

// Check the Controller Pak again.
BaseWidget* PakButton_CheckAgain(BaseWidget* w0, BaseWidget* w1) {
    Controller::GetDelay(0);
    contPakDat->GetPFSErr(w1->varU8);
    return NULL;
}

// Open the Controller Pak manager.
BaseWidget* PakButton_OpenManager(BaseWidget* w0, BaseWidget* w1) {
    Controller::GetDelay(0);
    contPakDat->OpenPakManager();
    return NULL;
}

// Repair the Controller Pak.
BaseWidget* PakButton_Repair(BaseWidget* w0, BaseWidget* w1) {
    Controller::GetDelay(0);
    contPakDat->TryRepair(w1->varU8);
    return NULL;
}

// Repair the Controller Pak after a short wait.
BaseWidget* PakButton_RepairAfterWait(BaseWidget* w0, BaseWidget* w1) {
    Controller::GetDelay(0);
    contPakDat->RepairWithWait(w1->varU8);
    return NULL;
}

// Ask "delete that game?" (the file number is in the button's varU16).
BaseWidget* PakButton_AskDelete(BaseWidget* w0, BaseWidget* w1) {
    Controller::GetDelay(0);
    WidgetChoiceDia* box = OpenChoiceBox(PakMessage_Close, &contPakDat->wHandler, 2, Cstring(DeleteConfirm), 0);
    BaseWidget* yes = ContPakTextWidget(Cstring(DeleteDelete), PakButton_EraseFile, 0x80);
    yes->varU16 = w1->varU16;
    box->AppendScrollMenu(yes);
    box->AppendScrollMenu(ContPakTextWidget(Cstring(DeleteCancel), NULL, 0x80));
    box->Update();
    return NULL;
}

// Ask "save over that game?" (the file number is in the button's varU16).
BaseWidget* PakButton_AskOverwrite(BaseWidget* w0, BaseWidget* w1) {
    Controller::GetDelay(0);
    WidgetChoiceDia* box = OpenChoiceBox(PakMessage_Close, &contPakDat->wHandler, 2, Cstring(ContPakOverwriteOK), 0);
    BaseWidget* yes = ContPakTextWidget(Cstring(ContPakOverwrite2), PakButton_UseFile, 0x80);
    yes->varU16 = w1->varU16;
    box->AppendScrollMenu(yes);
    box->AppendScrollMenu(ContPakTextWidget(Cstring(DeleteCancel), NULL, 0x80));
    box->Update();
    return NULL;
}

// Use the file in the button's varU16 (load it, or save over it).
BaseWidget* PakButton_UseFile(BaseWidget* w0, BaseWidget* w1) {
    Controller::GetDelay(0);
    contPakDat->LoadSaveFile(w1->varU16);
    return NULL;
}

// Erase the file in the button's varU16.
BaseWidget* PakButton_EraseFile(BaseWidget* w0, BaseWidget* w1) {
    Controller::GetDelay(0);
    contPakDat->EraseFile(w1->varU16);
    return NULL;
}

// Close the menu.
BaseWidget* PakButton_Cancel(BaseWidget* w0, BaseWidget* w1) {
    Controller::GetDelay(0);
    contPakDat->SetCancelled();
    return NULL;
}

// Clear the button list, then close the menu.
BaseWidget* PakButton_ClearAndCancel(BaseWidget* w0, BaseWidget* w1) {
    Controller::GetDelay(0);
    contPakDat->ClearScrollMenu();
    return PakButton_Cancel(w0, w1);
}

// Close the "please wait" box, clear the button list, then close the menu.
BaseWidget* PakButton_CloseWaitAndCancel(BaseWidget* w0, BaseWidget* w1) {
    Controller::GetDelay(0);
    contPakDat->FreeWaitPrompt();
    return PakButton_ClearAndCancel(w0, w1);
}

// Press A on the save file that is shown.
BaseWidget* PakButton_PressFile(BaseWidget* w0, BaseWidget* w1) {
    Controller::GetDelay(0);
    contPakDat->PressShownFile();
    return NULL;
}

// Make a new save file.
BaseWidget* PakButton_NewFile(BaseWidget* w0, BaseWidget* w1) {
    Controller::GetDelay(0);
    contPakDat->NewSaveFile();
    return NULL;
}

// Message box: the Controller Pak is full.
BaseWidget* PakMessage_Full(BaseWidget* w0, BaseWidget* w1) {
    Controller::GetDelay(0);
    WidgetChoiceDia* box = OpenChoiceBox(PakMessage_Close, &contPakDat->wHandler, 1, Cstring(ContPakFull03), 0);
    box->AppendScrollMenu(ContPakTextWidget(Cstring(ContPakContinue), PakButton_CheckAgain, 0x80));
    box->Update();
    return NULL;
}

// Message box: still not enough space.
BaseWidget* repeated_space_warning(BaseWidget* w0, BaseWidget* w1) {
    Controller::GetDelay(0);
    WidgetChoiceDia* box = OpenChoiceBox(PakMessage_Close, &contPakDat->wHandler, 1, Cstring(ContPakFull02), 0);
    box->AppendScrollMenu(ContPakTextWidget(Cstring(ContPakContinue), PakButton_CheckAgain, 0x80));
    box->Update();
    return NULL;
}

// Close a message box.
void PakMessage_Close(BaseWidget* box) {
    Controller::GetDelay(0);
    contPakDat->FreeWidget(box);
}

// Clear the button list and close the menu.
BaseWidget* PakButton_ClearAndCancelB(BaseWidget* w0, BaseWidget* w1) {
    Controller::GetDelay(0);
    contPakDat->ClearAndCancel();
    return NULL;
}

// Make a text button with the A button function `onA`.
WidgetClipText* PakMakeButton(u8 value8, u16 value16, char* text, BaseWidget::buttonFunc onA) {
    WidgetClipText* w = WClipTXTSafe(text);
    w->varU8 = value8;
    w->AButtonFunc = onA;
    w->varU16 = value16;
    return w;
}

// ---- WidgetContPakData ----

// Make the menu at (x, y); `title` is the Borg 8 picture of its title.
WidgetContPakData::WidgetContPakData(u16 x, u16 y, void (*onDone)(), void (*onCancel)(), u32 title,
                                     Color32* c0, Color32* c1, Color32* c2) {
    // (the colours are copied through locals: all loads first, then the stores)
    {
        u8 r = c0->R;
        u8 g = c0->G;
        u8 b = c0->B;
        u8 a = c0->A;
        Color32* to = &col0;
        to->R = r;
        to->G = g;
        to->B = b;
        to->A = a;
    }
    {
        u8 r = c1->R;
        u8 g = c1->G;
        u8 b = c1->B;
        u8 a = c1->A;
        Color32* to = &col1;
        to->R = r;
        to->G = g;
        to->B = b;
        to->A = a;
    }
    {
        u8 r = c2->R;
        u8 g = c2->G;
        u8 b = c2->B;
        u8 a = c2->A;
        Color32* to = &col2;
        to->R = r;
        to->G = g;
        to->B = b;
        to->A = a;
    }
    attemptedRepair = true;
    col.A = 0;
    N64memset(saveDatsP, 0, sizeof(saveDatsP));
    sliders = NULL;
    scroll = NULL;
    OtherState = 0;
    pfsErr = 0;
    saveSlot = 0;
    AidynSaveSlots = 0;
    pakManagerOpen = 0;
    funcA = onDone;
    funcB = onCancel;
    scrollInited = 0;
    menuX = x;
    menuY = y;
    titleIndex = title;
    waitPrompt = NULL;
    showingSaveFiles = false;
    titleWidget = NULL;
    for (int i = 0; i < OPTIONS_TITLE_PARTS; i++) autoTitle[i] = NULL;   // PORT (O2)
    contStatus = 0;
    Controller::GetStatus(0, &contStatus);
    wHandler.Init(font_pointer);
    CRCTable::Init();
    ReadPakPrompt();
}

// Free the menu, its save data and its message boxes.
WidgetContPakData::~WidgetContPakData() {
    CRCTable::Free();
    for (u8 i = 0; i < SaveFileMax; i++) {
        FREEPTR(saveDatsP[i].datStart, 513);
    }
    FreeWaitPrompt();
    if (titleWidget && titleWidget->borg8) FREEQB8(titleWidget->borg8);
    OptionsTitleFree(this, autoTitle);   // PORT (O2)
    ClearScrollMenu();
    // (wHandler, a member with its own destructor, is destroyed here by the compiler)
}

// One frame: run the open message box, or the menu and its current step.
u8 WidgetContPakData::Tick() {
    if (wHandler.GetTail()) {
        CheckContStatus();
        return wHandler.Tick(1);
    }
    Utilities::SetAlpha(this, col.A);
    u8 ret = false;
    if (attemptedRepair) {
        if (gGlobals.pause.BigAssMenu) {
            for (u32 i = 0; i < (u32)gGlobals.delta; i++) {
                ret = WidgetMenu::Tick();
            }
        } else {
            ret = WidgetMenu::Tick();
        }
    }
    switch (OtherState) {
        case 0:
            TestPak2();
            break;
        case 1:
            PfsErrAction();
            break;
        case 2:
            State2_ReadPrompt();
            break;
        case 3:
            ReadSaveFile();
            break;
        case 4:
            State4_FilesShown();
            break;
        case 5:
            State5_Done();
            break;
        case 6:
            State6_Cancelled();
            break;
        case 8:
            State8_WaitController();
            break;
        case 9:
            SavingPrompt();
            break;
        case 10:
            State10_WriteSave();
            break;
        case 11:
            State11_CloseSaving();
            break;
    }
    if (waitPrompt) Utilities::SetAlpha(waitPrompt, 0xFF);
    return ret;
}

// Draw the message boxes (with the title), the "please wait" box, or the save files.
Gfx* WidgetContPakData::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    if (wHandler.GetTail()) {
        if (titleWidget) g = titleWidget->Render(g, x0, y0, x1, y1);
        return wHandler.Render(g, x0, y0, x1, y1);
    }
    if (waitPrompt) return waitPrompt->Render(g, x0, y0, x1, y1);
    if (showingSaveFiles) g = WidgetMenu::Render(g, x0, y0, x1, y1);
    return g;
}

// A: press the highlighted button.
BaseWidget* WidgetContPakData::AFunc() {
    if (scroll) {
        BaseWidget* w = Utilities::GetHighlightedEntry(scroll);
        if (w) return w->AFunc();
    }
    return NULL;
}

// B: close the menu.
BaseWidget* WidgetContPakData::BFunc() {
    OtherState = 6;
    return NULL;
}

// Up: highlight the button above.
BaseWidget* WidgetContPakData::UpFunc() {
    if (scroll) {
        PLAYSFX(0x73B, 0, 1.0f, 30, 0);
        scroll->UpFunc();
    }
    return NULL;
}

// Down: highlight the button below.
BaseWidget* WidgetContPakData::DownFunc() {
    if (scroll) {
        PLAYSFX(0x73B, 0, 1.0f, 30, 0);
        scroll->DownFunc();
    }
    return NULL;
}

// Left: slide to the save file on the left.
BaseWidget* WidgetContPakData::LeftFunc() {
    if (!sliders) return NULL;
    sliders->ShiftLeft();
    ShowFileButtons();
    PLAYSFX(0x73D, 0, 1.0f, 30, 0);
    return NULL;
}

// Right: slide to the save file on the right.
BaseWidget* WidgetContPakData::RightFunc() {
    if (!sliders) return NULL;
    sliders->ShiftRight();
    ShowFileButtons();
    PLAYSFX(0x73D, 0, 1.0f, 30, 0);
    return NULL;
}

// Send the controller input to the message box, or to the menu (only while
// the save files are shown and not sliding).
BaseWidget* WidgetContPakData::Control(controller_aidyn* input) {
    if (wHandler.GetTail()) return wHandler.Control((ControllerFull*)input);
    if (sliders && !sliders->HasPrevFile() && OtherState == 4) return BaseWidget::Control(input);
    return NULL;
}

// Open the Controller Pak manager on top of the menu.
void WidgetContPakData::OpenPakManager() {
    open_mempak_menu(GameStateA_1, GameStateA_0, 87, 23, true);
    OtherState = 4;
    pakManagerOpen = 1;
}

// Read the Controller Pak's state again.
void WidgetContPakData::GetPFSErr(u8 unused) {
    Pfs2xCheck(pfsErr, Controller::GetPFSERR(0));
    OtherState = 0;
}

// Repair the Controller Pak and show whether it worked.
void WidgetContPakData::TryRepair(u8 unused) {
    attemptedRepair = true;
    if (Controller::RepairPak(0)) {
        RepairFail();
    } else {
        RepairOK();
    }
}

// Erase save file `file` from the pak.
void WidgetContPakData::EraseFile(u8 file) {
    Port_SavePictureForgetFile(file, NULL);   // PORT (U107, S5-E2): its sharp picture goes with it
    Pfs2xCheck(pfsErr, Controller::ErasePakSave(file, 0));
    if (pfsErr) {
        OtherState = 1;
    } else {
        OtherState = 0;
    }
}

// Close the menu.
void WidgetContPakData::SetCancelled() {
    OtherState = 6;
}

// Press A on the save file that is shown.
void WidgetContPakData::PressShownFile() {
    BaseWidget* w = sliders->getCurrFile();
    if (w) w->AFunc();
}

// Repair the Controller Pak after a one second "repairing" box.
void WidgetContPakData::RepairWithWait(u8 unused) {
    wHandler.AddWidget(new WidgetTimed(60, PakButton_Repair));
    attemptedRepair = false;
}

// Close the message box `box`.
void WidgetContPakData::FreeWidget(BaseWidget* box) {
    wHandler.FreeWidget(box);
    delete box;
}

// Clear the button list and close the menu.
void WidgetContPakData::ClearAndCancel() {
    ClearScrollMenu();
    SetCancelled();
}

// State 0: read the Controller Pak's state.
void WidgetContPakData::TestPak2() {
    Pfs2xCheck(pfsErr, Controller::GetPFSERR(0));
    OtherState = 1;
}

// State 1: act on the Controller Pak's state (show a message box on errors).
void WidgetContPakData::PfsErrAction() {
    OtherState = 4;
    switch (pfsErr) {
        case 0:
            PfsErrOK();
            break;
        case PFS_ERR_NOPACK:
            PfsErrNoPak();
            break;
        case PFS_ERR_DEVICE:
            PfsErrDevice();
            break;
        case PFS_ERR_NEW_PACK:
            NewContPak();
            break;
        case PFS_ERR_INCONSISTENT:
        case PFS_ERR_ID_FATAL:
            PfsErrBadPak();
            break;
        case PFS_ERR_CONTRFAIL:
        case PFS_ERR_INVALID:
        case PFS_ERR_BAD_DATA:
        case PFS_DATA_FULL:
        case PFS_DIR_FULL:
        case PFS_ERR_EXIST:
            PfsErrBadRead();
            break;
        default:
            PfsErrBadRead();
            break;
    }
}

// State 2: wait a little (10 ticks) with "Reading from Controller Pak", then
// start reading the save files.
void WidgetContPakData::State2_ReadPrompt() {
    ReadPakPrompt();
    if (gContPakDatTimer++ >= 10) {
        gContPakDatTimer = 0;
        saveSlot = 0;
        AidynSaveSlots = 0;
        OtherState = 3;
        if (!scrollInited) {
            MakeWidgets();
        } else {
            ClearScrollMenu();
        }
        Utilities::SetAlpha(this, col.A);
        Unused();
    }
}

// State 3: read the next save file (one per tick) and add a slider for it.
void WidgetContPakData::ReadSaveFile() {
    fileState_aidyn file;
    STACK_PAD(file);
    if (saveSlot >= SaveFileMax) {   // PORT FIX: asked before the step (the original stopped one short: the 16th save never showed)
        // all files read
        showingSaveFiles = true;
        ShowSaveFiles();
        OtherState = 4;
        return;
    }
    u8 index = saveSlot++;
    if (Port_ContPakSelected() == PORT_PAK_AUTO) index = Port_AutosaveReadOrder(index);   // PORT (O2): newest first
    pfsErr = Controller::GetPakSaveState(&file, index, 0);
    if (pfsErr == PFS_ERR_BAD_DATA) {
        pfsErr = Controller::GetPakSaveState(&file, index, 0);
        if (pfsErr == PFS_ERR_BAD_DATA) {
            OtherState = 4;
            CorruptSaveFile(index);
            return;
        }
    }
    if (pfsErr) return;
    if (file.comp_code != THQCompCode) return;
    if (file.game_code != AidynGameCode) return;
    // one of our save files: read it
    SaveDatStruct* data = saveDatsP[index].datStart;
    if (data == NULL) {
        ALLOCS(saveDatsP[index].datStart, sizeof(SaveDatStruct), 988);
        data = saveDatsP[index].datStart;
    }
    pfsErr = Controller::ReadPakSave((u8*)data, index, 0, sizeof(SaveDatStruct), 0);
    if (pfsErr == 0) Port_SaveSwapOrder(data);   // PORT: N64 byte order on the pak, native in memory (A4 M7)
    if (pfsErr == PFS_ERR_BAD_DATA) {
        pfsErr = Controller::ReadPakSave((u8*)data, index, 0, sizeof(SaveDatStruct), 0);
        OtherState = 4;
        CorruptSaveFile(index);
        return;
    }
    if (pfsErr) {
        OtherState = 1;
        return;
    }
    if (!QuestData::VerifyChecksum(data)) {
        OtherState = 4;
        CorruptSaveFile(index);
        return;
    }
    QuestData::SetPointers(data, &saveDatsP[index]);
    LoadSliders(&saveDatsP[index], index);
    AidynSaveSlots++;
}

// State 4: the save files are shown (or the Controller Pak manager is open).
void WidgetContPakData::State4_FilesShown() {
    FreeWaitPrompt();
    if (!pakManagerOpen) {
        CheckContStatus();
    } else if (ContPakManager_GetState()) {
        // the Controller Pak manager was closed
        OtherState = 0;
        pakManagerOpen = 0;
        if (ContPak_ContinueWithoutSaving()) OtherState = 5;
    }
}

// The pak was changed: close the boxes and start again.
void WidgetContPakData::RestartAfterPakChange() {
    CloseAllBoxes();
    OtherState = 0;
    TestPak2();
}

// The controller is gone: wait for it (state 8).
void WidgetContPakData::SetWaitController() {
    OtherState = 8;
}

// Watch the controller: if the pak is pulled out or a new one put in, start again.
void WidgetContPakData::CheckContStatus() {
    u8 err;
    if (OtherState == 8) return;
    u8 before = contStatus;
    if (!Controller::GetStatus(0, &contStatus) && !Controller::GetStatus(0, &contStatus)) {
        SetWaitController();
        return;
    }
    if (contStatus == CONT_CARD_ON && before == CONT_CARD_ON) return;
    if (contStatus == before) return;
    if (contStatus == (CONT_CARD_PULL | CONT_CARD_ON) && before == CONT_CARD_PULL) {
        // a pak was put in
        Pfs2xCheck(err, Controller::GetPFSERR(0));
        CloseAllBoxes();
        if (err == PFS_ERR_NEW_PACK) {
            pfsErr = PFS_ERR_NEW_PACK;
            OtherState = 1;
        } else if (err == 0) {
            // (no error: treat it as a new pak too)
            pfsErr = PFS_ERR_NEW_PACK;
            OtherState = 1;
        } else {
            pfsErr = err;
            OtherState = 1;
        }
    } else if (contStatus == CONT_CARD_PULL) {
        // the pak was pulled out
        if (before == CONT_CARD_ON) {
            RestartAfterPakChange();
        } else if (before != contStatus) {
            RestartAfterPakChange();
        }
    }
}

// State 5: done (run the "done" function, then close).
void WidgetContPakData::State5_Done() {
    if (funcA) funcA();
    contPakDat = NULL;
    OtherState = 7;
}

// State 6: cancelled (close, then run the "cancel" function).
void WidgetContPakData::State6_Cancelled() {
    OtherState = 7;
    if (funcB) funcB();
    contPakDat = NULL;
}

// State 8: wait for the controller to come back.
void WidgetContPakData::State8_WaitController() {
    if (Controller::CheckStatus(0)) RestartAfterPakChange();
}

// State 9: show "Saving..." and wait 20 ticks before writing.
void WidgetContPakData::SavingPrompt() {
    waitTicks = 20;
    FreeWaitPrompt();
    Color32 boxColor;
    STACK_PAD(boxColor);
    Color32 shadowColor;
    STACK_PAD(shadowColor);
    waitPrompt = new WidgetChoiceDia(1, "Saving. Do not turn the power OFF until the save is complete.", 100,
                                     SetColor32(&boxColor, 0xE1, 0xE1, 0xE1, 0xFF),
                                     SetColor32(&shadowColor, 0, 0, 0, 0), 1, 0, 0);
    if (gGlobals.pause.BigAssMenu) Utilities::MoveWidget(waitPrompt, 25, 0);
    waitPrompt->AppendScrollMenu(new WidgetText("...", 4));
    waitPrompt->Update();
    OtherState = 10;
}

// State 10: after the wait, write the save file.
void WidgetContPakData::State10_WriteSave() {
    if (waitTicks) {
        waitTicks--;
    } else {
        OtherState = 11;
        waitTicks = 20;
        WriteSaveFile(fileToSave);
    }
}

// State 11: after another wait, close "Saving...".
void WidgetContPakData::State11_CloseSaving() {
    if (waitTicks) {
        waitTicks--;
    } else {
        FreeWaitPrompt();
        AfterSaving();
    }
}

// Write save file `slot` (the save menu does it).
void WidgetContPakData::WriteSaveFile(u8 slot) {
}

// After saving (the save menu does it).
void WidgetContPakData::AfterSaving() {
}

// The pak is fine: read it (state 2).
void WidgetContPakData::PfsErrOK() {
    OtherState = 2;
}

// Message box: no Controller Pak.
void WidgetContPakData::PfsErrNoPak() {
    // 0xCA: "No Controller Pak detected. Insert Controller Pak or:", 0xCC: "Continue without saving"
    WidgetChoiceDia* box = OpenChoiceBox(PakMessage_Close, &wHandler, 1, gGlobals.CommonStrings[0xCA], 0);
    box->AppendScrollMenu(ContPakTextWidget(gGlobals.CommonStrings[0xCC], PakButton_Cancel, 0x80));
    box->Update();
}

// Message box: a new Controller Pak was put in.
void WidgetContPakData::NewContPak() {
    u8 err;
    Pfs2xCheck(err, Controller::GetPFSERR(0));
    if (err) {
        pfsErr = err;
        PfsErrAction();
    } else {
        // 0xAE: "New Controller Pak detected"
        WidgetChoiceDia* box = OpenChoiceBox(PakMessage_Close, &wHandler, 1, gGlobals.CommonStrings[0xAE], 0);
        box->AppendScrollMenu(ContPakTextWidget(Cstring(ContPakContinue), PakButton_CheckAgain, 0x80));
        box->Update();
    }
}

// Message box: the device in the controller isn't a Controller Pak.
void WidgetContPakData::PfsErrDevice() {
    WidgetChoiceDia* box = OpenChoiceBox(PakMessage_Close, &wHandler, 1, Cstring(NotContPak01), 0);
    // 0xCC: "Continue without saving"
    box->AppendScrollMenu(ContPakTextWidget(gGlobals.CommonStrings[0xCC], PakButton_CloseWaitAndCancel, 0x80));
    box->Update();
}

// Message box: the Controller Pak is corrupt.
void WidgetContPakData::CourrputPak() {
    ConfirmOverwrite(Cstring(ContPakCorrupt02));
}

// Message box: the Controller Pak is damaged.
void WidgetContPakData::DamagedPak() {
    ConfirmOverwrite(Cstring(ContPakDamaged02));
}

// Message box `text` with the buttons "repair" and "continue without saving".
void WidgetContPakData::ConfirmOverwrite(char* text) {
    WidgetChoiceDia* box = OpenChoiceBox(PakMessage_Close, &wHandler, 2, text, 0);
    box->AppendScrollMenu(ContPakTextWidget(Cstring(ContPakRepair02), PakButton_Repair, 0x80));
    box->AppendScrollMenu(ContPakTextWidget(Cstring(ContPakNoSave02), PakButton_ClearAndCancelB, 0x80));
    box->Update();
}

// Message box: the Controller Pak can't be read.
void WidgetContPakData::PfsErrBadRead() {
    WidgetChoiceDia* box = OpenChoiceBox(PakMessage_Close, &wHandler, 1, Cstring(ContPakError04), 0);
    box->AppendScrollMenu(ContPakTextWidget(Cstring(ContPakNoSave02), PakButton_Cancel, 0x80));
    box->Update();
}

// Message box: the Controller Pak is corrupt or damaged.
void WidgetContPakData::PfsErrBadPak() {
    if (Controller::GetStatus2(0)) {
        CourrputPak();
    } else {
        DamagedPak();
    }
}

// Message box: save file `file` is corrupt (delete it?).
void WidgetContPakData::CorruptSaveFile(u8 file) {
    // 0xBD: "The game saved in Note %d of the Controller Pak is corrupt..."
    Gsprintf(gGlobals.CommonStrings[0xBD], file + 1);
    WidgetChoiceDia* box = OpenChoiceBox(PakMessage_Close, &wHandler, 2, gGlobals.text, 0);
    // 0xBE: "Delete the corrupt game"
    BaseWidget* button = ContPakTextWidget(gGlobals.CommonStrings[0xBE], PakButton_EraseFile, 0x80);
    button->varU16 = file;
    box->AppendScrollMenu(button);
    box->AppendScrollMenu(ContPakTextWidget(Cstring(ContPakNoSave02), PakButton_Cancel, 0x80));
    box->Update();
}

// Message box: the repair failed.
void WidgetContPakData::RepairFail() {
    WidgetChoiceDia* box = OpenChoiceBox(PakMessage_Close, &wHandler, 2, Cstring(ContPakRepairFail02), 0);
    box->AppendScrollMenu(ContPakTextWidget(Cstring(ContPakRetry03), PakButton_RepairAfterWait, 0x80));
    box->AppendScrollMenu(ContPakTextWidget(Cstring(ContPakNoSave02), PakButton_Cancel, 0x80));
    box->Update();
}

// Message box: the repair worked.
void WidgetContPakData::RepairOK() {
    WidgetChoiceDia* box = OpenChoiceBox(PakMessage_Close, &wHandler, 1, Cstring(ContPakRepairOK02), 0);
    box->AppendScrollMenu(ContPakTextWidget(Cstring(ContPakContinue), PakButton_CheckAgain, 0x80));
    box->Update();
}

// Add a slider for save file `file` (data in `save`) and return it.
ControllerPakSliders* WidgetContPakData::LoadSliders(SaveDatPointers* save, u8 file) {
    s16 bounds[4];
    STACK_PAD(bounds);
    ControllerPakSliders* slider =
        new ControllerPakSliders(save, SetBounds16(bounds, menuX, menuY, menuX + 219, menuY + 192), &col0);
    slider->kept = Port_ContPakSelected() == PORT_PAK_AUTO && file == Port_AutosaveKeptFile();   // PORT: the last battle's
    s32 index = sliders->AddFileWidget(slider);
    slider->varU16 = file;
    Utilities::SetAlpha(this, col.A);
    if (SetupFileSlider(slider)) sliders->SetIndex(index);
    return slider;
}

// Remove all sliders and buttons.
void WidgetContPakData::ClearScrollMenu() {
    if (scrollInited) {
        sliders->FreeMenu();
        Utilities::ClearScrollMenu2(scroll);
    }
}

// Close the "please wait" box.
void WidgetContPakData::FreeWaitPrompt() {
    if (waitPrompt) {
        delete waitPrompt;
        waitPrompt = NULL;
    }
}

// Make the title, the slider list and the button list.
void WidgetContPakData::MakeWidgets() {
    if (Port_ContPakSelected() == PORT_PAK_AUTO) {   // PORT (O2): the Autosaves page: a text title (no picture for it)
        OptionsTitleMake(this, autoTitle, "AUTOSAVES", 1.5f, col.A);
        OptionsTitlePlace(autoTitle, menuX + 110 - autoTitle[0]->GetWidth() / 2, menuY + 2);
        titleWidget = NULL;
    } else
    titleWidget = Utilities::AddBorg8Widget(this, loadBorg8(titleIndex), menuX + 65, menuY);
    sliders = new WidgetMenuChild(menuX, menuY, menuX + 219, menuY + 192);
    Link(sliders);
    scroll = Utilities::AddScrollMenu(this, 4, menuX + 170, menuY + 156, FULL_SCREENSPACE, col0.R, col0.G,
                                      col0.B, col0.A, 0);
    scroll->SetFlags(1);
    Utilities::SetScrollMenuColors(scroll, col1.R, col1.G, col1.B, col1.A, col2.R, col2.G, col2.B, col2.A, 15);
    scrollInited = true;
}

// Show "Reading from Controller Pak" (once).
void WidgetContPakData::ReadPakPrompt() {
    if (waitPrompt) return;
    Color32 boxColor;
    STACK_PAD(boxColor);
    Color32 shadowColor;
    STACK_PAD(shadowColor);
    waitPrompt = new WidgetChoiceDia(1, "Reading from Controller Pak", 100,
                                     SetColor32(&boxColor, 0xE1, 0xE1, 0xE1, 0xFF),
                                     SetColor32(&shadowColor, 0, 0, 0, 0), 1, 0, 0);
    if (gGlobals.pause.BigAssMenu) Utilities::MoveWidget(waitPrompt, 25, 0);
    waitPrompt->AppendScrollMenu(new WidgetText("...", 4));
    waitPrompt->Update();
}

// Close all message boxes and buttons.
void WidgetContPakData::CloseAllBoxes() {
    Controller::GetDelay(0);
    ClearScrollMenu();
    BaseWidget* w;
    for (w = wHandler.RemoveWidget(); w; w = wHandler.RemoveWidget()) {
        w->BFunc();
        delete w;
    }
}

// ---- WidgetContPakDataSave: the "save game" menu ----

// Make the save menu, with a buffer for the save data.
WidgetContPakDataSave::WidgetContPakDataSave(u16 x, u16 y, void (*onDone)(), void (*onCancel)(), Color32* col0,
                                             Color32* col1, Color32* col2)
    : WidgetContPakData(x, y, onDone, onCancel, BORG8_SaveGameTitle, col0, col1, col2) {
    Port_ContPakSelect(PORT_PAK_NORMAL);   // PORT (O2): the Save page only ever writes the player's pak
    ALLOCS(dataBuffer, sizeof(SaveDatStruct), 1536);
    QuestData::InitSaveFile(dataBuffer);
    filenum = -1;
}

// Free the save menu and its buffer.
WidgetContPakDataSave::~WidgetContPakDataSave() {
    // PORT (U107, S5-E2): closed without saving: the sharp picture made as it opened goes (unless a save shows it)
    if (filenum == -1 && dataBuffer) Port_SavePictureForgetUnsaved(dataBuffer->screenshot);
    HFREE(dataBuffer, 1548);
}

// Unused.
void WidgetContPakDataSave::Unused() {
}

// All files read: add the "Create New Save" slider and show the buttons.
void WidgetContPakDataSave::ShowSaveFiles() {
    s16 bounds[4];
    STACK_PAD(bounds);
    Color32 color;
    STACK_PAD(color);
    // PORT (N10, Q20): the room is said on the panel (Jeremy: "Create New Save" alone reads as one slot): the free
    // notes of the pak's 16, or the free pages' worth, whichever is less
    static char sNewSaveText[48];
    {
        u8 used = 0;
        fileState_aidyn state;
        for (u8 i = 0; i < SaveFileMax; i++)
            if (Controller::GetPakSaveState(&state, i, 0) == 0) used++;
        int room = SaveFileMax - used;
        int byPages = Port_ContPakFreePages() / 28;
        if (byPages < room) room = byPages;
        if (room < 0) room = 0;
        sprintf(sNewSaveText, "Create New Save: %d of %d free", room, SaveFileMax);
    }
    WidgetBlankFile* slider =
        new WidgetBlankFile(sNewSaveText,
                            (u16(*)[4])SetBounds16(bounds, menuX, menuY, menuX + 200, menuY + 120),
                            SetColor32(&color, 0x67, 0x46, 0x3C, 0xFF), 0, 0x1C);
    slider->varU8 = 2;
    slider->AButtonFunc = PakButton_NewFile;
    sliders->AddFileWidget(slider);
    Utilities::SetAlpha(this, col.A);
    sliders->MoveWidgets();
    ShowFileButtons();
}

// Save the game in file `file` (after a short wait).
void WidgetContPakDataSave::LoadSaveFile(u8 file) {
    fileToSave = file;
    OtherState = 9;
}

// Set up a save file's slider: A asks "save over it?". True when it is the file just saved.
u32 WidgetContPakDataSave::SetupFileSlider(BaseWidget* w) {
    w->varU8 = 3;
    w->AButtonFunc = PakButton_AskOverwrite;
    if (filenum == -1) return false;
    if (w->varU16 != filenum) return false;
    filenum = -1;
    return true;
}

// Make a new save file on the pak (named "A" to "P", the first name not in use).
void WidgetContPakDataSave::NewSaveFile() {
    fileState_aidyn file;
    STACK_PAD(file);
    char names[SaveFileMax * 4];
    char name[64];
    u32 nameCount = 0;
    u32 fileCount = 0;
    u8 newFile = 0;
    u8 freeBlocks = 0;
    u8 i;
    u8 j;

    Pfs2xCheck(pfsErr, Controller::GetPakFreeBlocks8(&freeBlocks, 0));
    if (pfsErr) {
        OtherState = 1;
        return;
    }
    // list the names of our save files
    for (i = 0; i < SaveFileMax; i++) {
        u8 err;
        Pfs2xCheck(err, Controller::GetPakSaveState(&file, i, 0));
        if (err == 0) {
            fileCount++;
            if (file.comp_code == THQCompCode && file.game_code == AidynGameCode) {
                N64strcpy(names + nameCount * 4, file.ext_name);
                nameCount++;
            }
        }
    }
    if (fileCount == SaveFileMax) {
        FullWarning();
        return;
    }
    if (freeBlocks < sizeof(SaveDatStruct) / (PFS_ONE_PAGE * BLOCKSIZE)) {
        LowSpaceWarn();
        return;
    }
    // find the first free name
    for (i = 0; i < SaveFileMax; i++) {
        sprintf(name, "%c", i + 'A');
        for (j = 0; j < nameCount; j++) {
            if (!N64strcmp(names + j * 4, name)) break;
        }
        if (j == nameCount) break;
    }
    pfsErr = Controller::NewPakSave(&newFile, "CHRONICLES", name, THQCompCode, AidynGameCode,
                                    sizeof(SaveDatStruct), 0);
    if (pfsErr) {
        OtherState = 1;
    } else {
        OtherState = 9;
        fileToSave = newFile;
    }
}

// Show the buttons for the chosen slider: "Save", "Delete" and "Cancel".
void WidgetContPakDataSave::ShowFileButtons() {
    BaseWidget* file = sliders->getCurrFile();
    u8 flags = file->varU8;
    Utilities::ClearScrollMenu2(scroll);
    if (flags & 2) scroll->Append(PakMakeButton(0, file->varU16, gGlobals.CommonStrings[0x1A8], PakButton_PressFile));
    if (flags & 1) scroll->Append(PakMakeButton(0, file->varU16, gGlobals.CommonStrings[0x1A9], PakButton_AskDelete));
    scroll->Append(PakMakeButton(0, 0, gGlobals.CommonStrings[0x1AA], PakButton_Cancel));
}

// Write the save data to file `file`.
void WidgetContPakDataSave::WriteSaveFile(u8 file) {
    // PORT: written in N64 byte order (a copy: the menu keeps using dataBuffer; A4 M7)
    static SaveDatStruct n64;
    n64 = *dataBuffer;
    Port_SaveSwapOrder(&n64);
    Port_SavePictureForgetFile(file, dataBuffer->screenshot);   // PORT (U107, S5-E2): the save written over: its picture
    Pfs2xCheck(pfsErr, Controller::WritePakSave((u8*)&n64, file, 0, sizeof(SaveDatStruct), 0));
    if (pfsErr) OtherState = 1;
    else filenum = file;
}

// Message box: the game was saved.
void WidgetContPakDataSave::AfterSaving() {
    WidgetChoiceDia* box = OpenChoiceBox(PakMessage_Close, &wHandler, 1, gGlobals.CommonStrings[0x1A6], 0);
    box->AppendScrollMenu(ContPakTextWidget(gGlobals.CommonStrings[0xB0], PakButton_ClearAndCancel, 0x80));
    box->Update();
}

// Message box: the pak has no free file slot.
void WidgetContPakDataSave::FullWarning() {
    WidgetChoiceDia* box = OpenChoiceBox(PakMessage_Close, &wHandler, 3, gGlobals.CommonStrings[0xB7], 0);
    box->AppendScrollMenu(ContPakTextWidget(gGlobals.CommonStrings[0xB6], PakMessage_Full, 0x80));
    box->AppendScrollMenu(ContPakTextWidget(gGlobals.CommonStrings[0xB9], PakButton_OpenManager, 0x80));
    box->AppendScrollMenu(ContPakTextWidget(gGlobals.CommonStrings[0xBA], PakButton_Cancel, 0x80));
    box->Update();
}

// Message box: the pak has not enough free space.
void WidgetContPakDataSave::LowSpaceWarn() {
    WidgetChoiceDia* box = OpenChoiceBox(PakMessage_Close, &wHandler, 3, gGlobals.CommonStrings[0x188], 0);
    box->AppendScrollMenu(ContPakTextWidget(gGlobals.CommonStrings[0xB6], repeated_space_warning, 0x80));
    box->AppendScrollMenu(ContPakTextWidget(gGlobals.CommonStrings[0xB9], PakButton_OpenManager, 0x80));
    box->AppendScrollMenu(ContPakTextWidget(gGlobals.CommonStrings[0xBA], PakButton_Cancel, 0x80));
    box->Update();
}

// A new pak was put in: forget the file just saved.
void WidgetContPakDataSave::NewContPak() {
    filenum = -1;
    WidgetContPakData::NewContPak();
}

// ---- WidgetContPakDataLoad: the "load game" menu ----

// Make the load menu.
WidgetContPakDataLoad::WidgetContPakDataLoad(u16 x, u16 y, void (*onDone)(), void (*onCancel)(), Color32* col0,
                                             Color32* col1, Color32* col2)
    : WidgetContPakData(x, y, onDone, onCancel, BORG8_LoadGameTitle, col0, col1, col2) {
}

// Unused.
void WidgetContPakDataLoad::Unused() {
}

// PORT (O2): the Autosaves page: the autosaves' pak is selected while it exists.
WidgetContPakDataAuto::WidgetContPakDataAuto(u16 x, u16 y, void (*onDone)(), void (*onCancel)(), Color32* col0,
                                             Color32* col1, Color32* col2)
    : WidgetContPakDataLoad(x, y, onDone, onCancel, col0, col1, col2) {
    Port_ContPakSelect(PORT_PAK_AUTO);
}
WidgetContPakDataAuto::~WidgetContPakDataAuto() {
    Port_ContPakSelect(PORT_PAK_NORMAL);
}

// All files read: show the buttons (or a note when there is no saved game).
void WidgetContPakDataLoad::ShowSaveFiles() {
    if (AidynSaveSlots) {
        sliders->MoveWidgets();
        ShowFileButtons();
    } else {
        s16 bounds[4];
        STACK_PAD(bounds);
        sliders->AddFileWidget(
            new WidgetBlankFile("There are currently no games saved on this Controller Pak.",
                                (u16(*)[4])SetBounds16(bounds, menuX, menuY, menuX + 200, menuY + 120),
                                &col0, 0, 0x1C));
        Utilities::SetAlpha(this, col.A);
        sliders->MoveWidgets();
        ShowFileButtons();
    }
}

// Load the game in file `file`.
void WidgetContPakDataLoad::LoadSaveFile(u8 file) {
    u8 err;
    Pfs2xCheck(err, Controller::GetPFSERR(0));
    if (err) {
        OtherState = 0;
    } else {
        QuestData::LoadFromMemPak(saveDatsP[file].datStart, 0);
        OtherState = 5;
    }
}

// Set up a save file's slider: A loads it.
u32 WidgetContPakDataLoad::SetupFileSlider(BaseWidget* w) {
    w->varU8 = 3;
    w->AButtonFunc = PakButton_UseFile;
    return false;
}

// Show the buttons for the chosen slider: "Load", "Delete" and "Cancel".
void WidgetContPakDataLoad::ShowFileButtons() {
    BaseWidget* file = sliders->getCurrFile();
    u8 flags = file->varU8;
    Utilities::ClearScrollMenu2(scroll);
    if (flags & 2) scroll->Append(PakMakeButton(0, file->varU16, gGlobals.CommonStrings[0x1A7], PakButton_PressFile));
    if (flags & 1) scroll->Append(PakMakeButton(0, file->varU16, gGlobals.CommonStrings[0x1A9], PakButton_AskDelete));
    scroll->Append(PakMakeButton(0, 0, gGlobals.CommonStrings[0x1AA], PakButton_Cancel));
}

// Make a new save file (the save menu does it).
void WidgetContPakData::NewSaveFile() {
}
