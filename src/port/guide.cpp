// PORT (stage V, Q34): the QUEST GUIDE. See include/port/guide.h.
#include "port/guide.h"
#include "port/enhance.h"
#include "port/boot.h"
#include "port/port_log.h"
#include "port/shadow_plate.h"   // U69
#include "port/mods.h"           // (2026-12-13) Jeremy's crown on the compass, when a mod has it
#include "port/image2d.h"
#include "borg/borg8.h"
#include "globals.h"
#include "dialogue/dialoug.h"
#include "game/eventFlag.h"
#include "gameclasses/party.h"
#include "ui/font.h"
#include "world/ZoneEngine.h"
#include "borg/borg9.h"
#include "borg/borgHead.h"
#include "borg/borg9/b9voxel.h"
#include "world/borgMaps.h"
#include "world/wander.h"
#include "world/vobjects.h"
#include "world/MiniMap.h"
#include "engine/mathN64.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <vector>

Gfx* DrawRectangle(Gfx* gfx, u16 x, u16 y, u16 x1, u16 y1, u8 red, u8 green, u8 blue, u8 alpha);

namespace {
// The steps (research: claude/GUIDE_PLAN.md, from the journal's flags, the dialogues, map objects and code). Changes
// from the draft (Jeremy, 2026-11-02): M16 Pandara optional (the desert gate's riddle can be answered without her:
// dialogue 1187 only offers "consult a friend" with her amulet, flag 234); the Shadow (M41, M42) gets one place in V2.
// The hints say only what the game has told the player when the step appears (Jeremy, 2026-11-03: no spoilers): 18
// were reworded from the research's (names the story hadn't given yet: Edur, Kitarak, Pandara, Captain Amann, Loden,
// Pochanargat, the Oisin portal, the recruits; "the strange spirit" at the start).
// U14 (sweep 4, B4-01 to B4-05; Jeremy 2026-11-03: "per step"): the game clears some done flags again later (dialogue
// 1072 and the Port Saiid docks clear 3210, Roog's Cave's entrance trigger clears 587, a member leaving clears their
// joined flag: 412 Niesen, 89-91 the castle's three (5004), 574 Dougal), so those steps also count as done once a later
// story flag is set: M06 122 (Erromon reached), M24 308 (the island), M30 438 (the tower entered) and 448 (Niesen's
// sacrifice), M43 588, O17 582 (Dougal turned enemy). None of these is cleared by a dialogue. Before the tower, a
// Niesen who leaves brings M30 back on purpose (the tower's door wants him).
// 2026-11-23: 24 hints reworded by Jeremy after playing the quest lines (the tracker's Quest Guide tab: under 50
// characters as his rule, 57 the buffer's limit; no names the game hasn't given yet).
// {id, main, hint, needs (all), clear (none), until, region, cellX, cellY, x, z}
const PortGuideStep kSteps[] = {
    {1, true, "Someone is on the forest road", {5}, {45}, 0, 0, 9, 8, 15.0f, 76.0f},   // M01 verified
    {2, true, "Follow the forest road", {45}, {47}, 0, 0, 8, 8, 61.0f, 5.0f},   // M02 verified
    {3, true, "Speak to Oriana, then leave the hut", {47}, {51}, 0, 6, 5, 3, 5.0f, 9.0f},   // M03 verified (U79: Jeremy,
    // "Should be Speak to her and then leave the hut": talking to her, dialogue 917, sets 51 as the door's trigger does)
    {4, true, "Return to Gwernia Castle", {51}, {63}, 0, 0, 13, 6, 69.0f, 77.0f},   // M04 verified
    {5, true, "See the King in the throne room", {63}, {67}, 0, 4, 9, 1, 8.0f, 8.0f},   // M05 verified
    {6, true, "Find two companions in the castle", {67}, {5004, 122}, 0, 4, 7, 1, 13.0f, 10.0f},   // M06 verified
    {7, true, "Go to Erromon, the Mirari city", {5004}, {122}, 0, 0, 3, 9, 79.0f, 87.0f},   // M07 verified
    {8, true, "Meet King Txomin", {122}, {140, 166}, 0, 7, 11, 9, 14.0f, 8.0f},   // M08 verified
    {9, true, "End goblin raids by dispatching their leader", {140}, {154}, 0, 1, 3, 1, 3.0f, 3.0f},   // M09 verified
    {10, true, "Return to King Txomin", {140, 154}, {166}, 0, 7, 11, 9, 15.0f, 10.0f},   // M10 verified (2026-11-24: needs Kitarak dead, 154, not 156, the camp's exit trigger: with 156 no main step showed between his death and leaving the camp (the story run); the journal's entry 13 has told the player to fight the goblins for Txomin; his talk 984 itself still wants 156, computed 5059)
    {107, false, "Have dinner with Yeraza", {156, 169}, {190}, 0, 7, 1, 11, 10.0f, 10.0f},   // O07 verified
    {11, true, "Journey to Talewok", {166}, {204}, 0, 0, 9, 13, 78.0f, 7.0f},   // M11 reasoned
    {12, true, "Gather information at the Talewok inn", {204}, {214}, 0, 11, 3, 5, 12.0f, 5.0f},   // M12 verified
    {13, true, "Talk to the Wizard School's Door Warden", {214}, {215}, 0, 0, 8, 13, 18.0f, 10.0f},   // M13 verified
    {14, true, "Talk to Ardra", {215}, {218}, 0, 11, 11, 1, 7.0f, 10.0f},   // M14 verified
    {15, true, "Find the Amaranth in the Dryad forest", {218}, {222}, 0, 0, 8, 12, 27.0f, 4.0f},   // M15 verified
    {16, false, "Find the Dryad Queen", {218}, {231}, 0, 0, 7, 12, 58.0f, 52.0f},   // M16 verified
    {17, true, "Return to Ardra with the Amaranth", {222}, {240}, 0, 11, 11, 1, 6.0f, 6.0f},   // M17 verified
    {18, true, "Go to Port Saiid", {240}, {250}, 0, 0, 3, 15, 49.0f, 15.0f},   // M18 verified
    {19, true, "Find a ship's captain", {250}, {275, 277}, 0, 2, 1, 1, 4.0f, 9.0f},   // M19 verified
    {20, true, "Find the scroll under the city", {250}, {276}, 0, 2, 5, 1, 16.0f, 12.0f},   // M20 verified
    {21, true, "Get the lighthouse keeper's key", {250}, {285}, 0, 0, 5, 15, 12.0f, 48.0f},   // M21 verified
    {22, true, "Light the lighthouse", {276, 285}, {286}, 0, 3, 1, 5, 1.0f, 3.0f},   // M22 verified
    {23, true, "Tell the captain the lighthouse is lit", {277}, {278}, 0, 0, 3, 15, 72.0f, 84.0f},   // M23 verified
    {24, true, "Board the captain's ship", {278}, {3210, 308}, 0, 0, 3, 15, 77.0f, 84.0f},   // M24 verified
    {25, true, "Explore the unsettling island", {3210}, {308}, 0, 0, 4, 22, 94.0f, 94.0f},   // M25 reasoned
    {26, true, "Find Cradawgh on his island", {308}, {320}, 0, 0, 1, 22, 46.0f, 29.0f},   // M26 verified
    {27, true, "Sail back with Captain Amann", {320}, {323}, 0, 0, 1, 22, 84.0f, 82.0f},   // M27 verified
    {28, true, "Return to Ardra in Talewok", {323}, {343}, 0, 11, 11, 1, 8.0f, 5.0f},   // M28 verified (2026-11-24: needs 323, back in Port Saiid (M27's done flag), not her scene's own rule, computed 5026: 321, 327 leaving Port Saiid, 335 reaching Talewok, both on the way: until both, no main step showed but M30, Niesen at the inn, which needs only 320 (the story run); the journal's entry 39 tells the player to take Cradawgh's body to Ardra)
    {29, true, "Find Tamberlain in Terminor", {343}, {372}, 0, 8, 7, 1, 60.0f, 108.0f},   // M29 verified
    {30, true, "Meet Niesen at the Terminor inn", {320}, {412, 438, 448}, 0, 8, 3, 5, 12.0f, 10.0f},   // M30 verified
    // M30a, M30b, M33a (2026-11-24, Jeremy: "I rather have too many than annoying gaps"): the story run found no main
    // step between Niesen's talk and the trigger on the way to the tower, and between Shamsuk and the desert gate (a
    // walking check over the whole path: only these two). The hints are drafts: Jeremy writes them.
    {30, true, "Speak with Tamberlain again", {412}, {413}, 0, 8, 7, 1, 60.0f, 104.8f, 'a'},   // M30a verified (scene 1138 beside him: rule 5405, 373 set at the end of Niesen's talk, 413 clear; it sets 413)
    {30, true, "Leave Terminor on the road south", {413}, {403}, 0, 0, 9, 19, 49.8f, 11.3f, 'b'},   // M30b verified (the trigger at Overworld (9, 19) wants 413 and sets 403)
    {31, true, "Go to Shamsuk's tower", {403, 412}, {438}, 0, 0, 16, 17, 78.0f, 49.0f},   // M31 verified
    {32, true, "Battle to the top of the tower", {438}, {2133}, 0, 12, 7, 17, 65.0f, 61.0f},   // M32 verified
    {33, true, "Defeat Shamsuk", {2133}, {458}, 0, 0, 9, 8, 2.0f, 38.0f},   // M33 verified
    {33, true, "Seek the way into the desert", {458}, {477}, 0, 0, 16, 24, 5.1f, 75.9f, 'a'},   // M33a verified (the desert gate's trigger at Overworld (16, 24) sets 477 as the riddle starts)
    {34, true, "Solve the riddle of the desert gate", {458, 477}, {480}, 0, 0, 16, 24, 4.0f, 78.0f},   // M34 verified
    {35, true, "Speak with Zaratas in Ugarit", {480}, {518}, 0, 13, 15, 3, 26.0f, 16.0f},   // M35 verified
    {36, true, "Find the Fated sword", {518}, {548}, 0, 14, 3, 3, 12.0f, 12.0f},   // M36 verified
    {37, true, "Defeat the Barrow's seven guardians", {518}, {4279}, 0, 9, 4, 1, 3.0f, 7.0f},   // M37 reasoned
    {38, true, "Defeat Lugash", {548, 4279}, {533}, 0, 9, 7, 3, 21.0f, 13.0f},   // M38 verified
    {39, true, "Take the Horn of Kynon", {533}, {552}, 0, 9, 8, 3, 18.0f, 21.0f},   // M39 verified
    {40, true, "Return to Zaratas", {551}, {560}, 0, 13, 15, 3, 36.0f, 11.0f},   // M40 verified
    {41, true, "Meet the Shadow", {560}, {563}, 0, 0, 16, 24, 4.3f, 64.7f},   // M41 verified (V2: the desert gate's spot, map 4387 object 10, one of eight; met elsewhere, the flag still ends it)
    {42, true, "Join with the Shadow", {563}, {566}, 0, 0, 16, 24, 4.3f, 64.7f},   // M42 reasoned (V2: as M41)
    {43, true, "Find the dragon Rooughah", {566}, {587, 588}, 0, 10, 1, 3, 7.0f, 19.0f},   // M43 verified
    {44, true, "Return to Gwernia Castle", {588}, {595}, 0, 0, 13, 6, 69.0f, 70.0f},   // M44 reasoned
    {45, true, "Defend Gwernia Castle", {595}, {597}, 0, 4, 1, 1, 62.0f, 47.0f},   // M45 verified
    {46, true, "Face what waits in the castle", {597}, {598}, 0, 4, 1, 1, 66.0f, 14.0f},   // M46 verified
    {101, false, "There is a strange presence nearby, investigate?", {5}, {9}, 6, 0, 8, 8, 89.0f, 3.0f},   // O01 verified
    {102, false, "Speak to the traveller by the road", {51, 53}, {62, 67}, 7, 0, 9, 8, 79.0f, 52.0f},   // O02 verified
    {103, false, "Find Trahern's sword", {67}, {87}, 0, 4, 11, 5, -1.0f, -1.0f},   // O03 verified
    {104, false, "Locate mysterious camp", {67}, {58}, 8, 0, 13, 8, 50.0f, 76.0f},   // O04 verified
    {105, false, "Check on Oriana at her hut", {98}, {101}, 8, 6, 5, 3, 4.0f, 6.0f},   // O05 verified
    {119, false, "Break the news to Kendall's widow", {67}, {99}, 0, 6, 5, 7, 5.3f, 2.1f},   // O19 verified (2026-11-23, Jeremy: the King gives it with O05: dialogue 925 lines 51-52 "Find Kendall's family and tell them what has happened"; Meriona, talking NPC dialogue 947 in MiscInteriors (5,7), through the farm door J08Farminterior at Overworld (12,8); she shows by computed 5457 (67 set, 99 clear); every ending of 947 sets 99)
    {106, false, "Someone in Erromon may join you", {131}, {375}, 0, 6, 9, 7, 11.0f, 17.0f},   // O06 verified
    {108, false, "Something large blocks the bridge", {245}, {247}, 0, 0, 4, 14, 52.0f, 12.0f},   // O08 verified
    {109, false, "Someone at the inn may join you", {250}, {265}, 0, 2, 1, 7, 11.0f, 9.0f},   // O09 verified
    {110, false, "Search the cave under the city", {292}, {295}, 24, 2, 5, 1, 23.0f, 10.0f},   // O10 verified
    {111, false, "Defeat the trolls on the road", {400}, {399}, 0, 0, 13, 21, 62.0f, 16.0f},   // O11 verified
    {112, false, "Find the zombies in the bog", {391}, {392}, 0, 0, 12, 17, 36.0f, 62.0f},   // O12 verified
    {113, false, "Find Elisheva's tomb", {398}, {429}, 0, 6, 11, 5, 24.0f, 12.0f},   // O13 verified
    {114, false, "Meet the stranger to the south", {351}, {360}, 0, 0, 9, 19, 67.0f, 15.0f},   // O14 reasoned
    {115, false, "Two new companions in Terminor may join you", {458}, {380, 382}, 0, 8, 3, 5, 16.0f, 11.0f},   // O15 verified
    {116, false, "Someone in Ugarit may join you", {458}, {523}, 0, 13, 5, 9, 29.0f, 18.0f},   // O16 verified (V1: needs 458, Shamsuk defeated, so it waits for the desert; the draft had none)
    {117, false, "A companion in Terminor may join you", {551}, {574, 582}, 0, 8, 3, 5, 10.0f, 5.0f},   // O17 verified
    {118, false, "Visit Gotzone", {566}, {567}, 44, 0, 3, 9, 73.0f, 78.0f},   // O18 verified
};
const int kStepCount = (int)(sizeof kSteps / sizeof kSteps[0]);

const u16 kDUp = 0x0800;   // (U_JPAD: unused on the map by the game)
const int kShowFrames = 240;   // four seconds
int sShow = 0;
u16 sPrev = 0;
u64 sMainSig = 0;
bool sSigSet = false;

bool InGame() { return Port_GameBooted() && gGlobals.appstate == 1 && PARTY && gameStates; }

bool Walking() {
    return InGame() && gGlobals.gameStateA == GameStateA_1 && gPlayer && TerrainPointer &&
           gGlobals.screenFadeMode == ScreenFade_None && !dialougemode_pointer;
}

bool AllSet(const u16* f) {
    for (int i = 0; i < 3 && f[i]; i++)
        if (!getEventFlag(f[i])) return false;
    return true;
}
bool AnySet(const u16* f) {
    for (int i = 0; i < 3 && f[i]; i++)
        if (getEventFlag(f[i])) return true;
    return false;
}
// Main step `id` is current, or done (a later one may be current).
bool MainReached(u8 id) {
    for (int i = 0; i < kStepCount; i++) {
        const PortGuideStep& s = kSteps[i];
        if (s.main && s.id >= id && (AnySet(s.clear) || AllSet(s.needs))) return true;
    }
    return false;
}
bool Current(const PortGuideStep& s) {
    if (!AllSet(s.needs) || AnySet(s.clear)) return false;
    if (!s.main && s.until && MainReached(s.until)) return false;
    return true;
}
u64 MainSignature() {   // (by table index: a sub-step shares its id, 2026-11-24)
    u64 sig = 0;
    for (int i = 0; i < kStepCount; i++)
        if (kSteps[i].main && Current(kSteps[i])) sig = sig * 131 + (u64)i + 1;
    return sig;
}
} // namespace

