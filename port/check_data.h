// The data check mode (gwernia-reborn --check-data): loads and converts the game's data without opening a
// window, writes logs/check-data.txt next to the exe, and returns 0 if every check passed.

#pragma once

#include <string>

int RunCheckData(const std::string& romPath, const std::string& exeDir);
