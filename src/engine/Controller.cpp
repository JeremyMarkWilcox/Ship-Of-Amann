// =============================================================================
// Engine: controllers and the Controller Pak
//
// A controller thread reads all controller ports once per frame (with a
// second read every 5th frame on PAL consoles) and keeps the last 128 inputs
// of each port in a ring buffer. For each input it also works out:
//   - the analog stick as -1..1, with a dead zone around the centre
//   - the stick as 4 extra "buttons" (ANA_UP/DOWN/LEFT/RIGHT)
//   - which buttons were newly pressed, and how long each one is held
// The game takes inputs out of the buffer with GetInput.
//
// The rest are small wrappers around the N64 library for the Controller Pak
// (save files), the Rumble Pak and the Transfer Pak. Each one takes the
// controller lock (contMesgQ) first, so only one thread talks to the
// controllers at a time.
//
// Used by: every menu and game state (input), the save menus (Controller Pak).
//
// ROM: 0x91EA0-0x938A0 (Rev 1; splat name controller)
// BUILD: controller 91ea0
// =============================================================================
// All 28 functions match.

#include "include_rom.h"
#include "engine/Controller.h"
#include "engine/heapN64.h"
#include "lib/stringN64.h"
#include "port/controls_help.h"
#include "port/threads.h"   // PORT: the controller thread as a step (A4 M1)
#include "port/pad.h"       // PORT (stage I): the camera stick and the extra buttons
#include "port/tools.h"     // PORT (stage T): the skip tool
#include "port/script.h"    // PORT: scripted input (A4 M8)
#include "port/dialog_skip.h"   // PORT (L9): the conversation skip
#include "port/autosave.h"      // PORT (O2): the autosave
#include "port/record_steps.h"  // PORT (M20, from Eternal Chaos): story steps recorded by playing
#include "port/guide.h"         // PORT (V1): the quest guide
#include "port/report.h"        // PORT (U59): F11's note box

#define FILENAME "./src/controller.cpp"
#define INPUT_LOG_SIZE 128     // inputs kept per port (a ring buffer)
#define STICK_RANGE 80.0f      // the stick reaches about +-80
#define STICK_AS_BUTTON 0.7f   // stick further than this counts as a direction "button"
#define PFS_CHARSET_SIZE 0x42

// The game's compiler gave every local array or struct a 64-byte stack slot.
// GCC 2.95.2 doesn't, so each one is followed by padding up to 64 bytes.
// PORT: a matching aid (reserved the rest of the 64-byte stack slot the game's compiler gave a
// local); a no-op on PC, like STACK_PAD. (With 8-byte pointers the size went negative.)
#define SLOT_PAD(var)

// This file's data (still in the data block, not split yet).
u8 pfs_charset[68];   // Controller Pak character set (code -> ASCII)  // PORT: was extern (N64 data block). initial values from ROM 0xE4E60, filled at start-up (port/data_image.h) (size from the N64 layout)
u32 button_mirror[MAXCONTROLLERS];   // last frame's buttons, per port  // PORT: was extern (N64 data block). zero in the ROM too (0xE4EA4)
u16 D_up_hold[MAXCONTROLLERS];   // how many reads each button has been held  // PORT: was extern (N64 data block). zero in the ROM too (0xE4EB4)
u16 D_down_hold[MAXCONTROLLERS];  // PORT: was extern (N64 data block). zero in the ROM too (0xE4EBC)
u16 D_left_hold[MAXCONTROLLERS];  // PORT: was extern (N64 data block). zero in the ROM too (0xE4EC4)
u16 D_right_hold[MAXCONTROLLERS];  // PORT: was extern (N64 data block). zero in the ROM too (0xE4ECC)
u16 Up_hold[MAXCONTROLLERS];  // PORT: was extern (N64 data block). zero in the ROM too (0xE4ED4)
u16 down_hold[MAXCONTROLLERS];  // PORT: was extern (N64 data block). zero in the ROM too (0xE4EDC)
u16 left_hold[MAXCONTROLLERS];  // PORT: was extern (N64 data block). zero in the ROM too (0xE4EE4)
u16 right_hold[MAXCONTROLLERS];  // PORT: was extern (N64 data block). zero in the ROM too (0xE4EEC)
u16 c_up_hold[MAXCONTROLLERS];  // PORT: was extern (N64 data block). zero in the ROM too (0xE4EF4)
u16 C_down_hold[MAXCONTROLLERS];  // PORT: was extern (N64 data block). zero in the ROM too (0xE4EFC)
u16 c_left_hold[MAXCONTROLLERS];  // PORT: was extern (N64 data block). zero in the ROM too (0xE4F04)
u16 c_right_hold[MAXCONTROLLERS];  // PORT: was extern (N64 data block). zero in the ROM too (0xE4F0C)
u16 Start_hold[MAXCONTROLLERS];  // PORT: was extern (N64 data block). zero in the ROM too (0xE4F14)
u16 button_A_hold[MAXCONTROLLERS];  // PORT: was extern (N64 data block). zero in the ROM too (0xE4F1C)
u16 button_B_hold[MAXCONTROLLERS];  // PORT: was extern (N64 data block). zero in the ROM too (0xE4F24)
u16 Z_hold[MAXCONTROLLERS];  // PORT: was extern (N64 data block). zero in the ROM too (0xE4F2C)
u16 L_hold[MAXCONTROLLERS];  // PORT: was extern (N64 data block). zero in the ROM too (0xE4F34)
u16 R_hold[MAXCONTROLLERS];  // PORT: was extern (N64 data block). zero in the ROM too (0xE4F3C)
ContManageStruct gContManager;  // PORT: was extern (N64 data block). zero in the ROM too (0xE4F48)