bool Port_GuideOn() { return InGame() && Port_Enhanced(PORT_ENH_QUEST_GUIDE); }
int Port_GuideStepCount() { return kStepCount; }
const PortGuideStep* Port_GuideStep(int i) { return i >= 0 && i < kStepCount ? &kSteps[i] : nullptr; }

void Port_GuideLabel(const PortGuideStep* s, char out[8]) {   // (by the id: M16 is an optional step with a main id)
    if (s->sub) snprintf(out, 8, "%c%02d%c", s->id < 100 ? 'M' : 'O', s->id < 100 ? s->id : s->id - 100, s->sub);
    else snprintf(out, 8, "%c%02d", s->id < 100 ? 'M' : 'O', s->id < 100 ? s->id : s->id - 100);
}

bool Port_GuideStepCurrent(int i) { return gameStates && i >= 0 && i < kStepCount && Current(kSteps[i]); }

int Port_GuideCurrent(int* out, int max) {
    if (!InGame()) return 0;
    int n = 0;
    for (int pass = 0; pass < 2; pass++)   // main steps first
        for (int i = 0; i < kStepCount && n < max; i++)
            if (kSteps[i].main == (pass == 0) && Current(kSteps[i])) out[n++] = i;
    return n;
}

int Port_GuideFirstMain() {
    if (!Port_GuideOn()) return 0;
    for (int i = 0; i < kStepCount; i++)
        if (kSteps[i].main && Current(kSteps[i])) return kSteps[i].id;
    return 0;
}

