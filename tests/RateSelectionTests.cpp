#include <stdexcept>

#include "TestHarness.h"
#include "core/RateSelection.h"

using namespace fov;

TEST(Select_SupportedRateIsReturnedUnchanged) {
    SupportedRates s = SupportedRates::AllRates();
    for (ShadingRate r : kAllRates) CHECK(SelectSupportedRate(r, s) == r);
}

TEST(Select_4x4FallsBackTo2x2WhenOnlyCoreRates) {
    SupportedRates s = SupportedRates::CoreRates();
    CHECK(SelectSupportedRate(ShadingRate::R4x4, s) == ShadingRate::R2x2);
    CHECK(SelectSupportedRate(ShadingRate::R2x4, s) == ShadingRate::R2x2);
    CHECK(SelectSupportedRate(ShadingRate::R4x2, s) == ShadingRate::R2x2);
}

TEST(Select_FullRateOnlyMeansEverythingBecomes1x1) {
    SupportedRates s = SupportedRates::OnlyFullRate();
    for (ShadingRate r : kAllRates) CHECK(SelectSupportedRate(r, s) == ShadingRate::R1x1);
}

TEST(Select_EmptySetStillYields1x1) {
    SupportedRates s;
    CHECK(SelectSupportedRate(ShadingRate::R2x2, s) == ShadingRate::R1x1);
    CHECK(SelectSupportedRate(ShadingRate::R1x1, s) == ShadingRate::R1x1);
}

TEST(Select_NeverCoarserThanRequestedInEitherAxis) {
    // Requested 4x2 with {1x1, 2x2, 1x2, 2x1}: 2x2 is fine (<=4 wide, <=2 tall).
    // Requested 2x1 with {1x1, 2x2}: 2x2 is 2 tall > 1 -> must NOT be chosen.
    SupportedRates s;
    s.Add(ShadingRate::R1x1);
    s.Add(ShadingRate::R2x2);
    CHECK(SelectSupportedRate(ShadingRate::R2x1, s) == ShadingRate::R1x1);
    CHECK(SelectSupportedRate(ShadingRate::R1x2, s) == ShadingRate::R1x1);
    CHECK(SelectSupportedRate(ShadingRate::R4x2, s) == ShadingRate::R2x2);
}

TEST(Select_TieGoesToClosestAspect) {
    SupportedRates s;
    s.Add(ShadingRate::R1x1);
    s.Add(ShadingRate::R2x1);
    s.Add(ShadingRate::R1x2);
    CHECK(SelectSupportedRate(ShadingRate::R4x2, s) == ShadingRate::R2x1);
    CHECK(SelectSupportedRate(ShadingRate::R2x4, s) == ShadingRate::R1x2);
}

TEST(Select_InvalidRequestedThrows) {
    CHECK_THROWS(SelectSupportedRate(static_cast<ShadingRate>(0x3), SupportedRates::AllRates()));
}

TEST(Resolve_DefaultConfigOnCoreRatesBecomes1x1_2x2_2x2) {
    FoveationConfig c;  // requests 1x1 / 2x2 / 4x4
    FoveationConfig r = ResolveRates(c, SupportedRates::CoreRates());
    CHECK(r.innerRate == ShadingRate::R1x1);
    CHECK(r.middleRate == ShadingRate::R2x2);
    CHECK(r.outerRate == ShadingRate::R2x2);
    CHECK(ValidateConfig(r).empty());
    // geometry must be untouched
    CHECK_EQ(r.renderWidth, c.renderWidth);
    CHECK_NEAR(r.middleRadius, c.middleRadius, 0.0);
}

TEST(Resolve_AllRatesLeavesConfigUnchanged) {
    FoveationConfig c;
    FoveationConfig r = ResolveRates(c, SupportedRates::AllRates());
    CHECK(r.innerRate == c.innerRate && r.middleRate == c.middleRate && r.outerRate == c.outerRate);
}

int main() { return testing::RunAll(); }
