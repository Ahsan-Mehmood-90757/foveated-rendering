#include "core/ShadingRate.h"

namespace fov {

const char* RateName(ShadingRate r) {
    switch (r) {
        case ShadingRate::R1x1: return "1x1";
        case ShadingRate::R1x2: return "1x2";
        case ShadingRate::R2x1: return "2x1";
        case ShadingRate::R2x2: return "2x2";
        case ShadingRate::R2x4: return "2x4";
        case ShadingRate::R4x2: return "4x2";
        case ShadingRate::R4x4: return "4x4";
    }
    return "invalid";
}

}  // namespace fov
