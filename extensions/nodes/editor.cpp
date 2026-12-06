#include "xn/extensions/nodes.hpp"

namespace xn::nodes {
namespace {
constexpr int cardWidth = 160, header = 28, row = 19;
double distance(Point a, Point b) { return std::hypot(a.x - b.x, a.y - b.y); }
double segmentDistance(Point p, Point a, Point b) {
    const double dx = b.x - a.x, dy = b.y - a.y, squared = dx * dx + dy * dy;
    const double t = squared ? std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / squared, 0., 1.) : 0.;
    return distance(p, {a.x + t * dx, a.y + t * dy});
}
int pixel(double n) { return static_cast<int>(std::lround(n)); }
}

Point Editor::screen(Point p) const { return {pan_.x + p.x * zoom_, pan_.y + p.y * zoom_}; }
Point Editor::world(Point p) const { return {(p.x - pan_.x) / zoom_, (p.y - pan_.y) / zoom_}; }
Point Editor::position(const Node& n) const {
    if (drag_ == Drag::nodes && selected_.count(n.id))
        return {n.position.x + (cursor_.x - origin_.x) / zoom_, n.position.y + (cursor_.y - origin_.y) / zoom_};
    return n.position;
}
Point Editor::socketPosition(Port port) const {
    const auto& n = graph_.nodes().at(port.node);
    auto p = position(n);
    const auto& pins = graph_.types().at(n.type).sockets;
    for (size_t i = 0; i < pins.size(); ++i) if (pins[i].id == port.socket)
        return screen({p.x + (pins[i].input ? 0 : cardWidth), p.y + header + row * (i + 0.5)});
    return screen(p);
}
std::vector<Point> Editor::points(const Link& link) const {
    std::vector<Point> chain{socketPosition(link.from)};
    for (size_t i = 0; i < link.bends.size(); ++i) {
        auto p = screen(link.bends[i]);
        if (drag_ == Drag::nodes && selected_.count(link.from.node) && selected_.count(link.to.node)) {
            p.x += cursor_.x-origin_.x;
            p.y += cursor_.y-origin_.y;
        }
        chain.push_back(drag_ == Drag::bend && link.id == selectedLink_ && i == bend_ ? cursor_ : p);
    }
    chain.push_back(socketPosition(link.to));
    return chain;
}
Port Editor::hitSocket(Point p) const {
    for (auto it = graph_.nodes().rbegin(); it != graph_.nodes().rend(); ++it)
        for (const auto& pin : graph_.types().at(it->second.type).sockets) {
            Port port{it->first, pin.id};
            if (distance(p, socketPosition(port)) <= 7) return port;
        }
    return {};
}
Id Editor::hitNode(Point p) const {
    const auto w = world(p);
    for (auto it = graph_.nodes().rbegin(); it != graph_.nodes().rend(); ++it) {
        const auto& n = it->second;
        const auto top = position(n);
        const double height = header + row * static_cast<double>(graph_.types().at(n.type).sockets.size()) + 5;
        if (w.x >= top.x && w.x <= top.x + cardWidth && w.y >= top.y && w.y <= top.y + height) return n.id;
    }
    return 0;
}

void Editor::paint(dock::Canvas& c, int width, int height, const ui::Palette& p) const {
    c.fill(0, 0, width, height, p.background);
    for (const auto& [id, group] : graph_.comments()) {
        double l = 1e20, t = 1e20, r = -1e20, b = -1e20;
        for (Id member : group.nodes) {
            const auto& n = graph_.nodes().at(member);
            auto pos = position(n);
            l = std::min(l, pos.x); t = std::min(t, pos.y);
            r = std::max(r, pos.x + cardWidth);
            b = std::max(b, pos.y + header + row * graph_.types().at(n.type).sockets.size() + 5.);
        }
        auto a = screen({l - 12, t - 30}), z = screen({r + 12, b + 12});
        c.fill(pixel(a.x), pixel(a.y), pixel(z.x-a.x), pixel(z.y-a.y), p.raised);
        c.text(pixel(a.x)+4, pixel(a.y), pixel(z.x-a.x)-8, pixel(27*zoom_), group.text, p.muted);
    }
    auto line = [&](Point a, Point b, ui::Color color) { c.line(pixel(a.x), pixel(a.y), pixel(b.x), pixel(b.y), color); };
    for (const auto& [id, link] : graph_.links()) {
        const auto path = points(link);
        const auto color = selectedLink_ == id ? p.accent : p.muted;
        for (size_t i = 1; i < path.size(); ++i) line(path[i-1], path[i], color);
        for (size_t i = 1; i + 1 < path.size(); ++i) c.fill(pixel(path[i].x)-3, pixel(path[i].y)-3, 7, 7, color);
    }
    if (drag_ == Drag::link && graph_.socket(startPort_)) line(socketPosition(startPort_), cursor_, p.accent);
    for (const auto& [id, n] : graph_.nodes()) {
        const auto top = screen(position(n));
        const auto& pins = graph_.types().at(n.type).sockets;
        const int x = pixel(top.x), y = pixel(top.y), w = pixel(cardWidth*zoom_), h = pixel((header + row*pins.size()+5)*zoom_);
        const bool selected = selected_.count(id) != 0;
        c.fill(x-1, y-1, w+2, h+2, selected ? p.accent : p.border);
        c.fill(x, y, w, h, p.surface);
        c.fill(x, y, w, pixel(header*zoom_), selected ? p.selection : p.raised);
        c.text(x+7, y, w-14, pixel(header*zoom_), n.title, selected ? p.onSelection : p.text);
        for (const auto& pin : pins) {
            const auto at = socketPosition({id, pin.id});
            c.fill(pixel(at.x)-4, pixel(at.y)-4, 9, 9, p.accent);
            c.text(x+9, pixel(at.y)-pixel(row*zoom_/2), w-18, pixel(row*zoom_), pin.title, p.text);
        }
    }
}

