#pragma once

#include "dock.hpp"
#include <string>
#include <filesystem>

namespace xn::dock::detail {

// Normal bounds in physical pixels relative to the monitor's work area at saved DPI.
struct WindowFrame {
    std::string monitor;
    int dpi, workWidth, workHeight;
    Rect normal;
    bool maximized;
};

struct WindowLayout {
    WindowFrame frame;
    Node root;
};

struct WindowSnapshot {
    WindowFrame frame;
    const Node& root;
};

bool configureLayoutPath(std::filesystem::path& destination, std::filesystem::path path);
std::vector<WindowLayout> loadLayout(const std::filesystem::path& path, const std::vector<PanelId>& panels);
bool replaceLayout(const std::filesystem::path& path, const std::vector<WindowSnapshot>& windows);
// Physical pixels, relative to the top-left of the target work area.
Rect restoredBounds(const WindowFrame& frame, const std::string& monitor, int dpi, int width, int height);

constexpr std::size_t layoutByteLimit = 4 * 1024 * 1024;
std::string encodeLayout(const std::vector<WindowSnapshot>& windows);
// The first window is the main host, even when its tree is empty.
// Returns an empty vector for an invalid or entirely obsolete layout.
std::vector<WindowLayout> decodeLayout(const std::string& data, const std::vector<PanelId>& panels);

} // namespace xn::dock::detail
