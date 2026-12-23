// PORT (stage U33, Q36): CART TRAVEL. See include/port/cart_travel.h.
#include "port/cart_travel.h"
#include "port/enhance.h"
#include "port/port_log.h"
#include "port/tools.h"
#include "globals.h"
#include "borg/borg9.h"
#include "borg/borg9/b9voxel.h"
#include "borg/borg9/b9phys.h"
#include "world/ZoneEngine.h"
#include "world/world.h"
#include "world/vobjects.h"   // (TrekTextPopup)
#include "world/wander.h"     // (U107) the carter sent away
#include "game/eventFlag.h"
#include "dialogue/dialoug.h"
#include "gameclasses/party.h"
#include "gameclasses/entity.h"
#include "gameclasses/CharSkills.h"
#include "ui/widgets/WidgetChoiceDia.h"
#include "ui/widgets/WidgetText.h"
#include "ui/widgets/handler.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>

namespace {

constexpr u32 kCartModel = 3246;    // the cart by Gwernia's statue (Overworld (13, 7) object 56)
constexpr u32 kCartFarModel = 3248; // its far model
constexpr u16 kCarter = 0x0204;     // the Male Commoner
constexpr u32 kFarePerCell = 10;
constexpr u32 kCellsPerHour = 4;
constexpr int kPercentPerPoint = 5; // Merchant: off for each point
constexpr int kMostOff = 30;        // the shops' limit (PORT_BARTER_FLOOR)

struct Town {
    const char* name;
    u32 file;          // the cell's map (Borg 9) file
    u16 cellX, cellY;  // Overworld
    u16 flag;          // reached
    float cartX, cartZ, cartTurn;   // the cart (its turn about y, radians)
    float carterX, carterZ;         // the carter's spot
    float arriveX, arriveZ;         // where a trip puts the party
    float groundY;                  // about the ground's height there (the warp looks down from just above it)
};

// (the spots: open flat ground by the road in, from the cells' map data; Jeremy approves them on screenshots)
const Town kTowns[] = {
    // U109: the bluff south of the village, by the tree (Jeremy's report 2026-12-09-204008). U110 (his report
    // 2026-12-09-205347, "He has been to there though"): Gwernia is home, its cart there from the start: flag 1, which
    // always reads set (IsObjectShown, VoxelObjectIsVisible, getEventFlag). It was 63, set only by the castle's
    // return scene (dialogue 923, the quest guide's M04), so the village and the bluff had no cart until then.
    {"Gwernia",    4247, 13,  8,   1, 61.5f, 21.0f, 0.0f, 62.0f, 24.5f, 58.2f, 19.8f, -25.8f},
    {"Erromon",    3841,  3,  9, 122, 81.0f, 66.0f, 0.0f, 78.0f, 68.5f, 76.0f, 66.0f,   2.0f},   // inside the south gate
    {"Talewok",    4537,  9, 13, 204, 64.0f, 30.0f, 0.0f, 61.0f, 32.5f, 59.0f, 30.0f, -24.0f},   // below the north gate
    {"Port Saiid", 4527,  3, 15, 250, 40.0f, 24.0f, 0.0f, 43.0f, 26.5f, 45.0f, 24.0f, -27.0f},   // the square by the north road
    {"Terminor",   4100,  9, 19, 372, 63.0f, 31.0f, 0.0f, 60.0f, 33.5f, 58.0f, 31.0f, -12.0f},   // before the city gate
    {"Ugarit",     4499, 19, 27, 518,  9.0f, 82.0f, 0.0f, 12.0f, 84.5f, 14.0f, 82.0f,  11.0f},   // before the city gate
};
constexpr int kTownCount = (int)(sizeof kTowns / sizeof kTowns[0]);

// The height of triangle <p> at (x, z), or false when (x, z) isn't over it.
bool TriangleHeightAt(const borg9_phys& p, float x, float z, float* y) {
    const vec3f &a = *p.verts[0], &b = *p.verts[1], &c = *p.verts[2];
    float d = (b.z - c.z) * (a.x - c.x) + (c.x - b.x) * (a.z - c.z);
    if (d < 1e-6f && d > -1e-6f) return false;
    float l1 = ((b.z - c.z) * (x - c.x) + (c.x - b.x) * (z - c.z)) / d;
    float l2 = ((c.z - a.z) * (x - c.x) + (a.x - c.x) * (z - c.z)) / d;
    float l3 = 1.0f - l1 - l2;
    if (l1 < -1e-4f || l2 < -1e-4f || l3 < -1e-4f) return false;
    *y = l1 * a.y + l2 * b.y + l3 * c.y;
    return true;
}
// The highest solid floor under (x, z) within 4 of `hint` (the hint when there is none).
float Ground(const Borg9Data* d, float x, float z, float hint) {
    float best = hint;
    bool found = false;
    for (u32 i = 0; i < d->borghpys_count; i++) {
        const borg9_phys& p = d->phys_pointer[i];
        if ((p.flags & B9Phys_0001) || p.normal.y < 0.5f) continue;
        float y;
        if (!TriangleHeightAt(p, x, z, &y) || y < hint - 4.0f || y > hint + 4.0f) continue;
        if (!found || y > best) best = y;
        found = true;
    }
    return best;
}

// The cart's object number on a map with a carter, or -1 (the three are the map's last objects).
int CartIndex(const Borg9Data* map) {
    if (!map || !map->voxelObjs || map->voxelObjCount < 3) return -1;
    const voxelObject& carter = map->voxelObjs[map->voxelObjCount - 1];
    if (carter.header.type != VOXEL_MonsterParty || carter.monster.borg_13 != kPortCartMarker) return -1;
    const voxelObject& cart = map->voxelObjs[map->voxelObjCount - 3];
    if (cart.header.type != VOXEL_Scene || cart.scene.borgArray[0].borgIndex != kCartModel) return -1;
    return map->voxelObjCount - 3;
}

int sAskingTown = -1;   // the carter whose box is open
int sTripTo = -1;       // a trip chosen, made once the box has closed
int sTripFrom = -1;
int sWarnTown = -1;     // (U108) the carter whose box opens once the one-time warning's popup has closed

// (U108, S5-A1) Potions and spells running on the living members that run down with time (a spell of timer 0xFFFFFFFF
// never ends: not counted)
int RunningEffects() {
    if (!PARTY) return 0;
    int n = 0;
    for (u16 i = 0; i < MAXPARTY; i++) {
        CharSheet* c = PARTY->Members[i];
        if (!c || Entity::isDead(c)) continue;
        if (c->potionEffects)
            for (int k = 0; k < POTION_FXMAX; k++) n += c->potionEffects[k] != NULL;
        if (c->effects)
            for (int k = 0; k < MAGIC_FXMAX; k++) n += c->effects[k] != NULL && c->effects[k]->timer != 0xFFFFFFFF;
    }
    return n;
}
const char* const kCartWarning = "A ride takes hours: potions and spells wear off on the way, as they would on foot.";
void OpenBox(int town);   // (U108) the carter's choice box (below)

int BestMerchant() {
    int best = 0;
    if (!PARTY) return 0;
    for (u32 i = 0; i < MAXPARTY; i++) {
        CharSheet* m = PARTY->Members[i];
        if (!m || Entity::isDead(m)) continue;
        int s = m->Skills->getModdedSkill(SKILL_Merchant);
        if (s > best) best = s;
    }
    return best;
}

BaseWidget* Go(BaseWidget*, BaseWidget* entry) {
    if (sAskingTown < 0 || !entry) return NULL;
    int to = entry->varU16;
    u32 fare, hours, cells;
    int off;
    if (!Port_CartFare(sAskingTown, to, BestMerchant(), &fare, &hours, &cells, &off)) return NULL;
    if (!PARTY || PARTY->Gold < fare) {
        Port_Log("cart travel: %s: not enough gold (%u of %u)", kTowns[to].name, PARTY ? PARTY->Gold : 0, fare);
        sAskingTown = -1;   // (the box closes on any line: the carter says why)
        static char why[80];
        snprintf(why, sizeof why, "\"%u gold to %s, and not a coin less.\"", fare, kTowns[to].name);
        TrekTextPopup(why);
        return NULL;
    }
    Port_Log("cart travel: %s chosen", kTowns[to].name);
    sTripFrom = sAskingTown;
    sTripTo = to;
    sAskingTown = -1;
    return NULL;
}

BaseWidget* Stay(BaseWidget*, BaseWidget*) {
    if (sAskingTown >= 0) Port_Log("cart travel: Stay");
    sAskingTown = -1;
    return NULL;
}

} // namespace