// Count how long a button is held: +1 per read while held, 0 when let go.
#define HOLD_TIME(bit, counter, field)                    \
    if (buttons & (bit)) counter[port]++;                 \
    else counter[port] = 0;                               \
    entry->field = counter[port]

// Start the controller thread (scheduler <sched>, <ports> controller ports).
void Controller::Init(OSSched *sched, u8 ports, u8 pri, u8 id) {
    gContManager.ossched = sched;
    gContManager.ports = ports;
    ALLOCS(gContManager.thread_stack, ContThreadStack, 200);
    osCreateThread(&gContManager.Thread, id, proc, NULL,
                   (void *)((uintptr_t)gContManager.thread_stack + ContThreadStack), pri);   // PORT: uintptr_t (was a 32-bit cast of a pointer)
    osStartThread(&gContManager.Thread);
}

static bool ControllerProc_Step();   // PORT: one pass of Controller::proc's loop (include/port/threads.h)

// The controller thread: read the controllers on every retrace.
// PORT: on PC this is the part before the loop; the loop is ControllerProc_Step, run by the scheduler (A4 M1).
void Controller::proc(void *arg) {
    InitBuffer();
    Port_SetThreadStep(ControllerProc_Step);
}

// PORT: one pass of Controller::proc's loop: handle one message, or return false if there is none.
static bool ControllerProc_Step() {
    s16 *msg;
    OSMesg rawMsg;   // PORT: received here, then msg = its .ptr
    {   // (the loop's body, as it was)
        if (osRecvMesg(&gContManager.mesgClient, &rawMsg, OS_MESG_NOBLOCK) == -1) return false;   // PORT: OSMesg through .ptr (libultraship's OSMesg is a union); waiting
        msg = (s16 *)rawMsg.ptr;
        if (*msg != OS_SC_RETRACE_MSG) return true;   // PORT: was continue
        Controller::ReadInput();
        gContManager.Timer++;
        if (osTvType == OS_TV_PAL) {
            // PAL runs at 50 Hz: read twice every 5th frame to keep 60 reads a second
            gContManager.Timer %= 5;
            if (gContManager.Timer == 0) Controller::ReadInput();
        }
        else gContManager.Timer %= 6;
    }
    return true;
}

