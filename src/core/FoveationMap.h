// FoveationMap.h - platform-independent concentric foveation map generator.
//
// Produces one requested ShadingRate per shading-rate-image tile. No DirectX.
//
// Geometry conventions (important, see docs/architecture.md):
//  * Fixation point is normalized (0..1) over the whole render target; (0,0) is
//    the top-left. This matches D3D12 texture row order (row 0 = top).
//  * Radii are normalized by min(renderWidth, renderHeight) -- i.e. screen height
//    on a landscape display. Distances are measured in *pixels* (isotropic), so
//    zones are true circles on screen, not ellipses stretched by aspect ratio.
//  * A tile is classified by the distance from its centre. For partial edge tiles
//    the centre is that of the pixels the tile actually covers.
//  * Zone boundaries are strict: distance < innerRadius -> inner,
//    distance < middleRadius -> middle, otherwise outer.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "core/ShadingRate.h"

namespace fov {

struct FoveationConfig {
    uint32_t renderWidth = 1920;
    uint32_t renderHeight = 1080;
    // Shading-rate image tile size in pixels. 8x8 is only a development default:
    // the real value comes from D3D12_FEATURE_DATA_D3D12_OPTIONS6::ShadingRateImageTileSize.
    uint32_t tileWidth = 8;
    uint32_t tileHeight = 8;

    float fixationX = 0.5f;
    float fixationY = 0.5f;

    float innerRadius = 0.18f;
    float middleRadius = 0.38f;

    ShadingRate innerRate = ShadingRate::R1x1;
    ShadingRate middleRate = ShadingRate::R2x2;
    ShadingRate outerRate = ShadingRate::R4x4;
};

struct FoveationMap {
    uint32_t tilesX = 0;
    uint32_t tilesY = 0;
    std::vector<ShadingRate> rates;  // row-major, tilesX * tilesY, row 0 = top

    ShadingRate at(uint32_t tx, uint32_t ty) const { return rates[size_t(ty) * tilesX + tx]; }
};

struct Point2D {
    double x;
    double y;
};

// Empty string if the config is valid, otherwise a human-readable reason.
std::string ValidateConfig(const FoveationConfig& cfg);

// Number of tiles needed to cover the render target (ceil division).
uint32_t TilesX(const FoveationConfig& cfg);
uint32_t TilesY(const FoveationConfig& cfg);

// Centre, in pixels, of the part of tile (tx,ty) that lies inside the render target.
Point2D TileCentrePx(const FoveationConfig& cfg, uint32_t tx, uint32_t ty);

// Throws std::invalid_argument (with ValidateConfig's message) on invalid input.
FoveationMap GenerateFoveationMap(const FoveationConfig& cfg);

struct FoveationStats {
    std::array<uint64_t, 16> tiles{};   // indexed by numeric ShadingRate value
    std::array<uint64_t, 16> pixels{};  // pixels covered (partial tiles counted exactly)
    uint64_t totalPixels = 0;
    // sum(pixels / rateArea) / totalPixels. THEORETICAL fraction of pixel-shader
    // invocations versus full rate. It ignores quad overshading, helper lanes,
    // vertex/RT work and fixed per-frame costs, so it is an upper bound on
    // shading savings, NOT a performance prediction.
    double shadingInvocationFraction = 1.0;

    double PixelFraction(ShadingRate r) const {
        return totalPixels ? double(pixels[static_cast<uint8_t>(r)]) / double(totalPixels) : 0.0;
    }
};
FoveationStats ComputeStats(const FoveationConfig& cfg, const FoveationMap& map);

// Bytes for an R8_UINT shading-rate image: tilesY rows of rowPitchBytes each, one
// byte per tile (the numeric D3D12_SHADING_RATE value), padding zero-filled.
// rowPitchBytes == 0 means tightly packed (tilesX). D3D12 upload copies need
// the pitch rounded up to 256 (D3D12_TEXTURE_DATA_PITCH_ALIGNMENT).
// Throws std::invalid_argument if rowPitchBytes < tilesX.
std::vector<uint8_t> PackShadingRateImage(const FoveationMap& map, uint32_t rowPitchBytes = 0);

}  // namespace fov
