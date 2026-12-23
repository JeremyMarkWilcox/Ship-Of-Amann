// PORT (stage O, O2): the autosave. See include/port/autosave.h.
#include "port/autosave.h"
#include "port/last_battle.h"
#include "port/contpak.h"
#include "port/boot.h"
#include "port/port_log.h"
#include "port/save_order.h"
#include "port/tools.h"   // Port_ToolsWarpPending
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
#include "ui/widgets/handler.h"   // WHANDLE
#include "world/ZoneEngine.h"
#include "gameclasses/party.h"
#include "game/game.h"   // gTrekStateAfterFade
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
int sKeep = 0;                    // reads left for the save asked for at the last battle's door to be made (0: none asked)
bool sKeptNow = false;            // the save before the last battle is this visit's
int sAway = 0;                    // walking reads outside the courtyard since it was made
std::chrono::steady_clock::time_point sLast;   // the last autosave (or the run's start)
bool sLastSet = false;
// The autosave pak's label (page 0's first 32 bytes): [0] 'A' once the ring has been written, [1] the next slot 0..4.
const int kLabelMark = 0, kLabelNext = 1;

bool Walking() {
    // (O4: not during a talk on the map either: it runs in the walking state, and the game never saves mid-talk)
    // (nor while the trek does something else or is about to: a chest's lid takes a second to open, and its flag is set
    // already but nothing given yet: a save made then held an open, empty chest; nor with a question box up, nor in the one
    // read between a cart's fare and the ride)
    return Port_GameBooted() && gGlobals.appstate == 1 && gGlobals.gameStateA == GameStateA_1 && PARTY && gPlayer &&
           TerrainPointer && gGlobals.screenFadeMode == ScreenFade_None && !dialougemode_pointer &&
           gGlobals.playerCharStruct.gameStateB == GameStateB_3 && gTrekStateAfterFade == -1 &&
           !Port_ToolsWarpPending() && !WHANDLE->GetTail();   // (a cart ride asked for: its fare is paid and the party still here)
}

const int kFiles = PORT_AUTOSAVE_RING + 1;   // the ring's and the one kept apart

// Our files on the selected pak: `slots[i]` = the pak index holding slot i ("1".."5" the ring, "6" the kept one), or -1.
void FindSlots(int slots[kFiles]) {
    for (int i = 0; i < kFiles; i++) slots[i] = -1;
    for (u8 i = 0; i < 16; i++) {
        fileState_aidyn f;
        memset(&f, 0, sizeof f);
        u8 err;
        Pfs2xCheck(err, Controller::GetPakSaveState(&f, i, 0));
        if (err || f.comp_code != THQCompCode || f.game_code != AidynGameCode) continue;
        int d = f.ext_name[0] - '1';
        if (d >= 0 && d < kFiles && f.ext_name[1] == 0) slots[d] = i;
    }
}

// The record `n64` (the N64's order) as slot `slot`'s file on the selected pak, over the one there; `thumb`: its picture.
bool WriteSlot(int slot, SaveDatStruct* n64, const void* thumb) {
    int slots[kFiles];
    FindSlots(slots);
    u8 err = 0;
    if (slots[slot] >= 0) {   // the ring's oldest (or the last kept one): written over
        Port_SavePictureForgetFile((u8)slots[slot], thumb);   // (U107, S5-E2) its picture goes with it
        Pfs2xCheck(err, Controller::ErasePakSave((u8)slots[slot], 0));
        if (err) { Port_Log("autosave: erase of slot %d failed (pfs %d)", slot + 1, err); return false; }
    }
    char ext[4] = { (char)('1' + slot), 0, 0, 0 };
    u8 file = 0;
    err = Controller::NewPakSave(&file, "AUTOSAVE", ext, THQCompCode, AidynGameCode, sizeof(SaveDatStruct), 0);
    if (err) { Port_Log("autosave: new file for slot %d failed (pfs %d)", slot + 1, err); return false; }
    Pfs2xCheck(err, Controller::WritePakSave((u8*)n64, file, 0, sizeof(SaveDatStruct), 0));
    if (err) { Port_Log("autosave: write of slot %d failed (pfs %d)", slot + 1, err); return false; }
    return true;
}