void Port_GuideLog() {
    int cur[16];
    int n = Port_GuideCurrent(cur, 16);
    Port_Log("guide: %s, %d current step(s)", Port_GuideOn() ? "on" : "off", n);
    for (int i = 0; i < n; i++) {
        const PortGuideStep& s = kSteps[cur[i]];
        char label[8];
        Port_GuideLabel(&s, label);
        float dx = 0, dz = 0;
        bool door = false;
        if (Port_GuideCompassOn() && Port_GuidePoint(cur[i], &dx, &dz, &door))
            Port_Log("guide:   %s %s: %s (points %s: %.1f east, %.1f south)", label,
                     s.main ? "main" : "optional", s.hint, door ? "at a door on the way" : "at the target", dx, dz);
        else
            Port_Log("guide:   %s %s: %s", label, s.main ? "main" : "optional", s.hint);
    }
    if (Port_GuideCompassOn()) Port_GuideLogMinimap();
}

void Port_GuideTick(u16 buttons) {
    u16 pressed = buttons & ~sPrev;
    sPrev = buttons;
    if (sShow > 0) sShow--;
    if (buttons & 0x1000) sShow = 0;   // Start: the pause copies the last frame; the line must not be in it
    if (!Port_GuideOn() || !Walking()) return;
    u64 sig = MainSignature();
    if (!sSigSet || sig != sMainSig) {
        if (sig) {
            sShow = kShowFrames;
            Port_Log("guide: the next step changed");
            Port_GuideLog();
        }
        sMainSig = sig;
        sSigSet = true;
    }
    if (pressed & kDUp) {
        sShow = kShowFrames;
        Port_Log("guide: shown (D-pad Up)");
    }
}

