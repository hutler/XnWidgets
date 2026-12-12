#include "dock_layout_file.hpp"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
#include <locale>
#include <set>
#include <sstream>

namespace xn::dock::detail {
namespace {
constexpr int maxWindows = 1024, maxDepth = 128, maxTabs = 65536;

bool writeNode(std::ostream& out, const Node& node, int depth, std::set<PanelId>& seen) {
    if (depth > maxDepth) return false;
    if (node.first && node.second) {
        out << "split " << (node.axis == Axis::horizontal ? 'h' : 'v') << ' ' << node.ratio << '\n';
        return writeNode(out, *node.first, depth + 1, seen) && writeNode(out, *node.second, depth + 1, seen);
    }
    if (node.first || node.second || node.tabs.size() > maxTabs) return false;
    out << "tabs " << node.active << ' ' << node.tabs.size();
    for (auto id : node.tabs) {
        // Never replace a good layout with a duplicate that the reader must reject.
        if (id<=0 || !seen.insert(id).second) return false;
        out << ' ' << (node.hidden.count(id) ? -id : id);
    }
    out << '\n';
    return true;
}

bool readNode(std::istream& in, Node& node, int depth, int version, const std::set<PanelId>& registered,
              std::set<PanelId>& seen) {
    std::string kind;
    if (depth > maxDepth || !(in >> kind)) return false;
    if (kind == "split") {
        char axis;
        if (!(in >> axis >> node.ratio) || (axis != 'h' && axis != 'v') ||
            !std::isfinite(node.ratio) || node.ratio < 0 || node.ratio > 1) return false;
        node.axis = axis == 'h' ? Axis::horizontal : Axis::vertical;
        auto a = std::make_unique<Node>(), b = std::make_unique<Node>();
        if (!readNode(in, *a, depth + 1, version, registered, seen) ||
            !readNode(in, *b, depth + 1, version, registered, seen)) return false;
        if (!a->first && a->tabs.empty()) node = std::move(*b);
        else if (!b->first && b->tabs.empty()) node = std::move(*a);
        else { node.first = std::move(a); node.second = std::move(b); }
        return true;
    }
    int active, count;
    if (kind != "tabs" || !(in >> active >> count) || count < 0 || count > maxTabs) return false;
    bool foundActive = false, anyVisible = false;
    for (int i = 0; i < count; ++i) {
        PanelId id;
        if (!(in >> id) || !id || id == std::numeric_limits<int>::min()) return false;
        const bool hidden = id < 0;
        if (hidden && version == 1) return false;
        if (hidden) id = -id;
        if (!seen.insert(id).second) return false;
        if (!hidden) {
            anyVisible = true;
            if (id == active) foundActive = true;
        }
        if (registered.count(id)) {
            node.tabs.push_back(id);
            if (hidden) node.hidden.insert(id);
            else if (id == active) node.active = id;
        }
    }
    if (!node.active) node.active = node.firstVisibleTab();
    return foundActive || (!anyVisible && active == 0);
}
} // namespace

Rect restoredBounds(const WindowFrame& frame, const std::string& monitor, int dpi, int width, int height) {
    const auto scale = [&](int v) { return static_cast<int>(std::lround(double(v) * dpi / frame.dpi)); };
    Rect r{scale(frame.normal.x), scale(frame.normal.y), std::max(1, scale(frame.normal.w)),
           std::max(1, scale(frame.normal.h))};
    if (frame.monitor != monitor || frame.workWidth != width || frame.workHeight != height ||
        frame.dpi != dpi || r.x + r.w <= 0 || r.x >= width || r.y + r.h <= 0 || r.y >= height) {
        r.w = std::min(r.w, width);
        r.h = std::min(r.h, height);
        r.x = std::clamp(r.x, 0, width - r.w);
        r.y = std::clamp(r.y, 0, height - r.h);
    }
    return r;
}

std::string encodeLayout(const std::vector<WindowSnapshot>& windows) {
    if (windows.empty() || windows.size() > maxWindows) return {};
    std::set<PanelId> seen;
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::setprecision(std::numeric_limits<double>::max_digits10) << "XnDock 2 " << windows.size() << '\n';
    for (const auto& w : windows) {
        const auto& f = w.frame;
        const auto& r = f.normal;
        out << "window " << std::quoted(f.monitor) << ' ' << f.dpi << ' ' << f.workWidth << ' ' << f.workHeight
            << ' ' << r.x << ' ' << r.y << ' ' << r.w << ' ' << r.h << ' ' << f.maximized << '\n';
        if (!writeNode(out, w.root, 0, seen) || out.tellp() > static_cast<std::streamoff>(layoutByteLimit)) return {};
    }
    return out.str();
}

std::vector<WindowLayout> decodeLayout(const std::string& data, const std::vector<PanelId>& panels) {
    if (data.size() > layoutByteLimit) return {};
    std::istringstream in(data);
    in.imbue(std::locale::classic());
    std::string token;
    int version, count;
    if (!(in >> token >> version >> count) || token != "XnDock" || (version != 1 && version != 2) ||
        count <= 0 || count > maxWindows) return {};
    const std::set<PanelId> registered(panels.begin(), panels.end());
    std::set<PanelId> seen;
    std::vector<WindowLayout> result;
    for (int i = 0; i < count; ++i) {
        WindowLayout w{};
        auto& f = w.frame;
        auto& r = f.normal;
        if (!(in >> token >> std::quoted(f.monitor) >> f.dpi >> f.workWidth >> f.workHeight
                 >> r.x >> r.y >> r.w >> r.h >> f.maximized) ||
            token != "window" || f.monitor.empty() || f.monitor.size() > 128 || f.dpi < 48 || f.dpi > 960 ||
            f.workWidth <= 0 || f.workHeight <= 0 || r.w <= 0 || r.h <= 0 ||
            r.w > 1000000 || r.h > 1000000 || r.x < -1000000 || r.x > 1000000 ||
            r.y < -1000000 || r.y > 1000000 || !readNode(in, w.root, 0, version, registered, seen)) return {};
        if (i == 0 || w.root.first || !w.root.tabs.empty()) result.push_back(std::move(w));
    }
    if (in >> token || std::none_of(panels.begin(), panels.end(), [&](PanelId id) { return seen.count(id); })) return {};
    Node* group = &result.front().root;
    while (group->first) group = group->first.get();
    for (PanelId id : panels) if (!seen.count(id)) group->tabs.push_back(id);
    if (!group->active) group->active = group->firstVisibleTab();
    return result;
}
} // namespace xn::dock::detail
