// PORT (U46f): the pointer pictures' plain part (port/cursor_art.h).
#include "port/cursor_art.h"

bool Port_CursorScale(const u8* rgba, int w, int h, int factor, std::vector<u8>* out) {
    if (!rgba || w <= 0 || h <= 0 || w > 256 || h > 256 || factor < 1 || factor > 16) return false;
    int bw = w * factor, bh = h * factor;
    out->assign((size_t)bw * bh * 4, 0);
    for (int y = 0; y < bh; y++)
        for (int x = 0; x < bw; x++) {
            const u8* from = rgba + ((size_t)(y / factor) * w + x / factor) * 4;
            u8* to = out->data() + ((size_t)y * bw + x) * 4;
            to[0] = from[0], to[1] = from[1], to[2] = from[2], to[3] = from[3];
        }
    return true;
}

int Port_CursorFactor(int windowHeight) {
    // (U62, Jeremy 2026-11-27: "shrink the cursor's two images in half"): half the game pixel's size, rounded
    int f = (windowHeight + 240) / 480;
    return f < 1 ? 1 : f > 16 ? 16 : f;
}

int Port_CursorCount(int (*show)(bool), bool visible) {
    const int want = visible ? 0 : -1;
    int count = show(visible);   // (this way first: 0 goes to 1 and back, -1 to -2 and back, never across)
    for (int i = 0; i < 1000 && count != want; i++) count = show(count < want);
    return count;
}

std::vector<std::string> Port_CursorPaths(const std::string& exeDir, const std::string& name) {
    std::vector<std::string> paths;
    if (!exeDir.empty()) paths.push_back(exeDir + "/cursor/" + name);
    paths.push_back("assets/cursor/" + name);
    return paths;
}
