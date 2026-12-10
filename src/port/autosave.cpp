// PORT (stage O, O2): the autosave. See include/port/autosave.h.
#include "port/autosave.h"
#include "port/contpak.h"
#include "port/boot.h"
#include "port/port_log.h"
#include "port/save_order.h"
#include "port/picture.h"   // O3b: the note at the window's right edge when wide
#include "port/shadow_plate.h"   // U69
#include "port/save_picture.h"   // U107 (S5-E2)
#include "globals.h"
#include "dialogue/dialoug.h"   // O4: dialougemode_pointer
#include "engine/Controller.h"
#include "lib/CRC.h"
#include "save/QuestData.h"
#include "save/savefiles.h"
#include "ui/font.h"
#include "world/ZoneEngine.h"
#include "gameclasses/party.h"
#include "gameclasses/PlayerData.h"
#include <chrono>
#include <cstdio>
#include <cstring>

Gfx* DrawRectangle(Gfx* gfx, u16 x, u16 y, u16 x1, u16 y1, u8 red, u8 green, u8 blue, u8 alpha);

namespace {
const char* sPending = nullptr;   // the trigger waiting for the player to be walking
int sSettle = 0;                  // walking reads since the trigger
int sShow = 0;                    // reads the indicator stays up
int sCount = 0;
std::chrono::steady_clock::time_point sLast;   // the last autosave (or the run's start)
bool sLastSet = false;
// The autosave pak's label (page 0's first 32 bytes): [0] 'A' once the ring has been written, [1] the next slot 0..4.
const int kLabelMark = 0, kLabelNext = 1;

bool Walking() {
    // (O4: not during a talk on the map either: it runs in the walking state, and the game never saves mid-talk)
    return Port_GameBooted() && gGlobals.appstate == 1 && gGlobals.gameStateA == GameStateA_1 && PARTY && gPlayer &&
           TerrainPointer && gGlobals.screenFadeMode == ScreenFade_None && !dialougemode_pointer;
}

// Our files on the selected pak: `slots[i]` = the pak index holding ring slot i ("1".."5"), or -1.
void FindSlots(int slots[PORT_AUTOSAVE_RING]) {
    for (int i = 0; i < PORT_AUTOSAVE_RING; i++) slots[i] = -1;
    for (u8 i = 0; i < 16; i++) {
        fileState_aidyn f;
        memset(&f, 0, sizeof f);
        u8 err;
        Pfs2xCheck(err, Controller::GetPakSaveState(&f, i, 0));
        if (err || f.comp_code != THQCompCode || f.game_code != AidynGameCode) continue;
        int d = f.ext_name[0] - '1';
        if (d >= 0 && d < PORT_AUTOSAVE_RING && f.ext_name[1] == 0) slots[d] = i;
    }
}

bool Write(const char* why) {
    int before = Port_ContPakSelected();
    Port_ContPakSelect(PORT_PAK_AUTO);
    bool ok = false;
    do {
        if (!Port_ContPakPresent()) { Port_Log("autosave: no autosave pak"); break; }
        int next = Port_ContPakLabelByte(kLabelMark) == 'A' ? Port_ContPakLabelByte(kLabelNext) % PORT_AUTOSAVE_RING : 0;
        int slots[PORT_AUTOSAVE_RING];
        FindSlots(slots);
        u8 err = 0;
        if (slots[next] >= 0) {   // the ring's oldest: written over
            Port_SavePictureForgetFile((u8)slots[next], nullptr);   // (U107, S5-E2) its picture goes with it
            Pfs2xCheck(err, Controller::ErasePakSave((u8)slots[next], 0));
            if (err) { Port_Log("autosave: erase of slot %d failed (pfs %d)", next + 1, err); break; }
        }
        // the record, as the Save page makes it (the picture: the frame just drawn)
        QuestData::TakeSnapshot();
        CRCTable::Init();
        static SaveDatStruct save;
        QuestData::InitSaveFile(&save);
        QuestData::FreeSnapshot();   // (else the pause menu's own picture would be skipped: TakeSnapshot is once)
        char ext[4] = { (char)('1' + next), 0, 0, 0 };
        u8 file = 0;
        err = Controller::NewPakSave(&file, "AUTOSAVE", ext, THQCompCode, AidynGameCode, sizeof(SaveDatStruct), 0);
        if (err) { Port_Log("autosave: new file for slot %d failed (pfs %d)", next + 1, err); break; }
        static SaveDatStruct n64;
        n64 = save;
        Port_SaveSwapOrder(&n64);
        Pfs2xCheck(err, Controller::WritePakSave((u8*)&n64, file, 0, sizeof(SaveDatStruct), 0));
        if (err) { Port_Log("autosave: write of slot %d failed (pfs %d)", next + 1, err); break; }
        Port_ContPakSetLabelByte(kLabelMark, 'A');
        Port_ContPakSetLabelByte(kLabelNext, (u8)((next + 1) % PORT_AUTOSAVE_RING));
        sCount++;
        Port_Log("autosave: %s: slot %d of %d (%s, play time %d, at (%.1f, %.1f))", why, next + 1, PORT_AUTOSAVE_RING,
                 save.headerDat.name, save.headerDat.time, gPlayer->collision.pos.x, gPlayer->collision.pos.z);
        ok = true;
    } while (false);
    Port_ContPakSelect(before);
    return ok;
}
}   // namespace

