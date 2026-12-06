#include "workspace_layout_win32.hpp"
#include <algorithm>
#include <fstream>

namespace xn::dock::detail {
std::vector<WindowLayout> loadLayout(const std::filesystem::path& path, const std::vector<PanelId>& panels) {
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    auto length = input.tellg();
    if (length <= 0 || length > static_cast<std::streamoff>(layoutByteLimit)) return {};
    std::string bytes(static_cast<size_t>(length), '\0');
    input.seekg(0);
    return input.read(bytes.data(), bytes.size()) ? decodeLayout(bytes, panels) : std::vector<WindowLayout>{};
}

bool replaceLayout(const std::filesystem::path& path, const std::vector<WindowSnapshot>& windows) {
    const auto bytes = encodeLayout(windows);
    if (bytes.empty()) return false;
    std::error_code error;
    std::filesystem::create_directories(path.parent_path(), error);
    if (error) return false;
    auto temporary = path;
    temporary += L"." + std::to_wstring(GetCurrentProcessId()) + L"." + std::to_wstring(GetTickCount64()) + L".tmp";
    HANDLE file = CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    const bool complete = WriteFile(file, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr) &&
                          written == bytes.size() && FlushFileBuffers(file);
    CloseHandle(file);
    if (complete && MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        return true;
    DeleteFileW(temporary.c_str());
    return false;
}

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
    const auto scale = [&](int v) { return MulDiv(v, dpi, frame.dpi); };
    const RECT& work = info.rcWork;
    const int width = work.right - work.left, height = work.bottom - work.top;
    Rect r{scale(frame.normal.x), scale(frame.normal.y), std::max(1, scale(frame.normal.w)),
           std::max(1, scale(frame.normal.h))};
    if (frame.monitor != info.szDevice || frame.workWidth != width || frame.workHeight != height ||
        frame.dpi != static_cast<int>(dpi) || r.x + r.w <= 0 || r.x >= width || r.y + r.h <= 0 || r.y >= height) {
        r.w = std::min(r.w, width);
        r.h = std::min(r.h, height);
        r.x = std::clamp(r.x, 0, width - r.w);
        r.y = std::clamp(r.y, 0, height - r.h);
    }
    return SetWindowPos(window, nullptr, work.left + r.x, work.top + r.y, r.w, r.h, SWP_NOZORDER | SWP_NOACTIVATE);
}
} // namespace xn::dock::detail