int Port_CartTownCount() { return kTownCount; }
const char* Port_CartTownName(int town) { return town >= 0 && town < kTownCount ? kTowns[town].name : "?"; }

bool Port_CartFare(int from, int to, int merchant, u32* fare, u32* hours, u32* cells, int* percentOff) {
    if (from < 0 || from >= kTownCount || to < 0 || to >= kTownCount || from == to) return false;
    int dx = abs((int)kTowns[from].cellX - (int)kTowns[to].cellX), dy = abs((int)kTowns[from].cellY - (int)kTowns[to].cellY);
    u32 n = (u32)(dx > dy ? dx : dy);
    int off = merchant > 0 ? merchant * kPercentPerPoint : 0;
    if (off > kMostOff) off = kMostOff;
    u32 base = n * kFarePerCell;
    *cells = n;
    *percentOff = off;
    *fare = (base * (u32)(100 - off) + 50) / 100;   // (rounded to the nearest gold)
    *hours = (n + kCellsPerHour - 1) / kCellsPerHour;
    if (*hours < 1) *hours = 1;
    return true;
}

int Port_CartAddObjects(u32 index, Borg9Data* map) {
    if (!Port_Enhanced(PORT_ENH_CART_TRAVEL) || !map || !map->voxelObjs) return 0;
    int town = -1;
    for (int t = 0; t < kTownCount; t++)
        if (kTowns[t].file == index) town = t;
    if (town < 0) return 0;
    if (CartIndex(map) >= 0) return 0;   // (already there)
    u16 n = map->voxelObjCount;
    if (map->voxelObjs[n].header.type != kPortMapRoomMark) {   // (a file whose converter left no room: a mod's?)
        Port_Log("cart travel: map %u has no room for the cart", index);
        return 0;
    }
    const Town& T = kTowns[town];
    voxelObject* cart = &map->voxelObjs[n];
    voxelObject* spot = &map->voxelObjs[n + 1];
    voxelObject* carter = &map->voxelObjs[n + 2];
    memset(cart, 0, sizeof(voxelObject) * 3);
    for (voxelObject* v : {cart, spot, carter}) v->header.LinkID[0] = v->header.LinkID[1] = 0xFFFF;

    // the cart: as Gwernia's (its origin on the ground; the near model to 10, the far one to 30)
    float ground = Ground(map, T.cartX, T.cartZ, T.groundY);
    cart->header.pos = {T.cartX, ground, T.cartZ};
    cart->header.size = 30.0f;
    cart->header.Bitfeild = 0x4300;   // Gwernia's 0x43C0 without VOXEL_CheckFlagC (shown once flag C is set) and the
                                      // Expansion Pak bit (always there on PC)
    cart->header.type = VOXEL_Scene;
    cart->header.flagC = T.flag;
    cart->scene.borgArray[0].renderProx = 10.0f;
    cart->scene.borgArray[0].borgIndex = kCartModel;
    cart->scene.borgArray[1].renderProx = 30.0f;
    cart->scene.borgArray[1].borgIndex = kCartFarModel;
    cart->scene.rotation = {0.0f, T.cartTurn, 0.0f};
    cart->scene.scale = {1.0f, 1.0f, 1.0f};
    cart->scene.BorgCount = 2;
    cart->scene.sceneflags = 0;   // (as Gwernia's: faded when it stands between the camera and the player)

    // the carter's spot: he goes there and stays (a wander node that leads to itself)
    float carterY = Ground(map, T.carterX, T.carterZ, T.groundY);
    spot->header.pos = {T.carterX, carterY, T.carterZ};
    spot->header.Bitfeild = 0x0380;   // (as the game's nodes)
    spot->header.type = VOXEL_WanderNode;
    spot->wander.wanderRadius = 1.0f;
    spot->wander.Timer = 600;
    spot->wander.nodeflags = WANDER_MOVE;
    spot->wander.NodeSiblings[0] = spot->wander.NodeSiblings[1] = n + 1;

    // the carter: a talking NPC (shown once flag A is set), whose "dialogue" is the marker
    carter->header.pos = spot->header.pos;
    carter->header.size = 4.0f;
    carter->header.Bitfeild = 0x0080;
    carter->header.type = VOXEL_MonsterParty;
    carter->header.flagA = T.flag;
    carter->monster.entityID = (ItemID)kCarter;
    carter->monster.unk0x2c = (ItemID)kCarter;
    carter->monster.globalLoot = (ItemID)(town + 1);   // (his town; a talker has no loot)
    carter->monster.minsize = carter->monster.maxsize = 1;
    carter->monster.wanderNode = n + 1;
    carter->monster.borg_13 = kPortCartMarker;

    map->voxelObjCount = n + 3;
    Port_Log("cart travel: the cart and carter of %s added to map %u (objects %u-%u)", T.name, index, n, n + 2);
    return 3;
}

