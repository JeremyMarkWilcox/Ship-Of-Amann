// =============================================================================
// UI: the font engine (draws text with Borg8 font sheets)
//
// A font face is one Borg8 image holding all characters in a grid (rows x
// cols cells). When a face is loaded, SetupBorg8() measures how wide each
// character really is (the "kerning" table) by looking for the background
// colour at the right of its cell. Text is then drawn one character at a
// time with N64BorgImageDraw(), clipped to a rectangle and word-wrapped.
// Characters 0x7F-0x89 are controller buttons, drawn in their own colours.
//
// Used by: the widgets (WidgetText), menus, the title screen, debug print.
//
// The table extraFontColors belongs to this file but stays in the data
// block for now (declared extern below).
//
// ROM: 0xAAEA0-0xAC690 (Rev 1); yaml name "font"
// Status: all 20 functions match.
// =============================================================================
// BUILD: font aaea0

#include "ui/font.h"
#include "engine/heapN64.h"
#include "unkStructs.h"
#include "port/image2d.h"   // PORT: text is a kind of 2D for the filter toggle (stage F)
#include "port/button_icons.h"   // PORT (U50, Q61): BUTTON ICONS
#include "port/font_slim.h"      // PORT (U68): a narrow face made from the main one isn't a Borg

#define FILENAME "./src/fontengine.cpp"

// The colour of each button icon (A, B, 4 C buttons, Start, D-pad, Z, L, R).
u8 extraFontColors[12][3];  // PORT: was extern (N64 data block). initial values from ROM 0xE576C, filled at start-up (port/data_image.h) (size from the N64 layout)

// Font sheet cells marked with this index are not drawn.
#define FONT_NO_CHAR 0x2b

// The cell of the character c in the font sheet is FONT_INDEX(c - ' ').
// (The ROM computes c - ' ' on its own, so the code keeps it in a u32 first.)
// PORT: bounds-checked. The table has 108 cells, ' ' to 0x8B (the last 13 are the button icons); the ROM looked
// any character up unchecked. For a character below ' ' (a newline, in most texts) c - ' ' wrapped, and on the
// N64 the 32-bit address wrapped with it, so it read one of the struct's bytes just before the table (a newline's
// result is ignored everywhere). On PC the same index is 4 GB past the table: the game crashed measuring the
// first message box with a newline ("no Controller Pak", A4 M3). Outside the table: no cell.
static inline u8 FontIndex(u32 i) {
    return i < sizeof(struct_unk_.textIndexies) ? struct_unk_.textIndexies[i] : FONT_NO_CHAR;
}
#define FONT_INDEX(i) FontIndex((u32)(i))
int Port_FontCellOf(u8 chara) { return FONT_INDEX(chara - ' '); }   // PORT (U50, Q61)

// The colour of button icon x (the character minus 0x7F).
void Font::GetButtonColor(u8 x, u8* r, u8* g, u8* b) {
    *r = extraFontColors[x][0];
    *g = extraFontColors[x][1];
    *b = extraFontColors[x][2];
}

// Set up a font with room for `faces` font faces. False if out of memory.
bool Font::Init(FontStruct* font, u8 faces) {
    ALLOCS(font->substruct0, faces * sizeof(FontSubstruct), 63);
    if (font->substruct0 == NULL) return false;
    for (int i = 0; i < faces; i++) {
        font->substruct0[i].borgIndex = 0;
        font->substruct0[i].borgP = NULL;
        font->substruct0[i].charH = 0;
        font->substruct0[i].charW = 0;
        font->substruct0[i].borgH = 0;
        font->substruct0[i].borgW = 0;
        font->substruct0[i].rows = 0;
        font->substruct0[i].cols = 0;
    }
    font->col.R = 0xe1;
    font->col.G = 0xe1;
    font->col.B = 0xe1;
    font->col.A = 0xff;
    font->fontsLoaded = 0;
    font->fontTotal = faces;
    font->fontIndex = 0;
    font->currFont = NULL;
    font->scale = 1.0f;
    return true;
}

