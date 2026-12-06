#include "xn/keyed_tree.hpp"
#include <stdexcept>

namespace {
using namespace xn;
void require(bool ok,const char* why) { if (!ok) throw std::runtime_error(why); }
}
int main() {
    using I=dock::InputKind;
    ui::KeyedTree tree;
    const std::string a="d354d1fa-409e-4362-a2ee-000000000001", b="d354d1fa-409e-4362-a2ee-000000000002";
    std::vector<ui::KeyedTreeItem> rows{{"world","",L"World"},{a,"world",L"Brush"},{b,"world",L"Brush"},{"target","",L"Target"}};
    require(tree.setItems(rows),"initial rows");
    auto panel=tree.surface();
    int approvals=0,moves=0;
    bool accept=false;
    const ui::KeyedTree::Keys both{a,b};
    tree.allowDrop=[&](const auto& keys,const auto& target) {
        require(keys==both && target=="target","selected GUIDs and target reach application"); ++approvals;return accept;
    };
    tree.onDrop=[&](const auto&,const auto&){
        ++moves;
        require(tree.setItems({rows[0],rows[3],{a,"target",L"Brush"},{b,"target",L"Brush"}}),"apply approved snapshot");
    };
    auto input=[&](I kind,int row,bool ctrl=false,bool shift=false) {
        dock::SurfaceInput e{kind,60,23*row+8,300,230,dock::MouseButton::primary};
        e.ctrl=ctrl;e.shift=shift;panel.onInput(e);
    };
    auto click=[&](int row,bool ctrl,bool shift){input(I::down,row,ctrl,shift);input(I::up,row,ctrl,shift);};
    click(1,false,false); click(2,true,false);
    require(tree.selected()==both,"Ctrl-click selects both equal-labelled nodes");
    click(1,false,false); click(2,false,true);
    require(tree.selected()==both,"Shift-click selects a visible range");
    auto drag=[&]{input(I::down,1);input(I::move,3);};
    drag(); dock::SurfaceInput escape{I::key}; escape.key=dock::Key::escape; panel.onInput(escape);input(I::up,3);
    require(!approvals && !moves && tree.selected()==both,"Escape cancels before approval");
    drag();input(I::up,3); require(approvals==1 && !moves,"rejected drop never commits");
    accept=true;drag();
    require(tree.setLabel("world",L"Renamed while dragging") && !tree.setLabel("missing",L"Unused") &&
            tree.selected()==both,"editing an unrelated label preserves the active drag");
    input(I::up,3);
    require(approvals==2 && moves==1 && tree.selected()==both,"approved drop commits once and retains stable selection");
    require(!tree.setItems({{"a","b",L"Invalid"}}) && !tree.select({"unknown"}) && tree.selected()==both,"invalid changes are atomic");
}
