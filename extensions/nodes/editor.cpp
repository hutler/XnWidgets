#include "xn/extensions/nodes.hpp"

namespace xn::nodes {
namespace {
constexpr int cardWidth = 160, header = 28, row = 19;
constexpr int navigationHeight = 32, backWidth = 96;
bool overBack(Point p) { return p.x >= 0 && p.x < backWidth && p.y >= 0 && p.y < navigationHeight; }
double distance(Point a, Point b) { return std::hypot(a.x - b.x, a.y - b.y); }
double segmentDistance(Point p, Point a, Point b) {
    const double dx = b.x - a.x, dy = b.y - a.y, squared = dx * dx + dy * dy;
    const double t = squared ? std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / squared, 0., 1.) : 0.;
    return distance(p, {a.x + t * dx, a.y + t * dy});
}
int pixel(double n) { return static_cast<int>(std::lround(n)); }
}

void Editor::leaveLevel() {
    auto& previous = path_.back();
    pan_ = previous.pan;
    zoom_ = previous.zoom;
    selected_ = std::move(previous.selection);
    selectedLink_ = previous.link;
    path_.pop_back();
    ++navigationRevision_;
    drag_ = Drag::none;
    cursor_ = {};
}

void Editor::pruneSelection(const Graph& graph) {
    for (auto it = selected_.begin(); it != selected_.end();) {
        if (!graph.nodes().count(*it)) it = selected_.erase(it);
        else ++it;
    }
    if (!graph.links().count(selectedLink_)) selectedLink_ = 0;
}

Graph& Editor::currentGraph() {
    // The application may replace the document or remove an ancestor while this panel is open.
    Graph* graph = &root_;
    for (size_t i = 0; i < path_.size(); ++i) {
        Graph* child = graph->subgraph(path_[i].owner);
        if (!child) {
            while (path_.size() > i) leaveLevel();
            pruneSelection(*graph);
            break;
        }
        graph = child;
    }
    return *graph;
}

bool Editor::openSubgraph(Id owner) {
    if (!currentGraph().subgraph(owner)) return false;
    path_.push_back({owner, pan_, zoom_, selected_, selectedLink_});
    ++navigationRevision_;
    pan_ = {16,16};
    zoom_ = 1;
    selected_.clear();
    selectedLink_ = 0;
    drag_ = Drag::none;
    cursor_ = {};
    return true;
}

bool Editor::goBack() {
    if (path_.empty()) return false;
    leaveLevel();
    pruneSelection(currentGraph());
    return true;
}

Point Editor::screen(Point p) const {
    return {pan_.x + p.x * zoom_, (path_.empty() ? 0 : navigationHeight) + pan_.y + p.y * zoom_};
}
Point Editor::world(Point p) const {
    return {(p.x - pan_.x) / zoom_, (p.y - (path_.empty() ? 0 : navigationHeight) - pan_.y) / zoom_};
}
Point Editor::position(const Node& n) const {
    if (drag_ == Drag::nodes && selected_.count(n.id))
        return {n.position.x + (cursor_.x - origin_.x) / zoom_, n.position.y + (cursor_.y - origin_.y) / zoom_};
    return n.position;
}
Point Editor::socketPosition(const Graph& graph, Port port) const {
    const auto& n = graph.nodes().at(port.node);
    auto p = position(n);
    const auto& pins = graph.types().at(n.type).sockets;
    for (size_t i = 0; i < pins.size(); ++i) if (pins[i].id == port.socket)
        return screen({p.x + (pins[i].input ? 0 : cardWidth), p.y + header + row * (i + 0.5)});
    return screen(p);
}
std::vector<Point> Editor::points(const Graph& graph, const Link& link) const {
    std::vector<Point> chain{socketPosition(graph, link.from)};
    for (size_t i = 0; i < link.bends.size(); ++i) {
        auto p = screen(link.bends[i]);
        if (drag_ == Drag::nodes && selected_.count(link.from.node) && selected_.count(link.to.node)) {
            p.x += cursor_.x-origin_.x;
            p.y += cursor_.y-origin_.y;
        }
        chain.push_back(drag_ == Drag::bend && link.id == selectedLink_ && i == bend_ ? cursor_ : p);
    }
    chain.push_back(socketPosition(graph, link.to));
    return chain;
}
Port Editor::hitSocket(const Graph& graph, Point p) const {
    for (auto it = graph.nodes().rbegin(); it != graph.nodes().rend(); ++it)
        for (const auto& pin : graph.types().at(it->second.type).sockets) {
            Port port{it->first, pin.id};
            if (distance(p, socketPosition(graph, port)) <= 7) return port;
        }
    return {};
}
Id Editor::hitNode(const Graph& graph, Point p) const {
    const auto w = world(p);
    for (auto it = graph.nodes().rbegin(); it != graph.nodes().rend(); ++it) {
        const auto& n = it->second;
        const auto top = position(n);
        const double height = header + row * static_cast<double>(graph.types().at(n.type).sockets.size()) + 5;
        if (w.x >= top.x && w.x <= top.x + cardWidth && w.y >= top.y && w.y <= top.y + height) return n.id;
    }
    return 0;
}