// Free all loaded faces and the face list.
void Font::Free(FontStruct* font) {
    for (int i = 0; i < font->fontsLoaded; i++) {
        if (font->substruct0[i].borgP) {
            if (!Port_FontSlimOwns(font->substruct0[i].borgP)) borg8_free_ofunc(font->substruct0[i].borgP);
            font->substruct0[i].borgP = NULL;
            font->substruct0[i].borgIndex = 0;
            HFREE(font->substruct0[i].rowsCols, 114);
        }
    }
    HFREE(font->substruct0, 117);
}

// Load the font sheet `b8` (rows x cols characters) as a new face and make
// it the current one. False if there is no room or it doesn't load.
u8 Font::LoadFace(FontStruct* font, u32 b8, u8 rows, u8 cols) {
    if (font->fontsLoaded < font->fontTotal) {
        if (font->fontsLoaded == 0) font->fontIndex = font->fontsLoaded;
        font->fontsLoaded++;
        FontSubstruct* face = &font->substruct0[font->fontsLoaded - 1];
        font->currFont = loadBorg8(b8);
        if (font->currFont) {
            face->borgP = font->currFont;
            face->borgW = font->currFont->dat.Width;
            face->borgIndex = b8;
            face->borgH = font->currFont->dat.Height;
            face->charW = face->borgW / cols;
            face->charH = face->borgH / rows;
            face->rowsCols = (u16*)HALLOC(sizeof(u16) * rows * cols, 160);
            face->rows = rows;
            face->cols = cols;
            SetupBorg8(font, font->currFont, face->rowsCols, rows, cols);
            // PORT (2D FILTER: UPSCALED): the sheet is enlarged a cell at a time (port/image2d.h)
            Port_Image2DSetGrid(font->currFont->dat.offset, face->charW, face->charH);
            font->charW = face->charW;
            font->charH = face->charH;
            font->BorgW = face->borgW;
            font->BorgH = face->borgH;
            font->kerning = face->rowsCols;
            return true;
        }
    }
    return false;
}

// Make the loaded face with Borg index `b8` the current one. True if found.
u8 Font::SetFace(FontStruct* font, u32 b8) {
    for (int i = 0; i < font->fontsLoaded; i++) {
        if (font->substruct0[i].borgIndex == b8) {
            font->fontIndex = i;
            font->charW = font->substruct0[font->fontIndex].charW;
            font->charH = font->substruct0[font->fontIndex].charH;
            font->BorgW = font->substruct0[font->fontIndex].borgW;
            font->currFont = font->substruct0[font->fontIndex].borgP;
            font->BorgH = font->substruct0[font->fontIndex].borgH;
            font->kerning = font->substruct0[font->fontIndex].rowsCols;
            return true;
        }
    }
    return false;
}

// Print at the font's own scale (used for the copyright text on the splash screen).
void Font::print800b44dc(FontStruct* font, Gfx** gg, char* txt, s32 x, s32 y) {
    printSimple(font, gg, txt, x, y, font->scale, font->scale);
}

// Print without clipping or word wrap. Returns the x after the text.
int Font::printSimple(FontStruct* font, Gfx** gg, char* txt, int x, int y, float scalex, float scaley) {
    int startX = x;
    int charW = font->charW;
    u32 charH = font->charH;
    int i = 0;
    if (font->currFont != NULL && *txt) {
        do {
            if (txt[i] == '\n') {
                y += (int)(font->charH * scaley);
                x = startX;
            } else if (FONT_INDEX(txt[i] - ' ') != FONT_NO_CHAR) {
                int index = FONT_INDEX(txt[i] - ' ');
                int rows = font->substruct0[font->fontIndex].rows;
                int column = index / rows;
                int row = index % rows;
                u8 red = font->col.R;
                u8 green = font->col.G;
                u8 blue = font->col.B;
                if (txt[i] > '~') GetButtonColor(txt[i] - 0x7F, &red, &green, &blue);
                int u = column * charW;
                int v = row * charH;
                Port_Image2DScope port2d(PORT_2D_TEXT);   // PORT (stage F)
                // PORT (U50, Q61): BUTTON ICONS: YOURS draws the player's button in the icon's place
                if (txt[i] <= '~' || !Port_ButtonIconDraw(font, gg, (u8)txt[i], x, y, scalex, scaley, font->col.A))
                    *gg = N64BorgImageDraw(*gg, font->currFont, x, y, u, v, font->kerning[index] + u,
                                           v + charH, scalex, scaley, red, green, blue, font->col.A);
                x += GetCharWidthScaled(font, txt[i], scalex);
            }
            i++;
        } while (txt[i]);
    }
    // written this way to match the original: an empty asm that uses x (last-resort value barrier, no code):
    // the extra use ranks x above row, so x gets $s4 like in the ROM.
    return x;
}