bool Port_CartHidden(const voxelObject* v) {
    return v && v->header.type == VOXEL_MonsterParty && v->monster.borg_13 == kPortCartMarker &&
           !Port_Enhanced(PORT_ENH_CART_TRAVEL);
}

bool Port_CartTalk(voxelObject* v) {
    if (!v || v->header.type != VOXEL_MonsterParty || v->monster.borg_13 != kPortCartMarker) return false;
    if (!Port_Enhanced(PORT_ENH_CART_TRAVEL)) {   // (U107, S5-A2) the row turned off since the town loaded: no trips
        Port_Log("cart travel: the row is off: the carter says nothing");
        return true;
    }
    int town = (int)v->monster.globalLoot - 1;
    if (town < 0 || town >= kTownCount) return true;
    if (sAskingTown >= 0 || sTripTo >= 0 || sWarnTown >= 0) return true;   // (the box is up, or a trip on its way)
    // (U108, S5-A1) once a game, while a potion or spell runs on the party: the popup first, then the box
    if (!getEventFlag(kPortCartWarnedFlag) && RunningEffects() > 0) {
        setEventFlag(kPortCartWarnedFlag, true);
        sWarnTown = town;
        TrekTextPopup(kCartWarning);
        Port_Log("cart travel: the one-time warning (%d potions and spells running): \"%s\"", RunningEffects(), kCartWarning);
        return true;
    }
    OpenBox(town);
    return true;
}

