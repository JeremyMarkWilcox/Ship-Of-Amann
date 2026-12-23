// PORT (the test audit's item 6): what a run's switches start (include/port/launch.h).

#include "port/launch.h"

#include <filesystem>
#include <fstream>
#include "port/script.h"

bool Port_LaunchThrowawayPaks(const PortLaunch& l) {
    return !l.script.empty() || !l.playHere.empty() || !l.loadSave.empty() || !l.storyPoint.empty() || !l.tryPath.empty();
}

bool Port_LaunchBox(const PortLaunch& l) {
    return l.script.empty() && l.playHere.empty() && l.storyPoint.empty() && l.tryPath.empty();
}

bool Port_LaunchDevKeys(const PortLaunch& l) {
    return l.dev || !l.playHere.empty() || !l.loadSave.empty() || !l.storyPoint.empty() || !l.tryPath.empty();
}

std::string Port_LaunchStoryRunText(const std::string& words) {
    return "skip-splash\nstory-run" + words + "\n";
}

std::string Port_LaunchSaveFile(const std::string& exeDir, const std::string& loadSave) {
    bool asPath = loadSave.size() > 4 && loadSave.compare(loadSave.size() - 4, 4, ".sav") == 0;
    return asPath ? loadSave : (std::filesystem::path(exeDir) / "saves" / "library" / (loadSave + ".sav")).string();
}

bool Port_LaunchLeadIn(const PortLaunch& l, std::vector<std::string>* lines, std::string* name, std::string* why) {
    lines->clear();
    why->clear();
    if (!l.script.empty()) return false;
    if (!l.storyPoint.empty()) {   // (M16) the story point loaded, its profile; the player takes over
        lines->push_back("story-point " + l.storyPoint);
        if (l.recordSteps) lines->push_back("record-steps start");   // (M20: from the moment the player has the controls)
        *name = "story point " + l.storyPoint;
    } else if (!l.tryPath.empty()) {   // a set-up script (give, recruit, stat ...; its `quit` lines left out), then the player
        std::ifstream tf(l.tryPath);
        for (std::string line; std::getline(tf, line);) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.rfind("quit", 0) != 0) lines->push_back(line);
        }
        if (!tf.eof() || lines->empty()) {
            lines->clear();
            *why = "can't read " + l.tryPath;
            return false;
        }
        *name = "try " + l.tryPath;
    } else if (!l.playHere.empty()) {   // (E5) the editor's "Play here": New Game as `start-game` does, then the warp
        *lines = Port_PlayHereLines(l.playHere);
        *name = "play here: warp " + l.playHere;
    } else if (!l.loadSave.empty()) {   // (M23) a report's save (or any of the library's) as the place to start
        *lines = {"start-game", "load " + l.loadSave};
        *name = "load save " + l.loadSave;
    } else {
        return false;
    }
    return true;
}

bool Port_LaunchLoad(const PortLaunch& l, bool* skipSplash, std::string* why) {
    if (!l.script.empty()) return Port_ScriptLoad(l.script, why);   // (its why names the file and the line)
    std::vector<std::string> lines;
    std::string name;
    if (!Port_LaunchLeadIn(l, &lines, &name, why)) {
        if (why->empty()) return true;   // (nothing to lead in: the player starts the game)
        *why = "--try: " + *why;
        return false;
    }
    if (!Port_ScriptLoadLeadIn(lines, name.c_str(), why)) {
        const char* sw = !l.storyPoint.empty() ? "--story-point" : !l.tryPath.empty() ? "--try"
                       : !l.playHere.empty() ? "--play-here" : "--load-save";
        *why = std::string(sw) + ": " + *why;
        return false;
    }
    *skipSplash = true;
    return true;
}