// Unused: PrintWapperA at the font's own scale.
int Font::printUnused(FontStruct* font, Gfx** gg, char* txt, int x, int y, int left, int top,
                      int right, int bottom) {
    return PrintWapperA(font, gg, txt, x, y, left, top, right, bottom, font->scale, font->scale);
}

// Print wrapped and clipped (used by WidgetText::Render()).
int Font::PrintWapperA(FontStruct* font, Gfx** gg, char* txt, int x, int y, int left, int top,
                       int right, int bottom, float scaleX, float scaleY) {
    return PrintMain(font, gg, txt, x, y, left, right, left, top, right, bottom, scaleX, scaleY);
}

// Unused: PrintMain at the font's own scale.
int Font::PrintWapperUnused(FontStruct* font, Gfx** gg, char* txt, int x, int y, s16 wrapLeft,
                            s16 wrapRight, int clipX0, int clipY0, int clipX1, int clipY1) {
    return PrintMain(font, gg, txt, x, y, wrapLeft, wrapRight, clipX0, clipY0, clipX1, clipY1,
                     font->scale, font->scale);
}

// Print txt at (x, y): words that would pass wrapRight go to the next line,
// and only what is inside the clip rectangle is drawn. Returns the height
// of the printed text.
int Font::PrintMain(FontStruct* font, Gfx** gg, char* txt, int x, int y, s16 wrapLeft, s16 wrapRight,
                    int clipX0, int clipY0, int clipX1, int clipY1, float scaleX, float scaleY) {
    int startX = x;
    int startY = y;
    int charW = font->charW;
    int charH = font->charH;
    int i = 0;
    if (font->currFont == NULL || wrapRight <= wrapLeft || clipX1 <= clipX0 || clipY1 <= clipY0)
        return 0;
    int lineH = charH * scaleY + 2.0f;
    if (*txt != '\0') {
        do {
            int width = GetCharWidthScaled(font, txt[i], scaleX);
            if (txt[i] == '\n') {
                i++;
                y += lineH;
                x = startX;
                continue;
            }
            if (FONT_INDEX(txt[i] - ' ') == FONT_NO_CHAR) {
                i++;
                continue;
            }
            if (txt[i] == ' ') {
                if (x == startX) {          // no space at the start of a line
                    i++;
                    continue;
                }
                x += width;
                i++;
                if (wrapRight < x) {
                    y += lineH;
                    x = startX;
                    continue;
                }
                // does the next word still fit on this line?
                int end = x;
                int j = i;
                while (txt[j] && (txt[j] != ' ') && (txt[j] != '\n')) {
                    if (FONT_INDEX(txt[j] - ' ') != FONT_NO_CHAR) end += GetCharWidthScaled(font, txt[j], scaleX);
                    j++;
                }
                if (wrapRight < end) {
                    y += lineH;
                    x = startX;
                }
                continue;
            }
            u16 h = font->charH;
            int index = FONT_INDEX(txt[i] - ' ');
            if (clipY0 < y + h && y < clipY1) {
                int rows = font->substruct0[font->fontIndex].rows;
                int col = index / rows;
                int row = index % rows;
                int cutTop = 0, cutBottom = 0, cutLeft = 0, cutRight = 0;
                if ((x < clipX0) || (clipX1 < x + font->kerning[index])) {
                    if (x < clipX0) cutLeft = (clipX0 - x) / scaleX;
                    if (clipX1 < x + font->kerning[index]) cutRight = ((x + font->kerning[index]) - clipX1) / scaleX;
                }
                // (written this way to match the original: the bottom tests read the font's
                // height again instead of h)
                if ((y < clipY0) || (clipY1 < y + font->charH)) {
                    if (y < clipY0) cutTop = (clipY0 - y) / scaleY;
                    if (clipY1 < y + font->charH) cutBottom = ((y + font->charH) - clipY1) / scaleY;
                }
                if (cutLeft < font->kerning[index] - cutRight && cutTop < charH - cutBottom) {
                    u8 red = font->col.R;
                    u8 green = font->col.G;
                    u8 blue = font->col.B;
                    if (txt[i] > '~') GetButtonColor(txt[i] - 0x7F, &red, &green, &blue);
                    int u = col * charW;
                    int v = row * charH;
                    Port_Image2DScope port2d(PORT_2D_TEXT);   // PORT (stage F)
                    // PORT (U50, Q61): BUTTON ICONS: YOURS (not when the icon is cut by the clip: the game's then)
                    if (txt[i] > '~' && !cutLeft && !cutRight && !cutTop && !cutBottom &&
                        Port_ButtonIconDraw(font, gg, (u8)txt[i], x, y, scaleX, scaleY, font->col.A)) {
                    } else
                    *gg = N64BorgImageDraw(*gg, font->currFont, x + cutLeft, y + cutTop,
                                           u + cutLeft, v + cutTop,
                                           (font->kerning[index] + u) - cutRight,
                                           (v + charH) - cutBottom, scaleX, scaleY,
                                           red, green, blue, font->col.A);
                }
            }
            x += width;
            i++;
        } while (txt[i]);
    }
    y += lineH;
    return y - startY;
}

