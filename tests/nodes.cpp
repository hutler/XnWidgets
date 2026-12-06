#include "xn/extensions/nodes.hpp"
#include "../examples/edit_history.hpp"
#include <iostream>
#include <stdexcept>

namespace {
using namespace xn;
void require(bool ok, const char* message) { if (!ok) throw std::runtime_error(message); }
void check() {
    nodes::Graph g;
    require(g.registerType({L"Source", {{1,L"out",L"number",false}}}) &&
            g.registerType({L"Target", {{1,L"in",L"number",true},{2,L"flag",L"bool",true}}}), "register node types");
    const auto a = g.add(L"Source",{0,0}), b = g.add(L"Target",{250,0});
    require(!g.connect({a,1},{b,2}) && !g.connect({b,1},{a,1}), "reject mismatched type and direction");
    nodes::Editor editor(g);
    History history;
    demo::ModelHistory graphHistory(g,history);
    int repaints = 0;
    auto panel = demo::withHistory(editor.surface(),history,[&]{ ++repaints; });
    int edits = 0;
    editor.onEdit = [&] { ++edits; graphHistory.record(); };
    auto event = [&](dock::InputKind kind, int x, int y, bool shift = false) {
        dock::SurfaceInput e{kind,x,y,700,400,dock::MouseButton::primary};
        e.shift = shift;
        panel.onInput(e);
    };
    auto key = [&](dock::Key k, bool ctrl = false) {
        dock::SurfaceInput e{dock::InputKind::key};
        e.key = k; e.ctrl = ctrl;
        panel.onInput(e);
    };
    using I = dock::InputKind;
    event(I::down,176,54); event(I::up,266,54);
    require(g.links().size() == 1 && edits == 1 && !g.connect({a,1},{b,1}), "drag a typed wire");
    event(I::doubleClick,220,54); event(I::up,220,54);
    event(I::down,220,54); event(I::move,210,90); event(I::up,210,90);
    require(g.links().begin()->second.bends.front().y == 74, "insert and drag a reroute");
    event(I::down,40,25); event(I::move,55,50); event(I::cancel,0,0);
    require(g.nodes().at(a).position.x == 0, "cancel node movement");
    event(I::down,40,25); event(I::move,42,26); event(I::move,50,31); event(I::up,60,35);
    require(g.nodes().at(a).position.x == 20 && g.nodes().at(a).position.y == 10, "commit node movement");
    key(dock::Key::z,true);
    require(g.nodes().at(a).position.x == 0 && g.links().begin()->second.bends.front().y == 74,
            "one undo restores the entire drag and preserves the previous edit");
    key(dock::Key::y,true);
    require(g.nodes().at(a).position.x == 20 && repaints == 2, "redo restores position and repaints other panels");
    event(I::down,300,25,true); event(I::up,300,25);
    key(dock::Key::g,true); key(dock::Key::c,true); key(dock::Key::v,true);
    require(g.nodes().size() == 4 && g.links().size() == 2 && g.comments().size() == 2 && editor.selection().size() == 2,
            "duplicate selected subgraph including internal wires, reroutes and comments");
    auto invalid = editor.clipboard();
    invalid.nodes.back().type = L"missing";
    require(g.paste(invalid,{}).empty() && g.nodes().size() == 4, "failed paste is atomic");
    key(dock::Key::erase);
    require(g.nodes().size() == 2 && g.links().size() == 1 && g.comments().size() == 1, "deletion cleans incident links and groups");
    panel.contextMenu(150,180).front().invoke();
    require(g.nodes().size() == 3, "registered types exposed as creation commands");
}

void checkNestedGraphs() {
    using I = dock::InputKind;
    nodes::Graph root;
    root.registerType({L"Group", {}, true});
    root.registerType({L"Value", {{1,L"in",L"N",true},{2,L"out",L"N",false}}});
    const auto owner = root.add(L"Group", {0,0});
    auto& child = *root.subgraph(owner);
    const auto inner = child.add(L"Group", {0,0});
    auto& leaf = *child.subgraph(inner);
    const auto a = leaf.add(L"Value", {0,0}), b = leaf.add(L"Value", {200,0});
    const auto link = leaf.connect({a,2},{b,1});
    require(link && leaf.insertBend(link,0,{180,90}) && leaf.comment(L"pair",{a,b}), "build a nested document");

    nodes::Editor editor(root);
    auto panel = editor.surface();
    auto mouse = [&](I kind, int x, int y, dock::MouseButton button = dock::MouseButton::primary) {
        return panel.onInput({kind,x,y,700,400,button});
    };
    auto key = [&](dock::Key k) {
        dock::SurfaceInput e{I::key};
        e.key = k;
        return panel.onInput(e);
    };
    int edits = 0, opens = 0;
    editor.onEdit = [&] { ++edits; };
    editor.onOpen = [&](nodes::Id id) {
        require(id == a && &editor.currentGraph() == &leaf, "ordinary node callback uses its local graph");
        ++opens;
    };
    // Move the root view so the original card position can no longer hit it.
    mouse(I::down,10,10,dock::MouseButton::middle); mouse(I::move,210,110); mouse(I::up,210,110);
    dock::SurfaceInput wheel{I::wheel,216,116};
    wheel.wheel = 2;
    panel.onInput(wheel);
    mouse(I::down,235,126); mouse(I::up,235,126);
    require(mouse(I::doubleClick,235,126) && &editor.currentGraph() == &child && editor.selection().empty(),
            "open by double-click and clear the child selection");
    mouse(I::down,30,58); mouse(I::up,30,58);
    require(key(dock::Key::enter) && &editor.currentGraph() == &leaf && edits == 0, "Enter opens the second level");
    mouse(I::doubleClick,30,58); mouse(I::up,30,58);
    require(opens == 1, "double-click still opens ordinary node details");
    auto addValue = panel.contextMenu(150,185).back();
    addValue.invoke();
    require(edits == 1 && leaf.nodes().size() == 3 && root.nodes().size() == 1, "edit only the active graph");
    mouse(I::down,20,16); mouse(I::cancel,20,16); mouse(I::up,20,16);
    require(&editor.currentGraph() == &leaf, "cancel the back gesture");
    require(key(dock::Key::backspace) && &editor.currentGraph() == &child && editor.selection().count(inner),
            "Backspace restores the immediate parent");
    addValue.invoke();
    require(edits == 1 && child.nodes().size() == 1, "dismissed menu cannot edit the wrong level");
    mouse(I::down,20,16); mouse(I::up,20,16);
    require(&editor.currentGraph() == &root && editor.selection().count(owner) && !editor.goBack(),
            "Back button restores the root and its selection");
    require(mouse(I::doubleClick,416,128) && &editor.currentGraph() == &child, "parent zoom and pan restored");
    require(editor.goBack(), "return before copying");

    const auto fragment = root.copy({owner});
    const auto copy = root.paste(fragment,{250,0});
    require(copy.size() == 1 && !copy.count(owner), "paste assigns a new owner");
    auto& copiedLeaf = *root.subgraph(*copy.begin())->subgraph(inner);
    require(copiedLeaf.nodes().size() == 3 && copiedLeaf.links().at(link).bends[0].x == 180 &&
            copiedLeaf.comments().size() == 1, "duplicate all nested data");
    copiedLeaf.eraseNode(a);
    require(leaf.nodes().count(a) && leaf.links().count(link), "copies edit independently");
    auto broken = fragment;
    broken.subgraphs.front().graph.content.subgraphs.clear();
    require(root.paste(broken,{}).empty() && root.nodes().size() == 2, "reject incomplete nested paste atomically");
    auto badSnapshot = root.snapshot();
    badSnapshot.content.subgraphs.back().owner = owner;
    require(!root.restore(badSnapshot) && root.subgraph(*copy.begin()), "reject duplicate child owners atomically");
    nodes::Graph restored;
    require(restored.restore(root.snapshot()) && restored.subgraph(owner)->subgraph(inner)->links().count(link),
            "restore nested IDs and links");
    require(editor.openSubgraph(owner) && editor.openSubgraph(inner), "open two levels programmatically");
    root.eraseNode(owner);
    require(&editor.currentGraph() == &root && editor.selection().empty() && !editor.goBack(),
            "removing an open ancestor returns to the nearest surviving graph");
}
}
int main() {
    try { check(); checkNestedGraphs(); } catch (const std::exception& e) { std::cerr << e.what(); return 1; }
}
