#include "xn/extensions/testing.hpp"
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>

#define CHECK(x) do { if (!(x)) {std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);return false;} } while (false)

namespace {
using namespace xn;
using namespace xn::dock;
using testing::WorkspaceSession;
using K=KeyboardKind;

ui::Form inspector() {
    ui::Form form;
    form.content=ui::column({ui::textField(1,L"Initial"),ui::button(2,L"Apply")});
    return form;
}
Surface canvas() {
    Surface surface;
    surface.paint=[](Canvas&,int,int,const ui::Palette&){};
    return surface;
}

bool lifecycle(const std::filesystem::path& path) {
    std::string floating,docked;
    {
        WorkspaceSession app({800,480,144});
        CHECK(!app.open() && !app.restoreLayoutFile(path) && app.saveLayout().empty());
        CHECK(!app.addPanel({0,L"Zero",canvas()}) && !app.addPanel({9,L"GPU",NativePanel{}}));
        CHECK(app.addPanel({10,L"Scene",canvas()}));
        CHECK(app.addPanel({20,L"Inspector",inspector()}));
        CHECK(app.addPanel({30,L"Log",canvas()}));
        CHECK(!app.addPanel({20,L"Duplicate",canvas()}));
        CHECK(!app.open({{10,20}}) && !app.open({{10,20,30},{30}}));
        int saves=0,intercepts=0;
        bool intercept=false;
        CHECK(app.setCommands({{{L's'},[&]{++saves;}}},[&](ui::Shortcut key) {
            if (intercept && key.ctrl && key.key==L'S') {++intercepts;return true;}
            return false;
        }));
        CHECK(!app.setCommands({{{L'S'},[]{}},{{L's'},[]{}}}));
        CHECK(app.open() && !app.open() && !app.setCommands({}));
        CHECK(app.windowCount()==1 && app.windowOf(10)==1 && app.windowOf(99)==0);
        CHECK(app.isPanelVisible(20) && !app.bounds(20) && !app.form(10));
        auto* form=app.form(20);
        CHECK(form && app.focusPanel(20) && form->edit(1,L"Edited") && form->focus()==1);
        CHECK(app.floatPanel(20) && !app.floatPanel(20));
        CHECK(app.isPanelFloating(20) && app.windowCount()==2 && app.windowOf(20)!=app.windowOf(10));
        CHECK(app.form(20)==form && form->focus()==1 && app.focusedPanel()==20);
        KeyboardEvent save{K::press,Key::s,31,true};
        CHECK(app.send(save) && saves==1);
        intercept=true;
        CHECK(app.send(save) && saves==1 && intercepts==1);
        intercept=false;
        CHECK(app.send({K::press,Key::tab}) && form->focus()==2);
        CHECK(app.send({K::press,Key::tab,0,false,true}) && form->focus()==1);
        CHECK(app.dockPanel(30,10,Placement::bottom));
        CHECK(app.bounds(30)->y>app.bounds(10)->y);
        floating=app.saveLayout();
        CHECK(floating.find("XnDock 2 2\n")==0 && app.saveLayoutFile(path));
        CHECK(!app.restoreLayout(floating+"trailing junk") && !app.restoreLayoutFile(path.string()+".absent"));
        CHECK(app.saveLayout()==floating && app.focusedPanel()==20 && form->focus()==1);
        CHECK(!app.dockPanel(20,20,Placement::left) && !app.dockPanel(20,99,Placement::tabs));
        CHECK(app.dockPanel(20,10,Placement::right) && app.windowCount()==1);
        CHECK(!app.isPanelFloating(20) && app.bounds(20)->x>app.bounds(10)->x);
        CHECK(app.focusedPanel()==20 && app.form(20)==form && form->focus()==1);
        CHECK(form->view().text(1)==L"Edited" && app.send(save) && saves==2);
        docked=app.saveLayout();
        CHECK(app.resetLayout() && app.tabGroup(20).active==10 && !app.focusedPanel());
        CHECK(app.restoreLayout(floating) && app.saveLayout()==floating);
        CHECK(app.form(20)==form && form->view().text(1)==L"Edited");
    }
    // A fresh instance registers the same IDs in another order.
    WorkspaceSession next;
    CHECK(next.addPanel({30,L"Log",canvas()}) && next.addPanel({20,L"Details",inspector()}));
    CHECK(next.addPanel({10,L"Scene",canvas()}) && next.open());
    CHECK(next.restoreLayoutFile(path) && next.saveLayout()==floating);
    CHECK(next.windowCount()==2 && next.isPanelFloating(20) && next.bounds(30)->y>next.bounds(10)->y);
    CHECK(next.form(20)->view().text(1)==L"Initial"); // The layout owns no application data.
    CHECK(next.dockPanel(20,10,Placement::right) && next.saveLayout()==docked);
    CHECK(next.restoreLayout(docked) && next.windowCount()==1 && next.bounds(20)->x>0);
    CHECK(next.setPanelVisible(20,false) && !next.isPanelVisible(20) && !next.focusPanel(20));
    CHECK(!next.floatPanel(20) && !next.dockPanel(10,20,Placement::tabs));
    CHECK(next.saveLayoutFile(path) && next.resetLayout() && next.restoreLayoutFile(path));
    CHECK(!next.isPanelVisible(20) && !next.bounds(20) && next.setPanelVisible(20,true));
    CHECK(next.saveLayout()==docked);
    std::ofstream(path,std::ios::binary)<<"XnDock 2 2\nwindow";
    CHECK(!next.restoreLayoutFile(path) && next.saveLayout()==docked);
    return true;
}

bool routing() {
    WorkspaceSession app;
    std::vector<K> events;
    std::vector<SurfaceInput> input;
    auto scene=canvas();
    scene.onKeyboard=[&](auto e){events.push_back(e.kind);return true;};
    scene.onInput=[&](auto e){input.push_back(e);return true;};
    auto form=inspector();
    int actions=0,saves=0;
    form.onAction=[&](ui::FormView&,ui::Id id){if (id==2) ++actions;};
    CHECK(app.addPanel({1,L"A",scene}) && app.addPanel({2,L"B",std::move(form)}));
    CHECK(app.setCommands({{{L'S'},[&]{++saves;}}}));
    CHECK(app.open({{1},{2}}) && app.windowCount()==2);
    auto a=*app.bounds(1),b=*app.bounds(2);
    SurfaceInput down{InputKind::down,a.x+12,a.y+7,0,0,MouseButton::primary};
    CHECK(!app.send(45,down) && !app.send(1,{InputKind::down,0,0}));
    CHECK(app.send(1,down) && app.focusedPanel()==1);
    CHECK(input.back().x==12 && input.back().y==7 && input.back().width==a.width);
    CHECK(app.send(1,{InputKind::move,-8,-3}) && input.back().x==-8);
    CHECK(app.send({K::press,Key::s,31,true}) && saves==1 && events.size()==1);
    CHECK(app.send({K::press,Key::a,30}) && app.focusPanel(2));
    CHECK(events==std::vector<K>({K::focusIn,K::press,K::cancel,K::focusOut}));
    CHECK(input.back().kind==InputKind::cancel && !app.send({K::release,Key::a,30}));
    auto button=app.form(2)->bounds(2);
    CHECK(button);
    down.x=b.x+button->x+2;down.y=b.y+button->y+2;
    CHECK(app.send(2,down) && actions==1 && app.form(2)->focus()==2);
    CHECK(app.dockPanel(2,1,Placement::tabs) && !app.send(2,down));
    CHECK(app.tabGroup(1).tabs==std::vector<int>({1,2}) && app.tabGroup(1).active==2);
    CHECK(!app.bounds(1) && app.setPanelVisible(2,false) && app.focusedPanel()==0);
    CHECK(!app.send({K::press,Key::s,31,true}) && saves==1);
    CHECK(app.focusPanel(1) && app.floatPanel(1) && app.windowCount()==2);
    CHECK(app.focusedPanel()==1 && app.send({K::press,Key::s,31,true}) && saves==2);
    CHECK(app.setPanelVisible(2,true) && app.dockPanel(1,2,Placement::left));
    CHECK(app.focusPanel(0) && events.back()==K::focusOut);
    return true;
}

bool nativeLayout() {
    // A persisted 3:1 split at 150%, with a hidden tab and a second window.
    const std::string bytes=
        "XnDock 2 2\n"
        "window \"Main\" 144 1920 1080 20 30 1200 750 0\n"
        "split h 0.75\n"
        "tabs 3 3 1 -2 3\n"
        "tabs 4 1 4\n"
        "window \"Aux\" 120 1600 900 40 80 500 375 1\n"
        "tabs 5 1 5\n";
    WorkspaceSession app;
    for (int id:{5,4,3,2,1}) CHECK(app.addPanel({id,L"Tool",canvas()}));
    CHECK(app.open() && app.restoreLayout(bytes) && app.saveLayout()==bytes);
    CHECK(app.tabGroup(1).tabs==std::vector<int>({1,3}) && app.tabGroup(1).active==3);
    CHECK(app.bounds(3) && app.bounds(4) && app.bounds(5));
    CHECK(app.bounds(3)->width>2*app.bounds(4)->width && app.bounds(5)->width==400);
    CHECK(app.setPanelVisible(2,true) && app.tabGroup(1).tabs==std::vector<int>({1,2,3}));
    CHECK(app.tabGroup(2).active==2 && app.isPanelFloating(5));
    CHECK(app.dockPanel(4,5,Placement::tabs) && app.windowOf(4)==app.windowOf(5));
    CHECK(app.bounds(2)->width==800 && app.tabGroup(5).active==4);
    CHECK(app.restoreLayout(bytes) && app.saveLayout()==bytes);
    return true;
}

bool legacyInput() {
    WorkspaceSession app;
    auto s=canvas();
    int presses=0,keys=0;
    s.onPress=[&](int,int,int,int){++presses;};
    s.onInput=[&](const SurfaceInput& e){
        if (e.kind!=InputKind::key || e.key!=Key::a) return false;
        ++keys; return true;
    };
    CHECK(app.addPanel({1,L"Input",s}) && app.open());
    CHECK(app.send(1,{InputKind::down,16,70,0,0,MouseButton::primary}) && presses==1);
    CHECK(app.send({K::press,Key::a,30}) && keys==1);
    CHECK(app.focusPanel(0) && !app.send({K::press,Key::a,30}));
    return true;
}

bool activation() {
    WorkspaceSession app;
    ui::Form tree;
    int changes=0;
    bool accepted=true;
    tree.content=ui::treeView(7,{{-1,L"Page",{},{},20},{-1,L"Page",{},{},10}},0);
    tree.onChange=[&](ui::FormView& view,int field) {
        ++changes;
        accepted &= field==7 && app.activatePanel(view.selectedTreeId(7));
    };
    CHECK(app.addPanel({1,L"Documents",std::move(tree)}));
    CHECK(app.addPanel({10,L"A",inspector()}) && app.addPanel({20,L"B",inspector()}));
    CHECK(!app.activatePanel(10) && app.open() && app.dockPanel(1,10,Placement::left));
    auto* a=app.form(10);
    auto* list=app.form(1);
    for (bool floating:{false,true}) {
        if (floating) CHECK(app.floatPanel(10) && app.dockPanel(20,10,Placement::tabs));
        CHECK(app.activatePanel(10,FocusPolicy::restore) && a->edit(1,L"draft"));
        CHECK(app.activatePanel(20) && app.focusedPanel()==0);
        CHECK(app.focusPanel(1) && list->focus()==7);
        // Only the form handler selects a document. The next arrow must still reach the tree.
        auto navigate=[&](Key key,int expected,KeyboardKind kind=K::press) {
            const int before=changes;
            return app.send({kind,key}) && accepted && changes==before+1 &&
                   list->view().selectedTreeId(7)==expected && app.tabGroup(10).active==expected &&
                   app.focusedPanel()==1 && list->focus()==7 && a->view().text(1)==L"draft";
        };
        if (floating) CHECK(navigate(Key::up,20));
        CHECK(navigate(Key::down,10) && navigate(Key::up,20) && navigate(Key::down,10,K::repeat));
        const int before=changes;
        CHECK(app.send({K::press,Key::down}) && !app.send({K::release,Key::up}) && changes==before);
        CHECK(app.activatePanel(10));
        CHECK(!app.activatePanel(999,FocusPolicy::restore) && !app.activatePanel(0));
        CHECK(app.tabGroup(10).tabs==std::vector<int>({10,20}) && app.tabGroup(10).active==10);
        CHECK(app.isPanelFloating(10)==floating && app.focusedPanel()==1 && list->focus()==7);
        CHECK(app.activatePanel(10,FocusPolicy::restore) && app.focusedPanel()==10);
        CHECK(a==app.form(10) && a->focus()==1 && a->view().text(1)==L"draft");
    }
    CHECK(app.setPanelVisible(20,false) && !app.activatePanel(20,FocusPolicy::restore));
    CHECK(!app.isPanelVisible(20) && app.focusedPanel()==10 && app.tabGroup(10).active==10);
    return true;
}

bool emptyMain() {
    WorkspaceSession app;
    CHECK(app.addPanel({7,L"Only",canvas()}) && app.open() && app.floatPanel(7));
    const auto layout=app.saveLayout();
    CHECK(app.windowCount()==2 && app.isPanelFloating(7));
    CHECK(app.restoreLayout(layout) && app.dockPanel(7,0,Placement::tabs));
    CHECK(app.windowCount()==1 && app.windowOf(7)==1 && !app.isPanelFloating(7));
    return true;
}
}

int main() {
    auto path=std::filesystem::temp_directory_path()/
        ("xn-headless-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    if (!std::filesystem::create_directory(path)) return 1;
    bool ok=lifecycle(path/"workspace.layout") && routing() && nativeLayout() && legacyInput() && activation() && emptyMain();
    std::filesystem::remove(path/"workspace.layout");
    std::filesystem::remove(path);
    return ok?0:1;
}
