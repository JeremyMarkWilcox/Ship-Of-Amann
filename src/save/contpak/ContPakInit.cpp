// =============================================================================
// Controller Pak: the start-up checks
//
// Before the title screen the game checks controller 1 and its Controller
// Pak (memory card): is a pak inserted, is it readable, is there a save file
// of this game, or enough free space for one? Each problem opens a message
// box (a choice dialog with buttons such as "continue without saving",
// "repair" or "open the Controller Pak menu"). The checks run as a small
// state machine (contCheckSwitch), one step per frame. The texts come from
// the "controller" string table in the ROM.
// The last functions belong to game state 4 and the "no controller" warning.
//
// Used by: the app's game-state loop (the Controller Pak check state and
// state 4), the boot code (check_for_controller).
//
// ROM: 0x82DB0-0x83F80 (Rev 1)
//
// All 38 functions match.
// =============================================================================
// BUILD: contPakInit 82db0

#include "globals.h"
#include "save/contpak/ContPakInit.h"
#include "game/romstring.h"
#include "ui/widgets/WidgetChoiceDia.h"
#include "world/sky.h"
#include "port/rom_offsets.h"   // PORT: ROM positions as offsets

// Start and end of the controller string table in the cartridge ROM (set by the linker).
static u8* const controller_ROM_START = ROM_PTR(u8, controller_ROM_START_OFFSET);  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC
static u8* const controller_ROM_END = ROM_PTR(u8, controller_ROM_END_OFFSET);  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC

// One frame of the Controller Pak check: run the current check step, or the
// open message boxes. Returns init_controller_data (0 when everything is done).
u32 appState_ContPakCheck(Gfx** gfx) {
    Gfx* g = *gfx;
    g = Graphics::StartDisplay(g, FULL_SCREENSPACE);
    g = Graphics::SomeOtherInit(g, FULL_SCREENSPACE, 0, 0, 0, 0);
    // the check steps, by contCheckSwitch
    ContPakFunc steps[] = {
        load_controller_romstring, Start_opens_mempak_menu, check_cont_error,
        check_mempak_freespace,    check_controller_filestate, func_checking_controller,
        ContPakStep6_Done,
    };
    STACK_PAD(steps);
    if (WHANDLE->GetTail()) {
        g = appState3_TickWidgets(g);
    } else {
        g = steps[contCheckSwitch](g);
    }
    *gfx = N64Print::Draw(g, 1);
    return init_controller_data;
}

// Step 0: load the texts and read the controller's status.
Gfx* load_controller_romstring(Gfx* g) {
    init_controller_data = 3;
    contCheckSwitch = 1;
    controller_romstring = RomString::Load(controller_ROM_START, controller_ROM_END - controller_ROM_START);
    init_controller_flag = 0;
    Controller::GetStatus(0, &init_controller_flag);
    N64Print::Init(&gGlobals.DebugQueue);
    return g;
}

// Step 1: if Start is pressed, open the Controller Pak menu.
Gfx* Start_opens_mempak_menu(Gfx* g) {
    u8 start = false;
    controller_aidyn* input = NULL;
    contCheckSwitch = 2;
    while (Controller::GetInput(&input, 0)) {
        if ((input->pressed | input->held) & START_BUTTON) start = true;
    }
    if (!start) return g;
    open_mempak_menu(GameStateA_Pause, GameStateA_Combat, 57, 23, 0);
    init_controller_data = 2;
    contCheckSwitch = 5;
    return g;
}

// Step 2: check the Controller Pak for errors.
Gfx* check_cont_error(Gfx* g) {
    u8 err;
    Pfs2xCheck(err, Controller::GetPFSERR(0));
    if (err == 0) {
        contCheckSwitch = 4;
    } else {
        run_cont_err_func(err);
    }
    return g;
}

// Step 3: check that the pak has room for a save file (28 blocks).
Gfx* check_mempak_freespace(Gfx* g) {
    u8 err;
    u8 blocks = 0;
    Pfs2xCheck(err, Controller::GetPakFreeBlocks8(&blocks, 0));
    if (err) {
        run_cont_err_func(err);
    } else if (blocks < 28) {
        not_enough_freespace(0);
    } else {
        clear_controller_romstring();
    }
    return g;
}

