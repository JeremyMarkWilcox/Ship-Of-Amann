// PORT (2026-10-30): the port's own volumes beside the game's MUSIC and SFX (which each save keeps, as on the N64).
//   MASTER    everything, at the very end (src/port/audio_out.cpp, after the test tools' dump: recordings unchanged)
//   AMBIENCE  the maps' background sounds (water, wind, crowds: the sound objects that aren't music zones), on top of
//             SFX (src/audio/Sfx.cpp renderAudioVoxel)
// Both 1.0 by default (as shipped), PC settings for every save (CVars gAmannVolMaster / gAmannVolAmbience, saved when
// the options page closes). A script keeps them at 1.0. Code: src/port/volume.cpp.
#pragma once

#include "typedefs.h"

extern float gAmannVolMaster;
extern float gAmannVolAmbience;
// The program (port/main.cpp) hands the save; called when the options page closes, it saves only what changed.
void Port_VolumeSetSaver(void (*saver)(float master, float ambience));
void Port_VolumeLoaded(float master, float ambience);
void Port_VolumeSaveIfChanged();
