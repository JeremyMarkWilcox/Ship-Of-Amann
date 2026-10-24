// Borg 6 asset layout: one animation (docs/formats/borg-animation.md).
// Code: none (a data layout only).

#pragma once

#include "borg/borgHead.h"
struct SceneData; // forward declaration

struct Borg6Struct3{ // a key frame
    u16 frame;
    s16 mask; // which values the key has; read signed in the ROM (lh, sra)
    float* values;
};

struct Borg6Struct2{ // a channel's key frames
    s16 lastFrame;
    s16 unk2;
    Borg6Struct3*struct3;
    s32 loopType; // what happens at the last frame (0 to 2)
    u32 unkc;
};

struct Borg6Struct5 { // a channel while playing
    Borg6Struct2 *struct2;
    Borg6Struct3 *struct3; // the next key frame
    float * values;        // the channel's current values
    u16 frame;
};

struct Borg6Struct1{
    uintptr_t borgInd; // PORT: uintptr_t (was u32): the Borg index from the file, then a pointer (A3)
    u32 type;//1= Borg5, 2=?,3=?
    void* target; //what the track animates, as stored in the file (copied to Borg6Struct4::target)
    u32 channelMask; //which values the track animates
    u32 struct2Count;
    Borg6Struct2* struct2;
    // PORT: the Borg index from the file, kept (A4 M5). ConnectBorg6ToScene overwrites borgInd with a pointer, but
    // these tracks are shared by every header made for the animation (getBorgItem shares a type 6 file's data and
    // makes a new header, flag 0, each time), so a second header connects them again. On the N64 it then looked
    // the pointer up as a file number (an unchecked read of unrelated RAM; for type 0 and 2 tracks it aimed the
    // animation at that); on PC that read crashed. With the number kept, every header connects the same way.
    u32 fileIndex;
};
struct Borg6Data{
    u32 borg5;
    s32 struct1Count;
    Borg6Struct1* struct1;
    s32 aniLength;
};
struct Borg6Struct4{
    Borg6Struct1* struct1;
    u32 unused4; //set to 0, never read
    u32 unused8; //set to 0, never read
    Borg6Struct5* struct5;
    void* target; //what the track animates (a model part, a Borg file's data, ...)
    u32 unk14; //unused?
};
struct Borg6Header {
    borgHeader head;
    SceneData* sceneDat;
    Borg6Header *link;
    Borg6Header * link2;
    Borg6Struct4 *struct4;
    u32 flag;
    float weight; //how strongly the tracks are applied (set to 1.0 at load)
    Borg6Data *dat;
};