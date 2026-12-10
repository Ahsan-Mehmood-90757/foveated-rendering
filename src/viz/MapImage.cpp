#include "viz/MapImage.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <stdexcept>

namespace fov::viz {

// ---- palette --------------------------------------------------------------------
// Colours for 1x1 / 2x2 / 4x4 are a viridis-style yellow / teal / purple: they differ
// strongly in luminance as well as hue, so they stay distinguishable in greyscale and
// for most colour-vision deficiencies.
uint32_t PaletteRgb(uint8_t i) {
    static const uint32_t kRates[16] = {
        /*0x0 1x1*/ 0xFDE725, /*0x1 1x2*/ 0xF28E2B, /*0x2*/ 0x000000, /*0x3*/ 0x000000,
        /*0x4 2x1*/ 0x9ADB5C, /*0x5 2x2*/ 0x21908D, /*0x6 2x4*/ 0x3B5BDB, /*0x7*/ 0x000000,
        /*0x8*/ 0x000000,     /*0x9 4x2*/ 0xB04FB0, /*0xA 4x4*/ 0x440154, /*bg*/ 0x1B1B1B,
        /*grid*/ 0x000000,    /*crosshair*/ 0xFF2A2A, /*text*/ 0xF2F2F2, 0x000000};
    return i < 16 ? kRates[i] : 0;
}

// ---- 5x7 digit font for the legend ------------------------------------------------
namespace {
struct Glyph { char ch; uint8_t rows[7]; };
const Glyph kFont[] = {
    {'0', {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}}, {'1', {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}},
    {'2', {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F}}, {'3', {0x1E, 0x01, 0x01, 0x0E, 0x01, 0x01, 0x1E}},
    {'4', {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}}, {'5', {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E}},
    {'6', {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}}, {'7', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}},
    {'8', {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}}, {'9', {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C}},
    {'x', {0x00, 0x00, 0x11, 0x0A, 0x04, 0x0A, 0x11}}, {'.', {0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C}},
    {'%', {0x19, 0x1A, 0x02, 0x04, 0x08, 0x0B, 0x13}},
};

constexpr uint32_t kGlyphScale = 3;
constexpr uint32_t kLegendHeight = 7 * kGlyphScale + 24;  // text + padding

void Put(IndexedImage& img, int64_t x, int64_t y, uint8_t v) {
    if (x < 0 || y < 0 || x >= int64_t(img.width) || y >= int64_t(img.height)) return;
    img.pixels[size_t(y) * img.width + size_t(x)] = v;
}

void DrawText(IndexedImage& img, int64_t x0, int64_t y0, const std::string& s) {
    for (char ch : s) {
        for (const Glyph& g : kFont) {
            if (g.ch != ch) continue;
            for (uint32_t r = 0; r < 7; ++r)
                for (uint32_t c = 0; c < 5; ++c)
                    if (g.rows[r] & (0x10u >> c))
                        for (uint32_t dy = 0; dy < kGlyphScale; ++dy)
                            for (uint32_t dx = 0; dx < kGlyphScale; ++dx)
                                Put(img, x0 + int64_t(c * kGlyphScale + dx), y0 + int64_t(r * kGlyphScale + dy),
                                    kPaletteText);
        }
        x0 += 6 * kGlyphScale;
    }
}

void FillRect(IndexedImage& img, int64_t x0, int64_t y0, int64_t w, int64_t h, uint8_t v) {
    for (int64_t y = y0; y < y0 + h; ++y)
        for (int64_t x = x0; x < x0 + w; ++x) Put(img, x, y, v);
}
}  // namespace

IndexedImage RenderMapImage(const FoveationConfig& cfg, const FoveationMap& map, const VizOptions& opt) {
    uint32_t cell = opt.cellPx ? opt.cellPx : std::max<uint32_t>(1, 960 / std::max<uint32_t>(1, map.tilesX));
    const uint32_t mapW = map.tilesX * cell, mapH = map.tilesY * cell;

    IndexedImage img;
    img.width = mapW;
    img.height = mapH + (opt.legend ? kLegendHeight : 0);
    img.pixels.assign(size_t(img.width) * img.height, kPaletteBackground);

    for (uint32_t y = 0; y < mapH; ++y)
        for (uint32_t x = 0; x < mapW; ++x) {
            uint8_t v = PaletteIndex(map.at(x / cell, y / cell));
            if (opt.grid && cell >= 4 && (x % cell == 0 || y % cell == 0)) v = kPaletteGrid;
            img.pixels[size_t(y) * img.width + x] = v;
        }

    if (opt.crosshair) {
        // Image px per render px = cell / tileWidth (resp. tileHeight).
        const int64_t ix = int64_t(double(cfg.fixationX) * cfg.renderWidth * cell / cfg.tileWidth);
        const int64_t iy = int64_t(double(cfg.fixationY) * cfg.renderHeight * cell / cfg.tileHeight);
        for (int64_t d = -8; d <= 8; ++d) {
            Put(img, ix + d, iy, kPaletteCrosshair);
            Put(img, ix, iy + d, kPaletteCrosshair);
        }
    }

    if (opt.legend) {
        const FoveationStats st = ComputeStats(cfg, map);
        std::vector<ShadingRate> present;
        for (ShadingRate r : kAllRates)
            if (st.pixels[static_cast<uint8_t>(r)] > 0) present.push_back(r);
        std::stable_sort(present.begin(), present.end(),
                         [](ShadingRate a, ShadingRate b) { return RateArea(a) < RateArea(b); });
        int64_t x = 12;
        const int64_t y = int64_t(mapH) + 12;
        for (ShadingRate r : present) {
            char buf[32];
            std::snprintf(buf, sizeof buf, "%s %.1f%%", RateName(r), 100.0 * st.PixelFraction(r));
            FillRect(img, x, y, 24, 24, PaletteIndex(r));
            DrawText(img, x + 32, y + 1, buf);
            x += 32 + int64_t(std::string(buf).size()) * 6 * kGlyphScale + 28;
        }
    }
    return img;
}

