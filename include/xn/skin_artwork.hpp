#pragma once
#include "xn/theme.hpp"
#include <array>
#include <vector>

namespace xn::ui {
// Opaque 0x00RRGGBB pixels, top-down. Each row of the atlas is one square state.
struct SkinAtlas {
    int tile = 0, border = 0;
    std::vector<Color> pixels;
    std::array<Color,4> text{};
    bool valid() const {
        return tile >= 8 && tile <= 128 && border > 0 && border < (tile+1)/2 &&
               pixels.size() == std::size_t(tile)*tile*4;
    }
    Color center(int row) const { return pixels[(row*tile + tile/2)*tile + tile/2]; }
};
struct SkinArtwork { SkinAtlas buttons, tabs, headers, fields; };
}
