// PORT: the display-list walker (stage A5 G1): see port/gfx_walk.h.

#include "port/gfx_walk.h"

#include <cstdio>
#include <cstring>
#include <map>
#include <tuple>
#include "engine/graphics.h"
#include "port/boot.h"
#include "port/game_heap.h"
#include "port/gfx_frame.h"
#include "port/port_log.h"
#include "port/image2d.h"   // the sharp copies live in the program's heap (stage F2)

extern gfxManager gGfxManager;   // src/engine/Gfx.cpp (the list buffer's size)

namespace {

constexpr int kMaxDepth = 18;             // F3DEX2's display-list stack
constexpr u32 kMaxCommands = 2000000;     // per frame: more is a list that never ends
constexpr int kExamples = 3;              // kept per kind for the report
constexpr int kSegments = 16;

const char* const kFindingNames[kGfxFindingKinds] = {
    "unmarked segment address", "unresolved", "bad segment", "unknown command", "list past its buffer",
    "lists nested too deep", "runaway list",
};

struct Example {
    char text[200];
};

Port_GfxWalkStats gStats;
Example gExamples[kGfxFindingKinds][kExamples];
Example gTileExamples[kExamples];   // tile loads an unpatched Fast3D would read as block loads
Example gRowExamples[kExamples];    // one-row tile loads it would read as empty
Example gShapeExamples[kExamples];  // tile loads with another load's address and size but not its shape
// every tile load seen: (start address, bytes, image row bytes) -> row bytes of the load (A5 G8, fix 3)
std::map<std::tuple<uintptr_t, u32, u32>, u32> gLoadShapes;
bool gLogFindings = true;

const char* OpName(u8 op) {
    switch (op) {
    case G_VTX: return "G_VTX";
    case G_BRANCH_Z: return "G_BRANCH_Z";
    case G_MTX: return "G_MTX";
    case G_MOVEMEM: return "G_MOVEMEM";
    case G_MOVEWORD: return "G_MOVEWORD";
    case G_DL: return "G_DL";
    case G_SETTIMG: return "G_SETTIMG";
    case G_SETZIMG: return "G_SETZIMG";
    case G_SETCIMG: return "G_SETCIMG";
    default: return "command";
    }
}

// The commands Fast3D's F3DEX2 table runs that the game may send (G_NOOP 0xC0 for the RDP; 0x00-0x07 and
// 0xD3-0xFF are F3DEX2's own), and the libultraship extensions the port itself adds in A5.
bool KnownOp(u8 op) {
    if (op <= 0x07 || op >= 0xD3 || op == 0xC0) return true;
    return op == G_INVALTEXCACHE || op == G_COPYFB || op == G_READFB || op == G_TEXRECT_WIDE || op == G_FILLWIDERECT;
}

struct Walker {
    const char* context;
    uintptr_t seg[kSegments] = {};
    const Gfx* stack[kMaxDepth];
    int depth = 0;
    u32 commands = 0;
    uintptr_t half1 = 0;  // the last G_RDPHALF_1's word (G_BRANCH_Z's list address)
    u32 imageWidth = 0;   // the last G_SETTIMG's width (pixels) and size (G_IM_SIZ_*)
    u32 imageSiz = 0;
    uintptr_t imageAddr = 0;   // the last G_SETTIMG's address, resolved
    uintptr_t heapStart = (uintptr_t)Port_GameHeapStart();
    uintptr_t heapEnd = heapStart + Port_GameHeapSize();

    void Find(Port_GfxFinding kind, const Gfx* at, const char* what) {
        u32 n = gStats.findings[kind]++;
        char text[200];
        snprintf(text, sizeof(text), "%s: %s (w0 %08lX w1 %lX) at depth %d, command %u of the frame; %s",
                 kFindingNames[kind], what, at ? (unsigned long)(u32)at->words.w0 : 0ul,
                 at ? (unsigned long)at->words.w1 : 0ul, depth, commands, context ? context : "");
        if (n < kExamples) strcpy(gExamples[kind][n].text, text);
        if (n == 0 && gLogFindings) Port_Log("gfx walk: %s", text);
    }