void Port_AutosaveRequest(const char* why) {
    sPending = why;
    sSettle = 0;
}

void Port_AutosaveTick(u16 buttons) {
    if (sShow > 0) sShow--;
    if (buttons & 0x1000) sShow = 0;   // Start: the pause menu shows the last frame drawn; the note must not be in it
    if (!Walking()) {
        if (sPending) sSettle = 0;   // (a door's pending save waits for the fade-in; a battle's for the map)
        return;
    }
    auto now = std::chrono::steady_clock::now();
    if (!sLastSet) { sLast = now; sLastSet = true; }
    const char* why = nullptr;
    if (sPending) {
        if (++sSettle < PORT_AUTOSAVE_SETTLE) return;
        why = sPending;
    } else if (std::chrono::duration_cast<std::chrono::minutes>(now - sLast).count() >= PORT_AUTOSAVE_FLOOR_MIN) {
        why = "ten minutes";
    }
    if (!why) return;
    sPending = nullptr;
    sSettle = 0;
    sLast = now;
    if (Write(why)) sShow = 120;   // (two seconds)
}

void Port_AutosaveDue() {
    sLast = std::chrono::steady_clock::now() - std::chrono::minutes(PORT_AUTOSAVE_FLOOR_MIN);
    sLastSet = true;
    Port_Log("autosave: the ten minutes counted as gone (script)");
}

Gfx* Port_AutosaveDraw(Gfx* g) {
    if (sShow <= 0 || !font_pointer) return g;
    // O3: nor on a frame where the map was just left (a shop or a trainer from a conversation, as well as the pause):
    // that frame becomes the next state's background picture (GetSnapshot_), and the note would be frozen into it
    if (gGlobals.playerCharStruct.gameStateB != GameStateB_3) {
        sShow = 0;
        Port_Log("autosave: note hidden (the map left: state %d)", (int)gGlobals.playerCharStruct.gameStateB);
        return g;
    }
    // (a text placeholder; an icon of Jeremy's later) O3b: top-right, where nothing else is drawn on the map (the
    // portraits end near x 235); at the window's right edge when wide, keeping the game's margin
    Port_PictureSideScope portSide(Port_PictureEdgeSide(1));
    const char* text = "AUTOSAVING";
    const float scale = 0.65f;
    int w = Font::GetWidthScaled(font_pointer, text, scale);
    int x1 = 306, y0 = 10, x0 = x1 - w - 6, y1 = y0 + 12;
    u8 a = sShow < 30 ? (u8)(sShow * 255 / 30) : 255;   // fades out over the last half second
    g = Port_ShadowPlate(g, x0, y0, x1, y1, (u8)(a * 220 / 255));   // (U69: the game's ragged shadow, not a box)
    font_pointer->col.R = 225;   // (U63, Jeremy 2026-11-27: white, was the purple OPTIONS_ACCENT)
    font_pointer->col.G = 225;
    font_pointer->col.B = 225;
    font_pointer->col.A = a;
    // (U82, Jeremy's report 2026-11-30-210451: "AutoSaving label needs to be centered": it sat at the plate's top; the
    // letters, 9 x 0.65 high, now in the middle of its 12)
    Font::PrintMain(font_pointer, &g, (char*)text, x0 + 3, y0 + 3, 0, 320, 0, 0, 320, 240, scale, scale);
    return g;
}

u8 Port_AutosaveReadOrder(u8 step) {
    static u8 order[16];
    if (step == 0) {   // (the page reads step 0 first: the order is worked out then, on the selected pak)
        int slots[PORT_AUTOSAVE_RING];
        FindSlots(slots);
        int next = Port_ContPakLabelByte(kLabelMark) == 'A' ? Port_ContPakLabelByte(kLabelNext) % PORT_AUTOSAVE_RING : 0;
        bool used[16] = {};
        int n = 0;
        for (int age = 0; age < PORT_AUTOSAVE_RING; age++) {   // newest (the slot before `next`) first
            int slot = (next - 1 - age + PORT_AUTOSAVE_RING * 2) % PORT_AUTOSAVE_RING;
            if (slots[slot] >= 0 && !used[slots[slot]]) { used[slots[slot]] = true; order[n++] = (u8)slots[slot]; }
        }
        for (u8 i = 0; i < 16; i++) if (!used[i]) order[n++] = i;
    }
    return order[step < 16 ? step : 15];
}

int Port_AutosaveCount() { return sCount; }