// PrintChara at the font's own scale.
void Font::PrintCharaWapper(FontStruct* font, Gfx** gg, u32 chara, u32 x, int y, s16 clipX0, s16 clipY0,
                            s16 clipX1, s16 clipY1) {
    PrintChara(font, gg, chara, x, y, clipX0, clipY0, clipX1, clipY1, font->scale, font->scale);
}

// Draw one character at (x, y), clipped to the rectangle. Returns the x
// after it (x itself if nothing could be drawn).
int Font::PrintChara(FontStruct* font, Gfx** gg, u8 chara, s32 x, int y, s16 clipX0, s16 clipY0,
                     s16 clipX1, s16 clipY1, float scaleX, float scaleY) {
    int index = FONT_INDEX(chara - ' ');   // PORT: bounds-checked (see FONT_INDEX)
    int charW = font->charW;
    int charH = font->charH;
    int cutTop, cutBottom, cutLeft, cutRight;
    cutTop = 0;   // (cleared before the divide, in this order, like the ROM)
    cutBottom = 0;
    cutLeft = 0;
    cutRight = 0;
    int rows = font->substruct0[font->fontIndex].rows;
    int column = index / rows;
    int row = index % rows;

    if (font->currFont == NULL || index == FONT_NO_CHAR || chara == '\n') return x;
    // only if the character sticks out of the clip rectangle: how much to cut off
    if ((y < clipY0) || (clipY1 < y + charH)) {
        if (y < clipY0) cutTop = (clipY0 - y) / scaleY;
        if (clipY1 < y + font->charH) cutBottom = ((y + font->charH) - clipY1) / scaleY;
    }
    if ((x < clipX0) || (clipX1 < x + font->kerning[index])) {
        if (x < clipX0) cutLeft = (clipX0 - x) / scaleX;
        if (clipX1 < x + font->kerning[index]) cutRight = ((x + font->kerning[index]) - clipX1) / scaleX;
    }
    if (cutLeft < font->kerning[index] - cutRight && cutTop < charH - cutBottom) {
        u8 red = font->col.R;
        u8 green = font->col.G;
        u8 blue = font->col.B;
        if (chara > '~') GetButtonColor(chara - 0x7F, &red, &green, &blue);
        int u = column * charW;
        int v = row * charH;
        Port_Image2DScope port2d(PORT_2D_TEXT);   // PORT (stage F)
        // PORT (U50, Q61): BUTTON ICONS: YOURS (not when the icon is cut by the clip: the game's then)
        if (chara > '~' && !cutLeft && !cutRight && !cutTop && !cutBottom &&
            Port_ButtonIconDraw(font, gg, chara, x, y, scaleX, scaleY, font->col.A)) {
        } else
        *gg = N64BorgImageDraw(*gg, font->currFont, x + cutLeft, y + cutTop, u + cutLeft, v + cutTop,
                               (font->kerning[index] + u) - cutRight, (v + charH) - cutBottom,
                               scaleX, scaleY, red, green, blue, font->col.A);
    }
    // (written this way to match the original: x itself is moved on and returned)
    x += font->kerning[index] - cutRight - cutLeft;
    return x;
}