    // An address in a command: check it as Fast3D will see it. Returns what it points to (NULL if nothing).
    const void* Address(const Gfx* at, uintptr_t a, const char* op) {
        char what[96];
        if (a & 1) {
            u32 s = (u32)(a >> 24);
            if (s >= kSegments) {
                snprintf(what, sizeof(what), "%s in segment %u", op, s);
                Find(kGfxBadSegment, at, what);
                return nullptr;
            }
            if (seg[s] == 0) {
                snprintf(what, sizeof(what), "%s in segment 0x%X, never set", op, s);
                Find(kGfxUnresolved, at, what);
                return nullptr;
            }
            return (const void*)(seg[s] + (a & 0x00FFFFFE));
        }
        if (a >= 0x01000000 && a < 0x10000000 && !(a >= heapStart && a < heapEnd) && !Port_Image2DOwns(a)) {
            snprintf(what, sizeof(what), "%s in segment 0x%X", op, (u32)(a >> 24));
            Find(kGfxUnmarked, at, what);
            return nullptr;
        }
        return (const void*)a;
    }

    // A tile load whose size equals its image's row size: Fast3D (before our fix) takes it for a block load and
    // reads its rows with the tile's own width as the stride (cmake/patch-libultraship.cmake, fix 1). The sizes as
    // GfxDpLoadTile computes them: 4- and 8-bit loads in bytes as they are, 16-bit times 2, 32-bit times 4.
    void TileLoad(const Gfx* g, uintptr_t w0, uintptr_t w1) {
        u32 uls = (u32)(w0 >> 12) & 0xFFF, ult = (u32)w0 & 0xFFF, lrs = (u32)(w1 >> 12) & 0xFFF, lrt = (u32)w1 & 0xFFF;
        if (lrs < uls || lrt < ult) return;
        u32 width = ((lrs - uls) >> 2) + 1, height = ((lrt - ult) >> 2) + 1;
        u32 shift = imageSiz == G_IM_SIZ_16b ? 1 : imageSiz == G_IM_SIZ_32b ? 2 : 0;
        u32 bytes = width << shift;
        if (height == 1 && width == imageWidth && (bytes & 7) != 0) {   // fix 2: its row taken as a padded TMEM line
            u32 n = gStats.oneRowTiles++;
            if (n < kExamples)
                snprintf(gRowExamples[n].text, sizeof(gRowExamples[n].text),
                         "a %ux1 tile of a %u-pixel-wide image (w0 %08lX w1 %lX); %s", width, imageWidth,
                         (unsigned long)(u32)w0, (unsigned long)w1, context ? context : "");
            return;
        }
        // fix 3: a load with the address and size of an earlier one but another shape (Fast3D's cache, unpatched,
        // hands back the earlier one's texture)
        if (imageAddr) {
            u32 imageLine = imageWidth << shift;
            auto key = std::make_tuple(imageAddr + (uintptr_t)(ult >> 2) * imageLine + ((uls >> 2) << shift),
                                       bytes * height, imageLine);
            auto it = gLoadShapes.find(key);
            if (it == gLoadShapes.end()) {
                gLoadShapes[key] = bytes;
            } else if (it->second != bytes) {
                u32 n = gStats.shapeClashes++;
                if (n < kExamples)
                    snprintf(gShapeExamples[n].text, sizeof(gShapeExamples[n].text),
                             "a %ux%u tile of a %u-pixel-wide image (%u bytes a row), after a load of as many bytes "
                             "there with %u a row (w0 %08lX w1 %lX); %s", width, height, imageWidth, bytes, it->second,
                             (unsigned long)(u32)w0,
                             (unsigned long)w1, context ? context : "");
                it->second = bytes;
            }
        }
        if (height < 2 || bytes * height != (imageWidth << shift)) return;
        u32 n = gStats.tilesAsBlocks++;
        if (n < kExamples)
            snprintf(gTileExamples[n].text, sizeof(gTileExamples[n].text),
                     "a %ux%u tile of a %u-pixel-wide image (w0 %08lX w1 %lX); %s", width, height, imageWidth,
                     (unsigned long)(u32)w0, (unsigned long)w1, context ? context : "");
    }