// Set up the message queues, the input buffers and the controllers.
void Controller::InitBuffer() {
    OSContStatus status[MAXCONTROLLERS];
    SLOT_PAD(status);
    u8 pattern;
    ALLOCS(gContManager.osmesgPointer, 8 * sizeof(OSMesg), 258);
    osCreateMesgQueue(&gContManager.mesgClient, gContManager.osmesgPointer, 8);
    osCreateMesgQueue(&gContManager.SIMesgQ, &gContManager.mesg0, 1);
    osSetEventMesg(OS_EVENT_SI, &gContManager.SIMesgQ, MesgInt(1));   // PORT: OSMesg through .ptr (libultraship's OSMesg is a union)
    osCreateMesgQueue(&gContManager.contMesgQ, &gContManager.mesg1, 1);
    ALLOCS(gContManager.BufferPointer, gContManager.ports * sizeof(controllerBuffer), 267);
    for (u8 i = 0; i < gContManager.ports; i++) {
        ControllerFull *log;
        ALLOCS(log, INPUT_LOG_SIZE * sizeof(ControllerFull), 273);
        gContManager.BufferPointer[i].inputlog = log;
        gContManager.BufferPointer[i].hori = 0.1f;   // dead zone of the stick
        gContManager.BufferPointer[i].vert = 0.1f;
        gContManager.BufferPointer[i].latest = 0;
        gContManager.BufferPointer[i].next = INPUT_LOG_SIZE - 1;
        gContManager.BufferPointer[i].ContGet = 0;
        gContManager.BufferPointer[i].ContRead = false;
    }
    osSendMesg(&gContManager.contMesgQ, MesgPtr(NULL), OS_MESG_BLOCK);   // PORT: OSMesg through .ptr (libultraship's OSMesg is a union)
    osContSetCh(gContManager.ports);
    osContInit(&gContManager.SIMesgQ, &pattern, status);
    osRecvMesg(&gContManager.contMesgQ, NULL, OS_MESG_BLOCK);
    osScAddClient(gContManager.ossched, &gContManager.client, &gContManager.mesgClient);
    gContManager.Timer = 0;
}

