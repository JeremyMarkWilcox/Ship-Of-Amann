// PORT: the pad's rebinding, the libultraship side (stage I4): see port/pad.h. The options page (game code) asks
// to listen for a press for an action's button bit, reads the bindings' names, and restores the defaults; this file
// does those through libultraship's ControlDeck (port 1's Controller and its ControllerButtons).
#include "port/pad.h"
#include "port/port_log.h"
#include "pad_bind.h"
#include "ship/controller/controldeck/ControlDeck.h"
#include "ship/config/Config.h"
#include "ship/config/ConsoleVariable.h"
#include "ship/controller/controldevice/controller/Controller.h"
#include "ship/controller/controldevice/controller/ControllerButton.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cctype>
#include <set>
#include <string>

// (libultraship defines its CVar prefixes for its own code only: the default of cmake/cvars.cmake, as the config shows)
#ifndef CVAR_PREFIX_CONTROLLERS
#define CVAR_PREFIX_CONTROLLERS "gControllers"
#endif

static std::shared_ptr<Ship::ControlDeck> sDeck;
static std::shared_ptr<Ship::Config> sConfig;
static std::shared_ptr<Ship::ConsoleVariable> sCvars;
void Port_PadBindSetDeck(std::shared_ptr<Ship::ControlDeck> deck, std::shared_ptr<Ship::Config> config,
                         std::shared_ptr<Ship::ConsoleVariable> cvars) {
    sDeck = deck;
    sConfig = config;
    sCvars = cvars;
}

