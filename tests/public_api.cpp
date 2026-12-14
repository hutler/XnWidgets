#include "xn/extensions/testing.hpp"
#include "xn/extensions/drawing.hpp"
#include <cstdio>
#define CHECK(x) do { if (!(x)) {std::fprintf(stderr,"check failed at %d: %s\n",__LINE__,#x);return 1;} } while(false)
using namespace xn;
int main() {
    testing::RasterCanvas c({32,32,144});
    ui::IconRaster src{3,1,{0x00000000,0x80ffffff,0xff123456}};
    CHECK(c.overlay(0,0,6,2,src));
    auto& p=c.image().pixels;
    CHECK(p[0]==0xff000000 && p[3]==0xff808080 && p[6]==0xff123456);
    c.fill(0,0,6,2,0xffffff);
    src.pixels[1]=0x80000000;
    CHECK(c.overlay(0,0,6,2,src) && p[0]==0xffffffff && p[3]==0xff7f7f7f);
    CHECK(c.blit(0,0,6,2,src) && p[0]==0xff000000);
    ui::Icon icon;
    icon.variants={{1,1,{0xffffffff}},{2,2,std::vector<unsigned>(4,0xff123456)}};
    CHECK(c.overlay(0,0,1,1,icon) && p[0]==0xff123456);
    CHECK(c.overlay(0,0,1,1,icon) && p[0]==0xff123456);
    drawing::Painter pen(c,16,16);
    pen.polyline({}, {1});
    pen.polyline({{0,0},{0,0}},{2});
    pen.polyline({{0,6},{4,6},{4,14}},{0xff00,2,{6,2}});
    CHECK(p[10*48+6]==0xff00ff00 && p[13*48+6]!=0xff00ff00);
    pen.ellipse({14,14},6,4,0xff00ff);
    CHECK(p[21*48+21]==0xffff00ff && p[21*48+24]==0xff000000);
    using namespace dock;
    std::vector<KeyboardKind> events;
    Surface s;
    int canceled=0;
    s.onInput=[&](auto e){canceled+=e.kind==InputKind::cancel;return true;};
    s.onKeyboard=[&](auto e){events.push_back(e.kind);return true;};
    testing::SurfaceSession surface(s);
    using K=KeyboardKind;
    surface.focus(true);
    surface.send(KeyboardEvent{K::press,Key::a,30});
    surface.send(KeyboardEvent{K::press,Key::a,30});
    surface.send(KeyboardEvent{K::text,Key::none,0,false,false,false,false,L"\u0444"});
    surface.send(KeyboardEvent{K::release,Key::a,30});
    surface.send(KeyboardEvent{K::release,Key::a,30});
    surface.send(KeyboardEvent{K::press,Key::a,30});
    surface.send(SurfaceInput{InputKind::down});
    surface.focus(false);
    CHECK(canceled==1 && events==std::vector<K>({K::focusIn,K::press,K::repeat,K::text,K::release,K::press,K::cancel,K::focusOut}));
    ui::Form form;
    form.content=ui::column({ui::textField(1,L""),ui::button(2,L"Apply")});
    int edits=0;
    form.onChange=[&](auto&,int id){edits+=id==1;};
    form.onAction=[](auto& v,int){v.close();};
    testing::Session session(form,{320,140});
    CHECK(session.focus()==1 && session.edit(1,L"abcdefghijklmnop") && edits==1);
    CHECK(session.view().text(1)==L"abcdefghijklmnop" && !session.clipped(1));
    auto before=session.bounds(1);
    auto a=session.snapshot();
    CHECK(a.pixels==session.snapshot().pixels);
    session.resize({100,140,144});
    CHECK(before && session.bounds(1)->width<before->width && session.clipped(1) && session.snapshot().width==150);
    CHECK(session.tab() && session.focus()==2 && session.tab(true) && session.focus()==1);
    CHECK(session.click(2) && session.closed());
}
