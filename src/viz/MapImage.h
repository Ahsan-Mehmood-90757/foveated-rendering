// MapImage.h - debug visualisation of a FoveationMap (platform independent).
//
// Renders a palette-indexed image (one colour per requested shading rate, an
// optional tile grid, fixation crosshair and a legend with the pixel share of each
// zone) and encodes it as a dependency-free PNG (palette, stored deflate blocks).
// Palette index == numeric ShadingRate value for rates, so image pixels can be
// compared directly against the map in tests.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "core/FoveationMap.h"

namespace fov::viz {

constexpr uint8_t kPaletteBackground = 11;
constexpr uint8_t kPaletteGrid = 12;
constexpr uint8_t kPaletteCrosshair = 13;
constexpr uint8_t kPaletteText = 14;
constexpr size_t kPaletteSize = 15;

inline uint8_t PaletteIndex(ShadingRate r) { return static_cast<uint8_t>(r); }
// 0xRRGGBB
uint32_t PaletteRgb(uint8_t index);

struct IndexedImage {
    uint32_t width = 0;
    uint32_t height = 0;
    std::vector<uint8_t> pixels;  // width*height palette indices, row 0 = top
};

struct VizOptions {
    uint32_t cellPx = 0;   // output pixels per tile; 0 = auto (~960 px wide map)
    bool grid = false;     // draw tile boundaries (needs cellPx >= 4)
    bool crosshair = true; // mark the fixation point
    bool legend = true;    // strip below the map: swatch + rate + pixel share
};

IndexedImage RenderMapImage(const FoveationConfig& cfg, const FoveationMap& map, const VizOptions& opt);

std::vector<uint8_t> EncodePng(const IndexedImage& img);  // throws std::invalid_argument
bool WriteFile(const std::string& path, const std::vector<uint8_t>& bytes);

// One character per (downsampled) tile: '1' = 1x1, '2' = 2x2, '4' = 4x4;
// other rates: 'a' 1x2, 'b' 2x1, 'c' 2x4, 'd' 4x2. At most maxCols columns wide.
std::string RenderAscii(const FoveationConfig& cfg, const FoveationMap& map, uint32_t maxCols);

uint32_t Crc32(const uint8_t* data, size_t n);
uint32_t Adler32(const uint8_t* data, size_t n);

}  // namespace fov::viz