namespace {
void OpenBox(int town) {
    int merchant = BestMerchant();
    int count = 0, offShown = 0;
    int list[kTownCount];
    for (int t = 0; t < kTownCount; t++)
        if (t != town && getEventFlag(kTowns[t].flag)) list[count++] = t;
    static char text[160];
    u32 gold = PARTY ? PARTY->Gold : 0;
    if (count == 0) snprintf(text, sizeof text, "\"I drive between the towns, but you know of none other yet.\"");
    else {
        u32 f, h, c;
        Port_CartFare(town, list[0], merchant, &f, &h, &c, &offShown);
        snprintf(text, sizeof text, "\"Where to?\"  (%u gold)", gold);
        if (offShown && Port_Enhanced(PORT_ENH_PRICE_DETAILS))
            snprintf(text + strlen(text), sizeof text - strlen(text), "  Merchant -%d percent", offShown);
    }
    Port_Log("cart travel: the carter of %s asks (%d towns, gold %u, Merchant %d)", kTowns[town].name, count, gold, merchant);
    sAskingTown = town;
    Color32 color = {0xE1, 0xFF, 0xE1, 0xFF};   // (the one-way warning's light green)
    WidgetChoiceDia* menu = new WidgetChoiceDia((u16)(count + 1), text, 220, &color, &color, 1, 10, 0);
    for (int i = 0; i < count; i++) {
        u32 fare, hours, cells;
        int off;
        Port_CartFare(town, list[i], merchant, &fare, &hours, &cells, &off);
        char line[64];
        snprintf(line, sizeof line, "%s: %u gold, %u hour%s", kTowns[list[i]].name, fare, hours, hours == 1 ? "" : "s");
        BaseWidget* entry = WTextSafe(line);
        entry->varU16 = (u16)list[i];
        entry->AButtonFunc = Go;
        if (gold < fare) entry->SetColor(0x80, 0x80, 0x80, 0xFF);   // (can't afford it)
        menu->AppendScrollMenu(entry);
        Port_Log("cart travel:   %s, %u cells: %u gold%s, %u hours", kTowns[list[i]].name, cells, fare, gold < fare ? " (too dear)" : "", hours);
    }
    BaseWidget* stay = WTextSafe("Stay");
    stay->AButtonFunc = Stay;
    menu->AppendScrollMenu(stay);
    menu->Update();
    WHANDLE->AddWidget(menu);
}
} // namespace