    void Run(const Gfx* g) {
        while (g) {
            if (++commands > kMaxCommands) {
                Find(kGfxRunaway, g, "the frame doesn't end");
                return;
            }
            uintptr_t w0 = g->words.w0, w1 = g->words.w1;
            u8 op = (u8)(w0 >> 24);
            if (!KnownOp(op)) {
                char what[48];
                snprintf(what, sizeof(what), "opcode 0x%02X", op);
                Find(kGfxUnknownOp, g, what);
            }
            switch (op) {
            case G_ENDDL:
                g = depth ? stack[--depth] : nullptr;
                continue;
            case G_DL: {
                const Gfx* target = (const Gfx*)Address(g, w1, "G_DL");
                bool branch = ((w0 >> 16) & 0xFF) == G_DL_NOPUSH;
                if (!target) {
                    if (w1 == 0) Find(kGfxUnresolved, g, "G_DL to nothing");
                    g++;
                    continue;
                }
                if (!branch) {
                    if (depth == kMaxDepth) {
                        Find(kGfxTooDeep, g, "G_DL");
                        g++;
                        continue;
                    }
                    stack[depth++] = g + 1;
                }
                g = target;
                continue;
            }
            case G_MOVEWORD:
                if (((w0 >> 16) & 0xFF) == G_MW_SEGMENT) {
                    u32 s = (u32)((w0 & 0xFFFF) / 4);
                    if (s >= kSegments) Find(kGfxBadSegment, g, "segment number past 15");
                    else {
                        if (w1 & 1) Find(kGfxBadSegment, g, "a segment base that is itself marked");
                        seg[s] = w1;
                    }
                }
                break;
            case G_RDPHALF_1: half1 = w1; break;
            case G_LOADTILE: TileLoad(g, w0, w1); break;
            case G_BRANCH_Z: Address(g, half1, OpName(op)); break;
            case G_SETTIMG:
                imageWidth = (u32)(w0 & 0xFFF) + 1;
                imageSiz = (u32)(w0 >> 19) & 3;
                imageAddr = w1 ? (uintptr_t)Address(g, w1, OpName(op)) : 0;
                break;
            case G_VTX:
            case G_MTX:
            case G_MOVEMEM:
            case G_SETZIMG:
                if (w1) Address(g, w1, OpName(op));
                break;
            case G_SETCIMG: {
                const void* p = Address(g, w1, OpName(op));
                if (p == Graphics::GetDepthBuffer()) gStats.depthClears++;
                else if (p != Graphics::GetFrameBuffer(0) && p != Graphics::GetFrameBuffer(1)) gStats.otherColorImages++;
                break;
            }
            case G_INVALTEXCACHE: gStats.invalidations++; break;
            case G_TEXRECT_WIDE: g += 2; break;    // libultraship's wide rectangles (stage H2): 3 and 2 words
            case G_FILLWIDERECT: g += 1; break;
            default: break;
            }
            g++;
        }
    }
};

} // namespace

void Port_GfxWalk(const Gfx* list, u32 listBytes, u32 bufferBytes, const char* context) {
    Walker w;
    w.context = context;
    if (bufferBytes && listBytes > bufferBytes) {
        char what[96];
        snprintf(what, sizeof(what), "%u bytes in a %u-byte buffer", listBytes, bufferBytes);
        w.Find(kGfxOverflow, list, what);
    }
    w.Run(list);
    gStats.frames++;
    gStats.commands += w.commands;
    if (w.commands > gStats.maxCommands) gStats.maxCommands = w.commands;
    if (listBytes > gStats.maxListBytes) gStats.maxListBytes = listBytes;
}

