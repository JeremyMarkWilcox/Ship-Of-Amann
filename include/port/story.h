// PORT (M16): the story run and story points: a testing net for the story (claude/STORY_RUN_PLAN.md in the claude.ai
// project; docs/STORY_RUN.md). Built in Eternal Chaos; brought over 2026-11-23 (the same code in both games).
//
// The story path (tools/port/story/main.txt) is the story as steps, each a few script lines (how to do it) and what
// must be true after. `story-run` plays the steps in order from a new game (or from the point before `from`); after
// each one it checks the step's own expects and the checks every step gets (a guide step: no longer current, the next
// main step current; the player standing, no popup; a save and load giving the same state), saves the step's story
// point (the library's story-<id>.sav, with story-<id>.txt saying when and from which path), and writes a line to
// logs/story-run.txt (its time, the flags it changed). It stops at the first step that fails. The run is fast (M17:
// turbo and the skip tool on at each step's start; a step's own `turbo 1` / `skip off` lines slow it where it needs
// the game's speed) unless the line ends with `slow`. `story-point <id>
// [profile <name>]` starts a new game, loads that point, then the profile's lines (tools/port/story/profiles.txt:
// levels, stats, gear, flags for a level of progression or a choice).
#pragma once

#include <string>
#include <vector>
#include "typedefs.h"

// A script line `story-run ...` or `story-point ...` made into the script lines it stands for (script.cpp's AddLine);
// false: why. Only these two words are expanded.
std::string Port_ToolsSavePath(const char* file);   // (src/port/tools.cpp) a file beside the library's saves
void Port_StorySetDir(const std::string& exeDir);   // the exe's folder: logs/story-run.txt goes there
bool Port_StoryIsLine(const std::string& line);
bool Port_StoryExpand(const std::string& line, std::vector<std::string>* out, std::string* why);

// The run's commands (script.cpp): `story-begin`, `story-step <id>`, `story-check <id>`, `story-done <id>`,
// `story-end`; and the point's `story-ready <id>`, `story-at <id>`.
void Port_StoryBegin(u32 retrace, bool fast);   // fast: turbo and the skip tool (M17; `story-run ... slow` is the other)
void Port_StoryStepStart(const std::string& id, u32 retrace, int failures);
bool Port_StoryCheck(const std::string& id, std::string* why);   // the checks every guide step gets
// false: it failed, the run stops (saved: the step's save was made, so a failed step's point note goes)
bool Port_StoryStepDone(const std::string& id, u32 retrace, int failures, bool saved = true);
bool Port_StoryStepFailing(int failures);   // a check of this step failed already (story-check stops there: no save)
void Port_StoryEnd(u32 retrace, int failures);
bool Port_StoryPointReady(const std::string& id, std::string* why);
void Port_StoryPointAt(const std::string& id);
