#pragma once

#include "xn/surface.hpp"
#include <map>
#include <memory>
#include <set>
#include <vector>
#include <string>

namespace xn::nodes {

using Id = int;
struct Point { double x = 0, y = 0; };
struct Socket { Id id; std::wstring title, type; bool input; };
struct NodeType {
    std::wstring name;
    std::vector<Socket> sockets;
    bool ownsSubgraph = false; // Each instance starts with its own graph and the current type catalog.
};
struct Node { Id id; std::wstring type, title; Point position; };
struct Port { Id node = 0, socket = 0; };
struct Link { Id id; Port from, to; std::vector<Point> bends; };
struct Comment { Id id; std::wstring text; std::set<Id> nodes; };

// A value snapshot can be passed between editors that register the same types.
struct SubgraphData;
struct Fragment {
    std::vector<Node> nodes;
    std::vector<Link> links;
    std::vector<Comment> comments;
    std::vector<SubgraphData> subgraphs;
};
struct GraphData { std::vector<NodeType> types; Fragment content; };
struct SubgraphData { Id owner; GraphData graph; }; // IDs are local to each graph.

class Graph {
public:
    Graph() = default;
    Graph(const Graph&);
    Graph& operator=(const Graph&);
    Graph(Graph&&) noexcept = default;
    Graph& operator=(Graph&&) noexcept = default;
    bool registerType(NodeType type);
    Id add(std::wstring type, Point at, std::wstring title = {});
    Graph* subgraph(Id owner);
    const Graph* subgraph(Id owner) const;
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
    std::map<Id, std::unique_ptr<Graph>> children_;
};

class Editor {
public:
    explicit Editor(Graph& graph) : root_(graph) {}
    // Supply the same clipboard to multiple editors to copy across graphs.
    Editor(Graph& graph, Fragment& sharedClipboard) : root_(graph), sharedClipboard_(&sharedClipboard) {}
    // Keep the editor and its graph alive while the returned panel is in use.
    dock::Surface surface();
    const auto& selection() const { return selected_; }
    std::function<void()> onEdit;
    std::function<void(Id)> onOpen; // Double-click on an ordinary node in currentGraph().
    Graph& currentGraph();
    bool openSubgraph(Id owner);
    bool goBack();
    std::wstring rootLabel = L"Graph", backLabel = L"Back";
    std::function<std::vector<dock::SurfaceAction>(Point)> contextMenu; // Extra application commands.
    Fragment& clipboard() { return sharedClipboard_ ? *sharedClipboard_ : localClipboard_; }
private:
    Graph& root_;
    Fragment localClipboard_;
    Fragment* sharedClipboard_ = nullptr;
    enum class Drag { none, nodes, link, bend, pan, back };
    Drag drag_ = Drag::none;
    std::set<Id> selected_;
    Id selectedLink_ = 0;
    Port startPort_;
    std::size_t bend_ = 0;
    Point origin_, cursor_, pan_{16, 16}, startPan_;
    double zoom_ = 1;
    struct Level {
        Id owner;
        Point pan;
        double zoom;
        std::set<Id> selection;
        Id link;
    };
    std::vector<Level> path_;
    std::size_t navigationRevision_ = 0;
    void leaveLevel();
    void pruneSelection(const Graph& graph);
    Point screen(Point world) const;
    Point world(Point screen) const;
    Point position(const Node& n) const;
    Point socketPosition(const Graph& graph, Port port) const;
    std::vector<Point> points(const Graph& graph, const Link& link) const;
    Port hitSocket(const Graph& graph, Point p) const;
    Id hitNode(const Graph& graph, Point p) const;
    void paint(dock::Canvas& c, int width, int height, const ui::Palette& palette);
    bool input(const dock::SurfaceInput& e);
};
} // namespace xn::nodes
