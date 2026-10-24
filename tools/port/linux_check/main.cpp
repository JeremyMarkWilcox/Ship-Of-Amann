// Linux test program for the data check (Claude's g++ check on the Linux side; not part of the Windows build).
// Runs the same RunCheckData as `gwernia-reborn --check-data`, without libultraship. See build.sh.

#include <cstdio>
#include <string>
#include "check_data.h"

int main(int argc, char** argv) {
    std::string exeDir = argc > 1 ? argv[1] : ".";
    std::string rom = argc > 2 ? argv[2] : "";
    return RunCheckData(rom, exeDir);
}
