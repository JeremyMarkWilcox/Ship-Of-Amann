// PORT (U99, tracker Q90; Jeremy 2026-12-02: "Can you equip the weapon when you buy it? I felt like there isn't an
// option to ask 'Equip now'"; his choice: both ways). In a shop (the game had no way to equip there):
//  - after buying gear the member shown at the top can wear (a weapon, armour, a shield, a ring or other gear; the
//    game's own checks: Port_GearWhyNot), a question: "Equip the <item> on <member>?" EQUIP / KEEP IT. EQUIP puts it
//    on; what it replaces goes into the pack, to sell. Anything else is bought as before, no question. U97's C-left /
//    C-right (the right stick) picks the member first.
//  - Z on gear in the party's pack equips it on the member shown the same way (one the member can't wear: a box says
//    why). Shown under the party's list while such a row is highlighted: "EQUIP" with the Z button, and on the
//    controls pop-up's SHOP page.
// No setting: neither changes anything unless used. Code: src/port/shop_equip.cpp; WidgetBarter (Barter.cpp: the
// question after a purchase, the hint line), the pause menu's Z (BigAssMenu.cpp).
#pragma once

#include "typedefs.h"

// Could the member shown wear the item in the pack with this ID? (a gear type, and the game's checks pass). `slot`: the
// pack's slot holding it (U107, sweep 5 S5-B1: a used and a fresh wand are two slots of one ID); -1: the ID's first.
bool Port_ShopEquipOffer(u16 id, s32 slot = -1);
// Equip the item with this ID from the pack (from `slot`, as above) on the member shown, and bring the shop's lists up
// to date. False (and a box saying why) when it can't be done.
bool Port_ShopEquip(u16 id, s32 slot = -1);
// After a purchase: the question, when Port_ShopEquipOffer.
void Port_ShopEquipAsk(u16 id);
// The pause menu's Z in a shop: equip the highlighted row of the party's pack (nothing on the shop's side).
void Port_ShopEquipZ();
// The hint under the party's list: "EQUIP" and the Z button's icon when the highlighted pack row could be equipped,
// else " ".
const char* Port_ShopEquipHint();
// For the scripts and the log: how many times gear was put on in a shop this run.
int Port_ShopEquipCount();
