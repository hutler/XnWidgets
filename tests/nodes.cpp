#include "xn/extensions/nodes.hpp"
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
    auto panel = editor.surface();
    int edits = 0;
    editor.onEdit = [&] { ++edits; };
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
    event(I::down,40,25); event(I::up,60,35);
    require(g.nodes().at(a).position.x == 20 && g.nodes().at(a).position.y == 10, "commit node movement");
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
}
int main() {
    try { check(); } catch (const std::exception& e) { std::cerr << e.what(); return 1; }
}
