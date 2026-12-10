#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

#include "TestHarness.h"
#include "core/FoveationMap.h"

using namespace fov;

namespace {
FoveationConfig Default1080p() { return FoveationConfig{}; }

// Extent in pixels of the contiguous run of `rate` tiles through the tile nearest
// the fixation point, horizontally (alongX) or vertically.
double ExtentPx(const FoveationConfig& c, const FoveationMap& m, ShadingRate rate, bool alongX) {
    uint32_t cx = uint32_t(c.fixationX * float(c.renderWidth)) / c.tileWidth;
    uint32_t cy = uint32_t(c.fixationY * float(c.renderHeight)) / c.tileHeight;
    cx = std::min(cx, m.tilesX - 1);
    cy = std::min(cy, m.tilesY - 1);
    uint32_t count = 0;
    if (alongX) {
        for (uint32_t x = 0; x < m.tilesX; ++x) count += m.at(x, cy) == rate;
        return double(count) * c.tileWidth;
    }
    for (uint32_t y = 0; y < m.tilesY; ++y) count += m.at(cx, y) == rate;
    return double(count) * c.tileHeight;
}

double Dist(const FoveationConfig& c, Point2D p) {
    double dx = p.x - c.fixationX * double(c.renderWidth);
    double dy = p.y - c.fixationY * double(c.renderHeight);
    return std::sqrt(dx * dx + dy * dy);
}
}  // namespace

// ---- tile grid ---------------------------------------------------------------

TEST(TileCount_ExactMultiple) {
    FoveationConfig c = Default1080p();
    CHECK_EQ(TilesX(c), 240u);
    CHECK_EQ(TilesY(c), 135u);
}

TEST(TileCount_OddDimensionsRoundUp) {
    FoveationConfig c = Default1080p();
    c.renderWidth = 1921;
    c.renderHeight = 1079;
    FoveationMap m = GenerateFoveationMap(c);
    CHECK_EQ(m.tilesX, 241u);
    CHECK_EQ(m.tilesY, 135u);
    CHECK_EQ(m.rates.size(), size_t(241) * 135);
}

TEST(TileCount_TileLargerThanTarget_IsSingleTile) {
    FoveationConfig c;
    c.renderWidth = 20;
    c.renderHeight = 10;
    c.tileWidth = 16;
    c.tileHeight = 16;
    FoveationMap m = GenerateFoveationMap(c);
    CHECK_EQ(m.tilesX, 2u);
    CHECK_EQ(m.tilesY, 1u);
}

TEST(TileCentre_PartialEdgeTileUsesCoveredArea) {
    FoveationConfig c;
    c.renderWidth = 100;
    c.renderHeight = 70;
    c.tileWidth = 32;
    c.tileHeight = 32;
    // last column covers x in [96,100) -> centre 98 ; last row covers y in [64,70) -> centre 67
    Point2D p = TileCentrePx(c, 3, 2);
    CHECK_NEAR(p.x, 98.0, 1e-9);
    CHECK_NEAR(p.y, 67.0, 1e-9);
    Point2D q = TileCentrePx(c, 0, 0);
    CHECK_NEAR(q.x, 16.0, 1e-9);
    CHECK_NEAR(q.y, 16.0, 1e-9);
}

// ---- zone classification -----------------------------------------------------

TEST(Zones_CentreInnerCornersOuter) {
    FoveationConfig c = Default1080p();
    FoveationMap m = GenerateFoveationMap(c);
    CHECK(m.at(m.tilesX / 2, m.tilesY / 2) == ShadingRate::R1x1);
    CHECK(m.at(0, 0) == ShadingRate::R4x4);
    CHECK(m.at(m.tilesX - 1, 0) == ShadingRate::R4x4);
    CHECK(m.at(0, m.tilesY - 1) == ShadingRate::R4x4);
    CHECK(m.at(m.tilesX - 1, m.tilesY - 1) == ShadingRate::R4x4);
}

TEST(Zones_RateNeverGetsFinerWithDistance) {
    // Property: sorting all tiles by distance from fixation, rate area is monotone.
    FoveationConfig c = Default1080p();
    c.fixationX = 0.31f;
    c.fixationY = 0.62f;
    FoveationMap m = GenerateFoveationMap(c);
    struct T { double d; uint32_t area; };
    std::vector<T> v;
    for (uint32_t y = 0; y < m.tilesY; ++y)
        for (uint32_t x = 0; x < m.tilesX; ++x)
            v.push_back({Dist(c, TileCentrePx(c, x, y)), RateArea(m.at(x, y))});
    std::sort(v.begin(), v.end(), [](const T& a, const T& b) { return a.d < b.d; });
    for (size_t i = 1; i < v.size(); ++i) CHECK(v[i].area >= v[i - 1].area);
}

