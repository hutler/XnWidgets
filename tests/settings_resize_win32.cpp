#include "win32_demo.hpp"
#include <algorithm>
#include <vector>

namespace {
using namespace win32test;

std::vector<DWORD> clientPixels(HWND window) {
    RECT r{};
    GetClientRect(window, &r);
    HDC src = GetDC(window), dst = CreateCompatibleDC(src);
    BITMAPINFO info{};
    info.bmiHeader = {sizeof(BITMAPINFOHEADER), r.right, -r.bottom, 1, 32, BI_RGB};
    void* bits = nullptr;
    HBITMAP image = CreateDIBSection(src, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    require(src && dst && image, "allocate client capture");
    auto old = SelectObject(dst, image);
    // Read the existing pixels. WM_PRINTCLIENT would draw a fresh, always-correct button.
    bool copied = BitBlt(dst, 0, 0, r.right, r.bottom, src, 0, 0, SRCCOPY) != FALSE;
    GdiFlush();
    auto* pixels = static_cast<const DWORD*>(bits);
    std::vector<DWORD> result(pixels, pixels + r.right * r.bottom);
    SelectObject(dst, old);
    DeleteObject(image);
    DeleteDC(dst);
    ReleaseDC(window, src);
    require(copied, "read button pixels");
    for (auto& pixel : result) pixel &= 0xffffff;
    return result;
}

void checkResize(const wchar_t* exe, std::wstring& desktop) {
    DemoProcess demo;
    demo.start(exe, desktop);
    HWND form = demo.window(L"#32770");
    HWND apply = GetDlgItem(form, IDOK), cancel = GetDlgItem(form, IDCANCEL);
    require(apply && cancel, "settings action buttons");
    const RECT frame = bounds(form);
    const int width = frame.right - frame.left, height = frame.bottom - frame.top;
    SetWindowPos(form, nullptr, 25, 25, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
    RedrawWindow(form, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
    const auto reference = clientPixels(apply);
    require(!reference.empty() && std::any_of(reference.begin(), reference.end(),
        [&](DWORD pixel) { return pixel != reference.front(); }), "visible caption and button surface");

    for (int i = 1; i <= 60; ++i) {
        const int dw = i % 3 == 0 ? 0 : (i * 19) % 147;
        const int dh = i % 5 == 0 ? 0 : (i * 37) % 119;
        require(SetWindowPos(form, nullptr, 0, 0, width + dw, height + dh,
                SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE), "resize form");
        RedrawWindow(form, nullptr, nullptr, RDW_ALLCHILDREN | RDW_UPDATENOW);
        for (HWND button : {apply, cancel}) {
            const auto actual = clientPixels(button);
            RedrawWindow(button, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
            require(actual == clientPixels(button), button == apply ?
                    "Apply after resize differs from a clean repaint" : "Cancel after resize differs from a clean repaint");
        }
    }
    SendMessageW(form, WM_CLOSE, 0, 0);
}
}

int wmain(int argc, wchar_t** argv) {
    if (argc != 2) return 1;
    return win32test::onDesktop([&](std::wstring& desktop) { checkResize(argv[1], desktop); });
}