// Give button `to` a copy of the mapping `id` (one of another button's): its saved CVars are copied under a new id
// with the bitmask changed, loaded from there, and saved again under the mapping's own id (what the factory makes).
static void CopyMappingTo(std::shared_ptr<Ship::ControllerButton> to, u16 toBit, const std::string& id) {
    if (!sCvars) return;
    static const char* const kKeys[] = { "ButtonMappingClass", "SDLControllerButton", "SDLControllerAxis", "AxisDirection",
                                         "KeyboardScancode",   "MouseButton",         "WheelDirection" };
    std::string from = std::string(CVAR_PREFIX_CONTROLLERS ".ButtonMappings.") + id;
    std::string tmpId = "amann-swap";
    std::string tmp = std::string(CVAR_PREFIX_CONTROLLERS ".ButtonMappings.") + tmpId;
    std::string cls = sCvars->GetString((from + ".ButtonMappingClass").c_str(), "");
    if (cls.empty()) return;
    sCvars->SetString((tmp + ".ButtonMappingClass").c_str(), cls.c_str());
    sCvars->SetInteger((tmp + ".Bitmask").c_str(), toBit);
    for (int k = 1; k < 7; k++) {
        std::string key = std::string(".") + kKeys[k];
        if (sCvars->Get((from + key).c_str()) != nullptr)
            sCvars->SetInteger((tmp + key).c_str(), sCvars->GetInteger((from + key).c_str(), 0));
    }
    std::set<std::string> before;
    for (auto& [mid, mapping] : to->GetAllButtonMappings()) before.insert(mid);
    to->LoadButtonMappingFromConfig(tmpId);
    for (auto& [mid, mapping] : to->GetAllButtonMappings())
        if (!before.count(mid)) mapping->SaveToConfig();
    to->SaveButtonMappingIdsToConfig();
    for (int k = 0; k < 7; k++) sCvars->ClearVariable((tmp + "." + kKeys[k]).c_str());
    sCvars->ClearVariable((tmp + ".Bitmask").c_str());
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
    // U30 (B88): a stick's direction is never bound to a button (either stick: the left one walks, the right one turns
    // the camera and makes the C buttons itself, port/pad.cpp: bound by hand it pressed the button as well, B35's
    // double); dropped, and the page goes on listening (libultraship's id "P<port>-B<bit>-SDLA<axis>-AD<P|N>"; the
    // sticks are SDL's axes 0-3, the triggers 4-5 stay bindable: LT is Z)
    for (int axis = SDL_GAMEPAD_AXIS_LEFTX; axis <= SDL_GAMEPAD_AXIS_RIGHTY; axis++)
        if (sAddedId.find("-SDLA" + std::to_string(axis) + "-") != std::string::npos) {
            Port_PadBindUndo(bit);
            Port_Log("pad: a stick can't be bound to a button (axis %d): still listening", axis);
            return 0;
        }
    // the pad's View (Back) button and the keyboard's Escape cancel, and are never bound (Escape by its place, scancode 1:
    // its name is Windows' own, "Esc" or what the keyboard's language calls it, and with "Escape" it was bound)
    if (added) {
        std::string name = added->GetPhysicalInputName();
        const size_t key = sAddedId.rfind("-KB");
        if (name == "View" || name == "Back" || (key != std::string::npos && sAddedId.compare(key, std::string::npos, "-KB1") == 0)) {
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
        { "\xef\x81\xa2", "UP" }, { "\xef\x81\xa3", "DOWN" }, { "\xef\x81\xa0", "LEFT" }, { "\xef\x81\xa1", "RIGHT" },
        { "\xef\x83\x89", "MENU" } };   // (S11: libultraship names the pad's Start (Menu) button by its icon alone)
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
// The key at that place on an English keyboard, for one whose name has nothing the font can show (Windows names a letter key
// by the layout in use: Cyrillic, Greek...); such keyboards have the English letters printed beside their own. `id` is
// libultraship's, "P<port>-B<bit>-KB<scancode>".
static std::string NameByPlace(const std::string& id) {
    static const struct { int first; const char* keys; } kRows[] = {
        { 0x02, "1234567890-=" }, { 0x10, "QWERTYUIOP[]" }, { 0x1E, "ASDFGHJKL;'`" }, { 0x2B, "\\ZXCVBNM,./" } };
    const size_t at = id.rfind("-KB");
    if (at == std::string::npos) return "";
    const int code = atoi(id.c_str() + at + 3);
    for (auto& row : kRows)
        if (code >= row.first && code < row.first + (int)strlen(row.keys)) return std::string(1, row.keys[code - row.first]);
    return "KEY " + std::to_string(code);
}
void Port_PadBindKeep(u16 bit) {
    auto controller = PadController();
    if (!controller || sAddedId.empty()) return;
    auto button = controller->GetButtonByBitmask(bit);
    if (!button) return;
    auto added = button->GetButtonMappingById(sAddedId);
    if (!added) return;
    if (sConfig) sConfig->HoldSaves();
    // the press was another action's on this device: that action gets this action's old mapping (a swap), so no
    // action is left without a button (a playtest was stranded with A and B on one button; stealing alone left holes)
    std::string pressName = added->GetPhysicalInputName();
    std::vector<std::string> old;   // this button's other mappings on the device (the old binding)
    for (auto& [id, mapping] : button->GetAllButtonMappings())
        if (id != sAddedId && mapping->GetPhysicalDeviceType() == added->GetPhysicalDeviceType()) old.push_back(id);
    for (auto& [otherBit, other] : controller->GetAllButtons()) {
        if (otherBit == bit) continue;
        std::vector<std::string> same;
        for (auto& [id, mapping] : other->GetAllButtonMappings())
            if (mapping->GetPhysicalDeviceType() == added->GetPhysicalDeviceType() &&
                mapping->GetPhysicalInputName() == pressName)
                same.push_back(id);
        if (same.empty()) continue;
        for (auto& id : same) other->ClearButtonMapping(id);
        if (!old.empty()) CopyMappingTo(other, otherBit, old[0]);
        other->SaveButtonMappingIdsToConfig();
    }
    for (auto& id : old) button->ClearButtonMapping(id);
    button->SaveButtonMappingIdsToConfig();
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
                if (name.empty()) name = NameByPlace(id);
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
