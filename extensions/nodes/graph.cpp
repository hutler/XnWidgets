#include "xn/extensions/nodes.hpp"
#include <algorithm>
#include <limits>

namespace xn::nodes {
namespace {
bool valid(Point p) { return std::abs(p.x) <= 1000000 && std::abs(p.y) <= 1000000; }
}

bool Graph::registerType(NodeType type) {
    if (type.name.empty() || types_.count(type.name)) return false;
    std::set<Id> ids;
    for (const auto& pin : type.sockets)
        if (pin.id <= 0 || pin.type.empty() || !ids.insert(pin.id).second) return false;
    const auto name = type.name;
    types_.emplace(name, std::move(type));
    return true;
}

Id Graph::add(std::wstring type, Point at, std::wstring title) {
    if (!types_.count(type) || !valid(at) || next_ == std::numeric_limits<Id>::max()) return 0;
    if (title.empty()) title = type;
    const Id id = next_++;
    nodes_.emplace(id, Node{id, std::move(type), std::move(title), at});
    return id;
}

const Socket* Graph::socket(Port port) const {
    const auto n = nodes_.find(port.node);
    if (n != nodes_.end()) {
        for (const auto& socket : types_.at(n->second.type).sockets) if (socket.id == port.socket) return &socket;
    }
    return nullptr;
}

Id Graph::connect(Port from, Port to) {
    const auto *out = socket(from), *in = socket(to);
    if (!out || !in || out->input || !in->input || out->type != in->type || from.node == to.node ||
        next_ == std::numeric_limits<Id>::max()) return 0;
    for (const auto& item : links_)
        if (item.second.to.node == to.node && item.second.to.socket == to.socket) return 0;
    const Id id = next_++;
    links_.emplace(id, Link{id, from, to, {}});
    return id;
}

Id Graph::comment(std::wstring text, std::set<Id> members) {
    if (text.empty() || members.empty() || next_ == std::numeric_limits<Id>::max()) return 0;
    for (Id id : members) if (!nodes_.count(id)) return 0;
    const Id id = next_++;
    comments_.emplace(id, Comment{id, std::move(text), std::move(members)});
    return id;
}

bool Graph::eraseNode(Id id) {
    if (!nodes_.erase(id)) return false;
    for (auto it = links_.begin(); it != links_.end();) {
        if (it->second.from.node == id || it->second.to.node == id) it = links_.erase(it);
        else ++it;
    }
    for (auto it = comments_.begin(); it != comments_.end();) {
        it->second.nodes.erase(id);
        if (it->second.nodes.empty()) it = comments_.erase(it);
        else ++it;
    }
    return true;
}
bool Graph::eraseLink(Id id) { return links_.erase(id) != 0; }
bool Graph::move(Id id, Point at) {
    auto n = nodes_.find(id);
    if (n == nodes_.end() || !valid(at)) return false;
    n->second.position = at;
    return true;
}
bool Graph::translate(const std::set<Id>& selection, Point delta) {
    if (selection.empty() || (delta.x == 0 && delta.y == 0)) return false;
    for (Id id : selection) {
        const auto n = nodes_.find(id);
        if (n == nodes_.end() || !valid({n->second.position.x + delta.x, n->second.position.y + delta.y})) return false;
    }
    for (Id id : selection) {
        auto& p = nodes_.at(id).position;
        p.x += delta.x;
        p.y += delta.y;
    }
    // Reroute points on internal links travel with the selected group.
    for (auto& [id, l] : links_) if (selection.count(l.from.node) && selection.count(l.to.node))
        for (auto& p : l.bends) { p.x = std::clamp(p.x+delta.x,-1e6,1e6); p.y = std::clamp(p.y+delta.y,-1e6,1e6); }
    return true;
}
bool Graph::insertBend(Id id, std::size_t segment, Point at) {
    auto link = links_.find(id);
    if (link == links_.end() || segment > link->second.bends.size() || !valid(at)) return false;
    link->second.bends.insert(link->second.bends.begin() + segment, at);
    return true;
}
bool Graph::moveBend(Id id, std::size_t index, Point at) {
    auto link = links_.find(id);
    if (link == links_.end() || index >= link->second.bends.size() || !valid(at)) return false;
    link->second.bends[index] = at;
    return true;
}

Fragment Graph::copy(const std::set<Id>& selection) const {
    Fragment result;
    for (const auto& item : nodes_) if (selection.count(item.first)) result.nodes.push_back(item.second);
    for (const auto& [id, l] : links_)
        if (selection.count(l.from.node) && selection.count(l.to.node)) result.links.push_back(l);
    for (const auto& [id, c] : comments_)
        if (std::includes(selection.begin(), selection.end(), c.nodes.begin(), c.nodes.end())) result.comments.push_back(c);
    return result;
}

std::set<Id> Graph::paste(const Fragment& fragment, Point offset) {
    if (fragment.nodes.empty()) return {};
    Graph staged;
    staged.types_ = types_;
    staged.next_ = next_;
    std::map<Id, Id> remap;
    std::set<Id> created;
    auto shifted = [offset](Point p) { return Point{p.x + offset.x, p.y + offset.y}; };
    for (const auto& n : fragment.nodes) {
        const Id id = staged.add(n.type, shifted(n.position), n.title);
        if (!id || !remap.emplace(n.id, id).second) return {};
        created.insert(id);
    }
    for (const auto& l : fragment.links) {
        if (!remap.count(l.from.node) || !remap.count(l.to.node)) return {};
        const Id id = staged.connect({remap.at(l.from.node), l.from.socket}, {remap.at(l.to.node), l.to.socket});
        if (!id) return {};
        for (Point p : l.bends) {
            if (!valid(shifted(p))) return {};
            staged.links_.at(id).bends.push_back(shifted(p));
        }
    }
    for (const auto& comment : fragment.comments) {
        std::set<Id> members;
        for (Id old : comment.nodes) {
            if (!remap.count(old)) return {};
            members.insert(remap.at(old));
        }
        if (!staged.comment(comment.text, std::move(members))) return {};
    }
    nodes_.merge(staged.nodes_);
    links_.merge(staged.links_);
    comments_.merge(staged.comments_);
    next_ = staged.next_;
    return created;
}

GraphData Graph::snapshot() const {
    GraphData result;
    for (const auto& entry : types_) result.types.push_back(entry.second);
    for (const auto& entry : nodes_) result.content.nodes.push_back(entry.second);
    for (const auto& entry : links_) result.content.links.push_back(entry.second);
    for (const auto& entry : comments_) result.content.comments.push_back(entry.second);
    return result;
}

bool Graph::restore(const GraphData& data) {
    Graph candidate;
    std::set<Id> ids;
    auto reserve = [&](Id id) {
        if (id <= 0 || id == std::numeric_limits<Id>::max() || !ids.insert(id).second) return false;
        candidate.next_ = id;
        return true;
    };
    for (const auto& type : data.types) if (!candidate.registerType(type)) return false;
    for (const auto& n : data.content.nodes)
        if (!reserve(n.id) || !candidate.add(n.type,n.position,n.title)) return false;
    for (const auto& link : data.content.links) {
        if (!reserve(link.id) || !candidate.connect(link.from,link.to)) return false;
        for (auto p : link.bends) if (!valid(p)) return false;
        candidate.links_.at(link.id).bends = link.bends;
    }
    for (const auto& c : data.content.comments)
        if (!reserve(c.id) || !candidate.comment(c.text,c.nodes)) return false;
    candidate.next_ = ids.empty() ? 1 : *ids.rbegin()+1;
    *this = std::move(candidate);
    return true;
}
} // namespace xn::nodes
