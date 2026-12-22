// The data check of a first start (port/rom_setup.h): the ROM found under any name, in a zip or by choosing it, the wrong
// files told apart, and the game's folder fit to play in. Works in logs/rom-setup next to the exe and clears it.
#pragma once
#include <string>
void CheckSetup(const std::string& exeDir);
