// PORT: the pad's rebinding, the libultraship side (stage I4): see port/pad.h. The options page (game code) asks
// to listen for a press for an action's button bit, reads the bindings' names, and restores the defaults; this file
// does those through libultraship's ControlDeck (port 1's Controller and its ControllerButtons).
#include "port/pad.h"
#include "port/port_log.h"
#include "pad_bind.h"
#include "ship/controller/controldeck/ControlDeck.h"
#include "ship/controller/controldevice/controller/Controller.h"
#include "ship/controller/controldevice/controller/ControllerButton.h"
#include <cstdio>
#include <cstring>
#include <cctype>
#include <set>
#include <string>

static std::shared_ptr<Ship::ControlDeck> sDeck;
void Port_PadBindSetDeck(std::shared_ptr<Ship::ControlDeck> deck) {
    sDeck = deck;
}
static std::shared_ptr<Ship::Controller> PadController() {
    if (!sDeck) return nullptr;
    return sDeck->GetControllerByPort(0);
}

// Poll libultraship's raw-press binding for the bit. When a press has been bound, the bit's other mappings on the
// same device (keyboard, or the pad) are dropped, so the new press replaces the old one there.
int Port_PadBindListen(u16 bit) {
    auto controller = PadController();
    if (!controller) return 0;
    auto button = controller->GetButtonByBitmask(bit);
    if (!button) return 0;
    std::set<std::string> before;
    for (auto& [id, mapping] : button->GetAllButtonMappings()) before.insert(id);
    if (!button->AddOrEditButtonMappingFromRawPress(bit, "")) return 0;
    std::shared_ptr<Ship::ControllerButtonMapping> added;
    for (auto& [id, mapping] : button->GetAllButtonMappings())
        if (!before.count(id)) added = mapping;
    if (added) {
        std::vector<std::string> drop;
        for (auto& [id, mapping] : button->GetAllButtonMappings())
            if (mapping != added && mapping->GetPhysicalDeviceType() == added->GetPhysicalDeviceType()) drop.push_back(id);
        for (auto& id : drop) button->ClearButtonMapping(id);
        button->SaveButtonMappingIdsToConfig();
    }
    return 1;
}

// "<pad button> / <key>", upper case, a dash for a device with nothing.
void Port_PadBindingText(u16 bit, char* out, int size) {
    std::string pad, key;
    auto controller = PadController();
    if (controller) {
        auto button = controller->GetButtonByBitmask(bit);
        if (button) {
            for (auto& [id, mapping] : button->GetAllButtonMappings()) {
                std::string name = mapping->GetPhysicalInputName();
                for (auto& c : name) c = (char)toupper((unsigned char)c);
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

void Port_PadLayoutDefaults() {
    auto controller = PadController();
    if (!controller) return;
    controller->ClearAllMappings();
    controller->AddDefaultMappings(Ship::PhysicalDeviceType::Keyboard);
    controller->AddDefaultMappings(Ship::PhysicalDeviceType::Mouse);
    controller->AddDefaultMappings(Ship::PhysicalDeviceType::SDLGamepad);
}
