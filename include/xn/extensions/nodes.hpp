#pragma once

#include "xn/surface.hpp"
#include <map>
#include <set>
#include <vector>
#include <string>

namespace xn::nodes {

using Id = int;
struct Point { double x = 0, y = 0; };
struct Socket { Id id; std::wstring title, type; bool input; };
struct NodeType { std::wstring name; std::vector<Socket> sockets; };
struct Node { Id id; std::wstring type, title; Point position; };
struct Port { Id node = 0, socket = 0; };
struct Link { Id id; Port from, to; std::vector<Point> bends; };
struct Comment { Id id; std::wstring text; std::set<Id> nodes; };

// A value snapshot can be passed between editors that register the same types.
struct Fragment { std::vector<Node> nodes; std::vector<Link> links; std::vector<Comment> comments; };
struct GraphData { std::vector<NodeType> types; Fragment content; };

class Graph {
public:
    bool registerType(NodeType type);
    Id add(std::wstring type, Point at, std::wstring title = {});
    Id connect(Port from, Port to);
    Id comment(std::wstring text, std::set<Id> members);
    bool eraseNode(Id id);
    bool eraseLink(Id id);
    bool move(Id id, Point at);
    bool translate(const std::set<Id>& selection, Point delta);
    bool insertBend(Id link, std::size_t segment, Point at);
    bool moveBend(Id link, std::size_t index, Point at);
    Fragment copy(const std::set<Id>& selection) const;
    std::set<Id> paste(const Fragment& fragment, Point offset);
    GraphData snapshot() const;
    // Replace atomically, retaining IDs used by the application's document.
    bool restore(const GraphData& data);
    const Socket* socket(Port port) const;
    const auto& types() const { return types_; }
    const auto& nodes() const { return nodes_; }
    const auto& links() const { return links_; }
    const auto& comments() const { return comments_; }
private:
    Id next_ = 1;
    std::map<std::wstring, NodeType> types_;
    std::map<Id, Node> nodes_;
    std::map<Id, Link> links_;
    std::map<Id, Comment> comments_;
};

class Editor {
public:
    explicit Editor(Graph& graph) : graph_(graph) {}
    // Supply the same clipboard to multiple editors to copy across graphs.
    Editor(Graph& graph, Fragment& sharedClipboard) : graph_(graph), sharedClipboard_(&sharedClipboard) {}
    // Keep the editor and its graph alive while the returned panel is in use.
    dock::Surface surface();
    const auto& selection() const { return selected_; }
    std::function<void()> onEdit;
    std::function<void(Id)> onOpen; // Double-click a node to open its inspector or a nested graph.
    std::function<std::vector<dock::SurfaceAction>(Point)> contextMenu; // Extra application commands.
    Fragment& clipboard() { return sharedClipboard_ ? *sharedClipboard_ : localClipboard_; }
private:
    Graph& graph_;
    Fragment localClipboard_;
    Fragment* sharedClipboard_ = nullptr;
    enum class Drag { none, nodes, link, bend, pan };
    Drag drag_ = Drag::none;
    std::set<Id> selected_;
    Id selectedLink_ = 0;
    Port startPort_;
    std::size_t bend_ = 0;
    Point origin_, cursor_, pan_{16, 16}, startPan_;
    double zoom_ = 1;
    Point screen(Point world) const;
    Point world(Point screen) const;
    Point position(const Node& n) const;
    Point socketPosition(Port port) const;
    std::vector<Point> points(const Link& link) const;
    Port hitSocket(Point p) const;
    Id hitNode(Point p) const;
    void paint(dock::Canvas& c, int width, int height, const ui::Palette& palette) const;
    bool input(const dock::SurfaceInput& e);
};
} // namespace xn::nodes