Gfx* Port_GuideDraw(Gfx* g) {
    if (sShow <= 0 || !font_pointer || !Port_GuideOn()) return g;
    // not on a frame where the map was just left: it becomes the next state's background (as the autosave note, O3)
    if (gGlobals.playerCharStruct.gameStateB != GameStateB_3) {
        sShow = 0;
        return g;
    }
    int cur[3];
    int n = 0;
    for (int i = 0; i < kStepCount && n < 3; i++)
        if (kSteps[i].main && Current(kSteps[i])) cur[n++] = i;
    if (!n) return g;
    const float scale = 0.65f;
    u8 a = sShow < 30 ? (u8)(sShow * 255 / 30) : 255;   // fades out over the last half second
    // bottom centre, one line a step (a choice of order shows them all)
    int y0 = 214 - 11 * (n - 1);
    // the game's font has a narrow space that all but vanishes at this size ("Talk toEdur"): each word is drawn on its
    // own with a gap (as the controls pop-up's foot, S11b)
    const int gap = 4;
    {   // (U69) one plate under all the lines: the game's ragged shadow picture, as wide as the widest line
        int widest = 0;
        for (int k = 0; k < n; k++) {
            char text[64];
            snprintf(text, sizeof text, "NEXT: %s", kSteps[cur[k]].hint);
            int w = 0, count = 0;
            for (char* t = strtok(text, " "); t; t = strtok(nullptr, " "), count++)
                w += Font::GetWidthScaled(font_pointer, t, scale) + (count ? gap : 0);
            if (w > widest) widest = w;
        }
        g = Port_ShadowPlate(g, 160 - widest / 2 - 5, y0 - 1, 160 + widest / 2 + 5, y0 + 11 * n + 1, (u8)(a * 220 / 255));
    }
    for (int k = 0; k < n; k++) {
        char text[64];
        snprintf(text, sizeof text, "NEXT: %s", kSteps[cur[k]].hint);
        char* words[16];
        int count = 0;
        for (char* t = strtok(text, " "); t && count < 16; t = strtok(nullptr, " ")) words[count++] = t;
        int w = 0;
        for (int i = 0; i < count; i++) w += Font::GetWidthScaled(font_pointer, words[i], scale) + (i ? gap : 0);
        int x0 = 160 - w / 2 - 3, x1 = 160 + w / 2 + 3, y = y0 + 11 * k;
        (void)x1;
        int x = x0 + 3;
        for (int i = 0; i < count; i++) {
            font_pointer->col.R = 230;   // gold: the main path
            font_pointer->col.G = 200;
            font_pointer->col.B = 120;
            font_pointer->col.A = a;
            // (U70, Jeremy's report 2026-11-28-111956: "center the quest lines in the black png box": 3 down, was 1)
            Font::PrintMain(font_pointer, &g, words[i], x, y + 3, 0, 320, 0, 0, 320, 240, scale, scale);
            x += Font::GetWidthScaled(font_pointer, words[i], scale) + gap;
        }
    }
    return g;
}