void Editor::paint(dock::Canvas& c, int width, int height, const ui::Palette& p) {
    const Graph& graph = currentGraph();
    c.fill(0, 0, width, height, p.background);
    for (const auto& [id, group] : graph.comments()) {
        double l = 1e20, t = 1e20, r = -1e20, b = -1e20;
        for (Id member : group.nodes) {
            const auto& n = graph.nodes().at(member);
            auto pos = position(n);
            l = std::min(l, pos.x); t = std::min(t, pos.y);
            r = std::max(r, pos.x + cardWidth);
            b = std::max(b, pos.y + header + row * graph.types().at(n.type).sockets.size() + 5.);
        }
        auto a = screen({l - 12, t - 30}), z = screen({r + 12, b + 12});
        c.fill(pixel(a.x), pixel(a.y), pixel(z.x-a.x), pixel(z.y-a.y), p.raised);
        c.text(pixel(a.x)+4, pixel(a.y), pixel(z.x-a.x)-8, pixel(27*zoom_), group.text, p.muted);
    }
    auto line = [&](Point a, Point b, ui::Color color) { c.line(pixel(a.x), pixel(a.y), pixel(b.x), pixel(b.y), color); };
    for (const auto& [id, link] : graph.links()) {
        const auto path = points(graph, link);
        const auto color = selectedLink_ == id ? p.accent : p.muted;
        for (size_t i = 1; i < path.size(); ++i) line(path[i-1], path[i], color);
        for (size_t i = 1; i + 1 < path.size(); ++i) c.fill(pixel(path[i].x)-3, pixel(path[i].y)-3, 7, 7, color);
    }
    if (drag_ == Drag::link && graph.socket(startPort_)) line(socketPosition(graph, startPort_), cursor_, p.accent);
    for (const auto& [id, n] : graph.nodes()) {
        const auto top = screen(position(n));
        const auto& pins = graph.types().at(n.type).sockets;
        const int x = pixel(top.x), y = pixel(top.y), w = pixel(cardWidth*zoom_), h = pixel((header + row*pins.size()+5)*zoom_);
        const bool selected = selected_.count(id) != 0;
        c.fill(x-1, y-1, w+2, h+2, selected ? p.accent : p.border);
        c.fill(x, y, w, h, p.surface);
        c.fill(x, y, w, pixel(header*zoom_), selected ? p.selection : p.raised);
        const bool nested = graph.subgraph(id) != nullptr;
        c.text(x+7, y, std::max(0,w-(nested ? 32 : 14)), pixel(header*zoom_), n.title, selected ? p.onSelection : p.text);
        if (nested) c.text(x+w-18,y,16,pixel(header*zoom_),L"›",selected ? p.onSelection : p.accent);
        for (const auto& pin : pins) {
            const auto at = socketPosition(graph, {id, pin.id});
            c.fill(pixel(at.x)-4, pixel(at.y)-4, 9, 9, p.accent);
            c.text(x+9, pixel(at.y)-pixel(row*zoom_/2), w-18, pixel(row*zoom_), pin.title, p.text);
        }
    }
    if (!path_.empty()) {
        std::wstring trail = rootLabel;
        const Graph* ancestor = &root_;
        for (const auto& level : path_) {
            trail += L"  ›  " + ancestor->nodes().at(level.owner).title;
            ancestor = ancestor->subgraph(level.owner);
        }
        c.fill(0,0,width,navigationHeight,p.surface);
        c.fill(2,2,backWidth-4,navigationHeight-4,drag_ == Drag::back ? p.selection : p.raised);
        c.text(9,0,backWidth-18,navigationHeight,L"‹  " + backLabel,drag_ == Drag::back ? p.onSelection : p.text);
        c.text(backWidth+6,0,std::max(0,width-backWidth-12),navigationHeight,trail,p.text);
        c.fill(0,navigationHeight-1,width,1,p.border);
    }
}

