// PORT: the data block image and the start-up fill (see port/data_image.h).

#include "port/data_patch.h"
#include "port/data_image.h"

#include <cstring>
#include <vector>
#include "port/rom.h"

namespace {

std::vector<u8> gImage;   // the data block, big-endian, as in the ROM

struct Filler {
    PortDataFillFn fn;
    const char* file;
};
std::vector<Filler>& Fillers() {
    static std::vector<Filler> list;   // function-local: safe whatever order files are initialised in
    return list;
}

inline size_t Index(u32 a, size_t n) {
    if (a < kDataBlockStart || a + n > kDataBlockEnd) {
        fprintf(stderr, "[amann] data block read outside the block: 0x%08X (%zu bytes)\n", a, n);
        abort();
    }
    return a - kDataBlockStart;
}

} // namespace

u8 PortDataImage::Read8(u32 a) const {
    return gImage[Index(a, 1)];
}
u16 PortDataImage::Read16(u32 a) const {
    size_t i = Index(a, 2);
    return (u16)(gImage[i] << 8 | gImage[i + 1]);
}
u32 PortDataImage::Read32(u32 a) const {
    size_t i = Index(a, 4);
    return (u32)gImage[i] << 24 | (u32)gImage[i + 1] << 16 | (u32)gImage[i + 2] << 8 | gImage[i + 3];
}
u64 PortDataImage::Read64(u32 a) const {
    return (u64)Read32(a) << 32 | Read32(a + 4);
}
float PortDataImage::ReadF32(u32 a) const {
    u32 v = Read32(a);
    float f;
    memcpy(&f, &v, 4);
    return f;
}
double PortDataImage::ReadF64(u32 a) const {
    u64 v = Read64(a);
    double d;
    memcpy(&d, &v, 8);
    return d;
}
void PortDataImage::ReadBytes(void* dst, u32 a, size_t n) const {
    memcpy(dst, &gImage[Index(a, n)], n);
}
const u8* PortDataImage::Ptr(u32 a) const {
    return &gImage[Index(a, 1)];
}

const PortDataImage& Port_DataImage() {
    static PortDataImage image;
    return image;
}

void Port_ConvertGfx(Gfx* dst, u32 a) {
    // F3DEX2 commands keep their N64 encoding in libultraship; only the word size grows. The two display
    // lists filled this way hold render-state commands only (no RAM addresses), which the generator checks.
    const PortDataImage& im = Port_DataImage();
    dst->words.w0 = im.Read32(a);
    dst->words.w1 = im.Read32(a + 4);
}

PortDataFiller::PortDataFiller(PortDataFillFn fn, const char* file) {
    Fillers().push_back({ fn, file });
}

int Port_DataFillerCount() {
    return (int)Fillers().size();
}

int Port_FillData(std::string* error) {
    if (!Rom::IsLoaded()) {
        if (error) *error = "the ROM isn't loaded";
        return -1;
    }
    gImage.resize(kDataBlockEnd - kDataBlockStart);
    Rom::Read(gImage.data(), kDataBlockRom, gImage.size());
    for (const Filler& f : Fillers()) f.fn();
    Port_PatchData();   // PORT (U6): fixes to the tables just filled (port/data_patch.h)
    return (int)Fillers().size();
}
