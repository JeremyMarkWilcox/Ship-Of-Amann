// PORT: 2D texture filtering (stage F): the kinds, the settings and the counts. See include/port/image2d.h.

#include "port/image2d.h"
#include <cstdio>
#include "port/port_log.h"

namespace {

Port_Image2DKind sKind = PORT_2D_OTHER;
Port_Image2DFilter sSetting = kPortImage2DDefault;
int sOverride[PORT_2D_KINDS] = {-1, -1, -1, -1, -1, -1, -1, -1};
const void* sPhotos[8];   // marked picture headers (a few at most: the pak menus' panels)
u32 sCounts[PORT_2D_KINDS][PORT_2D_FILTERS];
int sRenderHeight = -1;   // -1: nothing asked

const char* const kKindNames[PORT_2D_KINDS] = {"other", "text", "menu", "hud", "combat", "logo", "picture", "photo"};
const char* const kFilterNames[PORT_2D_FILTERS] = {"smooth", "sharp", "crisp", "upscaled"};
const char* const kOldFilterNames[PORT_2D_FILTERS] = {"vanilla", "sharp", "pixel", "upscaled"};   // F1/F2's words

} // namespace

Port_Image2DScope::Port_Image2DScope(Port_Image2DKind kind) : saved(sKind) {
    sKind = kind;
}
Port_Image2DScope::~Port_Image2DScope() {
    sKind = saved;
}
Port_Image2DKind Port_Image2DCurrentKind() {
    return sKind;
}

void Port_Image2DSetSetting(Port_Image2DFilter filter) {
    sSetting = filter < PORT_2D_FILTERS ? filter : kPortImage2DDefault;
}
Port_Image2DFilter Port_Image2DGetSetting() {
    return sSetting;
}
void (*sSaver)(Port_Image2DFilter) = nullptr;
const char* Port_Image2DOptionText() {
    static const char* const kTexts[PORT_2D_FILTERS] = {"2D FILTER: SMOOTH", "2D FILTER: SHARP", "2D FILTER: CRISP",
                                                        "2D FILTER: UPSCALED"};
    return kTexts[sSetting];
}
int sOptionDir = 1;
void Port_Image2DOptionDir(int dir) {
    sOptionDir = dir < 0 ? -1 : 1;
}
void Port_Image2DOptionFlip() {
    // Right: upscaled -> crisp -> smooth -> upscaled; Left the other way (sharp, the CVar's own, goes to upscaled)
    static const Port_Image2DFilter kRound[3] = {PORT_2D_UPSCALED, PORT_2D_CRISP, PORT_2D_SMOOTH};
    int at = sSetting == PORT_2D_CRISP ? 1 : sSetting == PORT_2D_SMOOTH ? 2 : 0;
    sSetting = sSetting == PORT_2D_SHARP ? PORT_2D_UPSCALED : kRound[(at + sOptionDir + 3) % 3];
    if (sSaver) sSaver(sSetting);
    Port_Log("options: 2D filter %s", kFilterNames[sSetting]);
}
void Port_Image2DSetSaver(void (*saver)(Port_Image2DFilter)) {
    sSaver = saver;
}
void Port_Image2DSetOverride(Port_Image2DKind kind, int filter) {
    if (kind < PORT_2D_KINDS) sOverride[kind] = (filter >= 0 && filter < PORT_2D_FILTERS) ? filter : -1;
}
int Port_Image2DGetOverride(Port_Image2DKind kind) {
    return kind < PORT_2D_KINDS ? sOverride[kind] : -1;
}
Port_Image2DFilter Port_Image2DFilterFor(Port_Image2DKind kind) {
    if (kind == PORT_2D_OTHER || kind >= PORT_2D_KINDS) return PORT_2D_SMOOTH;
    if (sOverride[kind] >= 0) return (Port_Image2DFilter)sOverride[kind];
    if (kind == PORT_2D_PHOTO) return PORT_2D_SMOOTH;
    return sSetting;
}

void Port_Image2DMarkPhoto(const void* h, bool photo) {
    if (!h) return;
    for (auto& p : sPhotos)
        if (p == h) {
            if (!photo) p = nullptr;
            return;
        }
    if (photo)
        for (auto& p : sPhotos)
            if (p == nullptr) {
                p = h;
                return;
            }
}
bool Port_Image2DIsPhoto(const void* h) {
    if (!h) return false;
    for (const void* p : sPhotos)
        if (p == h) return true;
    return false;
}

const char* Port_Image2DKindName(Port_Image2DKind kind) {
    return kind < PORT_2D_KINDS ? kKindNames[kind] : "?";
}
const char* Port_Image2DFilterName(Port_Image2DFilter filter) {
    return filter < PORT_2D_FILTERS ? kFilterNames[filter] : "?";
}
bool Port_Image2DParseFilter(const std::string& word, Port_Image2DFilter* filter) {
    for (int i = 0; i < PORT_2D_FILTERS; i++)
        if (word == kFilterNames[i] || word == kOldFilterNames[i]) {
            *filter = (Port_Image2DFilter)i;
            return true;
        }
    return false;
}
bool Port_Image2DParseKind(const std::string& word, Port_Image2DKind* kind) {
    for (int i = 0; i < PORT_2D_KINDS; i++)
        if (word == kKindNames[i]) {
            *kind = (Port_Image2DKind)i;
            return true;
        }
    return false;
}

void Port_Image2DCountDraw(Port_Image2DKind kind, Port_Image2DFilter filter) {
    if (kind < PORT_2D_KINDS && filter < PORT_2D_FILTERS) sCounts[kind][filter]++;
}
u32 Port_Image2DDrawCount(Port_Image2DKind kind, Port_Image2DFilter filter) {
    return (kind < PORT_2D_KINDS && filter < PORT_2D_FILTERS) ? sCounts[kind][filter] : 0;
}
void Port_Image2DReport() {
    char line[512];
    int n = snprintf(line, sizeof line, "2D draws: setting %s;", kFilterNames[sSetting]);
    u32 total = 0;
    for (int k = 0; k < PORT_2D_KINDS; k++) {
        for (int f = 0; f < PORT_2D_FILTERS; f++) {
            if (!sCounts[k][f]) continue;
            total += sCounts[k][f];
            if (n < (int)sizeof line - 40)   // (room for an entry; the line is long enough for all 21)
                n += snprintf(line + n, sizeof line - n, " %s %u %s,", kKindNames[k], sCounts[k][f], kFilterNames[f]);
            sCounts[k][f] = 0;
        }
    }
    Port_Image2DSharpStats sh = Port_Image2DSharpGetStats();
    if (total)
        Port_Log("%.*s; sharp copies %u (%llu KB), made %u, dropped %u, blocks %u; HD picture draws %u", n - 1, line,
                 sh.copies, (unsigned long long)(sh.bytes / 1024), sh.made, sh.dropped, sh.blocks,
                 Port_Image2DHDDrawCount());
}

void Port_Image2DRequestRenderHeight(int height) {
    sRenderHeight = height < 0 ? -1 : height;
}
bool Port_Image2DTakeRenderHeight(int* height) {
    if (sRenderHeight < 0) return false;
    *height = sRenderHeight;
    sRenderHeight = -1;
    return true;
}
