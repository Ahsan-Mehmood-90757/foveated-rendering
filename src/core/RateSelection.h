// RateSelection.h - map *requested* shading rates onto what the GPU supports.
//
// The Windows backend (M2) will build a SupportedRates from runtime queries.
// Nothing here assumes any particular GPU supports anything beyond 1x1.
#pragma once
#include <cstdint>

#include "core/FoveationMap.h"
#include "core/ShadingRate.h"

namespace fov {

class SupportedRates {
public:
    SupportedRates() = default;  // empty set; 1x1 is still always usable (see Select)

    static SupportedRates OnlyFullRate();  // {1x1}
    static SupportedRates CoreRates();     // {1x1,1x2,2x1,2x2}: the rates D3D12 VRS
                                           // defines without the "additional rates" cap
    static SupportedRates AllRates();      // CoreRates + 2x4, 4x2, 4x4

    void Add(ShadingRate r) { bits_ |= uint16_t(1u << static_cast<uint8_t>(r)); }
    bool Contains(ShadingRate r) const { return (bits_ >> static_cast<uint8_t>(r)) & 1u; }

private:
    uint16_t bits_ = 0;
};

// Returns `requested` if supported. Otherwise the best supported rate that is NOT
// coarser than requested in either axis (never silently degrades quality more than
// asked): largest pixel footprint wins; ties go to the rate whose aspect is closest
// to the requested one. Falls back to 1x1. Throws std::invalid_argument for an
// invalid `requested` value.
ShadingRate SelectSupportedRate(ShadingRate requested, const SupportedRates& supported);

// Applies SelectSupportedRate to the three zone rates. Callers should surface any
// difference between requested and resolved rates to the user -- do not hide it.
FoveationConfig ResolveRates(const FoveationConfig& cfg, const SupportedRates& supported);

}  // namespace fov
