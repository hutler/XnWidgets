#pragma once

#include "dock_layout_file.hpp"
#include <windows.h>
#include <filesystem>
#include <optional>

namespace xn::dock::detail {
std::vector<WindowLayout> loadLayout(const std::filesystem::path& path, const std::vector<PanelId>& panels);
bool replaceLayout(const std::filesystem::path& path, const std::vector<WindowSnapshot>& windows);
std::optional<WindowFrame> captureFrame(HWND window);
HMONITOR savedMonitor(const WindowFrame& frame, const std::vector<HMONITOR>& monitors);
bool positionWindow(HWND window, HMONITOR monitor, const WindowFrame& frame);
} // namespace xn::dock::detail
