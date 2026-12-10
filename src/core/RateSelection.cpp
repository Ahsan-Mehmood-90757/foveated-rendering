#include "core/RateSelection.h"

#include <cstdlib>
#include <stdexcept>

namespace fov {

namespace {
int Log2Width(ShadingRate r) { return (static_cast<uint8_t>(r) >> 2) & 3; }
int Log2Height(ShadingRate r) { return static_cast<uint8_t>(r) & 3; }
}  // namespace

SupportedRates SupportedRates::OnlyFullRate() {
    SupportedRates s;
    s.Add(ShadingRate::R1x1);
    return s;
}

SupportedRates SupportedRates::CoreRates() {
    SupportedRates s = OnlyFullRate();
    s.Add(ShadingRate::R1x2);
    s.Add(ShadingRate::R2x1);
    s.Add(ShadingRate::R2x2);
    return s;
}

SupportedRates SupportedRates::AllRates() {
    SupportedRates s = CoreRates();
    s.Add(ShadingRate::R2x4);
    s.Add(ShadingRate::R4x2);
    s.Add(ShadingRate::R4x4);
    return s;
}

ShadingRate SelectSupportedRate(ShadingRate requested, const SupportedRates& supported) {
    if (!IsValidRate(requested)) throw std::invalid_argument("invalid requested shading rate");
    if (supported.Contains(requested)) return requested;

    // Aspect of a rate in log2 units: +1 = 2:1 wide, -1 = 1:2 tall.
    auto aspect = [](ShadingRate r) { return Log2Width(r) - Log2Height(r); };

    ShadingRate best = ShadingRate::R1x1;  // always usable
    for (ShadingRate c : kAllRates) {
        if (!supported.Contains(c)) continue;
        if (Log2Width(c) > Log2Width(requested) || Log2Height(c) > Log2Height(requested)) continue;
        // Prefer the largest footprint; on a tie, the aspect closest to the request.
        if (RateArea(c) > RateArea(best) ||
            (RateArea(c) == RateArea(best) &&
             std::abs(aspect(c) - aspect(requested)) < std::abs(aspect(best) - aspect(requested)))) {
            best = c;
        }
    }
    return best;
}

FoveationConfig ResolveRates(const FoveationConfig& cfg, const SupportedRates& supported) {
    FoveationConfig out = cfg;
    out.innerRate = SelectSupportedRate(cfg.innerRate, supported);
    out.middleRate = SelectSupportedRate(cfg.middleRate, supported);
    out.outerRate = SelectSupportedRate(cfg.outerRate, supported);
    return out;
}

}  // namespace fov
