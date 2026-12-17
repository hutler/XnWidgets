#include "xn/extensions/testing.hpp"
#include <cstdio>

#define CHECK(x) do { if (!(x)) {std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);return false;} } while (false)

namespace {
using namespace xn;
using dock::Key;
using K=dock::KeyboardKind;
using Keys=std::vector<ui::Id>;
constexpr ui::Id tree=7;

std::vector<ui::TreeNode> nodes(bool moved=false) {
    std::vector<ui::TreeNode> result;
    auto add=[&](int parent,int id) {
        result.push_back({parent,std::to_wstring(id),{},{},id});
    };
    add(-1,60);
    if (moved) add(0,90);
    add(moved?1:0,80);
    add(moved?2:1,40);
    add(moved?1:0,12);
    if (!moved) add(0,90);
    for (int i=100;i<140;++i) add(-1,i);
    result.back().text.assign(110,L'x');
    return result;
}

bool gestures() {
    int changes=0,actions=0,renames=0,checks=0,drops=0;
    bool allow=false,refresh=false,published=false;
    Keys delivered;
    ui::Id target=0;
    ui::Form form;
    testing::Session* mounted=nullptr;
    ui::TreeOptions options;
    options.multiple=true;
    options.canRename=[](int id){return id!=60;};
    options.rename=[&](int id,const std::wstring& name) -> std::wstring {
        ++renames;
        if (id!=80 || name.empty()) return L"Required";
        return {};
    };
    options.allowDrop=[&](const Keys& ids,int destination) {
        ++checks;
        if (refresh) mounted->view().setTreeNodes(tree,nodes());
        return allow && ids==Keys{80,12} && destination==90;
    };
    options.onDrop=[&](ui::TreeView& view,const Keys& ids,int destination) {
        ++drops;
        delivered=ids;
        target=destination;
        published=&view==mounted->view().tree(tree) && view.setNodes(nodes(true));
    };
    form.content=ui::column({ui::treeView(tree,nodes(),0,std::move(options)),ui::button(8,L"Done")});
    form.onChange=[&](ui::FormView&,int field){if (field==tree) ++changes;};
    form.onAction=[&](ui::FormView&,int field){if (field==tree) ++actions;};
    testing::Session s(std::move(form),{300,180});
    mounted=&s;
    auto* model=s.view().tree(tree);
    CHECK(model && s.selectTree(tree,{60}) && s.focus()==tree && !changes);
    CHECK(s.send({K::press,Key::right}) && !changes); // Expand.
    CHECK(s.send({K::press,Key::down}) && s.view().selectedTreeId(tree)==80);
    CHECK(s.send({K::press,Key::right}) && changes==1);
    CHECK(s.send({K::press,Key::down,0,false,true}) && model->selectedIds()==Keys({80,40}));
    CHECK(s.send({K::repeat,Key::down,0,false,true}) && model->selectedIds()==Keys({80,40,12}));
    CHECK(s.send({K::press,Key::enter}) && actions==1 && changes==3);
    CHECK(!s.beginTreeRename(tree,60) && !s.beginTreeRename(tree,999));
    CHECK(s.selectTree(tree,{12,80}) && s.view().selectedTreeId(tree)==80 && changes==4);
    CHECK(s.selectTree(tree,{12,80}) && changes==4);
    CHECK(!s.selectTree(tree,{80,999}) && !s.selectTree(tree,{80,80}) && changes==4);
    CHECK(s.send({K::press,Key::f2}) && s.draft(tree)->row==80 && s.draft(tree)->value==L"80");
    CHECK(!s.submitTreeRename(tree,L"") && s.draft(tree)->error==L"Required");
    CHECK(!s.send({K::press,Key::down}) && !s.beginTreeDrag(tree,80) && !s.selectTree(tree,{90}));
    CHECK(s.submitTreeRename(tree,L"Oak") && !s.draft(tree) && renames==2);
    CHECK(model->beginRename(80) && s.draft(tree)->value==L"Oak");
    CHECK(s.send({K::press,Key::escape}) && !s.draft(tree) && renames==2);
    CHECK(s.beginTreeRename(tree,80) && s.cancelTreeRename(tree) && !s.cancelTreeRename(tree));
    CHECK(s.view().setTreeViewport(tree,{{60,80},80,23}));
    auto intact=[&] {
        auto vp=s.view().treeViewport(tree);
        return vp && vp->expandedIds==Keys{60,80} && vp->firstVisibleId==80 &&
            vp->horizontalOffset==23 && s.view().selectedTreeId(tree)==80 &&
            model->selectedIds()==Keys{80,12} && changes==4 && !drops;
    };
    CHECK(intact() && !s.beginTreeDrag(tree,90) && !s.dropTree(tree,90));
    CHECK(s.beginTreeDrag(tree,12) && !s.beginTreeDrag(tree,80));
    CHECK(s.send({K::press,Key::escape}) && !s.dropTree(tree,90) && intact());
    CHECK(s.beginTreeDrag(tree,80) && s.cancelTreeDrag(tree) && intact());
    for (int invalid:{999,80,40}) {
        CHECK(s.beginTreeDrag(tree,80) && !s.dropTree(tree,invalid) && !checks && intact());
    }
    CHECK(s.beginTreeDrag(tree,80) && !s.dropTree(tree,90) && checks==1 && intact());
    CHECK(s.beginTreeDrag(tree,80) && s.tab() && !s.dropTree(tree,90) && intact());
    allow=true;
    refresh=true;
    CHECK(s.beginTreeDrag(tree,80) && !s.dropTree(tree,90) && checks==2 && !drops);
    refresh=false;
    CHECK(s.beginTreeDrag(tree,80) && s.view().setTreeNodes(tree,nodes()) && !s.dropTree(tree,90));
    CHECK(s.beginTreeDrag(tree,12) && s.view().setTreeText(tree,40,L"Child") && s.dropTree(tree,90));
    CHECK(!s.dropTree(tree,90) && published && changes==4 && drops==1 && checks==3);
    CHECK(target==90 && delivered==Keys({80,12}) && model->selectedIds()==delivered);
    CHECK(s.view().treeViewport(tree)->expandedIds==Keys({60,90,80}));
    return true;
}

bool workspaceCancel() {
    testing::WorkspaceSession app;
    bool intercept=true;
    int drops=0;
    ui::TreeOptions options;
    options.multiple=true;
    options.allowDrop=[](const Keys&,int){return true;};
    options.onDrop=[&](ui::TreeView&,const Keys&,int){++drops;};
    ui::Form list,other;
    list.content=ui::treeView(tree,nodes(),0,std::move(options));
    other.content=ui::textField(1,L"Other");
    CHECK(app.setCommands({},[&](ui::Shortcut key){return intercept && key.key==27;}));
    CHECK(app.addPanel({1,L"Tree",std::move(list)}) && app.addPanel({2,L"Editor",std::move(other)}));
    CHECK(app.open() && app.focusPanel(1));
    auto& form=*app.form(1);
    CHECK(form.selectTree(tree,{12,80}) && form.beginTreeDrag(tree,12));
    CHECK(app.send({K::press,Key::escape}) && !form.beginTreeDrag(tree,12));
    intercept=false;
    CHECK(app.send({K::press,Key::escape}) && !form.dropTree(tree,90));
    CHECK(form.beginTreeDrag(tree,12) && app.focusPanel(2) && app.focusPanel(1));
    CHECK(!form.dropTree(tree,90) && !drops && form.view().tree(tree)->selectedIds()==Keys({80,12}));
    return true;
}

bool unavailable() {
    ui::Form form;
    ui::TreeOptions single;
    single.allowDrop=[](const Keys&,int){return true;};
    form.content=ui::column({ui::treeView(tree,nodes(),0),ui::treeView(8,nodes(),0,single),
                             ui::textField(9,L"Other")});
    testing::Session s(std::move(form));
    s.view().focus(9);
    CHECK(s.focus()==9);
    for (int id:{tree,9,999}) {
        CHECK(!s.selectTree(id,{80,12}) && !s.beginTreeRename(id,60));
        CHECK(!s.beginTreeDrag(id,60) && !s.dropTree(id,90) && !s.cancelTreeDrag(id));
    }
    CHECK(!s.selectTree(8,{80,12}) && !s.beginTreeDrag(8,60) && s.focus()==9);
    CHECK(s.selectTree(8,{80}) && !s.send({K::press,Key::f2}));
    s.view().setEnabled(8,false);
    CHECK(!s.selectTree(8,{12}) && !s.send({K::press,Key::down}));
    CHECK(s.view().selectedTreeId(8)==80);
    return true;
}
}
int main() {return gestures() && workspaceCancel() && unavailable() ? 0 : 1;}
