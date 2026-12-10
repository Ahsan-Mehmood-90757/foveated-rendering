// ShadingRate.h - requested shading rates, platform independent.
//
// The numeric values deliberately match D3D12_SHADING_RATE
// (D3D12_MAKE_COARSE_SHADING_RATE(x, y) = (x << 2) | y, where x/y are log2 of the
// pixel footprint width/height) so a map can be copied byte-for-byte into a
// D3D12 shading-rate image later. No D3D12 header is needed here.
//
// These are *requested* rates. Whether the GPU supports 2x4 / 4x2 / 4x4 is a
// runtime property (D3D12_FEATURE_DATA_D3D12_OPTIONS6::AdditionalShadingRatesSupported)
// and is resolved in RateSelection.h.
#pragma once
#include <cstdint>

namespace fov {

enum class ShadingRate : uint8_t {
    R1x1 = 0x0,
    R1x2 = 0x1,  // 1 pixel wide, 2 tall
    R2x1 = 0x4,
    R2x2 = 0x5,
    R2x4 = 0x6,
    R4x2 = 0x9,
    R4x4 = 0xA,
};

inline constexpr ShadingRate kAllRates[] = {
    ShadingRate::R1x1, ShadingRate::R1x2, ShadingRate::R2x1, ShadingRate::R2x2,
    ShadingRate::R2x4, ShadingRate::R4x2, ShadingRate::R4x4};

constexpr bool IsValidRate(uint8_t v) {
    for (ShadingRate r : kAllRates)
        if (static_cast<uint8_t>(r) == v) return true;
    return false;
}
constexpr bool IsValidRate(ShadingRate r) { return IsValidRate(static_cast<uint8_t>(r)); }

constexpr uint32_t RateWidth(ShadingRate r) { return 1u << ((static_cast<uint8_t>(r) >> 2) & 3u); }
constexpr uint32_t RateHeight(ShadingRate r) { return 1u << (static_cast<uint8_t>(r) & 3u); }
// Pixels covered by one shading invocation.
constexpr uint32_t RateArea(ShadingRate r) { return RateWidth(r) * RateHeight(r); }

const char* RateName(ShadingRate r);  // "1x1", "2x2", ... or "invalid"

}  // namespace fov
