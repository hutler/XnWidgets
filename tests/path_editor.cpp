#include "xn/extensions/path_editor.hpp"
#include "xn/extensions/testing.hpp"
#include "xn/history.hpp"
#include <cstdio>
#define CHECK(x) do { if (!(x)) {std::fprintf(stderr,"check failed at %d: %s\n",__LINE__,#x);return 1;} } while(false)
using namespace xn;
using namespace xn::dock;
int main() {
    paths::Editor editor;
    History history;
    vg::Shape s;
    s.path.moveTo({10,10}).lineTo({50,10}).lineTo({30,50}).close();
    editor.setScene({s});
    size_t edits=0;
    editor.onEdit=[&](size_t i,auto before,auto after){
        ++edits;
        history.record([&,i,before]{return editor.setShape(i,before);},[&,i,after]{return editor.setShape(i,after);});
    };
    auto surface=editor.surface();
    testing::RasterCanvas canvas({160,100,144});
    surface.paint(canvas,160,100,ui::darkPalette);
    auto send=[&](InputKind kind,int x,int y,bool shift=false,MouseButton button=MouseButton::primary){
        SurfaceInput e{kind,x,y,160,100,button};
        e.shift=shift;
        return surface.onInput(e);
    };
    auto key=[&](Key key){return surface.onInput({InputKind::key,0,0,160,100,MouseButton::none,key});};
    using K=InputKind;
    auto path=[&]{return editor.scene()[0].path;};
    CHECK(send(K::down,10,10) && send(K::up,10,10));
    CHECK(send(K::down,50,10,true) && send(K::up,50,10) && editor.selected().size()==2);
    editor.setGrid(10);
    CHECK(send(K::down,10,10) && send(K::move,18,24) && path().contours[0].nodes[1].position.x==60);
    CHECK(key(Key::escape) && edits==0 && path().contours[0].nodes[1].position.x==50);
    CHECK(send(K::down,10,10) && send(K::move,24,24) && send(K::up,31,20) && edits==1);
    CHECK(path().contours[0].nodes[1].position.x==70 && path().contours[0].nodes[2].position.x==30);
    CHECK(editor.eraseSelected() && path().contours[0].nodes.size()==1 && history.undo());
    CHECK(history.undo() && path().contours[0].nodes[0].position.x==10 && history.redo());
    CHECK(path().contours[0].nodes[0].position.x==30 && edits==2);
    editor.setTool(paths::Tool::pen);
    CHECK(send(K::down,93,13) && send(K::move,110,20) && send(K::cancel,0,0));
    CHECK(path().contours.size()==1 && edits==2);
    CHECK(send(K::down,90,10) && send(K::up,110,10));
    CHECK(send(K::down,120,40) && send(K::up,120,40));
    CHECK(send(K::down,120,80) && send(K::up,120,80));
    CHECK(send(K::down,90,10) && path().contours[1].closed && key(Key::enter) && !path().contours[1].closed);
    editor.setTool(paths::Tool::select);
    CHECK(send(K::down,110,10) && send(K::up,110,20));
    CHECK(path().contours[1].nodes[0].out.y==10);
    CHECK(send(K::down,0,0,false,MouseButton::middle) && send(K::up,10,10));
    CHECK(editor.view().tx==10 && surface.onInput({K::wheel,10,10,160,100,MouseButton::none,Key::none,1}));
    CHECK(editor.view().a>1 && editor.view().tx==10);
    s.transform=vg::Transform::translate(50,0);
    editor.setScene({vg::Shape{},s});
    editor.setView(1,{});
    int selected=-1;
    editor.onSelect=[&](size_t i){selected=int(i);};
    CHECK(send(K::down,80,20) && selected==1 && editor.active()==1);
    CHECK(send(K::down,60,10) && send(K::up,68,18));
    CHECK(editor.scene()[1].path.contours[0].nodes[0].position.x==20);
    editor.setScene({});
    CHECK(!editor.eraseSelected() && !editor.toggleClosed() && !editor.select(0));
}