TEST(Zones_AreCirclesInPixelSpace_Landscape) {
    // A map normalised per-axis would make the inner zone 16/9 wider than tall.
    FoveationConfig c = Default1080p();
    FoveationMap m = GenerateFoveationMap(c);
    double w = ExtentPx(c, m, ShadingRate::R1x1, true);
    double h = ExtentPx(c, m, ShadingRate::R1x1, false);
    double expected = 2.0 * c.innerRadius * 1080.0;  // diameter in pixels
    CHECK_NEAR(w, expected, 2.0 * c.tileWidth);
    CHECK_NEAR(h, expected, 2.0 * c.tileHeight);
    CHECK_NEAR(w, h, 2.0 * c.tileWidth);
}

TEST(Zones_AreCirclesInPixelSpace_Portrait) {
    FoveationConfig c = Default1080p();
    c.renderWidth = 1080;
    c.renderHeight = 1920;
    FoveationMap m = GenerateFoveationMap(c);
    double w = ExtentPx(c, m, ShadingRate::R1x1, true);
    double h = ExtentPx(c, m, ShadingRate::R1x1, false);
    CHECK_NEAR(w, h, 2.0 * c.tileWidth);
    CHECK_NEAR(w, 2.0 * c.innerRadius * 1080.0, 2.0 * c.tileWidth);  // min(W,H) = 1080
}

TEST(Zones_AreaFractionsMatchAnalyticCircles) {
    // 1080p, r1=0.18H, r2=0.38H, both circles fully on screen.
    FoveationConfig c = Default1080p();
    c.tileWidth = c.tileHeight = 4;  // finer grid -> tighter match
    FoveationStats s = ComputeStats(c, GenerateFoveationMap(c));
    const double pi = 3.14159265358979323846;
    double screen = 1920.0 * 1080.0;
    double r1 = 0.18 * 1080.0, r2 = 0.38 * 1080.0;
    CHECK_NEAR(s.PixelFraction(ShadingRate::R1x1), pi * r1 * r1 / screen, 0.003);
    CHECK_NEAR(s.PixelFraction(ShadingRate::R2x2), pi * (r2 * r2 - r1 * r1) / screen, 0.005);
    CHECK_NEAR(s.PixelFraction(ShadingRate::R4x4), 1.0 - pi * r2 * r2 / screen, 0.005);
}

TEST(Zones_MirrorSymmetricForCentredFixationOnEvenGrid) {
    FoveationConfig c = Default1080p();
    c.renderHeight = 1088;  // 136 tiles: even grid so the mirror is exact
    FoveationMap m = GenerateFoveationMap(c);
    for (uint32_t y = 0; y < m.tilesY; ++y)
        for (uint32_t x = 0; x < m.tilesX; ++x) {
            CHECK(m.at(x, y) == m.at(m.tilesX - 1 - x, y));
            CHECK(m.at(x, y) == m.at(x, m.tilesY - 1 - y));
        }
}

TEST(Zones_RadiusZeroMeansNoInnerRegion) {
    FoveationConfig c = Default1080p();
    c.innerRadius = 0.0f;
    FoveationStats s = ComputeStats(c, GenerateFoveationMap(c));
    CHECK_EQ(s.tiles[static_cast<uint8_t>(ShadingRate::R1x1)], 0u);
}

TEST(Zones_HugeRadiiCoverEverythingWithInner) {
    FoveationConfig c = Default1080p();
    c.innerRadius = 5.0f;
    c.middleRadius = 6.0f;
    FoveationMap m = GenerateFoveationMap(c);
    for (ShadingRate r : m.rates) CHECK(r == ShadingRate::R1x1);
}

TEST(Zones_InnerEqualsMiddleLeavesNoMiddleRing) {
    FoveationConfig c = Default1080p();
    c.middleRadius = c.innerRadius;
    FoveationStats s = ComputeStats(c, GenerateFoveationMap(c));
    CHECK_EQ(s.tiles[static_cast<uint8_t>(ShadingRate::R2x2)], 0u);
}

