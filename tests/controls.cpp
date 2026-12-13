#include "xn/extensions/breadcrumbs.hpp"
#include "xn/extensions/image_view.hpp"
#include "xn/extensions/pickers.hpp"
#include "xn/extensions/scrubber.hpp"
#include "xn/extensions/shortcut_edit.hpp"
#include "xn/extensions/status_bar.hpp"
#include "xn/extensions/tags.hpp"
#include "xn/extensions/toasts.hpp"
#include "xn/extensions/vector_edit.hpp"
#include <iostream>
#include <stdexcept>

namespace {
using namespace xn;
using namespace xn::dock;
void require(bool ok,const char* why) { if (!ok) throw std::runtime_error(why); }
struct Capture : Canvas {
    ui::IconRaster frame;
    double density=1;
    double pixelScale() const override { return density; }
    void fill(int,int,int,int,ui::Color) override {}
    void text(int,int,int,int,std::wstring_view,ui::Color) override {}
    bool blit(int,int,int,int,const ui::IconRaster& r) override {frame=r; return true;}
};
SurfaceInput key(Key k,int w=128) {
    SurfaceInput e{InputKind::key,0,0,w,120};
    e.key=k;
    return e;
}
void fields() {
    int decoded=0;
    ui::TileItems source{{{99,L"Shell",L"Mesh"},{11,L"\u0401\u0436",L"Texture"}},
        [&](int,int){++decoded; return std::shared_ptr<const ui::Icon>{};}};
    Picker assets(Picker::Mode::assets,source),combo(Picker::Mode::list,source);
    require(assets.matches(L"tex")==std::vector<int>{11} && combo.matches(L"sHEL")==std::vector<int>{99} &&
            combo.matches(L"\u0451\u0416")==std::vector<int>{11} && combo.matches(L"missing").empty(),"picker search by name or type");
    auto f=assets.dialog(11,[](int){});
    require(f.content.children.at(1).selectedIndex==1 && !decoded,"initial ID without decoding");
    bool rejected=false;
    try {source.items[1].id=99;Picker duplicate(Picker::Mode::assets,source);}
    catch (const std::invalid_argument&) {rejected=true;}
    require(rejected,"duplicate IDs");
    TagEditor tags({1,2,3,4,5},{L"UI"},{L"Glass",L"glass",L"Glossy",L"UI"});
    require(tags.suggest(L"gl").size()==2 && tags.values().size()==1,"pending tag stays separate");
    require(tags.add(L" UI,  glass ;metal\n GLASS \t \u0401\u0436,\u0451\u0416") &&
            tags.values().size()==4 && !tags.add(L"METAL") && tags.suggest(L"gl").size()==1,"tag paste and dedup");
    require(tags.remove(1) && !tags.remove(42) && tags.suggest(L"gl").size()==2,"remove and suggest again");
    for (int n=2;n<=4;++n) {
        History history;
        VectorEdit::Value model(n,1),original=model;
        std::vector<int> ids;
        for (int i=1;i<=n;++i) ids.push_back(i);
        VectorEdit editor(ids,10,{0,20,1},[&]{return model;},[&](const auto& next){
            if (next.back()==13) return false;
            model=next; return true;
        });
        require(!editor.apply({-1},history) && !editor.apply(VectorEdit::Value(n,13),history) &&
                !history.canUndo() && model==original,"vector rejection");
        require(editor.apply(VectorEdit::Value(n,3),history) && history.undo() &&
                model==original && !history.canUndo() && history.redo(),"one undo per vector");
        model[0]=10;
        require(!history.undo() && !editor.apply(original,history) && model[0]==10,"stale edits cannot overwrite model");
    }
    int calls=0;
    ShortcutEdit shortcuts(commands::Catalog({{{1,L"Test",{L'T'}},[&]{++calls;}},
                                              {{2,L"Save",{L'S'}},[&]{++calls;}}}));
    using Result=ShortcutEdit::Result;
    require(shortcuts.begin(1) && shortcuts.handle({L's'})==Result::conflict && !calls &&
            shortcuts.conflict()==2 && shortcuts.bindings()[0].shortcut.key==L'T',"binding conflict");
    require(shortcuts.handle({27})==Result::cancelled && shortcuts.handle({L'T'})==Result::invoked && calls==1,"escape capture");
    require(shortcuts.begin(1) && shortcuts.handle({L'8',false,true,true})==Result::recorded && calls==1 &&
            shortcuts.handle({L'T'})==Result::ignored && shortcuts.handle({L'8',false,true,true})==Result::invoked &&
            calls==2 && shortcuts.clear(1) && shortcuts.caption(1).empty() && shortcuts.reset(1),"record, invoke and reset");
}
void surfaces() {
    Capture c;
    int id=0;
    Breadcrumbs path;
    path.navigate=[&](int chosen){ id=chosen; };
    require(path.setPath({{51,L"Root"},{37,L"Folder"},{4,L"Leaf"}}) &&
            !path.setPath({{1,L"Bad"},{1,L"ID"}}) && path.layout(128).front().id==0,"overflow");
    path.input(key(Key::home)); path.input(key(Key::enter)); path.input(key(Key::up));
    path.paint(c,128,120,ui::darkPalette);
    require(path.input(key(Key::enter)) && id==51,"keyboard overflow menu");
    path.setPath({{7,L"New"},{2,L"End"}});
    path.input(key(Key::left,480)); path.input(key(Key::space,480));
    require(id==7 && !path.menuOpen(),"updated parent ID");
    StatusBar status({{1,L"Details",120,1},{2,L"Busy",80,5,50},{3,L"Run",65,2,-1,[&]{++id;}}});
    require(status.update(2,L"Done",100) && status.layout(64).size()==1 && status.layout(64).front().id==2,"status priority");
    status.paint(c,300,32,ui::lightPalette);
    require(status.input(key(Key::enter,300)) && id==8 && !status.input(key(Key::enter,64)),"hidden action not invoked");
    double value=5;
    History h;
    Scrubber scrub(L"Size",{0,10,1},h,[&]{return value;},[&](double v){value=v; return true;});
    SurfaceInput down{InputKind::down,5,0,100,30,MouseButton::primary};
    auto move=down; move.kind=InputKind::move; move.x=100;
    scrub.input(down); scrub.input(move);
    require(scrub.value()==10 && value==5 && scrub.input(key(Key::escape)) && value==5 && !h.canUndo(),"cancel bounded drag");
    move.shift=true; move.x=10;
    scrub.input(down); scrub.input(move); move.x=15; scrub.input(move);
    require(scrub.value()==6 && value==5,"precise preview");
    move.kind=InputKind::up; scrub.input(move);
    require(value==6 && h.undo() && value==5 && !h.canUndo() && scrub.input(key(Key::left)) && value==4,"one gesture, one record");
    Toasts alerts;
    using namespace std::chrono;
    Toasts::Clock::time_point now{};
    alerts.show({L"Retry?",L"Retry",[&]{++id;},milliseconds(10)},now);
    require(alerts.input(key(Key::enter)) && id==9 && !alerts.input(key(Key::enter)),"action once");
    alerts.show({L"Timeout",{}, {},milliseconds(10)},now);
    require(!alerts.tick(true,now+milliseconds(9)) && alerts.tick(true,now+milliseconds(10)),"monotonic expiry");
    alerts.show({L"Cancel",L"Stop",[&]{++id;}},now);
    require(alerts.input(key(Key::escape)) && id==9,"dismiss");
    alerts.show({L"Hidden"},now);
    require(alerts.tick(false,now) && !alerts.size(),"hidden panel clears notifications");
}
void images() {
    Capture c; c.density=2;
    ImageView viewer;
    auto image=std::make_shared<ui::IconRaster>();
    std::weak_ptr<ui::IconRaster> weak=image;
    image->width=400; image->height=200;
    require(!viewer.setImage(image),"bad pixel count");
    image->pixels.assign(80000,0x806699ff);
    require(viewer.setImage(image),"valid image");
    image.reset();
    viewer.paint(c,100,50,ui::darkPalette);
    require(viewer.zoom()==.5 && c.frame.valid() && c.frame.width==200,"fit on a 2x display");
    viewer.actualSize();
    auto old=viewer.imagePoint(30,18);
    SurfaceInput e{InputKind::wheel,30,18,100,50}; e.wheel=1;
    viewer.input(e);
    auto point=viewer.imagePoint(30,18);
    require(std::abs(point.first-old.first)<1e-8 && std::abs(point.second-old.second)<1e-8,"cursor anchored zoom");
    e.kind=InputKind::down; e.button=MouseButton::primary; viewer.input(e);
    e.kind=InputKind::move; e.x=99999; e.y=-99999; viewer.input(e);
    require(viewer.imagePoint(0,0).first>=0 && viewer.imagePoint(100,50).second<=200,"bounded pan");
    viewer.input({InputKind::cancel});
    e.kind=InputKind::key; e.key=Key::a; viewer.input(e);
    viewer.paint(c,100,50,ui::darkPalette);
    require(c.frame.pixels[0]==0xff808080,"alpha inspection");
    viewer.setImage(nullptr);
    require(weak.expired(),"release image");
}
}
int main() {
    try {fields(); surfaces(); images();}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