void Port_GfxWalkFrame(OSScTask* task, const Gfx* frame) {
    Port_GameStatus s;
    Port_GetGameStatus(&s);
    OSSched* sched = Port_GameScheduler();
    char context[96];
    snprintf(context, sizeof(context), "retrace %u, app %d, game %d, title %d", sched ? sched->retraceCount : 0,
             s.appState, s.gameState, s.titleMenu);
    Port_GfxWalk(frame, task->list.t.data_size, gGfxManager.dListSize, context);
}

void Port_GfxWalkTask(OSScTask* task) {
    if (task->list.t.type != M_GFXTASK) return;
    Port_GfxWalkFrame(task, Port_GfxWrapFrame((Gfx*)task->list.t.data_ptr));
}

void Port_GfxWalkReset(bool logFindings) {
    memset(&gStats, 0, sizeof(gStats));
    memset(gExamples, 0, sizeof(gExamples));
    memset(gTileExamples, 0, sizeof(gTileExamples));
    memset(gRowExamples, 0, sizeof(gRowExamples));
    memset(gShapeExamples, 0, sizeof(gShapeExamples));
    gLoadShapes.clear();
    gLogFindings = logFindings;
}

const Port_GfxWalkStats& Port_GfxWalkGetStats() { return gStats; }

u32 Port_GfxWalkFindingCount() {
    u32 n = 0;
    for (u32 f : gStats.findings) n += f;
    return n;
}

void Port_GfxWalkReport() {
    const Port_GfxWalkStats& s = gStats;
    Port_Log("gfx walk: %u frames, %llu commands (%llu a frame, at most %u), longest list %u bytes; %u depth clears, "
             "%u other colour images, %u texture invalidations",
             s.frames, (unsigned long long)s.commands, (unsigned long long)(s.frames ? s.commands / s.frames : 0),
             s.maxCommands, s.maxListBytes, s.depthClears, s.otherColorImages, s.invalidations);
    if (s.tilesAsBlocks) {
        Port_Log("gfx walk: %u tile loads an unpatched Fast3D reads as block loads (fixed: cmake/patch-libultraship.cmake), "
                 "e.g.:", s.tilesAsBlocks);
        for (int i = 0; i < kExamples && i < (int)s.tilesAsBlocks; i++) Port_Log("gfx walk:   %s", gTileExamples[i].text);
    }
    if (s.oneRowTiles) {
        Port_Log("gfx walk: %u one-row tile loads an unpatched Fast3D reads as empty (fixed: cmake/patch-libultraship.cmake), "
                 "e.g.:", s.oneRowTiles);
        for (int i = 0; i < kExamples && i < (int)s.oneRowTiles; i++) Port_Log("gfx walk:   %s", gRowExamples[i].text);
    }
    if (s.shapeClashes) {
        Port_Log("gfx walk: %u tile loads with the address and size of an earlier load but another shape: an unpatched "
                 "Fast3D gives them its texture (fixed: cmake/patch-libultraship.cmake), e.g.:", s.shapeClashes);
        for (int i = 0; i < kExamples && i < (int)s.shapeClashes; i++) Port_Log("gfx walk:   %s", gShapeExamples[i].text);
    }
    u32 total = Port_GfxWalkFindingCount();
    if (total == 0) {
        Port_Log("gfx walk: no findings");
        return;
    }
    for (int k = 0; k < kGfxFindingKinds; k++) {
        if (!s.findings[k]) continue;
        Port_Log("gfx walk: %u x %s, e.g.:", s.findings[k], kFindingNames[k]);
        for (int i = 0; i < kExamples && i < (int)s.findings[k]; i++) Port_Log("gfx walk:   %s", gExamples[k][i].text);
    }
}
