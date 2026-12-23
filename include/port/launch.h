// PORT (the test audit's item 6, 2026-11-24): what a run's switches start, built once here for the program
// (port/main.cpp) and the Linux check (tools/port/linux_check/main.cpp), so both start a run the same way and the data
// check tests each switch (port/check_data.cpp, "the way in"). Three of the four bugs found on 2026-11-23 were in
// main.cpp's part of this, which no check ran (--load-save on the player's own saves among them).
//
// A run is a script (--script, --story-run's own script) or a lead-in: script lines, then the player takes over
// (--story-point, --try, --play-here, --load-save; port/script.h's Port_ScriptLoadLeadIn).
#pragma once

#include <string>
#include <vector>

struct PortLaunch {
    std::string script;         // --script <file> (--story-run: its own script file, Port_LaunchStoryRunText)
    std::string storyPoint;     // --story-point <step> [profile <name>] (M16)
    bool recordSteps = false;   // --record-steps, with --story-point (M20)
    std::string tryPath;        // --try <file>
    std::string playHere;       // --play-here <region> <cellX> <cellY> [<x> <z> [<y>]] (E5)
    std::string loadSave;       // --load-save <name | path.sav> (M23)
    bool dev = false;           // --dev: the developer's keys in a release build too (port/tools.h)
};

// A script or any lead-in gets the throwaway Controller Paks (port/contpak.h: Port_ContPakPath's `script`), never the
// player's: a warp skips the story's flags, a story point or a report's save may be another game's, and start-game
// needs the empty pak's title (with the player's pak its presses took CONTINUE).
bool Port_LaunchThrowawayPaks(const PortLaunch& l);
// A player is there to read a start-up box: no script and no lead-in, or --load-save (whose player plays on at once).
bool Port_LaunchBox(const PortLaunch& l);
// The developer's keys are on: --dev, or a lead-in (only a developer starts one).
bool Port_LaunchDevKeys(const PortLaunch& l);
// --story-run's script: `skip-splash`, then `story-run` with its words (" from M05 slow").
std::string Port_LaunchStoryRunText(const std::string& words);
// --load-save's file: a path ending in .sav as it is, else <exeDir>/saves/library/<name>.sav (where the tools' load
// looks; the program says a missing one before the game starts).
std::string Port_LaunchSaveFile(const std::string& exeDir, const std::string& loadSave);
// The lead-in the switches make (one: --story-point, else --try, else --play-here, else --load-save; none with
// --script): its lines and its name for the log. --story-point: `story-point ...` (and `record-steps start`); --try:
// the file's lines, its `quit` lines left out; --play-here: Port_PlayHereLines; --load-save: `start-game`, `load ...`.
// False with *why when there is none (*why empty) or a --try file can't be read or holds nothing.
bool Port_LaunchLeadIn(const PortLaunch& l, std::vector<std::string>* lines, std::string* name, std::string* why);
// Loads the run (port/script.h): the script, or the lead-in (*skipSplash then set: a lead-in skips the splash
// screens). True with nothing loaded when there's neither. False with *why: a lead-in's starts with its switch
// ("--try: can't read ..."), a script's names its file and line.
bool Port_LaunchLoad(const PortLaunch& l, bool* skipSplash, std::string* why);
