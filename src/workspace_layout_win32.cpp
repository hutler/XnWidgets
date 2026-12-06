#include "workspace_layout_win32.hpp"

namespace xn::dock::detail {
std::optional<WindowFrame> captureFrame(HWND window) {
    const auto monitor = MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST);
    MONITORINFOEXA info{};
    info.cbSize = sizeof(info);
    WINDOWPLACEMENT wp{sizeof(wp)};
    if (!GetMonitorInfoA(monitor, &info) || !GetWindowPlacement(window, &wp)) return {};
    RECT r{};
    if (IsZoomed(window) || IsIconic(window)) {
        r = wp.rcNormalPosition;
        // WINDOWPLACEMENT uses workspace coordinates for overlapped windows.
        OffsetRect(&r, info.rcWork.left - info.rcMonitor.left, info.rcWork.top - info.rcMonitor.top);
    } else if (!GetWindowRect(window, &r)) return {};
    const RECT& work = info.rcWork;
    return WindowFrame{info.szDevice, static_cast<int>(GetDpiForWindow(window)), work.right - work.left,
                       work.bottom - work.top, {r.left - work.left, r.top - work.top, r.right - r.left, r.bottom - r.top},
                       IsZoomed(window) || (IsIconic(window) && (wp.flags & WPF_RESTORETOMAXIMIZED))};
}

HMONITOR savedMonitor(const WindowFrame& frame, const std::vector<HMONITOR>& monitors) {
    MONITORINFOEXA info{};
    info.cbSize = sizeof(info);
    for (auto monitor : monitors)
        if (GetMonitorInfoA(monitor, &info) && frame.monitor == info.szDevice) return monitor;
    return monitors.front(); // Primary is first.
}

bool positionWindow(HWND window, HMONITOR monitor, const WindowFrame& frame) {
    MONITORINFOEXA info{};
    info.cbSize = sizeof(info);
    if (!GetMonitorInfoA(monitor, &info)) return false;
    const auto dpi = GetDpiForWindow(window);
    const RECT& work = info.rcWork;
    const Rect r = restoredBounds(frame, info.szDevice, dpi, work.right - work.left, work.bottom - work.top);
    return SetWindowPos(window, nullptr, work.left + r.x, work.top + r.y, r.w, r.h, SWP_NOZORDER | SWP_NOACTIVATE);
}
} // namespace xn::dock::detail