// Read all controller ports and add one input to each port's buffer.
void Controller::ReadInput() {
    OSContPad pads[MAXCONTROLLERS];
    SLOT_PAD(pads);
    u32 buttons;
    float stickX, stickY;

    osSendMesg(&gContManager.contMesgQ, MesgPtr(NULL), OS_MESG_BLOCK);   // PORT: OSMesg through .ptr (libultraship's OSMesg is a union)
    osContStartReadData(&gContManager.SIMesgQ);
    osRecvMesg(&gContManager.SIMesgQ, NULL, OS_MESG_BLOCK);
    osContGetReadData(pads);
    Port_ScriptPads(pads);   // PORT: a scripted run replaces port 1's pad (port/script.h; A4 M8)
    pads[0].button |= Port_PadMouseButtons();   // PORT (layout 3): the right mouse button is C-down
    // PORT (S11): the controls pop-up open: B closes it, and the game gets nothing
    Port_ControlsPad(&pads[0].button, &pads[0].stick_x, &pads[0].stick_y, &pads[0].right_stick_x, &pads[0].right_stick_y);
    if (Port_ReportNoteBoxOpen()) {   // PORT (U59): F11's "what happened?" box is open: the game gets nothing
        pads[0].button = 0;
        pads[0].stick_x = pads[0].stick_y = 0;
        pads[0].right_stick_x = pads[0].right_stick_y = 0;
    }
    Port_ToolsSkipPad(&pads[0].button);   // PORT (stage T2): the skip tool's presses
    Port_ToolsBattleTick(&pads[0].button);   // PORT (stage T3): win / lose the battle
    Port_ToolsBattleStick(&pads[0].stick_x, &pads[0].stick_y);   // PORT (the spell tour): `walk` in a battle
    Port_DialogSkipPad(&pads[0].button);     // PORT (L9): hold Start 3 s to skip a conversation to its next question
    Port_ToolsSaveTick();                    // PORT (stage T5): quick save / load
    Port_RecordStepsTick();                  // PORT (M20): a story step being recorded (port/record_steps.h)
    Port_AutosaveTick(pads[0].button);       // PORT (O2): the autosave (a battle, a door, ten minutes)
    Port_GuideTick(pads[0].button);          // PORT (V1): the quest guide's line (a new step, D-pad Up)
    Port_ToolsWarpTick();                    // PORT (stage T4): the warp
    Port_ToolsEncounterTick();               // PORT (stage T7): an encounter
    // PORT (stage I): the camera stick and the extra buttons of port 1 (port/pad.h); the game sees only the N64's bits
    // (P1) and the C buttons the right stick presses where it is the C buttons (menus; in battle with R3 held)
    pads[0].button |= Port_PadRead(pads[0].right_stick_x / STICK_RANGE, pads[0].right_stick_y / STICK_RANGE, pads[0].button);
    pads[0].button &= 0xFFFF & ~PORT_BTN_SPRINT & ~PORT_BTN_RSTICK;
    for (u8 port = 0; port < gContManager.ports; port++) {
        controllerBuffer *buffer = &gContManager.BufferPointer[port];
        if (buffer->ContGet < INPUT_LOG_SIZE) {   // the buffer isn't full
            buffer->next++;
            buffer->next %= INPUT_LOG_SIZE;
            ControllerFull *entry = &buffer->inputlog[buffer->next];
            if (!(pads[port].err_no & CONT_NO_RESPONSE_ERROR)) {   // PORT: libultraship's name (was errno, a C library macro)
                buttons = pads[port].button;
                stickX = pads[port].stick_x / STICK_RANGE;
                stickY = pads[port].stick_y / STICK_RANGE;
                buffer->ContRead = true;
            }
            else {   // nothing plugged in
                stickY = 0.0f;
                buttons = 0;
                buffer->ContRead = false;
                stickX = 0.0f;
            }

            // stick -1..1, and 0 inside the dead zone
            if (stickX > 1.0f) entry->contAidyn.joy_x = 1.0f;
            else if (stickX < -1.0f) entry->contAidyn.joy_x = -1.0f;
            else if (stickX > buffer->hori) entry->contAidyn.joy_x = stickX;
            else if (stickX < -buffer->hori) entry->contAidyn.joy_x = stickX;
            else entry->contAidyn.joy_x = 0.0f;
            if (stickY > 1.0f) entry->contAidyn.joy_y = 1.0f;
            else if (stickY < -1.0f) entry->contAidyn.joy_y = -1.0f;
            else if (stickY > buffer->vert) entry->contAidyn.joy_y = stickY;
            else if (stickY < -buffer->vert) entry->contAidyn.joy_y = stickY;
            else entry->contAidyn.joy_y = 0.0f;

            if (stickX >= STICK_AS_BUTTON) buttons |= ANA_RIGHT;
            else if (stickX <= -STICK_AS_BUTTON) buttons |= ANA_LEFT;
            if (stickY >= STICK_AS_BUTTON) buttons |= ANA_UP;
            else if (stickY <= -STICK_AS_BUTTON) buttons |= ANA_DOWN;

            u32 previous = button_mirror[port];
            entry->contAidyn.held = buttons;
            entry->contAidyn.pressed = (buttons & previous) ^ buttons;   // new this read
            HOLD_TIME(START_BUTTON, Start_hold, holdTime_Start);
            HOLD_TIME(A_BUTTON, button_A_hold, holdTime_AButton);
            HOLD_TIME(B_BUTTON, button_B_hold, holdTime_BButton);
            HOLD_TIME(C_UP, c_up_hold, holdTime_CUp);
            HOLD_TIME(C_DOWN, C_down_hold, holdTime_CDown);
            HOLD_TIME(C_LEFT, c_left_hold, holdTime_CLeft);
            HOLD_TIME(C_RIGHT, c_right_hold, holdTime_CRight);
            HOLD_TIME(D_UP, D_up_hold, holdTime_DUp);
            HOLD_TIME(D_DOWN, D_down_hold, holdTime_DDown);
            HOLD_TIME(D_LEFT, D_left_hold, holdTime_DLeft);
            HOLD_TIME(D_RIGHT, D_right_hold, holdTime_Dright);
            HOLD_TIME(ANA_UP, Up_hold, holdTime_AUp);
            HOLD_TIME(ANA_DOWN, down_hold, holdTime_ADown);
            HOLD_TIME(ANA_LEFT, left_hold, holdTime_ALeft);
            HOLD_TIME(ANA_RIGHT, right_hold, holdTime_ARight);
            HOLD_TIME(Z_BUTTON, Z_hold, holdTime_ZButton);
            HOLD_TIME(L_BUTTON, L_hold, holdTime_LButton);
            HOLD_TIME(R_BUTTON, R_hold, holdTime_RButton);

            buffer->ContGet++;
            button_mirror[port] = buttons;
        }
    }
    osRecvMesg(&gContManager.contMesgQ, NULL, OS_MESG_BLOCK);
}

// Is a controller plugged into <port>?
u8 Controller::GetQuerey(u8 port) {
    OSContStatus status[MAXCONTROLLERS];
    SLOT_PAD(status);
    osSendMesg(&gContManager.contMesgQ, MesgPtr(NULL), OS_MESG_BLOCK);   // PORT: OSMesg through .ptr (libultraship's OSMesg is a union)
    osContStartQuery(&gContManager.SIMesgQ);
    osRecvMesg(&gContManager.SIMesgQ, NULL, OS_MESG_BLOCK);
    osContGetQuery(status);
    u8 plugged = true;
    if (status[port].err_no & CONT_NO_RESPONSE_ERROR) plugged = false;   // PORT: libultraship's name (was errno, a C library macro)
    osRecvMesg(&gContManager.contMesgQ, NULL, OS_MESG_BLOCK);
    return plugged;
}

