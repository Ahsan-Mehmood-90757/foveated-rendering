#include <cstring>
#include <string>

#include "TestHarness.h"
#include "viz/MapImage.h"

using namespace fov;
using namespace fov::viz;

namespace {
uint32_t BE32(const std::vector<uint8_t>& b, size_t o) {
    return (uint32_t(b[o]) << 24) | (uint32_t(b[o + 1]) << 16) | (uint32_t(b[o + 2]) << 8) | b[o + 3];
}
}  // namespace

TEST(Checksums_KnownVectors) {
    const char* s = "123456789";
    CHECK_EQ(Crc32(reinterpret_cast<const uint8_t*>(s), 9), 0xCBF43926u);
    const char* w = "Wikipedia";
    CHECK_EQ(Adler32(reinterpret_cast<const uint8_t*>(w), 9), 0x11E60398u);
}

TEST(Render_MapAreaMatchesTilesTimesCell) {
    FoveationConfig c;
    FoveationMap m = GenerateFoveationMap(c);
    VizOptions o;
    o.cellPx = 4;
    o.legend = false;
    IndexedImage img = RenderMapImage(c, m, o);
    CHECK_EQ(img.width, 240u * 4);
    CHECK_EQ(img.height, 135u * 4);
    CHECK_EQ(img.pixels.size(), size_t(img.width) * img.height);
}

TEST(Render_PixelsCarryRateIndexAndIdentifyZones) {
    FoveationConfig c;
    FoveationMap m = GenerateFoveationMap(c);
    VizOptions o;
    o.cellPx = 4;
    o.legend = false;
    o.crosshair = false;
    IndexedImage img = RenderMapImage(c, m, o);
    // top-left pixel: outer 4x4 ; a pixel a little right of centre: inner 1x1;
    CHECK_EQ(img.pixels[0], PaletteIndex(ShadingRate::R4x4));
    size_t cy = img.height / 2, cx = img.width / 2 + 10;
    CHECK_EQ(img.pixels[cy * img.width + cx], PaletteIndex(ShadingRate::R1x1));
    // 37 tiles (296 px) right of centre: inside the middle ring (194 px < 296 px < 410 px)
    size_t tx = m.tilesX / 2 + 37;
    CHECK(m.at(uint32_t(tx), m.tilesY / 2) == ShadingRate::R2x2);
    CHECK_EQ(img.pixels[cy * img.width + tx * 4 + 1], PaletteIndex(ShadingRate::R2x2));
}

TEST(Render_ZoneColoursAreDistinct) {
    CHECK(PaletteRgb(PaletteIndex(ShadingRate::R1x1)) != PaletteRgb(PaletteIndex(ShadingRate::R2x2)));
    CHECK(PaletteRgb(PaletteIndex(ShadingRate::R2x2)) != PaletteRgb(PaletteIndex(ShadingRate::R4x4)));
    CHECK(PaletteRgb(PaletteIndex(ShadingRate::R1x1)) != PaletteRgb(PaletteIndex(ShadingRate::R4x4)));
}

TEST(Render_LegendAddsRowsBelowMap) {
    FoveationConfig c;
    FoveationMap m = GenerateFoveationMap(c);
    VizOptions with, without;
    with.cellPx = without.cellPx = 4;
    without.legend = false;
    CHECK(RenderMapImage(c, m, with).height > RenderMapImage(c, m, without).height);
}

TEST(Render_CrosshairMarksFixationPoint) {
    FoveationConfig c;
    FoveationMap m = GenerateFoveationMap(c);
    VizOptions o;
    o.cellPx = 4;
    o.legend = false;
    o.crosshair = true;
    IndexedImage img = RenderMapImage(c, m, o);
    size_t cx = img.width / 2, cy = img.height / 2;
    CHECK_EQ(img.pixels[cy * img.width + cx], kPaletteCrosshair);
}

TEST(Render_AutoCellSizeKeepsImageNearTargetWidth) {
    FoveationConfig c;
    FoveationMap m = GenerateFoveationMap(c);
    IndexedImage img = RenderMapImage(c, m, VizOptions{});
    CHECK(img.width >= 800 && img.width <= 1100);
}

TEST(Png_HasSignatureHeaderAndEnd) {
    IndexedImage img;
    img.width = 3;
    img.height = 2;
    img.pixels = {0, 5, 10, 10, 5, 0};
    std::vector<uint8_t> png = EncodePng(img);
    const uint8_t sig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    CHECK(png.size() > 60);
    CHECK(std::memcmp(png.data(), sig, 8) == 0);
    CHECK(std::memcmp(png.data() + 12, "IHDR", 4) == 0);
    CHECK_EQ(BE32(png, 16), 3u);
    CHECK_EQ(BE32(png, 20), 2u);
    CHECK_EQ(png[24], 8);  // bit depth
    CHECK_EQ(png[25], 3);  // palette colour type
    CHECK(std::memcmp(png.data() + png.size() - 8, "IEND", 4) == 0);
    // IHDR CRC covers type+data
    CHECK_EQ(BE32(png, 29), Crc32(png.data() + 12, 17));
}

TEST(Png_LargeImageSplitsStoredBlocks) {
    IndexedImage img;
    img.width = 400;
    img.height = 400;  // > 65535 bytes of raw data -> multiple deflate stored blocks
    img.pixels.assign(size_t(400) * 400, 3);
    std::vector<uint8_t> png = EncodePng(img);
    CHECK(png.size() > 160000);
}

TEST(Png_RejectsInconsistentImage) {
    IndexedImage img;
    img.width = 4;
    img.height = 4;
    img.pixels.resize(5);
    CHECK_THROWS(EncodePng(img));
}

TEST(Ascii_ShowsZonesAsDigits) {
    FoveationConfig c;
    FoveationMap m = GenerateFoveationMap(c);
    std::string a = RenderAscii(c, m, 80);
    size_t lines = 0;
    for (char ch : a) lines += ch == '\n';
    CHECK(lines > 5 && lines < 80);
    CHECK(a.find('1') != std::string::npos);
    CHECK(a.find('2') != std::string::npos);
    CHECK(a.find('4') != std::string::npos);
    // first line: top row is all outer zone
    CHECK(a.substr(0, a.find('\n')).find_first_not_of('4') == std::string::npos);
}

int main() { return testing::RunAll(); }
