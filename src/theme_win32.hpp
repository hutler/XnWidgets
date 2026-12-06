#pragma once

#include "xn/theme.hpp"
#include <windows.h>

namespace xn::ui::win32 {
struct Appearance {
    Palette colors;
    bool dark, highContrast;
};
inline COLORREF native(Color color) { return RGB(color >> 16, color >> 8, color); }
Appearance resolve(const Theme& theme);
void applyCaption(HWND window, const Appearance& appearance);
} // namespace xn::ui::win32
