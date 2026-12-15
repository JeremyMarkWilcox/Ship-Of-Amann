// PORT (2026-12-14, Jeremy: "put all of the changes onto a toggle on NEW vs ORIGINAL"): MUSIC (Options, Audio, the
// last line): NEW (the default for players; a script starts at ORIGINAL and never saves it, U46g) or ORIGINAL.
//  - NEW: a song (a Borg12) with an OGG in the music folder next to the exe plays that OGG instead of its own notes.
//    The folder is searched with its subfolders; a file is matched by the number its name starts with, as the
//    editor's export names them (music/zones/01533_GwerniaCastle.ogg is Borg12 1533). A song with no OGG plays as
//    shipped. OGG Vorbis at 44,100 Hz, mono or stereo; others are skipped (said in the log).
//  - The song still runs as the game's own (its length, its end, its loop, everything that waits on it), only its
//    music notes are never started (DCM::VoiceHandler): a note is music if its sample (Borg11) is one the game's
//    music songs play (kMusicSongs in music_new.cpp, their instrument lists read from the ROM once). The others are
//    the sound effects a cinematic's shot carries in its song (voices, swords, footsteps, spells: Jeremy 2026-12-14,
//    "it also cuts out all of the sfx"): they still play under the OGG. A zone's or battle's song has only music
//    notes, so all of it is replaced. The OGG follows its volume (the MUSIC slider, the zone fades, a
//    music object's distance), stops when it is removed, and repeats while it loops: from LOOPSTART to
//    LOOPSTART + LOOPLENGTH (sample counts in the OGG's comments) if it has them, else the whole file.
//  - Flipping the line during a song: NEW stops its notes and starts the OGG; ORIGINAL stops the OGG and the song's
//    notes come back from its next ones.
//  - The OGGs aren't in the repository: they are a separate music pack in the release (their own licences).
// CVar gAmannMusicNew (1 NEW). Code: src/port/music_new.cpp (stb_vorbis, src/lib/stb_vorbis.c, decodes); hooks in
// borg/DCMModule.cpp (loadBorg12), audio/DCM.cpp (Add, Remove, StopAll, VoiceHandler), port/audio_out.cpp (the mix).
#pragma once

// (Jeremy, 2026-12-14: "turn off the option for now. I need to hand place it all") 0: the MUSIC line is left out of
// the Audio page and the music is ORIGINAL for everyone, gAmannMusicNew ignored; only the CVar gAmannMusicTest = 1
// (set by hand in ship-of-amann.cfg.json) plays the OGGs, for placing them. 1: the line back, as above.
#define PORT_MUSIC_NEW_SHOWN 0

#include "typedefs.h"
#include <cstdint>

struct Borg12Header;
struct Borg12Sub;

void Port_MusicInit(const char* exeDir);   // finds the OGGs in <exeDir>/music
void Port_MusicSet(bool on);               // the CVar, at start; a script
bool Port_MusicOn();
const char* Port_MusicOptionText();
void Port_MusicOptionFlip();
void Port_MusicSetSaver(void (*saver)(bool on));

void Port_MusicNoteBorg12(Borg12Header* header, u32 index);   // loadBorg12: which song this is
void Port_MusicNoteInstrument(Borg12Sub* song, u32 slot, u32 borg11);   // borg12_func_a: a song's samples
void Port_MusicSongAdded(u8 slot, u32 id, Borg12Sub* song, u8 loop);   // DCM::Add
void Port_MusicSongRemoved(u8 slot, u32 id);                           // DCM::Remove, DCM::StopAll
bool Port_MusicMutes(u8 slot, u32 id);   // does an OGG play instead of this song's music?
bool Port_MusicMutesNote(u8 slot, u32 id, u8 instrument);   // DCM::VoiceHandler: is this note music an OGG replaces?
void Port_MusicMix(int16_t* buf, int32_t frames);   // each output buffer (stereo, 44,100 Hz)