bool Editor::input(const dock::SurfaceInput& e) {
    using namespace dock;
    Graph& graph = currentGraph();
    const Point p{double(e.x), double(e.y)};
    const auto edited = [&] { if (onEdit) onEdit(); };
    if (e.kind == InputKind::cancel || (e.kind == InputKind::key && e.key == Key::escape)) {
        if (drag_ == Drag::pan) pan_ = startPan_;
        drag_ = Drag::none;
        return true;
    }
    if (e.kind == InputKind::key) {
        if (drag_ != Drag::none) return false;
        if (e.key == Key::backspace) return goBack();
        if (e.key == Key::enter && selected_.size() == 1) return openSubgraph(*selected_.begin());
        if (e.ctrl && (e.key == Key::c || e.key == Key::x)) clipboard() = graph.copy(selected_);
        if (e.key == Key::erase || (e.ctrl && e.key == Key::x)) {
            bool changed = graph.eraseLink(selectedLink_);
            for (Id id : selected_) changed |= graph.eraseNode(id);
            selected_.clear(); selectedLink_ = 0;
            if (changed) edited();
        } else if (e.ctrl && e.key == Key::v) {
            auto pasted = graph.paste(clipboard(), {24,24});
            if (!pasted.empty()) { selected_ = std::move(pasted); edited(); }
        } else if (e.ctrl && e.key == Key::g) {
            if (graph.comment(L"Group", selected_)) edited();
        } else if (e.key == Key::insert && !graph.types().empty()) {
            if (graph.add(graph.types().begin()->first, world(cursor_))) edited();
        } else if (e.key == Key::home) { pan_ = {16,16}; zoom_ = 1; }
        else return e.ctrl && e.key == Key::c;
        return true;
    }
    cursor_ = p;
    if (drag_ == Drag::none && !path_.empty() && p.y >= 0 && p.y < navigationHeight) {
        if (e.kind == InputKind::down && e.button == MouseButton::primary && overBack(p)) {
            drag_ = Drag::back;
            return true;
        }
        return false;
    }
    if (e.kind == InputKind::wheel && drag_ == Drag::none) {
        const auto anchor = world(p);
        zoom_ = std::clamp(zoom_ * std::pow(1.15, e.wheel), 0.35, 3.);
        const auto after = screen(anchor);
        pan_.x += p.x - after.x;
        pan_.y += p.y - after.y;
        return true;
    }
    if (e.kind == InputKind::move) {
        if (drag_ == Drag::pan) pan_ = {startPan_.x + p.x-origin_.x, startPan_.y + p.y-origin_.y};
        return drag_ != Drag::none;
    }
    if (e.kind == InputKind::up) {
        const auto gesture = drag_;
        drag_ = Drag::none;
        if (gesture == Drag::back) { if (overBack(p)) goBack(); return true; }
        bool changed = false;
        if (gesture == Drag::nodes) changed = graph.translate(selected_, {(p.x-origin_.x)/zoom_, (p.y-origin_.y)/zoom_});
        else if (gesture == Drag::bend) changed = graph.moveBend(selectedLink_, bend_, world(p));
        else if (gesture == Drag::link) {
            auto from = startPort_, to = hitSocket(graph, p);
            if (auto* pin = graph.socket(from); pin && pin->input) std::swap(from, to);
            changed = graph.connect(from, to) != 0;
        }
        if (changed) edited();
        return gesture != Drag::none;
    }
    if (e.kind != InputKind::down && e.kind != InputKind::doubleClick) return false;
    origin_ = p;
    if (e.button == MouseButton::middle) { startPan_ = pan_; drag_ = Drag::pan; return true; }
    if (e.button != MouseButton::primary) return false;
    startPort_ = hitSocket(graph, p);
    if (startPort_.node) { drag_ = Drag::link; return true; }
    const Id node = hitNode(graph, p);
    selectedLink_ = 0;
    if (node) {
        if (e.kind == InputKind::doubleClick) {
            if (openSubgraph(node)) return true;
            if (onOpen) { onOpen(node); return true; }
        }
        if (e.shift && selected_.erase(node)) return true;
        if (!e.shift && !selected_.count(node)) selected_.clear();
        selected_.insert(node);
        drag_ = Drag::nodes;
        return true;
    }
    if (!e.shift) selected_.clear();
    for (const auto& [id, link] : graph.links()) {
        auto chain = points(graph, link);
        for (size_t i = 1; i + 1 < chain.size(); ++i) if (distance(p, chain[i]) <= 7) {
            selectedLink_ = id; bend_ = i-1; drag_ = Drag::bend; return true;
        }
        for (size_t i = 1; i < chain.size(); ++i) if (segmentDistance(p, chain[i-1], chain[i]) < 6) {
            selectedLink_ = id;
            if (e.kind == InputKind::doubleClick && graph.insertBend(id, i-1, world(p))) edited();
            return true;
        }
    }
    return true;
}

dock::Surface Editor::surface() {
    return {[this](dock::Canvas& c, int w, int h, const ui::Palette& p) { paint(c,w,h,p); }, {},
            [this](const dock::SurfaceInput& e) { return input(e); },
            [this](int x, int y) {
                currentGraph();
                if (!path_.empty() && y < navigationHeight) return std::vector<dock::SurfaceAction>{};
                const auto revision = navigationRevision_;
                const auto at = world({double(x),double(y)});
                auto menu = contextMenu ? contextMenu(at) : std::vector<dock::SurfaceAction>{};
                const auto& levelGraph = currentGraph();
                if (revision != navigationRevision_) return std::vector<dock::SurfaceAction>{};
                for (const auto& [name, type] : levelGraph.types()) {
                    menu.push_back({name, [this, name = name, at, revision] {
                        auto& graph = currentGraph();
                        if (revision != navigationRevision_) return;
                        if (auto id = graph.add(name,at)) {
                            selected_ = {id};
                            if (onEdit) onEdit();
                        }
                    }});
                }
                return menu;
            }};
}
} // namespace xn::nodes
