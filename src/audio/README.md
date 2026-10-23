# Audio: sound effects, music and the sound thread

This folder is everything the player hears: the music, the sounds of the map
(water, wind), one-shot sound effects, and footsteps and other sounds that come
from the characters' animations. The game does not use libultra's own music or
sound players. It has its own small layers on top of libultra's synthesizer.

## How the files fit together (lowest layer first)

| File | What it does |
|---|---|
| `Audio.cpp` | The **sound thread** and its **32 voices**. At boot it starts its own thread with libultra's synthesizer. Every video frame the scheduler wakes it, and it builds an audio command list for the RSP. A "voice" (`Voice_Aidyn`) plays one sample; `AddVoice` reserves one, the `Set*` functions change pitch, volume and pan, and `soundVoiceHandler` (called by the synthesizer) passes the changes on. `dmaProc` widens 8-bit samples to 16 bits. |
| `DCM.cpp` | The **song player** ("DCM"). A song is a Borg12 file with several channels; each channel is a stream of small commands (wait, new note, pitch, volume, pan, tempo, stop). `DCM::VoiceHandler` reads them once per synthesizer frame and turns them into voice calls. Up to 32 songs play at once, each found again by its index and id. Music and sound effects are both DCM songs. |
| `Sfx.cpp` | **Sound objects.** 82 "audio bubbles" (`SoundStructA`): one per sound object of the loaded map chunks, plus one per playing one-shot effect. 16 one-shot effects (`SoundStructB`) each own a bubble with a made-up voxel. Every frame `ProcessAudioBubbles` fades bubbles in and out by the camera's distance, pans them, and starts or stops their DCM song. `GetSoundVolumePan` gives the volume and pan of a sound at a position. |
| `AudioKey.cpp` | **Sounds tied to animations.** When an actor's animation reaches a key frame, the actor code calls `player_audiokey`. A table from the ROM (the audiokey file) says which sounds belong to which keys for each kind of actor: footsteps that depend on the ground, the actor's own sounds, and a queued spell sound. |

So a sound effect goes: game code (`PLAYSFX`) -> `Sfx.cpp` (a bubble and its
volume and pan) -> `DCM.cpp` (the song's commands) -> `Audio.cpp` (voices) ->
libultra's synthesizer.

Outside this folder: `borg/DCMModule.cpp` loads the Borg12 song files and their
instruments (Borg11 samples); `game/title/IntroMusic.cpp` and the zone engine
start music; `world/` code creates the map's sound objects.

## Key structs (`include/audio/SFX.h`)

- `Audio_manager` (`gAudioManager`): the thread, its message queues, the
  synthesizer, the output buffers, the scale buffer for 8-bit samples, and the
  voice array.
- `Voice_Aidyn`: one of the 32 voices: its sample, pitch, volume, pan, loop
  points, and flags for the changes still to send (`VOICE_SETPITCH`, ...).
- `DCM_struct`: one playing song: its Borg12 data, its read position, how long
  it plays (`length`, `frames`), its tempo (`tickLength`, `tickTimer`), volume,
  pan, and whether it loops. `DCM_sub` is one channel of it.
- `SoundStructA` / `SoundStructB` / `SFX_Struct`: the audio bubbles, the
  one-shot effects, and the pools that hold them.

## Still parked (built from the ROM's own bytes for now)

All differ only in register choices or instruction order, not in what they do:

- `Audio.cpp` `AddVoice`: one branch delay slot is filled differently.
- `Audio.cpp` `soundVoiceHandler`: registers in a long function (87 lines).
- `DCM.cpp` `DCM::Pan`: two saved registers are swapped (10 lines).
- `DCM.cpp` `DCM::VoiceHandler`: three pointers use each other's registers.

Details and everything tried are in the maintainers' STUCK notes (not in this repository).
