// =============================================================================
// Cinematics: the captions under the animated scenes
//
// The captions come from two blocks in the ROM: a table (for each scene, its
// number of lines and, per line, the offset and size of the line in the
// second block) and the lines themselves, each compressed (LZO) and
// encrypted. A line starts with its start and end time. The hero's name is
// put in place of "Alaron"/"ALARON". One WidgetCinematicText shows the
// current line until its time runs out.
// (The original file name was ./src/cinematictext.cpp.)
//
// Used by: the cinematic player (Cinematic.cpp).
//
// ROM: 0x55010-0x558A0 (Rev 1)
// =============================================================================
// BUILD: cinematicText 55010

#include "globals.h"
#include "dialogue/cinematics.h"
#include "ui/widgets/WidgetText.h"
#include "borg/borg8.h"
#include "lib/stringDecrypt.h"
#include "lib/decompress.h"
#include "engine/heapN64.h"
#include "engine/romcopy.h"
#include "lib/stringN64.h"
#include "port/rom_offsets.h"   // PORT: ROM positions as offsets
#include "port/rom_records.h"   // PORT: big-endian caption table (A3 D5)

#define FILENAME "./src/cinematictext.cpp"

// The caption table and the caption lines in the cartridge ROM (set by the linker).
static u8* const cinematicTextTable_ROM_START = ROM_PTR(u8, cinematicTextTable_ROM_START_OFFSET);  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC
static u8* const cinematicTextTable_ROM_END = ROM_PTR(u8, cinematicTextTable_ROM_END_OFFSET);  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC
static u8* const cinematicText_ROM_START = ROM_PTR(u8, cinematicText_ROM_START_OFFSET);  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC

// Make a text widget with its place, bounds and colour. (Not used.)
WidgetText *MakeCaptionTextWidget(char *txt, u16 len, u16 x, u16 y, u16 x1, u16 y1, u8 r, u8 g, u8 b, u8 a) {
    WidgetText *w = new WidgetText(txt, len);
    w->SetCoords(x, y);
    w->SetBounds(y, x, x1, y1);
    w->SetColor(r, g, b, a);
    return w;
}

// A widget box: x, y, x1, y1.
typedef u16 Box[4];

// Fill a box (the ROM fills it while building the constructor's arguments).
static inline Box *SetBox(Box *box, u16 x, u16 y, u16 x1, u16 y1) {
    (*box)[0] = x;
    (*box)[1] = y;
    (*box)[2] = x1;
    (*box)[3] = y1;
    return box;
}

// Fill a colour.
static inline Color32 *SetColor32(Color32 *c, u8 r, u8 g, u8 b, u8 a) {
    c->R = r;
    c->G = g;
    c->B = b;
    c->A = a;
    return c;
}

// Make the caption widget and load the caption table. `name` is the hero's name.
void CinematicText::Init(char *name) {
    ALLOC(gCinematicTextP, 86);
    if (gCinematicTextP) {
        CLEAR(gCinematicTextP);
        if (name) N64strcpy(gCinematicTextP->AlaronName, name);
        gCinematicTextP->showCaptionTimer = 0;
        gCinematicTextP->runtime = 0xFFFF;
        Box dims;
        STACK_PAD(dims);
        Color32 color;
        STACK_PAD(color);
        gCinematicTextP->widget = new WidgetCinematicText(SetBox(&dims, 0, 200, 300, 230), 25, 5,
                                                          SetColor32(&color, COLOR_OFFWHITE2), 1);
        AllocPointer8();
    }
}

// Free the captions.
void CinematicText::Free(void) {
    if (gCinematicTextP) {
        FreePointer8();
        delete gCinematicTextP->widget;
        FREE(gCinematicTextP, 113);
    }
}

// Show a caption for `time` ticks.
void CinematicText::SetText(char *txt, int time) {
    if (txt && time && gCinematicTextP) {
        gCinematicTextP->widget->SetText(txt);
        gCinematicTextP->showCaptionTimer = time;
    }
}

// Draw the caption while its time lasts.
void CinematicText::Render(Gfx **GG, int delta) {
    if (gCinematicTextP) {
        gCinematicTextP->widget->Tick();
        int left = gCinematicTextP->showCaptionTimer - delta;
        Gfx *g = *GG;
        if (left < 0) gCinematicTextP->showCaptionTimer = 0;
        else {
            g = RSPFUNC6(g);
            fadeFloatMirror = 1.0f;
            g = gCinematicTextP->widget->Render(g, FULL_SCREENSPACE);
            gCinematicTextP->showCaptionTimer -= delta;
        }
        NOOP_8005d704(left);
        *GG = g;
    }
}

// Hide the caption.
void CinematicText::ResetTimer(void) {
    if (gCinematicTextP) gCinematicTextP->showCaptionTimer = 0;
}

// (does nothing)
void NOOP_8005d704(int x) {}

// Does `str` start with `word`?
bool CinematicText::StringEquals(char *str, const char* word) {
    char c = *word;
    while (c != '\0') {
        word++;
        if (c != *str) return false;
        c = *word;
        str++;
    }
    return true;
}

