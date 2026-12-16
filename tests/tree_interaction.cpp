#include "desktop_collection.hpp"
#include <chrono>
#include <iostream>
#include <stdexcept>

namespace {
using namespace xn::ui;
using namespace xn::ui::detail;
using Keys=std::vector<Id>;
TreeNode node(int parent,int id) { return {parent,std::to_wstring(id),{},{},id}; }
void check(bool ok,const char* message) { if (!ok) throw std::runtime_error(message); }

void gestures() {
    // Child 50 occurs after its uncle in the snapshot but before it on screen.
    std::vector<TreeNode> rows{node(-1,10),node(0,20),node(0,30),node(0,40),node(1,50),node(3,60)};
    DesktopCollection tree;
    int changes=0,allowed=0,drops=0;
    bool accept=false,replace=false;
    std::wstring label=L"20";
    TreeOptions options;
    options.multiple=true;
    options.canRename=[](Id id){return id!=10;};
    options.rename=[&](Id id,const std::wstring& value)->std::wstring {
        if (value.empty() || id!=20) return L"Required";
        label=value;
        return {};
    };
    options.allowDrop=[&](const Keys& ids,Id target) {
        ++allowed;
        check(ids==Keys({20,30}) && target==40,"stable keys at validation");
        if (replace) check(tree.setNodes(rows),"refresh during validation");
        return accept;
    };
    options.onDrop=[&](TreeView& view,const Keys& ids,Id parent) {
        check(ids==Keys({20,30}) && parent==40,"one transaction");
        ++drops;
        check(view.setNodes({node(-1,10),node(0,40),node(1,20),node(2,50),node(1,30),node(1,60)}),"accepted snapshot");
    };
    check(tree.initialize(treeView(1,rows,1,options)),"tree init");
    tree.resize(350,220,1);
    tree.changed=[&]{++changes;};
    check(tree.restore({{10,20},10,0}),"expanded");
    auto y=[](int n){return n*22+11;};
    auto click=[&](int n,bool ctrl=false,bool shift=false){
        tree.press(90,y(n),false,ctrl,shift); tree.release(90,y(n));
    };
    auto drag=[&](int from,int to,bool cancel=false) {
        tree.press(90,y(from)); tree.move(y(to),90);
        if (cancel) check(tree.cancelPress(),"active drag");
        tree.release(90,y(to));
    };
    click(3,false,true);
    check(tree.selectedIds()==Keys({20,30,50}),"visible Shift range includes nested child");
    click(2,true);
    check(tree.selectedIds()==Keys({20,30}) && changes==2,"Ctrl toggles");
    check(!tree.selectIds({10,999}) && !tree.selectIds({20,20}) && tree.selectedIds()==Keys({20,30}),"invalid selection");
    drag(1,4,true); drag(1,2); drag(3,1);
    check(!allowed && !drops,"Esc, descendant and self rejected");
    drag(1,4);
    check(allowed==1 && !drops && changes==2 && tree.selectedIds()==Keys({20,30}) &&
          tree.viewport()->expandedIds==Keys({10,20}) && tree.viewport()->firstVisibleId==10,"veto preserves viewport and group");
    accept=replace=true;
    drag(3,4);
    check(allowed==2 && !drops,"replaced snapshot invalidates drop");
    replace=false;
    drag(3,4);
    check(drops==1 && changes==2 && tree.selectedIds()==Keys({20,30}) && tree.selectedId()==30 &&
          tree.viewport()->expandedIds==Keys({10,40,20}),"target revealed, selection retained");
    click(2);
    check(tree.selectedIds()==Keys{20} && changes==3,"click narrows after release");
    tree.key(TileKey::down,true);
    check(tree.selectedIds()==Keys({20,50}),"Shift navigation");
    check(tree.selectIds({30,20}) && tree.selectedId()==20 && changes==4,"silent select");
    check(!tree.editCell(10,-1) && tree.editCell(20,-1),"edit permission");
    check(!tree.submitCell(L"",0) && tree.editor.id==20 && tree.editor.error==L"Required" && label==L"20",
          "rejected rename remains editable");
    check(tree.submitCell(L"Oak",0) && !tree.editor.id && label==L"Oak" && tree.editCell(20,-1) &&
          tree.editor.value==L"Oak","accepted label");
    check(tree.setNodes({node(-1,10),node(0,40),node(1,30)}) && !tree.editor.id &&
          tree.selectedIds()==Keys{30} && tree.selectedId()==30,"surviving key beats ancestor");
    DesktopCollection invalid;
    check(!invalid.initialize(treeView(1,{node(-1,0)},0,options)),"keys required");
}
void measure() {
    using Clock=std::chrono::steady_clock;
    DesktopCollection tree;
    std::vector<TreeNode> data;
    constexpr int count=100000;
    data.reserve(count);
    for (int i=0;i<count;++i) data.push_back(node(i%1000==0 ? -1 : i-i%1000,i+1));
    TreeOptions options;
    options.multiple=true;
    auto widget=treeView(1,std::move(data),-1,options);
    auto start=Clock::now();
    check(tree.initialize(widget),"large tree");
    auto built=Clock::now();
    tree.resize(350,440,1);
    check(tree.selectIds({99998,99999}) && tree.viewport()->expandedIds==Keys{99001},"open one branch");
    auto opened=Clock::now();
    check(tree.setNodes(*widget.nodes) && tree.selectedIds()==Keys({99998,99999}),"large refresh");
    auto refreshed=Clock::now();
    int painted=0;
    TilePainter p;
    p.fill=[](auto,auto){};
    p.text=[&](auto,const auto&,auto){++painted;};
    tree.paint(p,lightPalette,true);
    check(painted==20,"paint only visible rows");
    auto ms=[](auto delta){return std::chrono::duration<double,std::milli>(delta).count();};
    std::cout<<count<<" rows, build "<<ms(built-start)<<" ms, reveal and inspect "<<ms(opened-built)
             <<" ms, refresh "<<ms(refreshed-opened)<<" ms, painted "<<painted<<" labels\n";
}
}
int main() try { gestures(); measure(); }
catch (const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
