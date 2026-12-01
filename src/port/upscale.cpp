// PORT: enlarging a 2D picture k times with a filter. See include/port/upscale.h.

#include "port/upscale.h"

#include <cmath>
#include <cstring>
#include <utility>

namespace {

// (U88: plain pointers in the loops, not std::vector's operator[], which a Debug build checks on every use: the
// same sums in the same order, so the same bytes, 2-3 times quicker in Debug)
struct Image {   // 4 floats a pixel, 0-1
    int w = 0, h = 0;
    std::vector<float> v;
    Image() {}
    Image(int w_, int h_) : w(w_), h(h_), v((size_t)w_ * h_ * 4, 0.0f) {}
    float* at(int x, int y) { return v.data() + ((size_t)y * w + x) * 4; }
    const float* at(int x, int y) const { return v.data() + ((size_t)y * w + x) * 4; }
    float* px() { return v.data(); }
    const float* px() const { return v.data(); }
};

inline int Clamp(int v, int lo, int hi) {
    return v < lo ? lo : v > hi ? hi : v;
}
inline float Clamp01(float v) {
    return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v;
}

// Catmull-Rom's weight at distance t.
float Cubic(float t) {
    const float a = -0.5f;
    t = std::fabs(t);
    if (t <= 1.0f) return (a + 2.0f) * t * t * t - (a + 3.0f) * t * t + 1.0f;
    if (t < 2.0f) return a * t * t * t - 5.0f * a * t * t + 8.0f * a * t - 4.0f * a;
    return 0.0f;
}

// k times bigger, bicubic, the edges repeated.
Image Enlarge(const Image& s, int k) {
    // the four taps of each output phase (the same along both axes)
    std::vector<int> firstV(k);
    std::vector<float> weightV((size_t)k * 4);
    int* first = firstV.data();
    float* weight = weightV.data();
    for (int p = 0; p < k; p++) {
        float pos = ((float)p + 0.5f) / (float)k - 0.5f;
        int f = (int)std::floor(pos);
        first[p] = f - 1;
        for (int j = 0; j < 4; j++) weight[(size_t)p * 4 + j] = Cubic(pos - (float)(f - 1 + j));
    }
    Image mid(s.w * k, s.h);   // across
    for (int y = 0; y < s.h; y++)
        for (int x = 0; x < mid.w; x++) {
            int cell = x / k, p = x % k;
            float* o = mid.at(x, y);
            for (int j = 0; j < 4; j++) {
                const float* in = s.at(Clamp(cell + first[p] + j, 0, s.w - 1), y);
                float wgt = weight[(size_t)p * 4 + j];
                o[0] += in[0] * wgt, o[1] += in[1] * wgt, o[2] += in[2] * wgt, o[3] += in[3] * wgt;
            }
        }
    Image out(s.w * k, s.h * k);   // down
    for (int y = 0; y < out.h; y++) {
        int cell = y / k, p = y % k;
        for (int j = 0; j < 4; j++) {
            const float* in = mid.at(0, Clamp(cell + first[p] + j, 0, s.h - 1));
            float wgt = weight[(size_t)p * 4 + j];
            float* o = out.at(0, y);
            for (size_t i = 0, n = (size_t)out.w * 4; i < n; i++) o[i] += in[i] * wgt;
        }
    }
    return out;
}

// A small blur at the picture's own size: the weights 1 2 1 (wide false) or 1 4 6 4 1 along each axis.
Image Blur(const Image& s, bool wide) {
    static const float k3[3] = {0.25f, 0.5f, 0.25f}, k5[5] = {1 / 16.0f, 4 / 16.0f, 6 / 16.0f, 4 / 16.0f, 1 / 16.0f};
    const float* kernel = wide ? k5 : k3;
    int r = wide ? 2 : 1;
    Image mid(s.w, s.h), out(s.w, s.h);
    for (int y = 0; y < s.h; y++)
        for (int x = 0; x < s.w; x++) {
            float* o = mid.at(x, y);
            for (int j = -r; j <= r; j++) {
                const float* in = s.at(Clamp(x + j, 0, s.w - 1), y);
                for (int c = 0; c < 4; c++) o[c] += in[c] * kernel[j + r];
            }
        }
    for (int y = 0; y < s.h; y++)
        for (int x = 0; x < s.w; x++) {
            float* o = out.at(x, y);
            for (int j = -r; j <= r; j++) {
                const float* in = mid.at(x, Clamp(y + j, 0, s.h - 1));
                for (int c = 0; c < 4; c++) o[c] += in[c] * kernel[j + r];
            }
        }
    return out;
}

// A see-through pixel's colour means nothing, but enlarging mixes it into its neighbours: give each one beside a
// visible pixel the mean colour of its visible neighbours (two rings, enough for the filter's reach).
void SpreadColour(Image* img) {
    std::vector<uint8_t> hasV((size_t)img->w * img->h);
    uint8_t* has = hasV.data();
    const float* pix = img->px();
    for (int i = 0, n = img->w * img->h; i < n; i++) has[i] = pix[(size_t)i * 4 + 3] > 0.0f;
    for (int pass = 0; pass < 2; pass++) {
        std::vector<uint8_t> nextV(hasV);
        uint8_t* next = nextV.data();
        for (int y = 0; y < img->h; y++)
            for (int x = 0; x < img->w; x++) {
                if (has[(size_t)y * img->w + x]) continue;
                float sum[3] = {0, 0, 0};
                int n = 0;
                for (int dy = -1; dy <= 1; dy++)
                    for (int dx = -1; dx <= 1; dx++) {
                        int nx = x + dx, ny = y + dy;
                        if (nx < 0 || ny < 0 || nx >= img->w || ny >= img->h || !has[(size_t)ny * img->w + nx]) continue;
                        const float* p = img->at(nx, ny);
                        sum[0] += p[0], sum[1] += p[1], sum[2] += p[2];
                        n++;
                    }
                if (!n) continue;
                float* p = img->at(x, y);
                p[0] = sum[0] / n, p[1] = sum[1] / n, p[2] = sum[2] / n;
                next[(size_t)y * img->w + x] = 1;
            }
        hasV.swap(nextV);
        has = hasV.data();
    }
}

inline float SmoothStep(float x, float lo, float hi) {
    float t = Clamp01((x - lo) / (hi - lo));
    return t * t * (3.0f - 2.0f * t);
}

// One picture (or one cell of a grid), enlarged.
Image EnlargeOne(Image src, int k, Port_UpscaleMode mode, bool sharpenColour) {
    SpreadColour(&src);
    Image out = Enlarge(src, k);
    if (mode == PORT_UPSCALE_CLEAN) {
        // where the alpha has an edge (it differs from its own blur) and where it only slopes: 1 and 0
        Image blurred = Blur(src, true);
        Image edge(src.w, src.h);
        const float* sp = src.px();
        const float* bp = blurred.px();
        float* ep = edge.px();
        for (int i = 0, n = src.w * src.h; i < n; i++) {
            float d = std::fabs(sp[(size_t)i * 4 + 3] - bp[(size_t)i * 4 + 3]);
            ep[(size_t)i * 4] = ep[(size_t)i * 4 + 1] = ep[(size_t)i * 4 + 2] = ep[(size_t)i * 4 + 3] = d;
        }
        Image edgeBig = Enlarge(Blur(edge, false), k);
        Image low;
        if (sharpenColour) low = Enlarge(Blur(src, false), k);
        const float kEdge = 0.22f, kAmount = 0.7f;
        float* op = out.px();
        const float* eb = edgeBig.px();
        const float* lp = sharpenColour ? low.px() : nullptr;
        for (size_t i = 0, n = (size_t)out.w * out.h; i < n; i++) {
            float* p = op + i * 4;
            float a = Clamp01(p[3]);
            float wgt = Clamp01(eb[i * 4 + 3] * 8.0f);
            p[3] = a + (SmoothStep(a, 0.5f - kEdge, 0.5f + kEdge) - a) * wgt;
            if (sharpenColour) {
                const float* l = lp + i * 4;
                for (int c = 0; c < 3; c++) p[c] += kAmount * (p[c] - l[c]);
            }
        }
    }
    return out;
}

} // namespace

