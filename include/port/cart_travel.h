// PORT (stage U33, Q36): CART TRAVEL. Code: src/port/cart_travel.cpp.
//
// A carter and his cart stand by the road into each of the six towns (Overworld cells, found in the map data and
// chosen by Claude, 2026-11-06; Jeremy approves them on screenshots):
//   Gwernia (13, 7)   flag 63      Erromon (3, 9)     flag 122     Talewok (9, 13)   flag 204
//   Port Saiid (3, 15) flag 250    Terminor (9, 19)   flag 372     Ugarit (19, 27)   flag 518
// (the flag: the story's arrival there, as the quest guide reads it; a town's cart shows once it is set, and only
// such towns are offered). The cart is model 3246 (3248 from afar), the one by the statue in Gwernia's village
// (Jeremy picked it: Overworld (13, 7) object 56, whose reach and bits are copied; 9 in the game; a first try took
// 3281, a thin decoration of the castle grounds); the carter is avatar 0204, the Male
// Commoner, the townsman 31 of the game's talking NPCs are (Jeremy picked him: the shopkeeper of Gwernia's shop,
// GwerniaInteriors (1, 1) STAI01, wears the same model, 10160; 0231 is the Mirari Male).
//
// Talking to the carter opens a choice box (the one-way warning's, port/no_return.h): every other town reached, with
// its fare and hours; one you can't afford is grey. The fare is 10 gold a cell, counting the longer of the two
// distances between the carts' cells, less 5 percent for each point of the party's best Merchant skill (a living
// member's, as shops look for it), at most 30 percent off (the shops' limit). PRICE DETAILS says what Merchant did.
// The trip takes 1 hour for each 4 cells (rounded up): the clock moves on as at camp (no other timer runs), the
// gold is paid, and the party is put by the other town's carter (the warp tool's way: a loaded game's arrival).
//
// The objects: the cell converter leaves room for kPortMapSpareObjects more map objects after every map's own
// (src/port/borg/convert_b9.cpp, marked kPortMapRoomMark), and with the row on, a town cell's map gets three when it
// loads (Port_PatchMap): the cart (a scene object; scenery is drawn from the map's section lists, which can't grow, so
// Port_CartRender draws it after the cell's own), the carter's standing spot (a wander node) and the carter (a
// talking NPC whose dialogue number is kPortCartMarker; no dialogue file has it). Nothing is saved: the row makes
// them again at every load. ORIGINAL (the default): no carts.
#pragma once
#include "typedefs.h"
union Gfx;   // (libultra's gbi.h)
struct Borg9Data;
struct voxelObject;
struct vec3f;

constexpr u32 kPortMapSpareObjects = 4;   // the room after every map's objects
constexpr u16 kPortMapRoomMark = 0x7E57;  // the first spare slot's type, as converted: room is there
constexpr u32 kPortCartMarker = 0xCA27;   // the carter's dialogue number (the Borg listing has 14,585 files)
// U108 (sweep 5 S5-A1; Jeremy 2026-12-09: "fix so it drains ... a popup (1) time is enough of a warning"): a ride's
// hours run the party's potions and spells down, as on foot and at camp (the trip moved only the clock, so a potion
// drunk before a ride lasted through it). Once a game, the first time a carter is asked while a potion or spell runs
// on the party, a popup says so before his box: this event flag remembers it (free in the game's data: the data check;
// the port takes its flags from 4990 down).
constexpr u16 kPortCartWarnedFlag = 4980;

// Port_PatchMap: add the cart, the spot and the carter to town cell map file `index` (the row on, room there, not
// already added). Returns how many objects it added.
int Port_CartAddObjects(u32 index, Borg9Data* map);
// monsterpary_func: is this the carter? Then his choice box is open (true): no conversation. (U107, S5-A2) With the row
// off he says nothing (true still: the object isn't a fight).
bool Port_CartTalk(voxelObject* v);
// U107 (sweep 5 S5-A2; Jeremy 2026-12-09: "we should hide the cart and carter"): the carter of a map loaded with the row
// on, while the row is off (some_monster_check: not shown). The cart isn't drawn then (Port_CartRender), and
// Port_CartFrame sends away a carter already standing there.
bool Port_CartHidden(const voxelObject* v);
// RenderZones, after the scenery: the carts of the loaded cells.
Gfx* Port_CartRender(Gfx* g, vec3f* pos);
// ProcessVoxelObjects: a chosen trip starts once the box has closed.
void Port_CartFrame();

// For the data check: the fare and hours between towns `from` and `to` (0-5) with Merchant skill `merchant`, and the
// number of towns. False for a bad town.
int Port_CartTownCount();
bool Port_CartFare(int from, int to, int merchant, u32* fare, u32* hours, u32* cells, int* percentOff);
const char* Port_CartTownName(int town);