// Width of txt at the font's own scale.
int Font::GetWidth(FontStruct* font, const char* txt) {
    return GetWidthScaled(font, txt, font->scale);
}

// Width of txt (one line) at `scale`.
int Font::GetWidthScaled(FontStruct* font, const char* txt, float scale) {
    int w = 0;
    if (font->currFont == NULL) return 0;
    while (*txt) {
        u8 c = *txt;
        u32 i = c - ' ';
        if (FONT_INDEX(i) != FONT_NO_CHAR && c != '\n') w += (int)(font->kerning[FONT_INDEX(i)] * scale);
        txt++;
    }
    return w;
}

// Width of one character (unscaled).
u16 Font::GetCharWidth(FontStruct* font, u8 chara) {
    if (font->currFont == NULL) return 0;
    u32 i = chara - ' ';
    if (FONT_INDEX(i) != FONT_NO_CHAR && chara != '\n') return font->kerning[FONT_INDEX(i)];   // PORT: bounds-checked
    return 0;
}

// Width of one character at `scale`.
int Font::GetCharWidthScaled(FontStruct* font, char chara, float scale) {
    if (font->currFont == NULL) return 0;
    u32 i = (u8)chara - ' ';
    if (FONT_INDEX(i) != FONT_NO_CHAR && chara != '\n') return font->kerning[FONT_INDEX(i)] * scale;   // PORT: bounds-checked
    return 0;
}

// Height of str word-wrapped between x positions h and w, at the font's scale.
int Font::GetHeight(FontStruct* font, const char* str, int h, int w) {
    return GetHeightScaled(font, str, h, w, font->scale, font->scale);
}

// Height of str word-wrapped between x positions `x` and `right`.
int Font::GetHeightScaled(FontStruct* font, const char* str, int inputX, int right, float scaleX, float scaleY) {
    int i = 0;
    int x = inputX;   // the running x
    // written this way to match the original (last resort, no code): the starting x pinned to the
    // saved register $s7
    int startX = x;
    int height = 0;
    if ((font->currFont == NULL) || (str == NULL) || (x >= right) || (*str == '\0')) return 0;
    int lineH = font->charH * scaleY + 2.0f;
    do {
        int width = GetCharWidthScaled(font, (u8)str[i], scaleX);
        if ((u8)str[i] == '\n') {
            x = startX;
            height += lineH;
        } else if (FONT_INDEX((u8)str[i] - ' ') != FONT_NO_CHAR) {
            if ((u8)str[i] == ' ') {
                if (x != startX) {
                    // a space: wrap if the next word doesn't fit any more
                    x += width;
                    i++;
                    if (right < x) {
                        x = startX;
                        height += lineH;
                    } else {
                        int end = x;
                        int j = i;
                        while ((u8)str[j] && ((u8)str[j] != ' ') && ((u8)str[j] != '\n')) {
                            if (FONT_INDEX((u8)str[j] - ' ') != FONT_NO_CHAR) end += GetCharWidthScaled(font, (u8)str[j], scaleX);
                            j++;
                        }
                        if (right < end) {
                            x = startX;
                            height += lineH;
                        }
                    }
                    continue;
                }
            }
            else x += width;
        }
        i++;
    } while ((u8)str[i]);
    // written this way to match the original (last resort, no code): six uses of i raise its
    // allocation priority
    return height + lineH;
}


