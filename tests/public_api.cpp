#include "xn/extensions/testing.hpp"
#include "xn/extensions/drawing.hpp"
#include <cstdio>
#define CHECK(x) do { if (!(x)) {std::fprintf(stderr,"check failed at %d: %s\n",__LINE__,#x);return 1;} } while(false)
using namespace xn;
int main() {
    // The old two-method Canvas and short aggregates remain usable after recompilation.
    struct Legacy final : dock::Canvas {
        void fill(int,int,int,int,ui::Color) override {}
        void text(int,int,int,int,std::wstring_view,ui::Color) override {}
    } legacy;
    CHECK(!legacy.overlay(0,0,1,1,ui::IconRaster{1,1,{0xffffffff}}));
    auto tabIcon=std::make_shared<ui::Icon>();
    tabIcon->width=tabIcon->height=16;
    tabIcon->pixels.assign(256,0xff123456);
    tabIcon->variants={{24,24,std::vector<unsigned>(576,0xff654321)},{32,32,std::vector<unsigned>(1024,0xff456789)}};
    auto tabs=ui::tabs(4,{{L"General",ui::label(L"A")},{L"Appearance",ui::label(L"B"),tabIcon}});
    CHECK(!tabs.tabIcons.at(0) && tabs.tabIcons.at(1)==tabIcon);
    for (int dpi:{96,144,192}) {
        testing::RasterCanvas screen({16,16,dpi});
        CHECK(screen.overlay(0,0,16,16,*tabIcon));
        CHECK(screen.image().pixels.front()==(dpi==96 ? 0xff123456 : dpi==144 ? 0xff654321 : 0xff456789));
    }
    testing::RasterCanvas glyph({3,2,96,3,2,[](char32_t c,int x,int y){return c==U'X' && x==y;}});
    glyph.text(0,0,3,2,L"X",0xffffff);
    CHECK(glyph.image().pixels==std::vector<unsigned>({0xffffffff,0xff000000,0xff000000,0xff000000,0xffffffff,0xff000000}));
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
ui::Form table;
    std::vector<int> ids(100000);
    for (int i=0;i<100000;++i) ids[i]=i+1;
    int reads=0,committed=0;
    auto read=[&](int,int){++reads;return std::wstring(L"1");};
    auto model=ui::TableModel::keyed({{L"Name"},{L"N"},{L"On"},{L"State"}},{ids,read});
    auto cells=std::make_shared<ui::TableCells>();
    cells->describe=[](int,int col) {
        auto kind=std::vector<ui::CellKind>{ui::CellKind::text,ui::CellKind::number,ui::CellKind::check,ui::CellKind::choice};
        return ui::TableCell{kind.at(col),{L"1",L"2"}};
    };
    cells->commit=[&](int key,int,const std::wstring& draft)->std::wstring {
        if (draft.empty()) return L"Required";
        committed=key;return {};
    };
    model.cells=cells;
    table.content=ui::tableView(5,std::move(model));
    testing::Session grid(table);
    CHECK(grid.beginCell(5,42,0) && !grid.beginCell(5,99,0) && reads==1);
    CHECK(!grid.submitCell(5,L"") && grid.draft(5)->error==L"Required");
    std::reverse(ids.begin(),ids.end());
    CHECK(grid.view().setTableRows(5,{ids,read}));
    CHECK(grid.submitCell(5,L"ABC",1) && committed==42 && grid.draft(5)->column==1);
    CHECK(!grid.submitCell(5,L"2q") && grid.draft(5)->value==L"2q");
    CHECK(grid.submitCell(5,L"-2.5",1) && grid.submitCell(5,L"0",1));
    CHECK(!grid.submitCell(5,L"x") && grid.submitCell(5,L"2",-1) && grid.draft(5)->column==2);
    grid.cancelCell(5);
    CHECK(!grid.draft(5) && grid.beginCell(5,42,1));
    CHECK(grid.view().setTableRows(5,{{1,3},read}) && !grid.draft(5) && !grid.submitCell(5,L"1"));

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
