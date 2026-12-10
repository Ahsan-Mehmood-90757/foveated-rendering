#include "core/FoveationMap.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace fov {

namespace {
constexpr uint64_t kMaxTiles = uint64_t(1) << 26;  // sanity cap on allocation (~67M tiles)

uint32_t CeilDiv(uint32_t a, uint32_t b) { return uint32_t((uint64_t(a) + b - 1) / b); }

bool Finite(float v) { return std::isfinite(v); }
}  // namespace

std::string ValidateConfig(const FoveationConfig& c) {
    if (c.renderWidth == 0 || c.renderHeight == 0) return "render resolution must be non-zero";
    if (c.tileWidth == 0 || c.tileHeight == 0) return "tile size must be non-zero";
    if (uint64_t(TilesX(c)) * TilesY(c) > kMaxTiles) return "too many tiles (resolution / tile size)";
    if (!Finite(c.fixationX) || !Finite(c.fixationY)) return "fixation point must be finite";
    if (c.fixationX < 0.f || c.fixationX > 1.f || c.fixationY < 0.f || c.fixationY > 1.f)
        return "fixation point must be within [0,1]";
    if (!Finite(c.innerRadius) || !Finite(c.middleRadius)) return "radii must be finite";
    if (c.innerRadius < 0.f) return "inner radius must be >= 0";
    if (c.middleRadius < c.innerRadius) return "middle radius must be >= inner radius";
    if (!IsValidRate(c.innerRate) || !IsValidRate(c.middleRate) || !IsValidRate(c.outerRate))
        return "invalid shading rate value";
    if (RateArea(c.innerRate) > RateArea(c.middleRate) || RateArea(c.middleRate) > RateArea(c.outerRate))
        return "shading rates must not get finer toward the periphery (inner <= middle <= outer)";
    return {};
}

uint32_t TilesX(const FoveationConfig& c) { return CeilDiv(c.renderWidth, c.tileWidth); }
uint32_t TilesY(const FoveationConfig& c) { return CeilDiv(c.renderHeight, c.tileHeight); }

Point2D TileCentrePx(const FoveationConfig& c, uint32_t tx, uint32_t ty) {
    const uint64_t x0 = uint64_t(tx) * c.tileWidth, y0 = uint64_t(ty) * c.tileHeight;
    const uint64_t x1 = std::min<uint64_t>(x0 + c.tileWidth, c.renderWidth);
    const uint64_t y1 = std::min<uint64_t>(y0 + c.tileHeight, c.renderHeight);
    return {0.5 * double(x0 + x1), 0.5 * double(y0 + y1)};
}

FoveationMap GenerateFoveationMap(const FoveationConfig& c) {
    if (std::string err = ValidateConfig(c); !err.empty()) throw std::invalid_argument(err);

    FoveationMap m;
    m.tilesX = TilesX(c);
    m.tilesY = TilesY(c);
    m.rates.resize(size_t(m.tilesX) * m.tilesY);

    const double fx = double(c.fixationX) * c.renderWidth;
    const double fy = double(c.fixationY) * c.renderHeight;
    const double ref = double(std::min(c.renderWidth, c.renderHeight));  // radius unit, pixels
    const double r1 = double(c.innerRadius) * ref;
    const double r2 = double(c.middleRadius) * ref;

    for (uint32_t ty = 0; ty < m.tilesY; ++ty) {
        for (uint32_t tx = 0; tx < m.tilesX; ++tx) {
            const Point2D p = TileCentrePx(c, tx, ty);
            const double d = std::hypot(p.x - fx, p.y - fy);
            m.rates[size_t(ty) * m.tilesX + tx] =
                d < r1 ? c.innerRate : (d < r2 ? c.middleRate : c.outerRate);
        }
    }
    return m;
}

FoveationStats ComputeStats(const FoveationConfig& c, const FoveationMap& m) {
    FoveationStats s;
    double invocations = 0.0;
    for (uint32_t ty = 0; ty < m.tilesY; ++ty) {
        const uint64_t h = std::min<uint64_t>(uint64_t(ty + 1) * c.tileHeight, c.renderHeight) -
                           uint64_t(ty) * c.tileHeight;
        for (uint32_t tx = 0; tx < m.tilesX; ++tx) {
            const uint64_t w = std::min<uint64_t>(uint64_t(tx + 1) * c.tileWidth, c.renderWidth) -
                               uint64_t(tx) * c.tileWidth;
            const ShadingRate r = m.at(tx, ty);
            const size_t idx = static_cast<uint8_t>(r);
            s.tiles[idx] += 1;
            s.pixels[idx] += w * h;
            s.totalPixels += w * h;
            invocations += double(w * h) / double(RateArea(r));
        }
    }
    s.shadingInvocationFraction = s.totalPixels ? invocations / double(s.totalPixels) : 1.0;
    return s;
}

std::vector<uint8_t> PackShadingRateImage(const FoveationMap& m, uint32_t rowPitchBytes) {
    if (rowPitchBytes == 0) rowPitchBytes = m.tilesX;
    if (rowPitchBytes < m.tilesX) throw std::invalid_argument("row pitch smaller than tile row");
    std::vector<uint8_t> out(size_t(rowPitchBytes) * m.tilesY, 0);
    for (uint32_t y = 0; y < m.tilesY; ++y)
        for (uint32_t x = 0; x < m.tilesX; ++x)
            out[size_t(y) * rowPitchBytes + x] = static_cast<uint8_t>(m.at(x, y));
    return out;
}

}  // namespace fov