// Is a normal controller in <port> and working?
u8 Controller::CheckStatus(u8 port) {
    OSContStatus status[MAXCONTROLLERS];
    SLOT_PAD(status);
    osSendMesg(&gContManager.contMesgQ, MesgPtr(NULL), OS_MESG_BLOCK);   // PORT: OSMesg through .ptr (libultraship's OSMesg is a union)
    osContStartQuery(&gContManager.SIMesgQ);
    osRecvMesg(&gContManager.SIMesgQ, NULL, OS_MESG_BLOCK);
    osContGetQuery(status);
    u8 err = status[port].err_no;   // PORT: libultraship's name (was errno, a C library macro)
    u8 ok = true;
    if (err & CONT_NO_RESPONSE_ERROR) ok = false;
    if (err & CONT_OVERRUN_ERROR) ok = false;
    if ((status[port].type & CONT_TYPE_MASK) != CONT_TYPE_NORMAL) ok = false;
    osRecvMesg(&gContManager.contMesgQ, NULL, OS_MESG_BLOCK);
    return ok;
}

// Unused: did the last read of <port> get an answer?
u8 Controller::GetContRead(u8 port) {
    osSendMesg(&gContManager.contMesgQ, MesgPtr(NULL), OS_MESG_BLOCK);   // PORT: OSMesg through .ptr (libultraship's OSMesg is a union)
    u8 read = gContManager.BufferPointer[port].ContRead;
    osRecvMesg(&gContManager.contMesgQ, NULL, OS_MESG_BLOCK);
    return read;
}

// Start using the Controller Pak in <port> (returns a PFS error code).
u8 Controller::InitPak(u8 port) {
    osSendMesg(&gContManager.contMesgQ, MesgPtr(NULL), OS_MESG_BLOCK);   // PORT: OSMesg through .ptr (libultraship's OSMesg is a union)
    s32 err = osPfsInitPak(&gContManager.SIMesgQ, &gContManager.BufferPointer[port].pfs, port);
    osRecvMesg(&gContManager.contMesgQ, NULL, OS_MESG_BLOCK);
    return err;
}

// Start using the Rumble Pak in <port>.
u8 Controller::InitRumble(u8 port) {
    osSendMesg(&gContManager.contMesgQ, MesgPtr(NULL), OS_MESG_BLOCK);   // PORT: OSMesg through .ptr (libultraship's OSMesg is a union)
    s32 err = osMotorInit(&gContManager.SIMesgQ, &gContManager.BufferPointer[port].pfs, port);
    osRecvMesg(&gContManager.contMesgQ, NULL, OS_MESG_BLOCK);
    return err;
}

// Start using the Transfer Pak in <port>.
u8 Controller::InitGBPak(u8 port) {
    osSendMesg(&gContManager.contMesgQ, MesgPtr(NULL), OS_MESG_BLOCK);   // PORT: OSMesg through .ptr (libultraship's OSMesg is a union)
    s32 err = osGbpakInit(&gContManager.SIMesgQ, &gContManager.BufferPointer[port].pfs, port);
    osRecvMesg(&gContManager.contMesgQ, NULL, OS_MESG_BLOCK);
    return err;
}

// What is plugged into the controller in <port>? A Controller Pak (its PFS
// error code), nothing (PFS_ERR_DEVICE), or a Rumble/Transfer Pak
// (PFS_ERR_ID_FATAL: not a Controller Pak).
u8 Controller::GetPFSERR(u8 port) {
    s32 err = InitPak(port);
    if (err != PFS_ERR_DEVICE) return err;
    // no Controller Pak: is it a Rumble Pak or a Transfer Pak?
    if (InitRumble(port) != 0 && InitGBPak(port) != 0) {
        InitPak(port);
        return PFS_ERR_ID_FATAL;
    }
    InitPak(port);
    return PFS_ERR_DEVICE;
}

