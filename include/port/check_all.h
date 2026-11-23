// PORT (M18): "check everything": the data check, the regression scripts, the story run and the recorded sounds'
// SHA-1s, one after another, with one pass / fail report (docs/CHECK_EVERYTHING.md). Built in Eternal Chaos; brought
// over 2026-11-23.
//
// `ship-of-amann --check-everything` (check-everything.bat; the editor's File > Check everything) reads the list
// tools/port/check/everything.txt (`--check-everything quick`: check/quick.txt, the test audit's quick list), starts
// the exe again for each run and waits for it, and writes
// logs/check-everything.txt beside the exe: rewritten as each run starts and ends, so it can be watched. Each run's
// log is kept in logs/check-everything/<name>.txt. This code is the list, the report and the checks of each run's
// results; starting the exe is the program's (port/main.cpp with SDL's processes; the Linux check its own way).
#pragma once

#include <functional>
#include <string>

struct PortCheckAllHost {
    // Run the game once and wait for it: kind "data" (the data check), "script" (what: the script file's path, from
    // the folder the list's `tools` is in, which is the working folder by then) or "story" (the story run).
    // The exit code; -1: it couldn't be started; -2: it ran past `timeoutSeconds` and was stopped.
    std::function<int(const std::string& kind, const std::string& what, int timeoutSeconds)> run;
};

// Everything on the list run and the report written. 0: all passed; 1: something failed; 2: the list can't be read
// or another check is running (*why). `list`: the list's name, tools/port/check/<list>.txt (letters, digits, - and _).
int Port_CheckEverything(const std::string& exeDir, const PortCheckAllHost& host, std::string* why,
                         const std::string& list = "everything");