// (U107, S5-A2) The row turned off while a town with a cart is loaded: its carter goes at once (his wanderer and actor
// freed, his object made inactive; some_monster_check keeps him hidden at any later activation). The cart itself isn't
// drawn with the row off, and the next load adds neither.
static bool sCartersSent = false;   // a carter was sent away this session (BringCartersBack looks only then)
static void SendCartersAway() {
    GlobalsSub* vars = &gGlobals.gameVars;
    WanderManager* wander = &gGlobals.wander;
    for (int row = 0; row < 3; row++)
        for (int column = 0; column < 3; column++) {
            ZoneDat* cell = &vars->ZoneDatMtx[row][column];
            if (!cell->mapPointer) continue;
            Borg9Data* map = &cell->mapPointer->dat;
            int cart = CartIndex(map);
            if (cart < 0) continue;
            u16 index = (u16)(cart + 2);
            voxelObject* carter = &map->voxelObjs[index];
            u16 w = carter->monster.wandererIndex;
            if (wander->wanderSubstructs && w < (u16)wander->wanderersmax) {
                Wanderer* who = &wander->wanderSubstructs[w];
                if (who->isActive && who->VoxelIndex == index && (u32)who->MapTally == cell->MapTally) {
                    FreeWanderer(wander, who);
                    Port_Log("cart travel: the row is off: the carter of map %u sent away", (unsigned)cell->borg9_id);
                    sCartersSent = true;
                }
            }
            SetVoxelActive(carter, false);
        }
}

// The row turned on again while such a town is still loaded: the carter comes back (his object active again and a wanderer
// made for it, as the cell's load does), so the cart doesn't stand there without him until the next load.
static void BringCartersBack() {
    if (!sCartersSent) return;
    GlobalsSub* vars = &gGlobals.gameVars;
    WanderManager* wander = &gGlobals.wander;
    if (!wander->wanderSubstructs) return;
    bool left = false;
    for (int row = 0; row < 3; row++)
        for (int column = 0; column < 3; column++) {
            ZoneDat* cell = &vars->ZoneDatMtx[row][column];
            if (!cell->mapPointer) continue;
            Borg9Data* map = &cell->mapPointer->dat;
            int cart = CartIndex(map);
            if (cart < 0) continue;
            u16 index = (u16)(cart + 2);
            voxelObject* carter = &map->voxelObjs[index];
            if ((carter->header.Bitfeild & VOXEL_Active) || !IsObjectShown(carter->header.flagA, carter->header.Bitfeild)) continue;
            if (wander->wanderers >= wander->wanderersmax || PHANDLE.playerCount >= PHANDLE.max_player) { left = true; continue; }
            SetVoxelActive(carter, true);
            AllocWanderer(wander, index, cell->MapTally, cell->index);
            Port_Log("cart travel: the row is on again: the carter of map %u is back", (unsigned)cell->borg9_id);
        }
    sCartersSent = left;
}