// ---------------------------------------------------------------------------------------------------------------
// V2: + COMPASS. A mark on the compass ring at the bearing to each current main step, or to the first door on the
// way when the step is in another region or a part of this one the player can't walk to. The way is found over the
// game's own map: every cell of the 16 regions (the mapDataList tables), joined to the cells next to it (one apart)
// and by every door (a teleporter map object: its region, cell and position, and the cell it leads to). The table is
// built once, the first time it's needed (each region's map files loaded and freed in turn), then searched breadth
// first from the player's cell whenever the cell or the steps change.
namespace {
struct Door {
    u8 region, x, y;     // where it stands
    float px, pz;        // its place in that cell
    u8 toRegion, toX, toY;
    // U14 (sweep 4, A4-02): what the game asks before it shows or opens the door (TP_lock_secret_check,
    // Teleporter_DistCheck, VoxelObjects_Activate, teleporter_vobject_func)
    u16 bits, flagA, flagC;
    u16 secretVal, secretFlag;
    u16 lockLv, lockFlag;
};
// U14 (A4-02): can the player use door `d` now, as the game would show and open it? Not when hidden by its flags
// (flag C with bit 0x80, flag A with bit 0x100), when only for a game without the Expansion Pak (the port always has
// it), while a secret door is unfound (its flag is set when found), or while a lock of 10 (a key or an event: no pick
// opens it) has its lock flag unset. A lower lock can be picked: the door counts. When no way is open, the way may use
// a lock of 10 the player can see (the story's way often runs through one: Oriana's hut, the tower's inner door, the
// Ugarit gate by night): the mark then points at that door, where the story moves on. A hidden door is never used.
bool sAllOpen = false;   // (the data check's comparison: every door counted)
bool sLocksOk = false;   // (the second try: a visible lock of 10 counts)
bool DoorOpen(const Door& d) {
    if (sAllOpen) return true;
    if (d.bits & VOXEL_JumperPak) return false;
    if (!gameStates) return true;   // (no game: the data check's table walk; its flag walk loads a game)
    if (!trigger_event_flag_check(d.flagC, d.bits, VOXEL_CheckFlagC)) return false;
    if (!trigger_event_flag_check(d.flagA, d.bits, VOXEL_Flag100)) return false;
    if (d.secretVal && d.secretFlag && !getEventFlag(d.secretFlag)) return false;
    if (!sLocksOk && d.lockLv >= 10 && !(d.lockFlag && getEventFlag(d.lockFlag))) return false;
    return true;
}
// The search with the doors open now; else with the visible locks of 10 counted too.
bool SearchOpen(int start, int goal);
const int kRegions = 16, kGrid = 32;
std::vector<Door> sDoors;
bool sCell[kRegions][kGrid][kGrid];
bool sBuilt = false;

int Node(int r, int x, int y) { return (r * kGrid + x) * kGrid + y; }
std::vector<int> sFrom, sVia;
bool Search(int start, int goal);

void BuildDoors() {
    if (sBuilt) return;
    auto t0 = std::chrono::steady_clock::now();
    const mapDataList* lists[kRegions] = {mapDataList_Overworld, mapDataList_GoblinCamp, mapDataList_PortSaiid,
        mapDataList_Lighthouse, mapDataList_GwerniaCastle, mapDataList_GwerniaInteriors, mapDataList_MiscInteriors,
        mapDataList_Erromon, mapDataList_Terminor, mapDataList_Barrow, mapDataList_RoogsCave, mapDataList_JundarInteriors,
        mapDataList_EhudTower, mapDataList_Ugarit, mapDataList_Ugarit2, mapDataList_ChaosIsle};
    // (the tables' lengths, as the data check walks them: a (0, 0) entry ends one sooner)
    const u32 counts[kRegions] = {173, 20, 22, 5, 43, 12, 26, 29, 35, 17, 6, 27, 64, 37, 8, 7};
    memset(sCell, 0, sizeof sCell);
    int cells = 0;
    for (int r = 0; r < kRegions; r++)
        for (u32 i = 0; i < counts[r]; i++) {
            const mapDataList* m = &lists[r][i];
            if (m->mapShortA == 0 && m->MapShortB == 0) break;
            if (m->mapShortA >= kGrid || m->MapShortB >= kGrid) continue;
            if (get_borg_listing_type(m->borg9) != 9) continue;   // (no map file)
            sCell[r][m->mapShortA][m->MapShortB] = true;
            cells++;
            Borg9Header* h = loadBorg9(m->borg9);
            if (!h) continue;
            for (u16 i = 0; i < h->dat.voxelObjCount; i++) {
                const voxelObject& v = h->dat.voxelObjs[i];
                if (v.header.type != VOXEL_Teleporter) continue;
                const teleport_dat& t = v.teleport;
                if (t.MapDatA >= kRegions || t.MapShort1 >= kGrid || t.MapShort2 >= kGrid) continue;
                sDoors.push_back({(u8)r, (u8)m->mapShortA, (u8)m->MapShortB, v.header.pos.x, v.header.pos.z,
                                  (u8)t.MapDatA, (u8)t.MapShort1, (u8)t.MapShort2, v.header.Bitfeild, v.header.flagA,
                                  v.header.flagC, t.secretDoorVal, t.secrect_door_flag, t.lock_lv, t.lock_flag});
            }
            remove_borg_9(h);
        }
    sBuilt = cells > 0;   // (none: the map files aren't listed yet, as early in the data check; tried again later)
    long ms = (long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
    int byFlag = 0, secret = 0, locked = 0;
    for (const Door& d : sDoors) {
        if (d.flagA > 1 || d.flagC > 1) byFlag++;
        if (d.secretVal) secret++;
        if (d.lockLv >= 10) locked++;
    }
    Port_Log("guide: the way's table: %d cells, %zu doors (%d shown by flags, %d secret, %d with lock 10; %ld ms)", cells,
             sDoors.size(), byFlag, secret, locked, ms);
}

// Where to point for step `s` from the player's cell (region r, cell x, y): the target, or the first door on the
// way. Out: that cell and the place in it. False: no way found (the mark isn't drawn).
bool Waypoint(const PortGuideStep& s, int r, int x, int y, int* wx, int* wy, float* px, float* pz) {
    if (s.region < 0 || s.cellX < 0) return false;
    BuildDoors();
    if (r == s.region && x == s.cellX && y == s.cellY) {
        *wx = x; *wy = y; *px = s.x; *pz = s.z;
        return true;
    }
    std::vector<int>& from = sFrom;
    std::vector<int>& via = sVia;
    if (!SearchOpen(Node(r, x, y), Node(s.region, s.cellX, s.cellY))) {
        // U14: no way the game would let the player take now (a door still hidden by the story); in the target's own
        // region (inside a building), point at the target itself rather than at nothing
        if (r != s.region) return false;
        *wx = s.cellX; *wy = s.cellY; *px = s.x; *pz = s.z;
        return true;
    }
    int goal = Node(s.region, s.cellX, s.cellY);
    int firstDoor = -1;
    for (int c = goal; from[c] != -1; c = from[c])
        if (via[c] >= 0) firstDoor = via[c];
    if (firstDoor < 0) {   // walked all the way: the target itself
        *wx = s.cellX; *wy = s.cellY; *px = s.x; *pz = s.z;
        return true;
    }
    const Door& dr = sDoors[firstDoor];
    *wx = dr.x; *wy = dr.y; *px = dr.px; *pz = dr.pz;
    return true;
}

// The breadth-first search from node `start` until node `goal` is reached: sFrom (the node each was reached from;
// -1 the start, -2 not reached) and sVia (the door taken to reach it; -1 walked). True: the goal was reached.
bool Search(int start, int goal) {
    const int n = kRegions * kGrid * kGrid;
    std::vector<int>& from = sFrom;
    std::vector<int>& via = sVia;
    from.assign(n, -2);
    via.assign(n, -1);
    // U95: in a battle the game's place (mapDatA, mapShort1/2) is the arena's, outside the guide's grid: no way
    if (start < 0 || start >= n || goal < 0 || goal >= n) return false;
    std::vector<int> queue;
    from[start] = -1;
    queue.push_back(start);
    for (size_t q = 0; q < queue.size() && from[goal] == -2; q++) {
        int c = queue[q], cr = c / (kGrid * kGrid), cx = c / kGrid % kGrid, cy = c % kGrid;
        const int d[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        for (auto& k : d) {
            int nx = cx + k[0], ny = cy + k[1];
            if (nx < 0 || ny < 0 || nx >= kGrid || ny >= kGrid || !sCell[cr][nx][ny]) continue;
            int nn = Node(cr, nx, ny);
            if (from[nn] != -2) continue;
            from[nn] = c;
            queue.push_back(nn);
        }
        for (size_t i = 0; i < sDoors.size(); i++) {
            const Door& dr = sDoors[i];
            if (dr.region != cr || dr.x != cx || dr.y != cy || !DoorOpen(dr)) continue;
            int nn = Node(dr.toRegion, dr.toX, dr.toY);
            if (nn < 0 || nn >= n || from[nn] != -2) continue;
            from[nn] = c;
            via[nn] = (int)i;
            queue.push_back(nn);
        }
    }
    return from[goal] != -2;
}

bool SearchOpen(int start, int goal) {
    if (Search(start, goal)) return true;
    sLocksOk = true;
    bool found = Search(start, goal);
    sLocksOk = false;
    return found;
}

// The bearing from the player to place (cell wx, wy; px, pz in it), in world units along x (east) and z (south).
bool Bearing(int wx, int wy, float px, float pz, float* dx, float* dz) {
    if (!gPlayer) return false;
    playerData* p = gPlayer;
    vec3f whole;
    GetActorPosOnWholeMap(&p, &whole);   // (from the centre cell: the per-cell re-basing is in it)
    const GlobalsSub& v = gGlobals.gameVars;
    *dx = (wx - v.mapShort1) * v.mapCellSize.x + px - whole.x;
    *dz = (wy - v.mapShort2) * v.mapCellSize.y + pz - whole.z;
    return true;
}
} // namespace

bool Port_GuideWayFrom(int step, int r, int x, int y, int* wx, int* wy, bool* door) {
    if (step < 0 || step >= kStepCount) return false;
    const PortGuideStep& s = kSteps[step];
    float px, pz;
    if (!Waypoint(s, r, x, y, wx, wy, &px, &pz)) return false;
    if (door) *door = !(*wx == s.cellX && *wy == s.cellY && px == s.x && pz == s.z);
    return true;
}
int Port_GuideDoorCount() { BuildDoors(); return (int)sDoors.size(); }

bool Port_GuideWayBlocker(int step, int r, int x, int y, u16* flag) {
    if (step < 0 || step >= kStepCount) return false;
    const PortGuideStep& s = kSteps[step];
    if (s.region < 0 || s.cellX < 0) return false;
    BuildDoors();
    int goal = Node(s.region, s.cellX, s.cellY);
    sAllOpen = true;
    bool found = Search(Node(r, x, y), goal);
    sAllOpen = false;
    if (!found) return false;
    for (int c = goal; sFrom[c] != -1; c = sFrom[c]) {
        if (sVia[c] < 0) continue;
        const Door& d = sDoors[sVia[c]];
        sLocksOk = true;
        bool open = DoorOpen(d);
        sLocksOk = false;
        if (open) continue;
        // the flag that holds it: the first of the game's tests that fails (a flag of 0 or 1 holds it for good)
        if (d.bits & VOXEL_JumperPak) return false;
        if (!trigger_event_flag_check(d.flagC, d.bits, VOXEL_CheckFlagC)) *flag = d.flagC;
        else if (!trigger_event_flag_check(d.flagA, d.bits, VOXEL_Flag100)) *flag = d.flagA;
        else if (d.secretVal && d.secretFlag && !getEventFlag(d.secretFlag)) *flag = d.secretFlag;
        else return false;
        return *flag > 1;
    }
    return false;
}

bool Port_GuideMapPlace(int step, int* cellX, int* cellY, float* px, float* pz) {
    if (!InGame()) return false;
    const GlobalsSub& v = gGlobals.gameVars;
    return Port_GuideMapPlaceFrom(step, v.mapDatA, v.mapShort1, v.mapShort2, cellX, cellY, px, pz);
}

bool Port_GuideMapPlaceFrom(int step, int r, int x, int y, int* cellX, int* cellY, float* px, float* pz) {
    if (step < 0 || step >= kStepCount) return false;
    const PortGuideStep& s = kSteps[step];
    if (s.region < 0 || s.cellX < 0) return false;
    if (s.region == 0) {   // on the Overworld: its own place
        *cellX = s.cellX; *cellY = s.cellY; *px = s.x; *pz = s.z;
        return true;
    }
    BuildDoors();
    // elsewhere: the last Overworld cell on the way from the player, at the door that leaves it
    int goal = Node(s.region, s.cellX, s.cellY);
    if (SearchOpen(Node(r, x, y), goal)) {
        for (int c = goal; sFrom[c] != -1; c = sFrom[c]) {
            int p = sFrom[c];
            if (p / (kGrid * kGrid) == 0 && sVia[c] >= 0) {   // (the door out of the Overworld toward the goal)
                const Door& d = sDoors[sVia[c]];
                *cellX = d.x; *cellY = d.y; *px = d.px; *pz = d.pz;
                return true;
            }
        }
    }
    // (the way doesn't cross the Overworld, as inside the same town): any Overworld door into the target's region
    for (const Door& d : sDoors)
        if (d.region == 0 && d.toRegion == s.region && DoorOpen(d)) {
            *cellX = d.x; *cellY = d.y; *px = d.px; *pz = d.pz;
            return true;
        }
    return false;
}

bool Port_GuideMapsOn() { return InGame() && Port_EnhanceLevel(PORT_ENH_QUEST_GUIDE) >= 3; }

bool Port_GuideCompassOn() { return InGame() && Port_EnhanceLevel(PORT_ENH_QUEST_GUIDE) >= 2; }

bool Port_GuidePoint(int step, float* dx, float* dz, bool* door) {
    if (!InGame() || !gPlayer || step < 0 || step >= kStepCount) return false;
    const PortGuideStep& s = kSteps[step];
    const GlobalsSub& v = gGlobals.gameVars;
    int wx, wy;
    float px, pz;
    if (!Waypoint(s, v.mapDatA, v.mapShort1, v.mapShort2, &wx, &wy, &px, &pz)) return false;
    if (door) *door = !(wx == s.cellX && wy == s.cellY && px == s.x && pz == s.z);
    return Bearing(wx, wy, px, pz, dx, dz);
}

Gfx* Port_GuideCompassDraw(Gfx* g, vec2f* dir) {
    if (!Port_GuideCompassOn() || !dir) return g;
    if (gGlobals.playerCharStruct.gameStateB != GameStateB_3) return g;
    // the compass's own placing of its letters (Compass::Draw), 25 out from the centre (271, 199): north (-z) at
    // (-ax, az); east (+x) at (-az, -ax), where the picture the code calls W is drawn: the decomp's names for the two
    // pictures are swapped (gCompass->E holds the "W" letter; the screen is right: seen 2026-11-03, a chest at -x
    // stands to the player's right, and the W letter is on the right). So a world direction u lands at
    // (uz ax - ux az, -(ux ax + uz az)): a rotation, the way faced at the top.
    const float cx = 271.0f, cy = 199.0f, radius = 30.0f;
    float ax = dir->x, az = dir->y;
    int drawn = 0;
    for (int i = 0; i < kStepCount && drawn < 3; i++) {
        if (!kSteps[i].main || !Current(kSteps[i])) continue;
        float dx, dz;
        if (!Port_GuidePoint(i, &dx, &dz, nullptr)) continue;
        float len = _sqrtf(dx * dx + dz * dz);
        if (len < 2.0f) continue;   // (there: nothing to point at)
        float ux = dx / len, uz = dz / len;
        float sx = cx + (uz * ax - ux * az) * radius, sy = cy - (ux * ax + uz * az) * radius;
        int x = (int)sx, y = (int)sy;
        u8 a = (u8)(gGlobals.brightness * 255.0f);
        // (2026-12-13, Jeremy: the main quest's crown in place of the gold square, about its size; loaded once, the
        // picture kept for the run)
        static int crownState = -1;   // -1 not asked yet, 0 no mod has it, 1 loaded
        static Borg8Header* crown = nullptr;
        if (crownState < 0) {
            crownState = Port_ModHasPicture(PORT_PICTURE_QUEST_MAIN) ? 1 : 0;
            if (crownState) crown = loadBorg8(PORT_PICTURE_QUEST_MAIN);
            if (!crown || !crown->dat.Width || !crown->dat.Height) crownState = 0;
        }
        if (crownState) {
            const float w = 9.0f, h = 9.0f * crown->dat.Height / crown->dat.Width;   // (the square's width)
            Port_Image2DScope port2d(PORT_2D_HUD);
            g = Borg8_DrawSimple(g, crown, sx - w / 2, sy - h / 2, w / crown->dat.Width, h / crown->dat.Height, 255, 255,
                                 255, a);
            drawn++;
            continue;
        }
        g = DrawRectangle(g, x - 4, y - 4, x + 4, y + 4, 0, 0, 0, (u8)(a * 200 / 255));
        g = DrawRectangle(g, x - 3, y - 3, x + 3, y + 3, 230, 200, 120, a);   // gold: the main path
        drawn++;
    }
    return g;
}

// ---------------------------------------------------------------------------------------------------------------
// V2b: the corner map indoors (Gwernia Castle, Ehud's Tower, Erromon, the mage school, Roog's Cave, the Barrow),
// where no compass is drawn: a gold dot on the map's section (a cell's picture) of the step's target, or of the first
// door on the way (the way's first door is always in the player's own region), placed in the picture by the place in
// the cell; only on the floor shown, inside the map's box.
// Where step `i`'s dot goes on the corner map (screen x, y; `section` the map table's entry). False: not on the
// floor shown, no picture, or off the box.
static bool MinimapDot(int i, int* outX, int* outY, int* section) {
    MiniMap& m = gGlobals.minimap;
    if (!m.active || !m.current || !m.mapdat) return false;
    const GlobalsSub& v = gGlobals.gameVars;
    int wx, wy;
    float px, pz;
    if (!Waypoint(kSteps[i], v.mapDatA, v.mapShort1, v.mapShort2, &wx, &wy, &px, &pz)) return false;
    int found = -1;
    for (u16 k = 0; m.mapdat[k].borg8 != 0; k++)
        if (m.mapdat[k].mapshort1 == wx && m.mapdat[k].mapshort2 == wy && m.mapdat[k].flagIndex == m.floor &&
            m.ShowingSpecialSection(k)) {
            found = k;
            break;
        }
    if (found < 0) return false;   // (another floor, or no picture for that cell)
    // the section's picture size: its own widget if shown, else the current section's
    BaseWidget* pic = m.current;
    for (BaseWidget* w = m.sections; w != NULL; w = w->siblingR)
        if (w->varU8 == found) pic = w;
    float w = pic->GetWidth(), h = pic->GetHeight();
    float fx = v.mapCellSize.x > 0 ? px / v.mapCellSize.x : 0.5f, fz = v.mapCellSize.y > 0 ? pz / v.mapCellSize.y : 0.5f;
    fx = fx < 0 ? 0 : fx > 1 ? 1 : fx;
    fz = fz < 0 ? 0 : fz > 1 ? 1 : fz;
    int x = (int)(m.offsetX + m.mapdat[found].x + fx * w), y = (int)(m.offsetY + m.mapdat[found].y + fz * h);
    *section = found;
    *outX = x;
    *outY = y;
    return !(x < m.mapX + 2 || x > m.mapRight - 2 || y < m.mapY + 2 || y > m.mapBottom - 2);
}

Gfx* Port_GuideMinimapDraw(Gfx* g) {
    if (!Port_GuideCompassOn() || gGlobals.playerCharStruct.gameStateB != GameStateB_3) return g;
    MiniMap& m = gGlobals.minimap;
    if (!m.active || !m.current || !m.mapdat || !m.ShowMinimap) return g;
    int drawn = 0;
    for (int i = 0; i < kStepCount && drawn < 3; i++) {
        if (!kSteps[i].main || !Current(kSteps[i])) continue;
        int x, y, sec;
        if (!MinimapDot(i, &x, &y, &sec)) continue;
        g = DrawRectangle(g, x - 3, y - 3, x + 3, y + 3, 0, 0, 0, 200);
        g = DrawRectangle(g, x - 2, y - 2, x + 2, y + 2, 230, 200, 120, 255);   // gold: the main path
        drawn++;
    }
    return g;
}

void Port_GuideLogMinimap() {
    MiniMap& m = gGlobals.minimap;
    if (!InGame() || !m.active) {
        Port_Log("guide: no corner map here");
        return;
    }
    for (int i = 0; i < kStepCount; i++) {
        if (!kSteps[i].main || !Current(kSteps[i])) continue;
        int x = 0, y = 0, sec = -1;
        bool on = MinimapDot(i, &x, &y, &sec);
        char label[8];
        Port_GuideLabel(&kSteps[i], label);
        Port_Log("guide: corner map (floor %u, shown %u): %s %s (section %d, at %d, %d)", m.floor, m.ShowMinimap,
                 label, on ? "dot drawn" : "no dot", sec, x, y);
    }
}
