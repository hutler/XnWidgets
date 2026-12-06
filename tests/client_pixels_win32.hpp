#pragma once

#include "win32_demo.hpp"
#include <vector>

namespace win32test {
inline std::vector<DWORD> clientPixels(HWND window) {
    RECT r{};
    GetClientRect(window, &r);
    HDC src = GetDC(window), dst = CreateCompatibleDC(src);
    BITMAPINFO info{};
    info.bmiHeader = {sizeof(BITMAPINFOHEADER), r.right, -r.bottom, 1, 32, BI_RGB};
    void* bits = nullptr;
    HBITMAP image = CreateDIBSection(src, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    require(src && dst && image, "allocate client capture");
    auto old = SelectObject(dst, image);
    // Read the displayed frame. WM_PRINTCLIENT would render a new one.
    bool copied = BitBlt(dst, 0, 0, r.right, r.bottom, src, 0, 0, SRCCOPY) != FALSE;
    GdiFlush();
    auto* pixels = static_cast<const DWORD*>(bits);
    std::vector<DWORD> result(pixels, pixels + r.right * r.bottom);
    SelectObject(dst, old);
    DeleteObject(image);
    DeleteDC(dst);
    ReleaseDC(window, src);
    require(copied, "read displayed pixels");
    for (auto& pixel : result) pixel &= 0xffffff;
    return result;
}
}
