// PORT (M20): story steps recorded by playing (docs/STORY_RUN.md, "Recording a step"; the tooling round's item 6).
// Built in Eternal Chaos; brought over 2026-11-23. Code: src/port/record_steps.cpp.
//
// While it records, the game writes what the player does as story-path script lines (tools/port/story/main.txt's:
// include/port/script.h), ready to paste as a `step`: not the buttons pressed, but what happened, in the words a
// step is written in:
// - walks as `walk-to` points (the path walked, straightened), from a `warp` to where the recording began;
// - an object used with A as `use <object>`, a talker as `talk <hex entity>`;
// - a conversation as `wait-until box 1`, each answer picked as `answer <k>`, then `press-until box -1 A`;
// - a battle as `win-battle` (the story run tests the story, not the fights); a shop or trainer screen as its wait and
//   B out (what was bought isn't recorded); a cinematic as Start through it; a popup as B;
// - a change of region (a door, a scene that moves the player) as `wait-until region <n>`;
// - at the end, `expect flag <n> on` for the story flags the stretch set, the others in a comment.
// The step starts with `skip off`: it carries its own presses, so the skip tool mustn't press for it.
// Started and stopped with F4, a script's `record-steps start|stop`, or `--record-steps` with `--story-point` (it
// starts when the player gets the controls). Written to logs/recorded-step.txt beside the exe (the last one) and
// logs/recorded-steps/step-<date>-<time>.txt.
#pragma once

#include <string>
#include "typedefs.h"

struct voxelObject;

void Port_RecordStepsSetDir(const std::string& exeDir);
void Port_RecordStepsStart();
bool Port_RecordStepsStop();     // false: it wasn't recording, or the file couldn't be written
void Port_RecordStepsToggle();   // F4
bool Port_RecordingSteps();
// Once per controller read (Controller.cpp).
void Port_RecordStepsTick();
// The game's "use" of a map object (run_voxelFuncs0: A beside it, or a script's `use` / `talk`).
void Port_RecordUse(const voxelObject* v, u16 index);
// A warp asked for by the tools (a script's `warp`, the debug panel's): the story moving the player.
void Port_RecordWarp(int map, int cellX, int cellY, float x, float z);
// The note on the map ("RECORDING: F4 STOPS", then "STEP WRITTEN"; GameTrek.cpp).
Gfx* Port_RecordStepsDraw(Gfx* g);
