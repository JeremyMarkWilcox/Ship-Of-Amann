// PORT (stage V, Q34): the QUEST GUIDE. See include/port/guide.h.
#include "port/guide.h"
#include "port/enhance.h"
#include "port/boot.h"
#include "port/port_log.h"
#include "globals.h"
#include "dialogue/dialoug.h"
#include "game/eventFlag.h"
#include "gameclasses/party.h"
#include "ui/font.h"
#include "world/ZoneEngine.h"
#include <cstdio>
#include <cstring>

Gfx* DrawRectangle(Gfx* gfx, u16 x, u16 y, u16 x1, u16 y1, u8 red, u8 green, u8 blue, u8 alpha);

namespace {
// The steps (research: claude/GUIDE_PLAN.md, from the journal's flags, the dialogues, map objects and code). Changes
// from the draft (Jeremy, 2026-11-02): M16 Pandara optional (the desert gate's riddle can be answered without her:
// dialogue 1187 only offers "consult a friend" with her amulet, flag 234); the Shadow (M41, M42) gets one place in V2.
// The hints say only what the game has told the player when the step appears (Jeremy, 2026-11-03: no spoilers): 18
// were reworded from the research's (names the story hadn't given yet: Edur, Kitarak, Pandara, Captain Amann, Loden,
// Pochanargat, the Oisin portal, the recruits; "the strange spirit" at the start).
// {id, main, hint, needs (all), clear (none), until, region, cellX, cellY, x, z}
const PortGuideStep kSteps[] = {
    {1, true, "Talk to the man on the forest road", {5}, {45}, 0, 0, 9, 8, 15.0f, 76.0f},   // M01 verified
    {2, true, "Follow the road east", {45}, {47}, 0, 0, 8, 8, 61.0f, 5.0f},   // M02 verified
    {3, true, "Leave the hut", {47}, {51}, 0, 6, 5, 3, 5.0f, 9.0f},   // M03 verified
    {4, true, "Go to Gwernia Castle", {51}, {63}, 0, 0, 13, 6, 69.0f, 77.0f},   // M04 verified
    {5, true, "See the King in the throne room", {63}, {67}, 0, 4, 9, 1, 8.0f, 8.0f},   // M05 verified
    {6, true, "Find two companions in the castle", {67}, {5004}, 0, 4, 7, 1, 13.0f, 10.0f},   // M06 verified
    {7, true, "Go to Erromon, the Mirari city", {5004}, {122}, 0, 0, 3, 9, 79.0f, 87.0f},   // M07 verified
    {8, true, "Meet King Txomin", {122}, {140, 166}, 0, 7, 11, 9, 14.0f, 8.0f},   // M08 verified
    {9, true, "Go to the goblin camp", {140}, {154}, 0, 1, 3, 1, 3.0f, 3.0f},   // M09 verified
    {10, true, "Return to King Txomin", {140, 156}, {166}, 0, 7, 11, 9, 15.0f, 10.0f},   // M10 verified
    {107, false, "Have dinner with Yeraza", {156, 169}, {190}, 0, 7, 1, 11, 10.0f, 10.0f},   // O07 verified
    {11, true, "Go to Talewok, south-east", {166}, {204}, 0, 0, 9, 13, 78.0f, 7.0f},   // M11 reasoned
    {12, true, "Ask at the Talewok inn", {204}, {214}, 0, 11, 3, 5, 12.0f, 5.0f},   // M12 verified
    {13, true, "Talk to the Wizard School's gate", {214}, {215}, 0, 0, 8, 13, 18.0f, 10.0f},   // M13 verified
    {14, true, "Talk to Ardra in the Wizard School", {215}, {218}, 0, 11, 11, 1, 7.0f, 10.0f},   // M14 verified
    {15, true, "Find the Amaranth in the Dryad forest", {218}, {222}, 0, 0, 8, 12, 27.0f, 4.0f},   // M15 verified
    {16, false, "Find the Dryad Queen", {218}, {231}, 0, 0, 7, 12, 58.0f, 52.0f},   // M16 verified
    {17, true, "Bring the Amaranth to Ardra", {222}, {240}, 0, 11, 11, 1, 6.0f, 6.0f},   // M17 verified
    {18, true, "Go to Port Saiid, in the west", {240}, {250}, 0, 0, 3, 15, 49.0f, 15.0f},   // M18 verified
    {19, true, "Find a ship's captain", {250}, {275, 277}, 0, 2, 1, 1, 4.0f, 9.0f},   // M19 verified
    {20, true, "Find the scroll under the city", {250}, {276}, 0, 2, 5, 1, 16.0f, 12.0f},   // M20 verified
    {21, true, "Get the lighthouse keeper's key", {250}, {285}, 0, 0, 5, 15, 12.0f, 48.0f},   // M21 verified
    {22, true, "Light the lighthouse", {276, 285}, {286}, 0, 3, 1, 5, 1.0f, 3.0f},   // M22 verified
    {23, true, "Tell the captain the lighthouse is lit", {277}, {278}, 0, 0, 3, 15, 72.0f, 84.0f},   // M23 verified
    {24, true, "Board the captain's ship", {278}, {3210}, 0, 0, 3, 15, 77.0f, 84.0f},   // M24 verified
    {25, true, "Explore the island the storm hit", {3210}, {308}, 0, 0, 4, 22, 94.0f, 94.0f},   // M25 reasoned
    {26, true, "Find Cradawgh on his island", {308}, {320}, 0, 0, 1, 22, 46.0f, 29.0f},   // M26 verified
    {27, true, "Sail back with Captain Amann", {320}, {323}, 0, 0, 1, 22, 84.0f, 82.0f},   // M27 verified
    {28, true, "Return to Ardra in Talewok", {321, 327, 335}, {343}, 0, 11, 11, 1, 8.0f, 5.0f},   // M28 verified
    {29, true, "Find Tamberlain in Terminor", {343}, {372}, 0, 8, 7, 1, 60.0f, 108.0f},   // M29 verified
    {30, true, "Meet Niesen at the Terminor inn", {320}, {412}, 0, 8, 3, 5, 12.0f, 10.0f},   // M30 verified
    {31, true, "Go to Shamsuk's tower", {403, 412}, {438}, 0, 0, 16, 17, 78.0f, 49.0f},   // M31 verified
    {32, true, "Climb to the top of the tower", {438}, {2133}, 0, 12, 7, 17, 65.0f, 61.0f},   // M32 verified
    {33, true, "Defeat Shamsuk", {2133}, {458}, 0, 0, 9, 8, 2.0f, 38.0f},   // M33 verified
    {34, true, "Solve the riddle of the desert gate", {458, 477}, {480}, 0, 0, 16, 24, 4.0f, 78.0f},   // M34 verified
    {35, true, "Speak with Zaratas in Ugarit", {480}, {518}, 0, 13, 15, 3, 26.0f, 16.0f},   // M35 verified
    {36, true, "Find the sword Fate", {518}, {548}, 0, 14, 3, 3, 12.0f, 12.0f},   // M36 verified
    {37, true, "Defeat the Barrow's seven guardians", {518}, {4279}, 0, 9, 4, 1, 3.0f, 7.0f},   // M37 reasoned
    {38, true, "Defeat Lugash under the Barrow", {548, 4279}, {533}, 0, 9, 7, 3, 21.0f, 13.0f},   // M38 verified
    {39, true, "Take the Horn of Kynon", {533}, {552}, 0, 9, 8, 3, 18.0f, 21.0f},   // M39 verified
    {40, true, "Return to Zaratas", {551}, {560}, 0, 13, 15, 3, 36.0f, 11.0f},   // M40 verified
    {41, true, "Meet the Shadow", {560}, {563}, 0, 0, -1, -1, -1.0f, -1.0f},   // M41 verified
    {42, true, "Join with the Shadow", {563}, {566}, 0, 0, -1, -1, -1.0f, -1.0f},   // M42 reasoned
    {43, true, "Find the dragon Rooughah", {566}, {587}, 0, 10, 1, 3, 7.0f, 19.0f},   // M43 verified
    {44, true, "Return to Gwernia Castle", {588}, {595}, 0, 0, 13, 6, 69.0f, 70.0f},   // M44 reasoned
    {45, true, "Find Sheridan in the castle", {595}, {597}, 0, 4, 1, 1, 62.0f, 47.0f},   // M45 verified
    {46, true, "Face what waits in the castle", {597}, {598}, 0, 4, 1, 1, 66.0f, 14.0f},   // M46 verified
    {101, false, "Look around the forest road", {5}, {9}, 6, 0, 8, 8, 89.0f, 3.0f},   // O01 verified
    {102, false, "Talk to the traveller by the road", {51, 53}, {62, 67}, 7, 0, 9, 8, 79.0f, 52.0f},   // O02 verified
    {103, false, "Find Trahern's sword", {67}, {87}, 0, 4, 11, 5, -1.0f, -1.0f},   // O03 verified
    {104, false, "Look at the camp south of the castle", {67}, {58}, 8, 0, 13, 8, 50.0f, 76.0f},   // O04 verified
    {105, false, "Oriana's visitor", {98}, {101}, 8, 6, 5, 3, 4.0f, 6.0f},   // O05 verified
    {106, false, "Someone in Erromon may join you", {131}, {375}, 0, 6, 9, 7, 11.0f, 17.0f},   // O06 verified
    {108, false, "A traveller to the west may join you", {245}, {247}, 0, 0, 4, 14, 52.0f, 12.0f},   // O08 verified
    {109, false, "Someone in Port Saiid may join you", {250}, {265}, 0, 2, 1, 7, 11.0f, 9.0f},   // O09 verified
    {110, false, "The cave letter", {292}, {295}, 24, 2, 5, 1, 23.0f, 10.0f},   // O10 verified
    {111, false, "Defeat the trolls on the road", {400}, {399}, 0, 0, 13, 21, 62.0f, 16.0f},   // O11 verified
    {112, false, "Find the zombies in the bog", {391}, {392}, 0, 0, 12, 17, 36.0f, 62.0f},   // O12 verified
    {113, false, "Find Elisheva's tomb", {398}, {429}, 0, 6, 11, 5, 24.0f, 12.0f},   // O13 verified
    {114, false, "Meet the stranger to the south", {351}, {360}, 0, 0, 9, 19, 67.0f, 15.0f},   // O14 reasoned
    {115, false, "Two in Terminor may join you", {458}, {380, 382}, 0, 8, 3, 5, 16.0f, 11.0f},   // O15 verified
    {116, false, "Someone in Ugarit may join you", {458}, {523}, 0, 13, 5, 9, 29.0f, 18.0f},   // O16 verified (V1: needs 458, Shamsuk defeated, so it waits for the desert; the draft had none)
    {117, false, "Someone in Terminor may join you", {551}, {574}, 0, 8, 3, 5, 10.0f, 5.0f},   // O17 verified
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
u64 MainSignature() {
    u64 sig = 0;
    for (int i = 0; i < kStepCount; i++)
        if (kSteps[i].main && Current(kSteps[i])) sig |= 1ull << kSteps[i].id;
    return sig;
}
} // namespace

bool Port_GuideOn() { return InGame() && Port_Enhanced(PORT_ENH_QUEST_GUIDE); }
int Port_GuideStepCount() { return kStepCount; }
const PortGuideStep* Port_GuideStep(int i) { return i >= 0 && i < kStepCount ? &kSteps[i] : nullptr; }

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
        Port_Log("guide:   %c%02d %s: %s", s.main ? 'M' : 'O', s.main ? s.id : s.id - 100, s.main ? "main" : "optional", s.hint);
    }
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
    for (int k = 0; k < n; k++) {
        char text[64];
        snprintf(text, sizeof text, "NEXT: %s", kSteps[cur[k]].hint);
        char* words[16];
        int count = 0;
        for (char* t = strtok(text, " "); t && count < 16; t = strtok(nullptr, " ")) words[count++] = t;
        int w = 0;
        for (int i = 0; i < count; i++) w += Font::GetWidthScaled(font_pointer, words[i], scale) + (i ? gap : 0);
        int x0 = 160 - w / 2 - 3, x1 = 160 + w / 2 + 3, y = y0 + 11 * k;
        g = DrawRectangle(g, x0, y, x1, y + 11, 0, 0, 0, (u8)(a * 160 / 255));
        int x = x0 + 3;
        for (int i = 0; i < count; i++) {
            font_pointer->col.R = 230;   // gold: the main path
            font_pointer->col.G = 200;
            font_pointer->col.B = 120;
            font_pointer->col.A = a;
            Font::PrintMain(font_pointer, &g, words[i], x, y + 1, 0, 320, 0, 0, 320, 240, scale, scale);
            x += Font::GetWidthScaled(font_pointer, words[i], scale) + gap;
        }
    }
    return g;
}
