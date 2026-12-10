// foveation_viz - generate a foveation map and render it as PNG / ASCII / CSV stats.
//
//   foveation_viz --out map.png
//   foveation_viz --width 2560 --height 1440 --tile 16 --fx 0.35 --fy 0.5
//                 --inner 0.15 --middle 0.35 --rates 1x1,2x2,4x4 --supported core --grid --out map.png
//
// Shading rates are REQUESTED rates. --supported simulates a GPU's capability set
// (all | core | full-only) so the fallback behaviour can be inspected without a GPU.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include <string>

#include "core/RateSelection.h"
#include "viz/MapImage.h"

using namespace fov;

namespace {
void Usage() {
    std::puts(
        "usage: foveation_viz [options]\n"
        "  --width N --height N     render resolution (default 1920x1080)\n"
        "  --tile N | --tilew N --tileh N   shading-rate image tile size (default 8)\n"
        "  --fx F --fy F            fixation point, normalized 0..1 (default 0.5 0.5)\n"
        "  --inner F --middle F     radii, fraction of min(width,height) (default 0.18 0.38)\n"
        "  --rates A,B,C            requested inner,middle,outer (default 1x1,2x2,4x4)\n"
        "  --supported all|core|full-only   simulated GPU capability (default all)\n"
        "  --out FILE.png           write PNG\n"
        "  --cell N                 PNG pixels per tile (default auto)\n"
        "  --grid / --no-crosshair / --no-legend\n"
        "  --ascii [COLS]           print ASCII map (default 100 columns)");
}

bool ParseRate(const std::string& s, ShadingRate& out) {
    for (ShadingRate r : kAllRates)
        if (s == RateName(r)) { out = r; return true; }
    return false;
}

bool ParseRates(const std::string& s, FoveationConfig& c) {
    size_t a = s.find(','), b = a == std::string::npos ? a : s.find(',', a + 1);
    if (b == std::string::npos) return false;
    return ParseRate(s.substr(0, a), c.innerRate) && ParseRate(s.substr(a + 1, b - a - 1), c.middleRate) &&
           ParseRate(s.substr(b + 1), c.outerRate);
}
}  // namespace

int main(int argc, char** argv) {
    FoveationConfig cfg;
    viz::VizOptions vo;
    SupportedRates supported = SupportedRates::AllRates();
    std::string out;
    uint32_t asciiCols = 0;

    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        auto next = [&]() -> const char* {
            if (i + 1 >= argc) { std::fprintf(stderr, "missing value for %s\n", a.c_str()); std::exit(2); }
            return argv[++i];
        };
        if (a == "--width") cfg.renderWidth = uint32_t(std::strtoul(next(), nullptr, 10));
        else if (a == "--height") cfg.renderHeight = uint32_t(std::strtoul(next(), nullptr, 10));
        else if (a == "--tile") cfg.tileWidth = cfg.tileHeight = uint32_t(std::strtoul(next(), nullptr, 10));
        else if (a == "--tilew") cfg.tileWidth = uint32_t(std::strtoul(next(), nullptr, 10));
        else if (a == "--tileh") cfg.tileHeight = uint32_t(std::strtoul(next(), nullptr, 10));
        else if (a == "--fx") cfg.fixationX = std::strtof(next(), nullptr);
        else if (a == "--fy") cfg.fixationY = std::strtof(next(), nullptr);
        else if (a == "--inner") cfg.innerRadius = std::strtof(next(), nullptr);
        else if (a == "--middle") cfg.middleRadius = std::strtof(next(), nullptr);
        else if (a == "--rates") {
            if (!ParseRates(next(), cfg)) { std::fprintf(stderr, "bad --rates (use e.g. 1x1,2x2,4x4)\n"); return 2; }
        } else if (a == "--supported") {
            const std::string v = next();
            if (v == "all") supported = SupportedRates::AllRates();
            else if (v == "core") supported = SupportedRates::CoreRates();
            else if (v == "full-only") supported = SupportedRates::OnlyFullRate();
            else { std::fprintf(stderr, "bad --supported\n"); return 2; }
        } else if (a == "--out") out = next();
        else if (a == "--cell") vo.cellPx = uint32_t(std::strtoul(next(), nullptr, 10));
        else if (a == "--grid") vo.grid = true;
        else if (a == "--no-crosshair") vo.crosshair = false;
        else if (a == "--no-legend") vo.legend = false;
        else if (a == "--ascii") asciiCols = (i + 1 < argc && argv[i + 1][0] != '-') ? uint32_t(std::strtoul(next(), nullptr, 10)) : 100;
        else if (a == "--help" || a == "-h") { Usage(); return 0; }
        else { std::fprintf(stderr, "unknown option %s\n", a.c_str()); Usage(); return 2; }
    }

    try {
        const FoveationConfig resolved = ResolveRates(cfg, supported);
        auto show = [&](const char* label, ShadingRate req, ShadingRate got) {
            if (req != got)
                std::printf("NOTE: %s requested %s, simulated GPU lacks it -> using %s\n", label, RateName(req), RateName(got));
        };
        show("inner", cfg.innerRate, resolved.innerRate);
        show("middle", cfg.middleRate, resolved.middleRate);
        show("outer", cfg.outerRate, resolved.outerRate);

        const FoveationMap map = GenerateFoveationMap(resolved);
        const FoveationStats st = ComputeStats(resolved, map);

        std::printf("render %ux%u, tile %ux%u -> %ux%u tiles, fixation (%.3f, %.3f), radii %.3f / %.3f\n",
                    resolved.renderWidth, resolved.renderHeight, resolved.tileWidth, resolved.tileHeight,
                    map.tilesX, map.tilesY, double(resolved.fixationX), double(resolved.fixationY),
                    double(resolved.innerRadius), double(resolved.middleRadius));
        for (ShadingRate r : kAllRates) {
            const size_t k = static_cast<uint8_t>(r);
            if (st.tiles[k]) std::printf("  %s: %8llu tiles  %6.2f%% of pixels\n", RateName(r),
                                         (unsigned long long)st.tiles[k], 100.0 * st.PixelFraction(r));
        }
        std::printf("theoretical pixel-shader invocations vs full rate: %.1f%%  (upper bound on shading savings,\n"
                    "  NOT a performance prediction; ignores quad overshading, geometry, RT, post, etc.)\n",
                    100.0 * st.shadingInvocationFraction);

        if (asciiCols) std::fputs(viz::RenderAscii(resolved, map, asciiCols).c_str(), stdout);
        if (!out.empty()) {
            if (!viz::WriteFile(out, viz::EncodePng(viz::RenderMapImage(resolved, map, vo)))) {
                std::fprintf(stderr, "failed to write %s\n", out.c_str());
                return 1;
            }
            std::printf("wrote %s\n", out.c_str());
        }
    } catch (const std::exception& e) {
        std::fprintf(stderr, "error: %s\n", e.what());
        return 1;
    }
    return 0;
}