// Step 4: look for a save file of this game on the pak.
Gfx* check_controller_filestate(Gfx* g) {
    fileState_aidyn file;
    STACK_PAD(file);
    u8 freeSlot = false;
    for (u8 fileNo = 0; fileNo < SaveFileMax;) {
        u8 err;
        Pfs2xCheck(err, Controller::GetPakSaveState(&file, fileNo, 0));
        fileNo++;
        switch (err) {
            case 0:
                if (file.comp_code == THQCompCode && file.game_code == AidynGameCode) {
                    // found one: all is well
                    clear_controller_romstring();
                    return g;
                }
                break;
            case PFS_ERR_NOPACK:
            case PFS_ERR_NEW_PACK:
            case PFS_ERR_INCONSISTENT:
            case PFS_ERR_CONTRFAIL:
            case PFS_ERR_BAD_DATA:
            case PFS_DATA_FULL:
            case PFS_DIR_FULL:
            case PFS_ERR_ID_FATAL:
            case PFS_ERR_DEVICE:
                run_cont_err_func(err);
                return g;
            case PFS_ERR_INVALID:
            case PFS_ERR_EXIST:
                freeSlot = true;
                break;
            default:
                run_cont_err_func(err);
                // (barrier, last resort: it keeps GCC from merging this copy with the
                // error-list one, as the ROM keeps both; the goto/order shapes failed)
                COMPILER_BARRIER();
                return g;
        }
    }
    if (!freeSlot) {
        pfs_err_data_full(0);
    } else {
        contCheckSwitch = 3;
    }
    return g;
}

// Step 5 (after the Controller Pak menu): check again, or finish.
Gfx* func_checking_controller(Gfx* g) {
    if (!ContPak_ContinueWithoutSaving()) {
        init_controller_data = 3;
        contCheckSwitch = 2;
        init_controller_flag = 0;
        Controller::GetStatus(0, &init_controller_flag);
    } else {
        clear_controller_romstring();
    }
    return g;
}

// Step 6: nothing to do.
Gfx* ContPakStep6_Done(Gfx* g) {
    return g;
}

// End the checks: free the texts and the debug print queue.
void clear_controller_romstring() {
    init_controller_data = 0;
    contCheckSwitch = 0;
    RomString::Free(controller_romstring);
    controller_romstring = NULL;
    N64Print::Free();
}

// Close all open message boxes.
void ContPak_CloseAllBoxes() {
    BaseWidget* w;
    for (w = WHANDLE->RemoveWidget(); w; w = WHANDLE->RemoveWidget()) {
        w->BFunc();
        delete w;
    }
}

// Wait for the controller to come back (see ContPak_WatchController).
void set_contCheckSwitch_to_6() {
    contCheckSwitch = 6;
}

// Watch the controller while a message box is open: if the controller or the
// pak is pulled out or put back in, close the boxes and check again.
void ContPak_WatchController() {
    u8 err;
    if (WHANDLE->GetTail() == NULL) return;
    if (contCheckSwitch == 6) {
        // the controller was gone: is it back?
        if (Controller::CheckStatus(0)) {
            contCheckSwitch = 2;
            init_controller_flag = 0;
            Controller::GetStatus(0, &init_controller_flag);
            ContPak_CloseAllBoxes();
        }
        return;
    }
    u8 before = init_controller_flag;
    if (!Controller::GetStatus(0, &init_controller_flag) && !Controller::GetStatus(0, &init_controller_flag)) {
        set_contCheckSwitch_to_6();
        return;
    }
    if (init_controller_flag == CONT_CARD_ON && before == CONT_CARD_ON) return;
    if (init_controller_flag == before) return;
    if (init_controller_flag == (CONT_CARD_PULL | CONT_CARD_ON) && before == CONT_CARD_PULL) {
        // a pak was put in
        Pfs2xCheck(err, Controller::GetPFSERR(0));
        ContPak_CloseAllBoxes();
        if (err == PFS_ERR_NEW_PACK || err == 0) {
            run_cont_err_func(PFS_ERR_NEW_PACK);
        } else {
            run_cont_err_func(err);
        }
    } else if (init_controller_flag == CONT_CARD_PULL && (before == CONT_CARD_ON || before != init_controller_flag)) {
        // the pak was pulled out
        ContPak_CloseAllBoxes();
        contCheckSwitch = 2;
    }
}

// Run the open message boxes for one frame.
Gfx* appState3_TickWidgets(Gfx* g) {
    u8 delta = 0;
    ControllerFull* input = NULL;
    ContPak_WatchController();
    while (Controller::GetInput((controller_aidyn**)&input, 0)) {
        BaseWidget* w = WHANDLE->Control(input);
        delta++;
        if (w && freeWidgetFunc) freeWidgetFunc(w);
    }
    DeltaCap(delta);
    gGlobals.delta = (float)delta;
    return tick_and_render_widgets(g);
}

