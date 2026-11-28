// PORT (U68): the narrow font from the main one. See include/port/font_slim.h.
#include <cmath>   // (before the game's headers: mathN64.h declares __cosf its own way)
#include <cstring>
#include <cctype>
#include <string>
#include "port/font_slim.h"
#include "port/port_log.h"
#include "ui/font.h"
#include "borg/Borgindecies.h"

bool Port_FontSlimBuild(const Borg8Header* main, const u16* mainWidths, int mainRows, int mainCols, int cellW,
                        int cellH, int rows, int cols, float scale, Port_FontSlimSheet* out) {
    if (!main || !mainWidths || mainRows <= 0 || mainCols <= 0 || rows <= 0 || cols <= 0 || cellW <= 0 || cellH <= 0 ||
        !(scale > 0.0f) || scale > 1.0f)
        return false;
    const int k = Borg8_PortScale(&main->dat);
    const int fmt = main->dat.format;
    if (k < 2 || !main->dat.offset || (fmt != BORG8_IA16 && fmt != BORG8_RBGA32)) return false;
    if (main->dat.Width % mainCols || main->dat.Height % mainRows) return false;
    const int bytes = fmt == BORG8_IA16 ? 2 : 4;
    const int mCellW = main->dat.Width / mainCols, mCellH = main->dat.Height / mainRows;
    int gh = (int)std::lround(mCellH * k * scale);   // a letter's height here (it stands on the cell's floor)
    if (gh > cellH * k) gh = cellH * k;
    if (gh < 1) gh = 1;
    const int W = cellW * cols * k, H = cellH * rows * k, mW = main->dat.Width * k;
    const u8* src = (const u8*)main->dat.offset;
    Port_FontSlimSheet s;
    s.pixels.assign((size_t)W * H * bytes, 0);
    s.scale = scale;
    // one source pixel as straight RGBA (IA: the intensity three times)
    auto read = [&](int x, int y, float* rgba) {
        const u8* p = src + ((size_t)y * mW + x) * bytes;
        if (bytes == 2) rgba[0] = rgba[1] = rgba[2] = p[0], rgba[3] = p[1];
        else rgba[0] = p[0], rgba[1] = p[1], rgba[2] = p[2], rgba[3] = p[3];
    };
    const int cells = rows * cols < mainRows * mainCols ? rows * cols : mainRows * mainCols;
    for (int i = 0; i < cells; i++) {
        int mw = mainWidths[i];
        if (mw <= 0) continue;   // an empty cell stays all zero (0 wide)
        int nw = (int)std::lround(mw * scale);
        if (nw < 1) nw = 1;
        if (nw > cellW) nw = cellW;
        const int sx0 = (i / mainRows) * mCellW * k, sy0 = (i % mainRows) * mCellH * k;   // the letter in the main
        const int dx0 = (i / rows) * cellW * k, dy0 = (i % rows) * cellH * k;             // its cell here
        const float fx = (float)(mw * k) / (float)(nw * k), fy = (float)(mCellH * k) / (float)gh;
        for (int y = 0; y < cellH * k; y++)
            for (int x = 0; x < nw * k; x++) {
                u8* d = &s.pixels[((size_t)(dy0 + y) * W + dx0 + x) * bytes];
                int gy = y - (cellH * k - gh);   // the row of the shrunk letter (above it: nothing, but the width mark)
                if (gy < 0) {
                    if (bytes == 2) d[0] = 255, d[1] = 0;
                    else d[0] = d[1] = d[2] = 255, d[3] = 0;
                    continue;
                }
                // the source area this pixel covers, sampled 4 x 4 (a box filter: the letter shrunk evenly)
                float sum[4] = {0, 0, 0, 0}, a = 0;
                for (int sy = 0; sy < 4; sy++)
                    for (int sxx = 0; sxx < 4; sxx++) {
                        int px = sx0 + (int)((x + (sxx + 0.5f) / 4.0f) * fx);
                        int py = sy0 + (int)((gy + (sy + 0.5f) / 4.0f) * fy);
                        if (px >= sx0 + mw * k) px = sx0 + mw * k - 1;
                        if (py >= sy0 + mCellH * k) py = sy0 + mCellH * k - 1;
                        float c[4];
                        read(px, py, c);
                        sum[0] += c[0] * c[3], sum[1] += c[1] * c[3], sum[2] += c[2] * c[3];
                        a += c[3];
                    }
                u8 alpha = (u8)std::lround(a / 16.0f);
                if (alpha == 0) {   // see-through: white with no alpha, which marks the letter's width
                    if (bytes == 2) d[0] = 255, d[1] = 0;
                    else d[0] = d[1] = d[2] = 255, d[3] = 0;
                    continue;
                }
                u8 r = (u8)std::lround(sum[0] / a), g = (u8)std::lround(sum[1] / a), b = (u8)std::lround(sum[2] / a);
                if (bytes == 2) d[0] = (u8)((r + g + b) / 3), d[1] = alpha;
                else d[0] = r, d[1] = g, d[2] = b, d[3] = alpha;
            }
    }
    std::memset(&s.header, 0, sizeof s.header);
    s.header.head.index = -1;
    s.header.dat.format = (u16)fmt;
    s.header.dat.Width = (u16)(cellW * cols);
    s.header.dat.Height = (u16)(cellH * rows);
    s.header.dat.unk06 = (u16)k;
    *out = std::move(s);
    out->header.dat.offset = out->pixels.data();
    return true;
}

