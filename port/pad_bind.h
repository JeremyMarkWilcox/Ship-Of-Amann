// PORT: the pad's rebinding, the libultraship side (stage I4): port/pad_bind.cpp. main.cpp hands it the ControlDeck.
#pragma once
#include <memory>
namespace Ship { class ControlDeck; class Config; class ConsoleVariable; }
void Port_PadBindSetDeck(std::shared_ptr<Ship::ControlDeck> deck, std::shared_ptr<Ship::Config> config,
                         std::shared_ptr<Ship::ConsoleVariable> cvars);