// Show the message box for a Controller Pak error.
void run_cont_err_func(u8 err) {
    contCheckSwitch = 2;
    ContPakErrFunc errorBoxes[] = {
        NULL,                       // 0: no error
        pfs_err_Nopak,              // PFS_ERR_NOPACK
        pfs_err_new_pak,            // PFS_ERR_NEW_PACK
        psf_err_inconsistent,       // PFS_ERR_INCONSISTENT
        psf_err_contrfail,          // PFS_ERR_CONTRFAIL
        psf_err_contrfail,          // PFS_ERR_INVALID
        psf_err_contrfail,          // PFS_ERR_BAD_DATA
        pfs_err_data_full,          // PFS_DATA_FULL
        pfs_err_data_full,          // PFS_DIR_FULL
        psf_err_contrfail,          // PFS_ERR_EXIST
        pfs_err_id_fatal,           // PFS_ERR_ID_FATAL
        pfs_err_err_device,         // PFS_ERR_DEVICE
        psf_err_contrfail,          // 12
        psf_err_contrfail,          // 13
    };
    STACK_PAD(errorBoxes);
    if (err) {
        if (err >= 14) {
            psf_err_contrfail(err);
        } else {
            errorBoxes[err](err);
        }
    }
}

// Button: continue without saving.
BaseWidget* continue_without_saving_(BaseWidget* w0, BaseWidget* w1) {
    clear_controller_romstring();
    return NULL;
}

// Button: open the Controller Pak menu.
BaseWidget* ContPak_MenuButton(BaseWidget* w0, BaseWidget* w1) {
    contCheckSwitch = 0;
    open_mempak_menu(GameStateA_Pause, GameStateA_Combat, 57, 23, 0);
    init_controller_data = 2;
    contCheckSwitch = 5;
    return NULL;
}

// B button of the "repairing" box: take away its A button.
BaseWidget* ContPak_RepairBButton(BaseWidget* w0, BaseWidget* w1) {
    w1->AButtonFunc = NULL;
    return NULL;
}

// Button that does nothing (closes the box).
BaseWidget* ContPak_CloseButton(BaseWidget* w0, BaseWidget* w1) {
    return NULL;
}

// Repair the pak, then show whether it worked. (The error is in varU16.)
BaseWidget* ContPak_Repair(BaseWidget* w0, BaseWidget* w1) {
    if (Controller::RepairPak(0) || Controller::GetPFSERR(0)) {
        ContPak_ShowRepairFailedBox((u8)w1->varU16);
    } else {
        contpakwidget_repairOk((u8)w1->varU16);
    }
    return NULL;
}

// Returns 0.
u32 ContPak_Zero() {
    return 0;
}

// Button "repair": wait a second (60 frames), then repair.
BaseWidget* ContPak_RetryRepairButton(BaseWidget* w0, BaseWidget* w1) {
    WidgetTimed* w = new WidgetTimed(60, ContPak_Repair);
    w->BButtonFunc = ContPak_RepairBButton;
    w->varU16 = w1->varU16;
    WHANDLE->AddWidget(w);
    return NULL;
}

// Error box: a new (different) Controller Pak was inserted.
void pfs_err_new_pak(u8 err) {
    u8 err2;
    Pfs2xCheck(err2, Controller::GetPFSERR(0));
    if (err2) {
        run_cont_err_func(err2);
    } else {
        WidgetChoiceDia* box = ContPak_OpenMessageBox(1, controller_romstring[10]);
        BaseWidget* button = ContPakTextWidget(controller_romstring[11], ContPak_CloseButton, 0x80);
        box->AppendScrollMenu(button);
        button->varU16 = err;
        box->Update();
        box->varU16 = err;
    }
}

// Error box: no Controller Pak.
void pfs_err_Nopak(u8 err) {
    WidgetChoiceDia* box = ContPak_OpenMessageBox(1, controller_romstring[6]);
    BaseWidget* button = ContPakTextWidget(controller_romstring[7], continue_without_saving_, 0x80);
    box->AppendScrollMenu(button);
    button->varU16 = err;
    box->Update();
    box->varU16 = err;
    box->SetHighlight(1);
}

// Error box: the Controller Pak can't be read.
void psf_err_contrfail(u8 err) {
    WidgetChoiceDia* box = ContPak_OpenMessageBox(2, controller_romstring[3]);
    BaseWidget* button = ContPakTextWidget(controller_romstring[0], continue_without_saving_, 0x80);
    box->AppendScrollMenu(button);
    button->varU16 = err;
    button = ContPakTextWidget(controller_romstring[4], ContPak_CloseButton, 0x80);
    box->AppendScrollMenu(button);
    button->varU16 = err;
    box->Update();
    box->varU16 = err;
}

// Error box: the device in the controller isn't a Controller Pak.
void pfs_err_err_device(u8 err) {
    WidgetChoiceDia* box = ContPak_OpenMessageBox(1, controller_romstring[19]);
    BaseWidget* button = ContPakTextWidget(controller_romstring[7], continue_without_saving_, 0x80);
    box->AppendScrollMenu(button);
    button->varU16 = err;
    box->Update();
    box->varU16 = err;
    box->SetHighlight(1);
}