namespace {
Port_FontSlimSheet* sSheet = nullptr;   // the face's picture (kept for the program's life)
}

bool Port_FontSlimOwns(const Borg8Header* b8) {
    return sSheet && b8 == &sSheet->header;
}

bool Port_FontSlimFromMain(FontStruct* font) {
    if (!font || font->fontsLoaded < 2 || sSheet) return false;
    FontSubstruct* mainFace = nullptr;
    FontSubstruct* slim = nullptr;
    int slimIndex = -1;
    for (int i = 0; i < font->fontsLoaded; i++) {
        if (font->substruct0[i].borgIndex == BORG8_MainFont) mainFace = &font->substruct0[i];
        if (font->substruct0[i].borgIndex == BORG8_SlimFont) slim = &font->substruct0[i], slimIndex = i;
    }
    if (!mainFace || !slim || !mainFace->borgP || !slim->borgP || !mainFace->rowsCols || !slim->rowsCols) return false;
    if (Borg8_PortScale(&mainFace->borgP->dat) < 2 || Borg8_PortScale(&slim->borgP->dat) > 1) {
        Port_Log("font: the narrow face as it is (the main one isn't redrawn, or both are)");
        return false;
    }
    // how much narrower the narrow letters are than the main ones (A-Z, a-z): the amount the main letters shrink
    int mSum = 0, sSum = 0;
    for (int c = 'A'; c <= 'z'; c++) {
        int i = isalpha(c) ? Port_FontCellOf((u8)c) : PORT_FONT_NO_CELL;
        if (i == PORT_FONT_NO_CELL) continue;
        mSum += mainFace->rowsCols[i], sSum += slim->rowsCols[i];
    }
    float scale = mSum > 0 && sSum > 0 && sSum < mSum ? (float)sSum / (float)mSum : 1.0f;
    auto* sheet = new Port_FontSlimSheet;
    if (!Port_FontSlimBuild(mainFace->borgP, mainFace->rowsCols, mainFace->rows, mainFace->cols, slim->charW,
                            slim->charH, slim->rows, slim->cols, scale, sheet)) {
        delete sheet;
        Port_Log("font: the narrow face stays the ROM's (the main sheet can't be shrunk: format %d)",
                 mainFace->borgP->dat.format);
        return false;
    }
    sSheet = sheet;
    slim->borgP = &sheet->header;
    Font::SetupBorg8(font, slim->borgP, slim->rowsCols, slim->rows, slim->cols);   // the widths, as an HD sheet's
    if (font->fontIndex == slimIndex) {   // (the narrow face current: its picture and widths again)
        font->currFont = slim->borgP;
        font->kerning = slim->rowsCols;
    }
    Port_Log("font: the narrow face made from the redrawn main one (letters x %.3f: cells %dx%d from %dx%d, factor %d)",
             sheet->scale, slim->charW, slim->charH, mainFace->charW, mainFace->charH,
             (int)sheet->header.dat.unk06);
    return true;
}