// Repair the Controller Pak's ID area.
u8 Controller::RepairPak(u8 port) {
    osSendMesg(&gContManager.contMesgQ, MesgPtr(NULL), OS_MESG_BLOCK);   // PORT: OSMesg through .ptr (libultraship's OSMesg is a union)
    s32 err = osPfsRepairId(&gContManager.BufferPointer[port].pfs);
    osRecvMesg(&gContManager.contMesgQ, NULL, OS_MESG_BLOCK);
    return err;
}

// Unused: free space on the Controller Pak, in bytes (16-bit).
u8 Controller::GetPakFreeBlocks16(u16 *bytes, u8 port) {
    s32 bytesFree;
    osSendMesg(&gContManager.contMesgQ, MesgPtr(NULL), OS_MESG_BLOCK);   // PORT: OSMesg through .ptr (libultraship's OSMesg is a union)
    s32 err = osPfsFreeBlocks(&gContManager.BufferPointer[port].pfs, &bytesFree);
    if (err == 0) *bytes = bytesFree > 0xFFFF ? 0xFFFF : (u16)bytesFree;   // PORT (N10): a four-bank pak has more (nobody calls this)
    else *bytes = 0;
    osRecvMesg(&gContManager.contMesgQ, NULL, OS_MESG_BLOCK);
    return err;
}

// Free space on the Controller Pak, in pages (256 bytes).
u8 Controller::GetPakFreeBlocks8(u8 *pages, u8 port) {
    s32 bytesFree;
    osSendMesg(&gContManager.contMesgQ, MesgPtr(NULL), OS_MESG_BLOCK);   // PORT: OSMesg through .ptr (libultraship's OSMesg is a union)
    s32 err = osPfsFreeBlocks(&gContManager.BufferPointer[port].pfs, &bytesFree);
    // PORT (N10, Q20): the four-bank pak has up to 492 free pages; the game's counters are bytes and only ask
    // "at least 28?" (the pak manager prints the real number through Port_ContPakFreePages)
    if (err == 0) *pages = (bytesFree >> 8) > 255 ? 255 : (u8)(bytesFree >> 8);
    else *pages = 0;
    osRecvMesg(&gContManager.contMesgQ, NULL, OS_MESG_BLOCK);
    return err;
}

// Make a new save file on the Controller Pak; its number goes in *fileno.
u8 Controller::NewPakSave(u8 *fileno, const char* filename, char *filecode, u16 compCode, u32 GameCode,
                          u16 EXTName, u8 port) {
    u8 name[16];
    SLOT_PAD(name);
    u8 code[4];
    SLOT_PAD(code);
    s32 file;
    osSendMesg(&gContManager.contMesgQ, MesgPtr(NULL), OS_MESG_BLOCK);   // PORT: OSMesg through .ptr (libultraship's OSMesg is a union)
    controllerBuffer *buffer = &gContManager.BufferPointer[port];
    EncodeString(name, filename, 16);
    EncodeString(code, filecode, 4);
    s32 err = osPfsAllocateFile(&buffer->pfs, compCode, GameCode, name, code, EXTName, &file);
    if (err == 0) *fileno = file;
    else *fileno = 0;
    osRecvMesg(&gContManager.contMesgQ, NULL, OS_MESG_BLOCK);
    return err;
}

// Find a save file on the Controller Pak; its number goes in *fileno.
u8 Controller::GetPakSave(u8 *fileno, char *filename, char *filecode, u16 compCode, u32 GameCode,
                          u8 port) {
    u8 name[16];
    SLOT_PAD(name);
    u8 code[4];
    SLOT_PAD(code);
    s32 file;
    osSendMesg(&gContManager.contMesgQ, MesgPtr(NULL), OS_MESG_BLOCK);   // PORT: OSMesg through .ptr (libultraship's OSMesg is a union)
    controllerBuffer *buffer = &gContManager.BufferPointer[port];
    EncodeString(name, filename, 16);
    EncodeString(code, filecode, 4);
    s32 err = osPfsFindFile(&buffer->pfs, compCode, GameCode, name, code, &file);
    if (err == 0) *fileno = file;
    else *fileno = 0;
    osRecvMesg(&gContManager.contMesgQ, NULL, OS_MESG_BLOCK);
    return err;
}