// `ring`: the ring's next file; `keep`: the one kept apart as well. All of it is one write of the pak's file: all or nothing.
bool Write(const char* why, bool ring, bool keep) {
    auto start = std::chrono::steady_clock::now();
    int before = Port_ContPakSelected();
    Port_ContPakSelect(PORT_PAK_AUTO);
    Port_ContPakRefresh();
    int next = -1;
    bool kept = false;
    static SaveDatStruct save;
    if (!Port_ContPakPresent()) {
        Port_Log("autosave: no autosave pak");
    } else {
        // the record, as the Save page makes it (the picture: the frame just drawn)
        QuestData::TakeSnapshot();
        CRCTable::Init();
        QuestData::InitSaveFile(&save);
        QuestData::FreeSnapshot();   // (else the pause menu's own picture would be skipped: TakeSnapshot is once)
        static SaveDatStruct n64;
        n64 = save;
        Port_SaveSwapOrder(&n64);
        Port_ContPakHold(true);
        if (ring) {
            next = Port_ContPakLabelByte(kLabelMark) == 'A' ? Port_ContPakLabelByte(kLabelNext) % PORT_AUTOSAVE_RING : 0;
            if (WriteSlot(next, &n64, save.screenshot)) {
                Port_ContPakSetLabelByte(kLabelMark, 'A');
                Port_ContPakSetLabelByte(kLabelNext, (u8)((next + 1) % PORT_AUTOSAVE_RING));
            } else next = -1;
        }
        kept = keep && WriteSlot(PORT_AUTOSAVE_KEPT, &n64, save.screenshot);
        if (!Port_ContPakHold(false)) {
            Port_Log("autosave: the file couldn't be written");
            next = -1;
            kept = false;
        }
    }
    Port_ContPakSelect(before);
    int ms = (int)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
    if (next >= 0) {
        sCount++;
        Port_Log("autosave: %s: slot %d of %d (%s, play time %d, at (%.1f, %.1f)), %d ms", why, next + 1, PORT_AUTOSAVE_RING,
                 save.headerDat.name, save.headerDat.time, gPlayer->collision.pos.x, gPlayer->collision.pos.z, ms);
    }
    if (kept) {
        sKeptNow = true;
        Port_Log("autosave: before the last battle: kept apart (%s, play time %d, at (%.1f, %.1f)), %d ms", save.headerDat.name,
                 save.headerDat.time, gPlayer->collision.pos.x, gPlayer->collision.pos.z, ms);
    }
    return next >= 0 || kept;
}
}   // namespace

void Port_AutosaveRequest(const char* why) {
    sPending = why;
    sSettle = 0;
}

void Port_AutosaveTick(u16 buttons) {
    if (sShow > 0) sShow--;
    if (buttons & 0x1000) sShow = 0;   // Start: the pause menu shows the last frame drawn; the note must not be in it
    if (sKeep > 0) {   // the last battle's door waits for its save (not for long: a pak that can't be written never holds it)
        sKeep--;
        if (Walking()) {
            sKeep = 0;
            sAway = 0;
            if (Write("the last battle", false, true)) sShow = 120;
        }
        return;
    }
    if (!Walking()) {
        sSettle = 0;   // (a door's pending save waits for the fade-in; a battle's for the map)
        return;
    }
    if (sKeptNow && (sAway = Port_LastBattleHere() ? 0 : sAway + 1) > 120) sKeptNow = false;   // (gone elsewhere since)
    auto now = std::chrono::steady_clock::now();
    if (!sLastSet) { sLast = now; sLastSet = true; }
    if (sSettle < PORT_AUTOSAVE_SETTLE) sSettle++;
    const char* why = sPending;
    if (!why && std::chrono::duration_cast<std::chrono::minutes>(now - sLast).count() >= PORT_AUTOSAVE_FLOOR_MIN) why = "ten minutes";
    // Not at once, the ten minutes' either: when they ran out during a conversation that ends in a fight, the save fell in
    // the moment between the two: loaded, the fight never came.
    if (!why || sSettle < PORT_AUTOSAVE_SETTLE) return;
    sPending = nullptr;
    sSettle = 0;
    sLast = now;
    if (Write(why, true, Port_LastBattleKeeps())) sShow = 120;   // (two seconds)
}

void Port_AutosaveKeep() { sKeep = 60; }
bool Port_AutosaveKeeping() { return sKeep > 0; }
bool Port_AutosaveKeptNow() { return sKeptNow; }
int Port_AutosaveKeptFile() {
    int before = Port_ContPakSelected();
    Port_ContPakSelect(PORT_PAK_AUTO);
    int slots[kFiles];
    for (int& s : slots) s = -1;
    if (Port_ContPakPresent()) FindSlots(slots);
    Port_ContPakSelect(before);
    return slots[PORT_AUTOSAVE_KEPT];
}

void Port_AutosaveForget() {
    sPending = nullptr;
    sSettle = sKeep = 0;
    sKeptNow = false;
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
        int slots[kFiles];
        FindSlots(slots);
        int next = Port_ContPakLabelByte(kLabelMark) == 'A' ? Port_ContPakLabelByte(kLabelNext) % PORT_AUTOSAVE_RING : 0;
        bool used[16] = {};   // (the one kept apart comes after the ring's, with the rest)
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