bool Editor::input(const dock::SurfaceInput& e) {
    using namespace dock;
    const Point p{double(e.x), double(e.y)};
    const auto edited = [&] { if (onEdit) onEdit(); };
    if (e.kind == InputKind::cancel || (e.kind == InputKind::key && e.key == Key::escape)) {
        if (drag_ == Drag::pan) pan_ = startPan_;
        drag_ = Drag::none;
        return true;
    }
    if (e.kind == InputKind::key) {
        if (drag_ != Drag::none) return false;
        if (e.ctrl && (e.key == Key::c || e.key == Key::x)) clipboard() = graph_.copy(selected_);
        if (e.key == Key::erase || (e.ctrl && e.key == Key::x)) {
            bool changed = graph_.eraseLink(selectedLink_);
            for (Id id : selected_) changed |= graph_.eraseNode(id);
            selected_.clear(); selectedLink_ = 0;
            if (changed) edited();
        } else if (e.ctrl && e.key == Key::v) {
            auto pasted = graph_.paste(clipboard(), {24,24});
            if (!pasted.empty()) { selected_ = std::move(pasted); edited(); }
        } else if (e.ctrl && e.key == Key::g) {
            if (graph_.comment(L"Group", selected_)) edited();
        } else if (e.key == Key::insert && !graph_.types().empty()) {
            if (graph_.add(graph_.types().begin()->first, world(cursor_))) edited();
        } else if (e.key == Key::home) { pan_ = {16,16}; zoom_ = 1; }
        else return e.ctrl && e.key == Key::c;
        return true;
    }
    cursor_ = p;
    if (e.kind == InputKind::wheel && drag_ == Drag::none) {
        const auto anchor = world(p);
        zoom_ = std::clamp(zoom_ * std::pow(1.15, e.wheel), 0.35, 3.);
        pan_ = {p.x - anchor.x * zoom_, p.y - anchor.y * zoom_};
        return true;
    }
    if (e.kind == InputKind::move) {
        if (drag_ == Drag::pan) pan_ = {startPan_.x + p.x-origin_.x, startPan_.y + p.y-origin_.y};
        return drag_ != Drag::none;
    }
    if (e.kind == InputKind::up) {
        const auto gesture = drag_;
        drag_ = Drag::none;
        bool changed = false;
        if (gesture == Drag::nodes) changed = graph_.translate(selected_, {(p.x-origin_.x)/zoom_, (p.y-origin_.y)/zoom_});
        else if (gesture == Drag::bend) changed = graph_.moveBend(selectedLink_, bend_, world(p));
        else if (gesture == Drag::link) {
            auto from = startPort_, to = hitSocket(p);
            if (auto* pin = graph_.socket(from); pin && pin->input) std::swap(from, to);
            changed = graph_.connect(from, to) != 0;
        }
        if (changed) edited();
        return gesture != Drag::none;
    }
    if (e.kind != InputKind::down && e.kind != InputKind::doubleClick) return false;
    origin_ = p;
    if (e.button == MouseButton::middle) { startPan_ = pan_; drag_ = Drag::pan; return true; }
    if (e.button != MouseButton::primary) return false;
    startPort_ = hitSocket(p);
    if (startPort_.node) { drag_ = Drag::link; return true; }
    const Id node = hitNode(p);
    selectedLink_ = 0;
    if (node) {
        if (e.kind == InputKind::doubleClick && onOpen) { onOpen(node); return true; }
        if (e.shift && selected_.erase(node)) return true;
        if (!e.shift && !selected_.count(node)) selected_.clear();
        selected_.insert(node);
        drag_ = Drag::nodes;
        return true;
    }
    if (!e.shift) selected_.clear();
    for (const auto& [id, link] : graph_.links()) {
        auto chain = points(link);
        for (size_t i = 1; i + 1 < chain.size(); ++i) if (distance(p, chain[i]) <= 7) {
            selectedLink_ = id; bend_ = i-1; drag_ = Drag::bend; return true;
        }
        for (size_t i = 1; i < chain.size(); ++i) if (segmentDistance(p, chain[i-1], chain[i]) < 6) {
            selectedLink_ = id;
            if (e.kind == InputKind::doubleClick && graph_.insertBend(id, i-1, world(p))) edited();
            return true;
        }
    }
    return true;
}

dock::Surface Editor::surface() {
    return {[this](dock::Canvas& c, int w, int h, const ui::Palette& p) { paint(c,w,h,p); }, {},
            [this](const dock::SurfaceInput& e) { return input(e); },
            [this](int x, int y) {
                const auto at = world({double(x),double(y)});
                auto menu = contextMenu ? contextMenu(at) : std::vector<dock::SurfaceAction>{};
                for (const auto& [name, type] : graph_.types()) {
                    menu.push_back({name, [this, name = name, at] {
                        if (auto id = graph_.add(name,at)) {
                            selected_ = {id};
                            if (onEdit) onEdit();
                        }
                    }});
                }
                return menu;
            }};
}
} // namespace xn::nodes
