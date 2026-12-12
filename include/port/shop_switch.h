// PORT (U114, tracker Q96; Jeremy's report 2026-12-03-201028: "when you exit out of the shop or the skill trainer section
// it would be nice if he asked if you wanted to do the other so you don't have to go through the boilerplate convo
// again"). Opening a shop or a trainer ends the conversation in the game itself, so it can't be gone back to: instead,
// leaving (B) the shop of someone whose conversation also trains asks "Train with <name>?" (Train / Leave; B stays), and
// leaving his lessons asks "Shop with <name>?" (Shop / Leave). Train or Shop closes this screen and opens the other
// straight from the map, as the conversation's command would (no conversation between). Who does both: the
// conversation that opened the screen has the other command too (B13Com_Train / B13Com_Shop anywhere in it). No
// setting: nothing changes unless chosen. Code: src/port/shop_switch.cpp; DialogueActors.cpp (noted), Barter.cpp and
// DollMenuControl.cpp (asked), GameTrek.cpp (the other screen's data made), DialogueMode.cpp (Port_InitShopFor,
// Port_InitTrainerFor).
#pragma once

#include "typedefs.h"
#include "gameclasses/itemID.h"

struct Borg13Data;
class BaseWidget;

// A conversation opened a shop (kind 1) or a trainer (kind 2): note whether it has the other too.
void Port_ShopSwitchNote(int kind, Borg13Data* dat);
// B on a shop's or a trainer's screen: true when the question was asked (the screen stays open for now).
bool Port_ShopSwitchAsk();
// The map, as a shop or a trainer opens from it (GameTrek.cpp, gameStateB 7 or 5): a switch chosen makes its data now.
void Port_ShopSwitchTrek();
// For the scripts and the log: how many times the other screen was opened this way.
int Port_ShopSwitchCount();
// A script asks only after `shop-switch on` (its B presses leave a shop or a trainer as they always did).
void Port_ShopSwitchScriptAsks(bool on);

void Port_InitShopFor(ItemID keep);      // (DialogueMode.cpp)
void Port_InitTrainerFor(ItemID trainer);