// PORT (the L and R icons): the original measures a cell on its top row only. The main font's L and R button cells
// (characters 0x88, 0x89) start a row lower, so their top row is all background: measured 0 wide, they were never
// drawn (on the N64 too). A cell whose top row comes out blank (0, or wrapped past 0 to 0xFFFF) is measured again on
// its widest row, with the same key pixel; a cell blank on every row keeps the original's result. Every other cell
// keeps the original's width. gPortFontTopRowOnly: the check's switch to see the original's widths.
bool gPortFontTopRowOnly = false;
template <typename T>
static void PortWidenBlankCells(const T* pixels, u16* sizes, int count, int rows, int charW, int charH, int width,
                                bool keyOutside) {
    for (int i = 0; i < count; i++) {
        if (sizes[i] != 0 && sizes[i] <= charW) continue;
        int base = (i / rows) * charW + width * (i % rows) * charH;
        T key = pixels[base + (keyOutside ? charW : charW - 1)];   // (the original's key: 8-bit inside, else the next cell's)
        int widest = 0;
        for (int y = 0; y < charH; y++)
            for (int x = charW; x > widest; x--)
                if (pixels[base + y * width + x - 1] != key) {
                    widest = x;
                    break;
                }
        if (widest > 0) sizes[i] = widest;
    }
}

// PORT (HD pictures, borg8.h): an HD font sheet, k times the size in the same grid. A character is as wide as the
// last column of its cell with a pixel that isn't all zero bytes, on any row, rounded up to a whole pixel of the
// original's size (the text code counts in those). So the sheet's maker marks a character's width with pixels that
// are transparent but not zero (white with no alpha, as the ROM's own sheets do) and leaves the rest of the cell
// zero; a cell that is all zero is 0 wide. False for a 4-bit sheet (the converter refuses those).
static bool PortMeasureHDSheet(const Borg8Header* b8, u16* sizes, int rows, int cols, int k) {
    int bytes;
    switch (b8->dat.format) {
        case BORG8_RBGA32: bytes = 4; break;
        case BORG8_RGBA16: case BORG8_IA16: bytes = 2; break;
        case BORG8_CI8: case BORG8_IA8: case BORG8_I8: bytes = 1; break;
        default: return false;
    }
    int cellW = (b8->dat.Width / cols) * k, cellH = (b8->dat.Height / rows) * k;
    size_t stride = (size_t)b8->dat.Width * k * bytes;
    const u8* pixels = (const u8*)b8->dat.offset;
    for (int i = 0; i < rows * cols; i++) {
        const u8* cell = pixels + (size_t)(i % rows) * cellH * stride + (size_t)(i / rows) * cellW * bytes;
        int widest = 0;
        for (int y = 0; y < cellH; y++) {
            const u8* row = cell + (size_t)y * stride;
            for (int x = cellW; x > widest; x--) {
                const u8* px = row + (size_t)(x - 1) * bytes;
                bool set = false;
                for (int b = 0; b < bytes; b++) set = set || px[b] != 0;
                if (set) {
                    widest = x;
                    break;
                }
            }
        }
        sizes[i] = (u16)((widest + k - 1) / k);
    }
    return true;
}