// ---- moving fixation ---------------------------------------------------------

TEST(Fixation_MovesInnerZone) {
    FoveationConfig c = Default1080p();
    c.fixationX = 0.1f;
    c.fixationY = 0.5f;
    FoveationMap m = GenerateFoveationMap(c);
    CHECK(m.at(uint32_t(0.1 * m.tilesX), m.tilesY / 2) == ShadingRate::R1x1);
    CHECK(m.at(m.tilesX - 1, m.tilesY / 2) == ShadingRate::R4x4);
    CHECK(m.at(m.tilesX / 2, m.tilesY / 2) != ShadingRate::R1x1);
}

TEST(Fixation_AtCornersIsValid) {
    FoveationConfig c = Default1080p();
    for (float fx : {0.0f, 1.0f})
        for (float fy : {0.0f, 1.0f}) {
            c.fixationX = fx;
            c.fixationY = fy;
            FoveationMap m = GenerateFoveationMap(c);
            uint32_t tx = fx > 0.5f ? m.tilesX - 1 : 0;
            uint32_t ty = fy > 0.5f ? m.tilesY - 1 : 0;
            CHECK(m.at(tx, ty) == ShadingRate::R1x1);
        }
}

TEST(Fixation_ShiftedMapEqualsTranslatedMap_WhenTileAligned) {
    // Moving the fixation by exactly one tile moves every classification by one tile
    // (away from the borders). Guards against asymmetric / off-by-one centre maths.
    FoveationConfig a = Default1080p();
    a.renderWidth = 800;
    a.renderHeight = 800;
    a.fixationX = 0.5f;
    a.fixationY = 0.5f;
    FoveationConfig b = a;
    b.fixationX = 0.5f + 8.0f / 800.0f;
    FoveationMap ma = GenerateFoveationMap(a), mb = GenerateFoveationMap(b);
    for (uint32_t y = 0; y < ma.tilesY; ++y)
        for (uint32_t x = 20; x + 20 < ma.tilesX; ++x) CHECK(ma.at(x, y) == mb.at(x + 1, y));
}

// ---- validation --------------------------------------------------------------

TEST(Validate_DefaultConfigIsValid) { CHECK(ValidateConfig(Default1080p()).empty()); }

TEST(Validate_RejectsBadInputs) {
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float inf = std::numeric_limits<float>::infinity();
    auto bad = [](auto mutate) {
        FoveationConfig c = Default1080p();
        mutate(c);
        bool reported = !ValidateConfig(c).empty();
        bool threw = false;
        try { GenerateFoveationMap(c); } catch (const std::invalid_argument&) { threw = true; }
        return reported && threw;
    };
    CHECK(bad([](FoveationConfig& c) { c.renderWidth = 0; }));
    CHECK(bad([](FoveationConfig& c) { c.renderHeight = 0; }));
    CHECK(bad([](FoveationConfig& c) { c.tileWidth = 0; }));
    CHECK(bad([](FoveationConfig& c) { c.tileHeight = 0; }));
    CHECK(bad([&](FoveationConfig& c) { c.fixationX = nan; }));
    CHECK(bad([&](FoveationConfig& c) { c.fixationY = inf; }));
    CHECK(bad([](FoveationConfig& c) { c.fixationX = -0.01f; }));
    CHECK(bad([](FoveationConfig& c) { c.fixationY = 1.01f; }));
    CHECK(bad([](FoveationConfig& c) { c.innerRadius = -0.1f; }));
    CHECK(bad([&](FoveationConfig& c) { c.middleRadius = nan; }));
    CHECK(bad([](FoveationConfig& c) { c.innerRadius = 0.5f; c.middleRadius = 0.4f; }));
    CHECK(bad([](FoveationConfig& c) { c.innerRate = static_cast<ShadingRate>(0x3); }));
    CHECK(bad([](FoveationConfig& c) { c.innerRate = ShadingRate::R4x4; }));   // inner coarser than middle
    CHECK(bad([](FoveationConfig& c) { c.outerRate = ShadingRate::R1x1; }));   // outer finer than middle
    CHECK(bad([](FoveationConfig& c) { c.renderWidth = c.renderHeight = 1u << 20; c.tileWidth = c.tileHeight = 1; }));
}

// ---- stats -------------------------------------------------------------------