// ---- checksums & PNG --------------------------------------------------------------
uint32_t Crc32(const uint8_t* data, size_t n) {
    static const std::array<uint32_t, 256> table = [] {
        std::array<uint32_t, 256> t{};
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            t[i] = c;
        }
        return t;
    }();
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; ++i) c = table[(c ^ data[i]) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

uint32_t Adler32(const uint8_t* data, size_t n) {
    uint32_t a = 1, b = 0;
    for (size_t i = 0; i < n; ++i) {
        a = (a + data[i]) % 65521u;
        b = (b + a) % 65521u;
    }
    return (b << 16) | a;
}

namespace {
void PutBE32(std::vector<uint8_t>& v, uint32_t x) {
    for (int s = 24; s >= 0; s -= 8) v.push_back(uint8_t(x >> s));
}

void Chunk(std::vector<uint8_t>& out, const char type[4], const std::vector<uint8_t>& data) {
    PutBE32(out, uint32_t(data.size()));
    const size_t start = out.size();
    out.insert(out.end(), type, type + 4);
    out.insert(out.end(), data.begin(), data.end());
    PutBE32(out, Crc32(out.data() + start, out.size() - start));
}
}  // namespace

std::vector<uint8_t> EncodePng(const IndexedImage& img) {
    if (img.width == 0 || img.height == 0 || img.pixels.size() != size_t(img.width) * img.height)
        throw std::invalid_argument("image size does not match pixel buffer");

    std::vector<uint8_t> out = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};

    std::vector<uint8_t> ihdr;
    PutBE32(ihdr, img.width);
    PutBE32(ihdr, img.height);
    ihdr.insert(ihdr.end(), {8, 3, 0, 0, 0});  // 8-bit, palette, deflate, no filter method, no interlace
    Chunk(out, "IHDR", ihdr);

    std::vector<uint8_t> plte;
    for (size_t i = 0; i < kPaletteSize; ++i) {
        const uint32_t c = PaletteRgb(uint8_t(i));
        plte.insert(plte.end(), {uint8_t(c >> 16), uint8_t(c >> 8), uint8_t(c)});
    }
    Chunk(out, "PLTE", plte);

    // Raw scanlines, each prefixed with filter type 0, wrapped in zlib "stored" blocks
    // (no compression: simple, dependency-free; palette images stay reasonably small).
    std::vector<uint8_t> raw;
    raw.reserve((size_t(img.width) + 1) * img.height);
    for (uint32_t y = 0; y < img.height; ++y) {
        raw.push_back(0);
        raw.insert(raw.end(), img.pixels.begin() + size_t(y) * img.width,
                   img.pixels.begin() + size_t(y + 1) * img.width);
    }
    std::vector<uint8_t> z = {0x78, 0x01};
    for (size_t pos = 0; pos < raw.size();) {
        const size_t n = std::min<size_t>(65535, raw.size() - pos);
        const bool last = pos + n == raw.size();
        z.push_back(last ? 1 : 0);
        z.push_back(uint8_t(n & 0xFF));
        z.push_back(uint8_t(n >> 8));
        z.push_back(uint8_t(~n & 0xFF));
        z.push_back(uint8_t((~n >> 8) & 0xFF));
        z.insert(z.end(), raw.begin() + pos, raw.begin() + pos + n);
        pos += n;
    }
    PutBE32(z, Adler32(raw.data(), raw.size()));
    Chunk(out, "IDAT", z);
    Chunk(out, "IEND", {});
    return out;
}

bool WriteFile(const std::string& path, const std::vector<uint8_t>& bytes) {
    std::ofstream f(path, std::ios::binary);
    if (!f) return false;
    f.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
    return bool(f);
}

std::string RenderAscii(const FoveationConfig&, const FoveationMap& map, uint32_t maxCols) {
    if (map.tilesX == 0 || map.tilesY == 0 || maxCols == 0) return {};
    const uint32_t cols = std::min(map.tilesX, maxCols);
    const uint32_t stepX = (map.tilesX + cols - 1) / cols;
    const uint32_t stepY = stepX * 2;  // terminal glyphs are ~twice as tall as wide
    std::string s;
    for (uint32_t y0 = 0; y0 < map.tilesY; y0 += stepY) {
        const uint32_t ty = std::min(y0 + stepY / 2, map.tilesY - 1);
        for (uint32_t x0 = 0; x0 < map.tilesX; x0 += stepX) {
            const uint32_t tx = std::min(x0 + stepX / 2, map.tilesX - 1);
            char ch = '?';
            switch (map.at(tx, ty)) {
                case ShadingRate::R1x1: ch = '1'; break;
                case ShadingRate::R2x2: ch = '2'; break;
                case ShadingRate::R4x4: ch = '4'; break;
                case ShadingRate::R1x2: ch = 'a'; break;
                case ShadingRate::R2x1: ch = 'b'; break;
                case ShadingRate::R2x4: ch = 'c'; break;
                case ShadingRate::R4x2: ch = 'd'; break;
            }
            s += ch;
        }
        s += '\n';
    }
    return s;
}

}  // namespace fov::viz
