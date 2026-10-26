// PORT: the pad's rebinding, the libultraship side (stage I4): see port/pad.h. The options page (game code) asks
// to listen for a press for an action's button bit, reads the bindings' names, and restores the defaults; this file
// does those through libultraship's ControlDeck (port 1's Controller and its ControllerButtons).
#include "port/pad.h"
#include "port/port_log.h"
#include "pad_bind.h"
#include "ship/controller/controldeck/ControlDeck.h"
#include "ship/config/Config.h"
#include "ship/controller/controldevice/controller/Controller.h"
#include "ship/controller/controldevice/controller/ControllerButton.h"
#include <cstdio>
#include <cstring>
#include <cctype>
#include <set>
#include <string>

static std::shared_ptr<Ship::ControlDeck> sDeck;
static std::shared_ptr<Ship::Config> sConfig;
void Port_PadBindSetDeck(std::shared_ptr<Ship::ControlDeck> deck, std::shared_ptr<Ship::Config> config) {
    sDeck = deck;
    sConfig = config;
}
static std::shared_ptr<Ship::Controller> PadController() {
    if (!sDeck) return nullptr;
    return sDeck->GetControllerByPort(0);
}

// Poll libultraship's raw-press binding for the bit. A bound press is kept apart (its id remembered) until Keep
// drops the bit's other mappings on the same device, or Undo drops the press itself.
static std::string sAddedId;
int Port_PadBindListen(u16 bit) {
    auto controller = PadController();
    if (!controller) return 0;
    auto button = controller->GetButtonByBitmask(bit);
    if (!button) return 0;
    std::set<std::string> before;
    for (auto& [id, mapping] : button->GetAllButtonMappings()) before.insert(id);
    if (!button->AddOrEditButtonMappingFromRawPress(bit, "")) return 0;
    sAddedId.clear();
    std::shared_ptr<Ship::ControllerButtonMapping> added;
    for (auto& [id, mapping] : button->GetAllButtonMappings())
        if (!before.count(id)) { sAddedId = id; added = mapping; }
    // the pad's View (Back) button and the keyboard's Escape cancel, and are never bound
    if (added) {
        std::string name = added->GetPhysicalInputName();
        if (name == "View" || name == "Back" || name == "Escape") {
            Port_PadBindUndo(bit);
            return 2;
        }
    }
    return 1;
}

// A binding's name for the game's font: libultraship's names carry icon glyphs for the D-pad's and the sticks'
// directions; those become words, anything else beyond ASCII is dropped, and the rest is upper case.
static std::string PlainName(std::string name) {
    static const struct { const char* icon; const char* word; } kIcons[] = {
        { "\xef\x81\xa2", "UP" }, { "\xef\x81\xa3", "DOWN" }, { "\xef\x81\xa0", "LEFT" }, { "\xef\x81\xa1", "RIGHT" } };
    for (auto& i : kIcons) {
        size_t at;
        while ((at = name.find(i.icon)) != std::string::npos) name.replace(at, strlen(i.icon), i.word);
    }
    std::string out;
    for (unsigned char c : name)
        if (c < 0x80) out += (char)toupper(c);
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}
void Port_PadBindKeep(u16 bit) {
    auto controller = PadController();
    if (!controller || sAddedId.empty()) return;
    auto button = controller->GetButtonByBitmask(bit);
    if (!button) return;
    auto added = button->GetButtonMappingById(sAddedId);
    if (!added) return;
    if (sConfig) sConfig->HoldSaves();
    std::vector<std::string> drop;
    for (auto& [id, mapping] : button->GetAllButtonMappings())
        if (id != sAddedId && mapping->GetPhysicalDeviceType() == added->GetPhysicalDeviceType()) drop.push_back(id);
    for (auto& id : drop) button->ClearButtonMapping(id);
    button->SaveButtonMappingIdsToConfig();
    // one physical button per action: the same press on any other action goes (Jeremy: two actions on one button
    // confirmed and backed out at once)
    std::string pressName = added->GetPhysicalInputName();
    for (auto& [otherBit, other] : controller->GetAllButtons()) {
        if (otherBit == bit) continue;
        std::vector<std::string> same;
        for (auto& [id, mapping] : other->GetAllButtonMappings())
            if (mapping->GetPhysicalDeviceType() == added->GetPhysicalDeviceType() &&
                mapping->GetPhysicalInputName() == pressName)
                same.push_back(id);
        for (auto& id : same) other->ClearButtonMapping(id);
        if (!same.empty()) other->SaveButtonMappingIdsToConfig();
    }
    if (sConfig) sConfig->ReleaseSaves();
    sAddedId.clear();
}
void Port_PadBindUndo(u16 bit) {
    auto controller = PadController();
    if (!controller || sAddedId.empty()) return;
    auto button = controller->GetButtonByBitmask(bit);
    if (button) {
        button->ClearButtonMapping(sAddedId);
        button->SaveButtonMappingIdsToConfig();
    }
    sAddedId.clear();
}