TEST(Stats_FullRateMeansFractionOne) {
    FoveationConfig c = Default1080p();
    c.innerRadius = c.middleRadius = 10.0f;
    FoveationStats s = ComputeStats(c, GenerateFoveationMap(c));
    CHECK_EQ(s.totalPixels, uint64_t(1920) * 1080);
    CHECK_NEAR(s.shadingInvocationFraction, 1.0, 1e-12);
}

TEST(Stats_AllOuter4x4MeansOneSixteenth) {
    FoveationConfig c = Default1080p();
    c.innerRadius = c.middleRadius = 0.0f;
    c.innerRate = c.middleRate = ShadingRate::R4x4;
    FoveationStats s = ComputeStats(c, GenerateFoveationMap(c));
    CHECK_NEAR(s.shadingInvocationFraction, 1.0 / 16.0, 1e-12);
}

TEST(Stats_PartialTilesCountedExactly) {
    FoveationConfig c;
    c.renderWidth = 100;
    c.renderHeight = 70;
    c.tileWidth = c.tileHeight = 32;
    FoveationStats s = ComputeStats(c, GenerateFoveationMap(c));
    uint64_t sum = 0;
    for (uint64_t p : s.pixels) sum += p;
    CHECK_EQ(sum, uint64_t(7000));
    CHECK_EQ(s.totalPixels, uint64_t(7000));
}

TEST(Stats_DefaultZonesGiveRoughlyFifteenPercent) {
    // Analytic: 0.0573 + 0.198/4 + 0.745/16 ~= 0.153. Documents the theoretical bound.
    FoveationStats s = ComputeStats(Default1080p(), GenerateFoveationMap(Default1080p()));
    CHECK_NEAR(s.shadingInvocationFraction, 0.153, 0.01);
}

// ---- shading-rate image packing ----------------------------------------------

TEST(Pack_TightlyPackedByDefault) {
    FoveationMap m = GenerateFoveationMap(Default1080p());
    std::vector<uint8_t> b = PackShadingRateImage(m);
    CHECK_EQ(b.size(), size_t(240) * 135);
    CHECK_EQ(b[0], static_cast<uint8_t>(ShadingRate::R4x4));
    size_t centre = size_t(m.tilesY / 2) * m.tilesX + m.tilesX / 2;
    CHECK_EQ(b[centre], static_cast<uint8_t>(ShadingRate::R1x1));
}

TEST(Pack_AlignedRowPitchPadsWithZero) {
    FoveationMap m = GenerateFoveationMap(Default1080p());
    std::vector<uint8_t> b = PackShadingRateImage(m, 256);
    CHECK_EQ(b.size(), size_t(256) * 135);
    for (uint32_t y = 0; y < m.tilesY; ++y) {
        for (uint32_t x = 0; x < m.tilesX; ++x)
            CHECK_EQ(b[size_t(y) * 256 + x], static_cast<uint8_t>(m.at(x, y)));
        for (uint32_t x = m.tilesX; x < 256; ++x) CHECK_EQ(b[size_t(y) * 256 + x], 0);
    }
}

TEST(Pack_PitchSmallerThanRowThrows) {
    FoveationMap m = GenerateFoveationMap(Default1080p());
    CHECK_THROWS(PackShadingRateImage(m, 100));
}

// ---- shading rate encoding ----------------------------------------------------

TEST(Rates_NumericValuesMatchD3D12Enum) {
    // D3D12_SHADING_RATE_1X1=0, 1X2=1, 2X1=4, 2X2=5, 2X4=6, 4X2=9, 4X4=0xA
    CHECK_EQ(static_cast<int>(ShadingRate::R1x1), 0x0);
    CHECK_EQ(static_cast<int>(ShadingRate::R1x2), 0x1);
    CHECK_EQ(static_cast<int>(ShadingRate::R2x1), 0x4);
    CHECK_EQ(static_cast<int>(ShadingRate::R2x2), 0x5);
    CHECK_EQ(static_cast<int>(ShadingRate::R2x4), 0x6);
    CHECK_EQ(static_cast<int>(ShadingRate::R4x2), 0x9);
    CHECK_EQ(static_cast<int>(ShadingRate::R4x4), 0xA);
    CHECK_EQ(RateWidth(ShadingRate::R4x2), 4u);
    CHECK_EQ(RateHeight(ShadingRate::R4x2), 2u);
    CHECK_EQ(RateArea(ShadingRate::R4x4), 16u);
    CHECK(!IsValidRate(uint8_t(0x2)));
}

int main() { return testing::RunAll(); }