// Copy `in` to `out`, putting `name` in place of every `find`.
void CinematicText::InsertPlayerName(char *out, char *in, char *name, const char* find) {
    u8 findLen = strlen(find);
    u8 nameLen = strlen(name);
    while (*in) {
        if (!StringEquals(in, find)) *out++ = *in++;
        else {
            N64strcpy(out, name);
            out += nameLen;
            in += findLen;
        }
    }
    *out = '\0';
}

// When the next caption's time comes, show it (with the hero's name) and
// load the one after.
void CinematicText::NextLine(void) {
    char line[256];
    char named[256];
    char name[256];
    if (cinematic_runtime < gCinematicTextP->runtime) return;
    N64strcpy(line, gCinematicTextP->nextCaption);
    N64strcpy(name, gCinematicTextP->AlaronName);
    InsertPlayerName(named, gCinematicTextP->nextCaption, name, "Alaron");
    uppercase(name);
    InsertPlayerName(line, named, name, "ALARON");
    SetText(line, gCinematicTextP->captionTime);
    LoadNextLine();
}

// Restart the caption clock.
void CinematicText::ClearRuntime(void) {
    cinematic_runtime = 0;
}

// Advance the caption clock.
void CinematicText::IncRuntime(Gfx **unused, int delta) {
    cinematic_runtime += delta;
}

// Load the scene's next caption from the ROM (unpack and decrypt it).
void CinematicText::LoadNextLine(void) {
    u8 packed[512];
    struct {
        u16 start;  // in half ticks
        u16 end;
        char text[508];
    } unpacked;
    u32 unpackedSize;
    cinematictext_struct *p = gCinematicTextP;
    if (p->caption_index >= p->caption_scene_max) {
        p->runtime = 0xFFFF;  // no more lines in this scene
        return;
    }
    // each line has 3 numbers: its offset, (unused) and its packed size
    u16 offset = *p->shortsPointer++;
    u16 unused = *p->shortsPointer++;   // (read, not used: as in the ROM)
    u16 size = *p->shortsPointer++;
    unpackedSize = 0;
    u16 len = (size + 1) & ~1;
    ROMCOPYS(packed, cinematicText_ROM_START + offset, len, 263);
    decompress_LZ01(packed, len, (u8 *)&unpacked, &unpackedSize, 0);
    unpacked.start = Port_Swap16(unpacked.start);   // PORT: the line's times are big-endian
    unpacked.end = Port_Swap16(unpacked.end);
    s32 textLen = (u16)unpackedSize - 4;
    memcpy(gCinematicTextP->nextCaption, unpacked.text, textLen);
    u16 start = unpacked.start;
    u16 end = unpacked.end;
    decrypt_string(gCinematicTextP->nextCaption, 0x10, 0x103, textLen);
    cinematictext_struct *line = gCinematicTextP;
    line->runtime = start * 2;
    line->captionTime = (end - start) * 2;
    line->caption_index++;
}

// Load the caption table.
void CinematicText::AllocPointer8(void) {
    u16 *table = (u16 *)HALLOC(cinematicTextTable_ROM_END - cinematicTextTable_ROM_START, 285);
    gCinematicTextP->captionTable = table;
    gCinematicTextP->shortsPointer = table;
    ROMCOPYS(gCinematicTextP->shortsPointer, cinematicTextTable_ROM_START,
             cinematicTextTable_ROM_END - cinematicTextTable_ROM_START, 287);
    // PORT: the caption table is all u16, big-endian in the ROM
    Port_Swap16Array(table, (cinematicTextTable_ROM_END - cinematicTextTable_ROM_START) / 2);
    cinematictext_struct *p = gCinematicTextP;
    u16 scenes = *p->shortsPointer++;
    p->caption_index = 0;
    p->caption_scene_max = 0;
    p->sceneCount = scenes;
}

// Free the caption table.
void CinematicText::FreePointer8(void) {
    FREE(gCinematicTextP->captionTable, 297);
}

// Start the captions of scene `scene` (0xFFFF: none).
void CinematicText::Sequence(u32 scene) {
    if (scene == 0xFFFF) return;
    cinematictext_struct *p = gCinematicTextP;
    if (scene > p->sceneCount) return;
    // skip the scenes before it: each has a line count, then 3 numbers per line
    p->shortsPointer = p->captionTable + 1;
    for (u32 i = 0; i < scene; i++) {
        // (through gCinematicTextP itself, not `p`: the ROM re-reads it)
        u16 lines = *gCinematicTextP->shortsPointer++;
        for (u16 j = 0; j < lines; j++) gCinematicTextP->shortsPointer += 3;
    }
    cinematictext_struct* text = gCinematicTextP;   // (a new pointer here, as in the ROM)
    u16 lines = *text->shortsPointer++;
    text->caption_index = 0;
    text->caption_scene_max = lines;
    LoadNextLine();
    cinematic_runtime = 0;
}