void Port_UpscaleRgba(const uint8_t* src, int w, int h, int k, Port_UpscaleMode mode, bool sharpenColour, int cellW,
                      int cellH, std::vector<uint8_t>* out) {
    out->assign((size_t)w * k * h * k * 4, 0);
    if (w <= 0 || h <= 0 || k < 1) return;
    if (cellW <= 0 || cellH <= 0 || cellW > w || cellH > h) cellW = w, cellH = h;
    for (int cy = 0; cy < h; cy += cellH)
        for (int cx = 0; cx < w; cx += cellW) {
            int cw = cx + cellW <= w ? cellW : w - cx, ch = cy + cellH <= h ? cellH : h - cy;
            Image cell(cw, ch);
            for (int y = 0; y < ch; y++) {
                const uint8_t* in = src + ((size_t)(cy + y) * w + cx) * 4;
                float* o = cell.at(0, y);
                for (int i = 0; i < cw * 4; i++) o[i] = in[i] * (1.0f / 255.0f);
            }
            Image big = EnlargeOne(std::move(cell), k, mode, sharpenColour);
            for (int y = 0; y < big.h; y++) {
                const float* in = big.at(0, y);
                uint8_t* o = out->data() + ((size_t)(cy * k + y) * w * k + (size_t)cx * k) * 4;
                for (int i = 0; i < big.w * 4; i++) o[i] = (uint8_t)(Clamp01(in[i]) * 255.0f + 0.5f);
            }
        }
}