// Read the name, codes and size of save file <fileno> into *info.
u8 Controller::GetPakSaveState(fileState_aidyn *info, u8 fileno, u8 port) {
    OSPfsState state;
    SLOT_PAD(state);
    osSendMesg(&gContManager.contMesgQ, MesgPtr(NULL), OS_MESG_BLOCK);   // PORT: OSMesg through .ptr (libultraship's OSMesg is a union)
    s32 err = osPfsFileState(&gContManager.BufferPointer[port].pfs, fileno, &state);
    if (err == 0) {
        DecodeString(info->game_name, (u8 *)state.game_name, 16);
        DecodeString(info->ext_name, (u8 *)state.ext_name, 4);
        info->ext_name[1] = 0;
        info->comp_code = state.company_code;
        info->game_code = state.game_code;
        info->filesize = state.file_size;
    }
    else CLEAR(info);
    osRecvMesg(&gContManager.contMesgQ, NULL, OS_MESG_BLOCK);
    return err;
}

// Write <size> bytes from <buff> into save file <fileno> at <offset>.
u8 Controller::WritePakSave(u8 *buff, u8 fileno, u16 offset, u16 size, u8 port) {
    osSendMesg(&gContManager.contMesgQ, MesgPtr(NULL), OS_MESG_BLOCK);   // PORT: OSMesg through .ptr (libultraship's OSMesg is a union)
    s32 err = osPfsReadWriteFile(&gContManager.BufferPointer[port].pfs, fileno, PFS_WRITE, offset, size, buff);
    osRecvMesg(&gContManager.contMesgQ, NULL, OS_MESG_BLOCK);
    return err;
}

// Read <size> bytes of save file <fileno> at <offset> into <buff>.
u8 Controller::ReadPakSave(u8 *buff, u8 fileno, u16 offset, u16 size, u8 port) {
    osSendMesg(&gContManager.contMesgQ, MesgPtr(NULL), OS_MESG_BLOCK);   // PORT: OSMesg through .ptr (libultraship's OSMesg is a union)
    s32 err = osPfsReadWriteFile(&gContManager.BufferPointer[port].pfs, fileno, PFS_READ, offset, size, buff);
    osRecvMesg(&gContManager.contMesgQ, NULL, OS_MESG_BLOCK);
    return err;
}

// Delete save file <fileno>.
u8 Controller::ErasePakSave(u8 fileno, u8 port) {
    OSPfsState state;
    SLOT_PAD(state);
    osSendMesg(&gContManager.contMesgQ, MesgPtr(NULL), OS_MESG_BLOCK);   // PORT: OSMesg through .ptr (libultraship's OSMesg is a union)
    OSPfs *pfs = &gContManager.BufferPointer[port].pfs;
    s32 err = osPfsFileState(pfs, fileno, &state);
    if (err == 0)
        err = osPfsDeleteFile(pfs, state.company_code, state.game_code, (u8 *)state.game_name,
                              (u8 *)state.ext_name);
    osRecvMesg(&gContManager.contMesgQ, NULL, OS_MESG_BLOCK);
    return err;
}

// Is something plugged into the controller in <port>?
u32 Controller::GetPakPort(u8 port) {
    u8 plugged = 0;   // one bit per port
    osSendMesg(&gContManager.contMesgQ, MesgPtr(NULL), OS_MESG_BLOCK);   // PORT: OSMesg through .ptr (libultraship's OSMesg is a union)
    s32 err = osPfsIsPlug(&gContManager.SIMesgQ, &plugged);
    osRecvMesg(&gContManager.contMesgQ, NULL, OS_MESG_BLOCK);
    u32 result;
    if (err == 0) result = (plugged >> port) & 1;
    else result = 0;
    return result;
}

// Like CheckStatus; also gives the controller's status byte in *statOut.
u8 Controller::GetStatus(u8 port, u8 *statOut) {
    OSContStatus status[MAXCONTROLLERS];
    SLOT_PAD(status);
    osSendMesg(&gContManager.contMesgQ, MesgPtr(NULL), OS_MESG_BLOCK);   // PORT: OSMesg through .ptr (libultraship's OSMesg is a union)
    osContStartQuery(&gContManager.SIMesgQ);
    osRecvMesg(&gContManager.SIMesgQ, NULL, OS_MESG_BLOCK);
    osContGetQuery(status);
    u8 err = status[port].err_no;   // PORT: libultraship's name (was errno, a C library macro)
    u8 ok = true;
    if (err & CONT_NO_RESPONSE_ERROR) ok = false;
    if (err & CONT_OVERRUN_ERROR) ok = false;
    if ((status[port].type & CONT_TYPE_MASK) != CONT_TYPE_NORMAL) ok = false;
    osRecvMesg(&gContManager.contMesgQ, NULL, OS_MESG_BLOCK);
    if (statOut == NULL) return false;
    *statOut = status[port].status;
    return ok;
}

