#pragma once
#include "xn/theme.hpp"
#include <algorithm>
#include <vector>

namespace xn::ui {
struct IconRaster {
    int width = 0, height = 0;
    std::vector<std::uint32_t> pixels; // Row-major, straight-alpha 0xAARRGGBB.
    bool valid() const {
        return width>0 && height>0 && pixels.size()/size_t(width)==size_t(height) && pixels.size()%size_t(width)==0;
    }
};
struct Icon : IconRaster {
    std::vector<IconRaster> variants;
    // Choose the smallest valid raster at least as large as the target, or the largest available.
    const IconRaster* rasterFor(int targetPixels) const;
};

inline const IconRaster* Icon::rasterFor(int targetPixels) const {
    if (targetPixels <= 0) return nullptr;
    const IconRaster* best = nullptr;
    int bestSize = 0;
    auto consider = [&](const IconRaster& raster) {
        if (raster.width <= 0 || raster.height <= 0 ||
            std::uint64_t(raster.width) * raster.height != raster.pixels.size()) return;
        const int size = (std::max)(raster.width, raster.height);
        if (!best || (bestSize < targetPixels ? size > bestSize : size >= targetPixels && size < bestSize)) {
            best = &raster;
            bestSize = size;
        }
    };
    consider(*this);
    for (const auto& variant : variants) consider(variant);
    return best;
}
}