// "<pad button> / <key>", upper case, a dash for a device with nothing.
void Port_PadBindingText(u16 bit, char* out, int size) {
    std::string pad, key;
    auto controller = PadController();
    if (controller) {
        auto button = controller->GetButtonByBitmask(bit);
        if (button) {
            for (auto& [id, mapping] : button->GetAllButtonMappings()) {
                std::string name = PlainName(mapping->GetPhysicalInputName());
                std::string* into = mapping->GetPhysicalDeviceType() == Ship::PhysicalDeviceType::SDLGamepad ? &pad
                                    : mapping->GetPhysicalDeviceType() == Ship::PhysicalDeviceType::Keyboard  ? &key
                                                                                                                : nullptr;
                if (!into) continue;
                if (!into->empty()) *into += ",";
                *into += name;
            }
        }
    }
    if (pad.empty()) pad = "-";
    if (key.empty()) key = "-";
    snprintf(out, size, "%s / %s", pad.c_str(), key.c_str());
}

// Port 1 back to the defaults, a step a frame. Each mapping added would write the config file (libultraship saves
// the whole config per mapping: a second's stall on Windows when done in one go), so the config's saves are held
// from the first step to the last (libultraship fix 4, cmake/patch-libultraship.cmake) and the file is written once.
// Step 0 clears every mapping in memory; then one step per button and device type adds that button's defaults; the
// last steps do the sticks.
int Port_PadLayoutDefaultsStep(int step) {
    auto controller = PadController();
    if (!controller) return 0;
    static const Ship::PhysicalDeviceType kTypes[3] = { Ship::PhysicalDeviceType::Keyboard,
                                                        Ship::PhysicalDeviceType::Mouse,
                                                        Ship::PhysicalDeviceType::SDLGamepad };
    static std::vector<std::shared_ptr<Ship::ControllerButton>> buttons;
    if (step == 0) {
        if (sConfig) sConfig->HoldSaves();
        buttons.clear();
        for (auto& [bit, button] : controller->GetAllButtons()) buttons.push_back(button);
        for (auto& button : buttons) button->ClearAllButtonMappings();
        return 1;
    }
    int i = step - 1;
    int n = (int)buttons.size() * 3;
    if (i < n) {
        buttons[i / 3]->AddDefaultMappings(kTypes[i % 3]);
        return 1;
    }
    i -= n;
    if (i < 3) {
        controller->GetLeftStick()->ClearAllMappingsForDeviceType(kTypes[i]);
        controller->GetLeftStick()->AddDefaultMappings(kTypes[i]);
        return 1;
    }
    i -= 3;
    if (i < 3) {
        controller->GetRightStick()->ClearAllMappingsForDeviceType(kTypes[i]);
        controller->GetRightStick()->AddDefaultMappings(kTypes[i]);
        return 1;
    }
    buttons.clear();
    if (sConfig) sConfig->ReleaseSaves();
    return 0;
}
