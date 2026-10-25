// PORT: keeping Fast3D's texture cache honest (stage A5 G5): see port/tex_cache.h.

#include "port/tex_cache.h"

#include <algorithm>
#include "port/port_log.h"
#include "port/image2d.h"   // the sharp copies of changed images are dropped too (stage F2)

namespace {
std::vector<Port_TexRange> sQueue;
bool sTaken = false;
bool sClearEveryFrame = false;
Port_TexCounts sCounts = {};

void Queue(const void* p, size_t bytes) {
    if (!sTaken || p == nullptr || bytes == 0) return;
    sQueue.push_back({ (uintptr_t)p, (uintptr_t)p + bytes });
}
} // namespace

void Port_TexMemFreed(const void* p, size_t bytes) {
    sCounts.freed++;
    Queue(p, bytes);
    Port_Image2DTexMemChanged(p, bytes);
}

void Port_TexMemChanged(const void* p, size_t bytes) {
    sCounts.changed++;
    Queue(p, bytes);
    Port_Image2DTexMemChanged(p, bytes);
}

void Port_TexSetTaken(bool taken) {
    sTaken = taken;
    if (!taken) sQueue.clear();
}

std::vector<Port_TexRange> Port_TexTakeRanges() {
    std::vector<Port_TexRange> r;
    r.swap(sQueue);
    std::sort(r.begin(), r.end(), [](const Port_TexRange& a, const Port_TexRange& b) { return a.start < b.start; });
    size_t out = 0;
    for (size_t i = 0; i < r.size(); i++) {
        if (out > 0 && r[i].start <= r[out - 1].end) r[out - 1].end = std::max(r[out - 1].end, r[i].end);
        else r[out++] = r[i];
    }
    r.resize(out);
    return r;
}

bool Port_TexInRanges(const std::vector<Port_TexRange>& ranges, uintptr_t addr) {
    // the last range starting at or before addr
    auto it = std::upper_bound(ranges.begin(), ranges.end(), addr,
                               [](uintptr_t a, const Port_TexRange& r) { return a < r.start; });
    if (it == ranges.begin()) return false;
    --it;
    return addr < it->end;
}

void Port_TexSetClearEveryFrame(bool on) { sClearEveryFrame = on; }
bool Port_TexClearEveryFrame() { return sClearEveryFrame; }
void Port_TexNoteDropped(u32 n) { sCounts.dropped += n; }
Port_TexCounts Port_TexGetCounts() { return sCounts; }

void Port_TexReport() {
    Port_Log("texture cache: %llu frees and %llu in-place changes reported; %llu cached textures dropped",
             (unsigned long long)sCounts.freed, (unsigned long long)sCounts.changed,
             (unsigned long long)sCounts.dropped);
}