// Is a working controller with a Controller Pak in <port>?
u8 Controller::GetStatus2(u8 port) {
    OSContStatus status[MAXCONTROLLERS];
    SLOT_PAD(status);
    osSendMesg(&gContManager.contMesgQ, MesgPtr(NULL), OS_MESG_BLOCK);   // PORT: OSMesg through .ptr (libultraship's OSMesg is a union)
    osContStartQuery(&gContManager.SIMesgQ);
    osRecvMesg(&gContManager.SIMesgQ, NULL, OS_MESG_BLOCK);
    osContGetQuery(status);
    u8 err = status[port].err_no;   // PORT: libultraship's name (was errno, a C library macro)
    u8 ok = true;
    if (err & CONT_NO_RESPONSE_ERROR) ok = false;
    if (err & CONT_OVERRUN_ERROR) ok = false;
    if ((status[port].type & CONT_TYPE_MASK) != CONT_TYPE_NORMAL) ok = false;
    OSPfs *pfs = &gContManager.BufferPointer[port].pfs;
    u8 pakOk = false;
    if (pfs->status & 0x4) pakOk = true;  // (the ROM tests status bit 0x4, not PFS_INITIALIZED)
    osRecvMesg(&gContManager.contMesgQ, NULL, OS_MESG_BLOCK);
    if (!ok) return false;
    return pakOk;
}

// Unused: set the stick's dead zone for <port>.
s32 Controller::SetJoystick(float H, float V, u8 port) {
    osSendMesg(&gContManager.contMesgQ, MesgPtr(NULL), OS_MESG_BLOCK);   // PORT: OSMesg through .ptr (libultraship's OSMesg is a union)
    gContManager.BufferPointer[port].hori = H;
    gContManager.BufferPointer[port].vert = V;
    return osRecvMesg(&gContManager.contMesgQ, NULL, OS_MESG_BLOCK);
}

// Take the oldest input of <port> out of the buffer (in *input).
// Returns false if there was none. Loops of "while (GetInput(...)) n++"
// count how many frames passed.
u8 Controller::GetInput(controller_aidyn **input, u8 port) {
    u8 got;
    osSendMesg(&gContManager.contMesgQ, MesgPtr(NULL), OS_MESG_BLOCK);   // PORT: OSMesg through .ptr (libultraship's OSMesg is a union)
    controllerBuffer *buffer = &gContManager.BufferPointer[port];
    if (buffer->ContGet) {
        *input = &buffer->inputlog[buffer->latest].contAidyn;
        buffer->latest++;
        buffer->latest %= INPUT_LOG_SIZE;
        buffer->ContGet--;
        got = true;
    }
    else got = false;
    osRecvMesg(&gContManager.contMesgQ, NULL, OS_MESG_BLOCK);
    return got;
}

// Controller Pak characters -> ASCII ('*' for unknown ones).
void Controller::DecodeString(char *ascii, u8 *pfs, u8 len) {
    for (u32 i = 0; i < len; i++) {
        char c = '*';
        u8 code = pfs[i];
        if (code < PFS_CHARSET_SIZE) c = pfs_charset[code];
        ascii[i] = c;
    }
    ascii[len] = 0;
}

// ASCII -> Controller Pak characters, <len> of them (padded with 0).
void Controller::EncodeString(u8 *pfs, const char* ascii, u8 len) {
    u8 asciiLen = strlen(ascii);
    u8 done = 0;
    for (u8 i = 0; i < len; i++) {
        if (done < asciiLen) {
            u8 found = false;
            u8 code = 0;
            char c = ascii[i];
            do {
                if (pfs_charset[code] == c) {
                    pfs[i] = code;
                    found = true;
                }
                else code++;
            } while (!found && code < PFS_CHARSET_SIZE);
            if (!found) pfs[i] = 0xF;   // not in the character set
            done++;
        }
        else pfs[i] = 0;
    }
}

// How many inputs are waiting in <port>'s buffer (it empties the buffer).
u16 Controller::GetDelay(u8 port) {
    controller_aidyn *input = NULL;
    u16 count = 0;
    while (GetInput(&input, port)) count++;
    return count;
}

// PORT: fills this file's data-block globals at start-up (generated; see port/data_image.h).
#include "port/data/engine_Controller.inc"