// Error: the pak's ID area is damaged.
void pfs_err_id_fatal(u8 err) {
    if (Controller::GetStatus2(0)) {
        psf_err_inconsistent(err);
    } else {
        psf_err_id_damaged(err);
    }
}

// Error box with the buttons "retry", "Controller Pak menu" and "continue
// without saving".
void ContPak_ShowRetryBox(char* text, u8 err) {
    WidgetChoiceDia* box = ContPak_OpenMessageBox(3, text);
    BaseWidget* button = ContPakTextWidget(controller_romstring[4], ContPak_CloseButton, 0x80);
    box->AppendScrollMenu(button);
    button->varU16 = err;
    button = ContPakTextWidget(controller_romstring[9], ContPak_MenuButton, 0x80);
    box->AppendScrollMenu(button);
    button->varU16 = err;
    button = ContPakTextWidget(controller_romstring[0], continue_without_saving_, 0x80);
    box->AppendScrollMenu(button);
    button->varU16 = err;
    box->Update();
    box->varU16 = err;
}

// Error box: the pak is full.
void pfs_err_data_full(u8 err) {
    ContPak_ShowRetryBox(controller_romstring[1], err);
}

// Error box: not enough free space for a save file.
void not_enough_freespace(u8 err) {
    ContPak_ShowRetryBox(controller_romstring[2], err);
}

// Error box with the buttons "repair" and "continue without saving".
void ContPak_ShowRepairBox(char* text, u8 err) {
    WidgetChoiceDia* box = ContPak_OpenMessageBox(2, text);
    BaseWidget* button = ContPakTextWidget(controller_romstring[15], ContPak_Repair, 0x80);
    box->AppendScrollMenu(button);
    button->varU16 = err;
    button = ContPakTextWidget(controller_romstring[0], continue_without_saving_, 0x80);
    box->AppendScrollMenu(button);
    button->varU16 = err;
    box->Update();
    box->varU16 = err;
}

// Error box: the pak is damaged (ID area).
void psf_err_id_damaged(u8 err) {
    ContPak_ShowRepairBox(controller_romstring[13], err);
}

// Error box: the pak's data is inconsistent.
void psf_err_inconsistent(u8 err) {
    ContPak_ShowRepairBox(controller_romstring[12], err);
}

// Message box: the repair worked.
void contpakwidget_repairOk(u8 err) {
    WidgetChoiceDia* box = ContPak_OpenMessageBox(1, controller_romstring[16]);
    BaseWidget* button = ContPakTextWidget(controller_romstring[11], ContPak_CloseButton, 0x80);
    box->AppendScrollMenu(button);
    button->varU16 = err;
    box->Update();
    box->varU16 = err;
}

// Message box: the repair failed (buttons "retry" and "continue without saving").
void ContPak_ShowRepairFailedBox(u8 err) {
    WidgetChoiceDia* box = ContPak_OpenMessageBox(2, controller_romstring[17]);
    BaseWidget* button = ContPakTextWidget(controller_romstring[4], ContPak_RetryRepairButton, 0x80);
    box->AppendScrollMenu(button);
    button->varU16 = err;
    button = ContPakTextWidget(controller_romstring[0], continue_without_saving_, 0x80);
    box->AppendScrollMenu(button);
    button->varU16 = err;
    box->Update();
    box->varU16 = err;
}

// Game state 4: draw the sky and the open widgets.
int appState_4(Gfx** gfx) {
    Gfx* g = Sky::RenderSky(*gfx, 1);
    g = Graphics::StartDisplay(g, FULL_SCREENSPACE);
    g = ContPak_DrawNothing(g);
    RSPFUNC6(g);
    WHANDLE->Tick(1);
    *gfx = WHANDLE->Render(g, FULL_SCREENSPACE);
    return 4;
}

// Return true if controller 1 is plugged in; else show a warning.
bool check_for_controller() {
    if (Controller::CheckStatus(0)) return true;
    no_controller_warning();
    return false;
}

// Does nothing.
Gfx* ContPak_DrawNothing(Gfx* g) {
    return g;
}

// Show the "no controller" picture in the middle of the screen.
u8 no_controller_warning() {
    WidgetBorg8* w = WidgetB8(BORG8_WarningNoController);
    s16 x = SCREEN_CENTERW - (w->GetWidth() >> 1);
    s16 y = (SCREEN_HEIGHT / 2) - (w->GetHeight() >> 1);
    w->SetCoords(x, y);
    return WHANDLE->AddWidget(w);
}
