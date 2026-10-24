// The check mode's graphics section (stage A5).
//   G1: the display-list walker (port/gfx_walk.h) on small constructed lists, one per kind of finding.
//   G3: the frame the port gives Fast3D (port/gfx_frame.h) around a game list.
//   G3a: the walker counts tile loads an unpatched Fast3D reads as block loads (cmake/patch-libultraship.cmake).

#include "check_gfx.h"
#include "check_report.h"

#include "typedefs.h"
#include "engine/graphics.h"
#include "port/gfx_walk.h"
#include "port/gfx_frame.h"

using namespace CheckReport;

extern gfxManager gGfxManager;

namespace {

// Walk `list` alone (the stats start from nothing); `bufferBytes` 0: no buffer check.
const Port_GfxWalkStats& Walk(const Gfx* list, u32 listBytes = 0, u32 bufferBytes = 0) {
    Port_GfxWalkReset(false);
    Port_GfxWalk(list, listBytes, bufferBytes, "check");
    return Port_GfxWalkGetStats();
}

// Only the one kind of finding (once), nothing else.
bool Only(const Port_GfxWalkStats& s, Port_GfxFinding kind) {
    for (int k = 0; k < kGfxFindingKinds; k++)
        if (s.findings[k] != (k == kind ? 1u : 0u)) return false;
    return true;
}

void CheckWalker() {
    static Vtx vtx[4];
    static u16 texture[16];
    static Gfx child[2], top[8], bad[8], self[2];
    Gfx* g;

    // clean: a segment, a marked vertex load in it, a call to a list with a plain texture pointer
    g = child;
    gDPSetTextureImage(g++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, texture);
    gSPEndDisplayList(g++);
    g = top;
    gSPSegment(g++, 0xA, vtx);
    gSPVertex(g++, (Vtx*)(uintptr_t)0x0A000001, 4, 0);
    gSPDisplayList(g++, child);
    gDPPipeSync(g++);
    gSPEndDisplayList(g++);
    {
        const Port_GfxWalkStats& s = Walk(top, 5 * sizeof(Gfx), 0x6400 * sizeof(Gfx));
        u32 findings = Port_GfxWalkFindingCount();
        u32 commands = s.maxCommands;
        Check(findings == 0 && commands == 7, "a clean list: no findings (%u), 7 commands followed (%u)", findings,
              commands);
    }

    // a texture image in segment 0xB without bit 0 (what Anim.cpp's texture loads did before G2)
    g = bad;
    gDPSetTextureImage(g++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, (void*)(uintptr_t)0x0B000000);
    gSPEndDisplayList(g++);
    Check(Only(Walk(bad), kGfxUnmarked), "an unmarked segment address (0x0B000000) is found");

    // a call into a segment that was never set
    g = bad;
    gSPDisplayList(g++, (Gfx*)(uintptr_t)0x0D000001);
    gSPEndDisplayList(g++);
    Check(Only(Walk(bad), kGfxUnresolved), "a list call into an unset segment is unresolved");

    // a segment base that is itself marked
    g = bad;
    gSPSegment(g++, 0x6, (void*)(uintptr_t)0x0A000001);
    gSPEndDisplayList(g++);
    Check(Only(Walk(bad), kGfxBadSegment), "a marked segment base is a bad segment");

    // a command outside F3DEX2 and the port's extensions
    g = bad;
    g->words.w0 = (uintptr_t)0x20u << 24;
    g->words.w1 = 0;
    g++;
    gSPEndDisplayList(g++);
    Check(Only(Walk(bad), kGfxUnknownOp), "an unknown command (0x20) is found");

    // a list longer than its buffer
    Check(Only(Walk(child, 0x200, 0x100), kGfxOverflow), "a list past its buffer is found");

    // a list that calls itself: F3DEX2's 18 levels, then too deep (once)
    g = self;
    gSPDisplayList(g++, self);
    gSPEndDisplayList(g++);
    Check(Only(Walk(self), kGfxTooDeep), "lists nested past 18 levels are found");

    // a list that branches to itself never ends
    g = self;
    gSPBranchList(g++, self);
    gSPEndDisplayList(g++);
    Check(Only(Walk(self), kGfxRunaway), "a list that never ends is stopped and found");

    // a branch doesn't come back: the branching list's next command isn't run
    g = top;
    gSPBranchList(g++, child);
    gDPPipeSync(g++);
    gSPEndDisplayList(g++);
    {
        const Port_GfxWalkStats& s = Walk(top);
        u32 commands = s.maxCommands;
        Check(Port_GfxWalkFindingCount() == 0 && commands == 3, "a branch doesn't return (3 commands, %u)", commands);
    }

    // counted for the log: a depth clear, another colour image, a texture invalidation
    static u16 depth[16], other[16];
    u16* savedDepth = gGfxManager.DepthBuffer;
    gGfxManager.DepthBuffer = depth;
    g = top;
    gDPSetColorImage(g++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 4, depth);
    gDPSetColorImage(g++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 4, other);
    __gSPInvalidateTexCache(g++, (uintptr_t)texture);
    gSPEndDisplayList(g++);
    {
        const Port_GfxWalkStats& s = Walk(top);
        u32 clears = s.depthClears, others = s.otherColorImages, inval = s.invalidations;
        Check(Port_GfxWalkFindingCount() == 0 && clears == 1 && others == 1 && inval == 1,
              "counted: depth clears %u, other colour images %u, texture invalidations %u (1 each)", clears, others,
              inval);
    }
    gGfxManager.DepthBuffer = savedDepth;
    Port_GfxWalkReset();
}

// Tile loads from a 36-pixel-wide IA8 sheet, as the menu font's: a 4x9 glyph is 36 bytes, one row of the sheet.
u32 TilesAsBlocks(u32 width) {
    static u8 sheet[36 * 18];
    static Gfx list[16];
    Gfx* g = list;
    gDPLoadTextureTile(g++, sheet, G_IM_FMT_IA, G_IM_SIZ_8b, 36, 0, 12, 9, 12 + width - 1, 17, 0, G_TX_CLAMP,
                       G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
    gSPEndDisplayList(g++);
    Walk(list);
    return Port_GfxWalkFindingCount() == 0 ? Port_GfxWalkGetStats().tilesAsBlocks : 999;
}

void CheckTilesAsBlocks() {
    u32 narrow = TilesAsBlocks(4), wide = TilesAsBlocks(8);
    Check(narrow == 1, "a 4x9 tile of a 36-wide 8-bit image: counted as read as a block, no finding (%u)", narrow);
    Check(wide == 0, "an 8x9 tile of the same image: not counted (%u)", wide);
    Port_GfxWalkReset();
}

void CheckFrame() {
    static Gfx game[3];
    Gfx* g = game;
    gDPPipeSync(g++);
    gDPFullSync(g++);
    gSPEndDisplayList(g++);
    Gfx* frame = Port_GfxWrapFrame(game);
    u8 op0 = (u8)(frame[0].words.w0 >> 24), op1 = (u8)(frame[1].words.w0 >> 24);
    bool callsGame = op0 == G_DL && (Gfx*)frame[0].words.w1 == game && ((frame[0].words.w0 >> 16) & 0xFF) == G_DL_PUSH;
    Check(callsGame && op1 == G_ENDDL, "the frame calls the game's list (push), then ends (0x%02X 0x%02X)", op0, op1);
    const Port_GfxWalkStats& s = Walk(frame, sizeof(game), 0x6400 * sizeof(Gfx));
    u32 commands = s.maxCommands;
    Check(Port_GfxWalkFindingCount() == 0 && commands == 5, "the frame walks clean: the game's 3 commands and its 2 (%u)",
          commands);
    Port_GfxWalkReset();
}

} // namespace

void CheckGfx() {
    Section("A5 G1 display-list walker");
    Guarded("the walker", CheckWalker);
    Section("A5 G3 the frame");
    Guarded("the frame", CheckFrame);
    Section("A5 G3a tile loads read as blocks");
    Guarded("tile loads", CheckTilesAsBlocks);
}