// Measure how wide each character of a font sheet really is: from the right
// edge of its cell, columns in the background colour (the key pixel) are cut off.
u8 Font::SetupBorg8(FontStruct* font, Borg8Header* b8, u16* sizes, u16 rows, u16 cols) {
    // PORT (HD pictures): an HD sheet is measured its own way (the original's reads below take the picture's
    // pixels as Width wide)
    if (Borg8_PortScale(&b8->dat) > 1) return PortMeasureHDSheet(b8, sizes, rows, cols, Borg8_PortScale(&b8->dat));
    u16 charW = b8->dat.Width / cols;
    u16 charH = b8->dat.Height / rows;
    int width = b8->dat.Width;
    // (each case: written this way to match the original: a separate row local, so the multiplies
    // come in the original's order; px is set before the loop and in it, so it stays in one register)
    switch (b8->dat.format) {
        case BORG8_RBGA32:      // 32-bit pixels
            for (int i = 0; i < rows * cols; i++) {
                u32* pixels = (u32*)b8->dat.offset;
                int row = i % rows;
                int base = (i / rows) * charW + width * row * charH;
                sizes[i] = charW;
                u32 key = pixels[base + charW];
                u32 px = pixels[base + sizes[i] - 1];
                while (px == key) {
                    sizes[i]--;
                    if (sizes[i] == 0xFFFF) break;   // PORT: (as for 8-bit pixels below)
                    px = pixels[base + sizes[i] - 1];
                }
            }
            break;
        case BORG8_RGBA16:
        case BORG8_IA16:        // 16-bit pixels
            for (int i = 0; i < rows * cols; i++) {
                u16* pixels = (u16*)b8->dat.offset;
                int row = i % rows;
                int base = (i / rows) * charW + width * row * charH;
                sizes[i] = charW;
                u16 key = pixels[base + charW];
                u16 px = pixels[base + sizes[i] - 1];
                while (px == key) {
                    sizes[i]--;
                    if (sizes[i] == 0xFFFF) break;   // PORT: (as for 8-bit pixels below)
                    px = pixels[base + sizes[i] - 1];
                }
            }
            break;
        case BORG8_CI8:
        case BORG8_IA8:
        case BORG8_I8:          // 8-bit pixels
            for (int i = 0; i < rows * cols; i++) {
                u8* pixels = (u8*)b8->dat.offset;
                int row = i % rows;
                int base = (i / rows) * charW + width * row * charH;
                sizes[i] = charW;
                u8 key = pixels[base + charW - 1];
                u8 px = pixels[base + sizes[i] - 1];
                while (px == key) {
                    sizes[i]--;
                    // PORT: a cell with nothing in it, nor to its left: stop past 0 (65535, as on the N64), don't read
                    // 64 KB further on, past the picture
                    if (sizes[i] == 0xFFFF) break;
                    px = pixels[base + sizes[i] - 1];
                }
            }
            break;
        case BORG8_CI4:
        case BORG8_IA4:
        case BORG8_I4:          // 4-bit pixels (the key is the low 3 bits of byte charW; the test reads high nibbles)
            for (int i = 0; i < rows * cols; i++) {
                u8* pixels = (u8*)b8->dat.offset;
                int row = i % rows;
                int base = (i / rows) * charW + width * row * charH;
                sizes[i] = charW;
                u8 key = pixels[charW] & 7;
                // two pixels per step (always at least one cut): written this way to match the original
                u8 px = key;
                while (px == key) {
                    sizes[i]--;
                    px = (pixels[base + sizes[i] - 1] >> 4) & 7;
                    if (px != key) break;
                    sizes[i]--;
                    px = (pixels[base + sizes[i] - 1] >> 4) & 7;
                }
            }
            break;
        default:
            return false;
    }
    // PORT (the L and R icons): see PortWidenBlankCells
    if (!gPortFontTopRowOnly) {
        int count = rows * cols;
        switch (b8->dat.format) {
            case BORG8_RBGA32:
                PortWidenBlankCells((const u32*)b8->dat.offset, sizes, count, rows, charW, charH, width, true);
                break;
            case BORG8_RGBA16:
            case BORG8_IA16:
                PortWidenBlankCells((const u16*)b8->dat.offset, sizes, count, rows, charW, charH, width, true);
                break;
            case BORG8_CI8:
            case BORG8_IA8:
            case BORG8_I8:
                PortWidenBlankCells((const u8*)b8->dat.offset, sizes, count, rows, charW, charH, width, false);
                break;
            default:   // (4-bit sheets: no font uses one; left as the original measures them)
                break;
        }
    }
    return true;
}

// PORT: fills this file's data-block globals at start-up (generated; see port/data_image.h).
#include "port/data/ui_Font.inc"