void Port_CartFrame() {
    if (!Port_Enhanced(PORT_ENH_CART_TRAVEL)) SendCartersAway();   // (U107, S5-A2)
    else BringCartersBack();
    if (sAskingTown >= 0 && !WHANDLE->GetTail()) {   // the box closed with B
        Port_Log("cart travel: the box closed (B)");
        sAskingTown = -1;
    }
    // (U108) the one-time warning's popup closed: the carter's box
    if (sWarnTown >= 0 && !WHANDLE->GetTail() && Port_ToolsTrekPopup() == 0 && !isDialougeMode()) {
        int town = sWarnTown;
        sWarnTown = -1;
        if (Port_Enhanced(PORT_ENH_CART_TRAVEL)) OpenBox(town);
    }
    if (sTripTo < 0) return;
    if (WHANDLE->GetTail() || Port_ToolsTrekPopup() != 0 || isDialougeMode() || !PARTY || !TerrainPointer) return;
    int from = sTripFrom, to = sTripTo;
    sTripFrom = sTripTo = -1;
    u32 fare, hours, cells;
    int off;
    if (!Port_CartFare(from, to, BestMerchant(), &fare, &hours, &cells, &off) || PARTY->Gold < fare) return;
    PARTY->Gold -= fare;
    // the clock moves on the trip's hours (U108: the party's potions and spells with it, below)
    s32 ticks = (s32)(hours * HOURS(1) / (TerrainPointer->daySpeed ? TerrainPointer->daySpeed : 1));
    u8 hourWas = World::GetHour(TerrainPointer), minuteWas = World::GetMinute(TerrainPointer);
    World::IncGameTime(TerrainPointer, ticks);
    // (U108, S5-A1) the party's potions and spells run down with the hours, as on foot (TickGameTime) and at camp
    // (CampHeal): the same ticks. Damage over time ticks once at most and never kills (IncEnchantments, as at camp).
    int running = RunningEffects();
    for (u16 i = 0; i < MAXPARTY; i++)
        if (PARTY->Members[i]) Entity::IncEffects(PARTY->Members[i], NULL, (u32)ticks);
    Port_Log("cart travel: the party's potions and spells run down %u hours (%d running)", hours, running);
    const Town& T = kTowns[to];
    Port_Log("cart travel: %s to %s, %u cells: %u gold (Merchant -%d percent), %u hours (%02u:%02u -> %02u:%02u)", kTowns[from].name,
             T.name, cells, fare, off, hours, hourWas, minuteWas, World::GetHour(TerrainPointer), World::GetMinute(TerrainPointer));
    Port_ToolsRequestWarp(0, T.cellX, T.cellY, T.arriveX, T.arriveZ, T.groundY + 0.5f);
}

Gfx* Port_CartRender(Gfx* g, vec3f* pos) {
    if (!Port_Enhanced(PORT_ENH_CART_TRAVEL)) return g;
    GlobalsSub* vars = &gGlobals.gameVars;
    for (int row = 0; row < 3; row++)
        for (int column = 0; column < 3; column++) {
            ZoneDat* cell = &vars->ZoneDatMtx[row][column];
            if (!cell->mapPointer) continue;
            Borg9Data* map = &cell->mapPointer->dat;
            int cart = CartIndex(map);
            if (cart < 0) continue;
            u16 index = (u16)cart;
            CollideSection list = {};
            list.voxelIndecies = &index;
            list.voxelSceneCount = 1;
            // (the cell's offset from the centre, negated, as RenderZones passes it: Port_FarSceneryRender's)
            float camX = -(float)(row - 1) * vars->mapCellSize.x;
            float camZ = -(float)(column - 1) * vars->mapCellSize.y;
            g = RenderVoxelScenesList(g, map, pos, &list, camX, camZ);
        }
    return g;
}
