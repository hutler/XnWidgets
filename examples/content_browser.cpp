#include "xn/dock.hpp"
#include <algorithm>
#include <array>

namespace {
using namespace xn;
struct Asset { ui::Id id; const wchar_t* name; const wchar_t* type; };
constexpr Asset assets[]={
    {101,L"Basalt",L"Material"},{205,L"Oak",L"Texture"},{309,L"Steel",L"Material"},
    {412,L"Crate",L"Mesh"},{517,L"Sandstone",L"Material"},{623,L"Walnut",L"Texture"},
    {728,L"Copper",L"Material"},{831,L"Beam",L"Mesh"},{942,L"Slate",L"Material"},
    {1046,L"Pine",L"Texture"},{1153,L"Aluminium",L"Material"},{1267,L"Column",L"Mesh"},
    {1372,L"Granite",L"Material"},{1489,L"Birch",L"Texture"},{1591,L"Bronze",L"Material"},
    {1603,L"Door",L"Mesh"},{1721,L"Marble",L"Material"},{1832,L"Ash",L"Texture"},
    {1944,L"Brass",L"Material"},{2059,L"Arch",L"Mesh"}
};
const Asset* asset(ui::Id id) {
    auto it=std::find_if(std::begin(assets),std::end(assets),[&](const auto& a){return a.id==id;});
    return it==std::end(assets) ? nullptr : it;
}
// Paint each material swatch once, on its first appearance in the viewport.
std::shared_ptr<const ui::Icon> preview(ui::Id id,int) {
    static std::map<ui::Id,std::shared_ptr<const ui::Icon>> cache;
    auto* a=asset(id);
    if (!a || std::wstring_view(a->type)==L"Mesh") return {};
    auto& cached=cache[id];
    if (cached) return cached;
    auto image=std::make_shared<ui::Icon>();
    constexpr int size=80;
    image->width=image->height=size;
    const auto index=a-assets;
    const ui::Color base=std::array<ui::Color,5>{0x506273,0xa9835a,0x82949c,0xa89475,0xc3a482}[index%5];
    for (int y=0;y<size;++y) for (int x=0;x<size;++x) {
        const auto grain=(unsigned(x)*1973u+unsigned(y)*9277u+id)*26699u;
        int shade=int((grain^(grain>>8))%25)-12;
        if (index%4==1) shade+=(x+(y/13)%3)%9<2 ? -25 : 4;
        if (index%4==2) shade+=24-std::abs((x+y)%90-45);
        auto channel=[&](int shift){return std::clamp(int((base>>shift)&255)+shade,0,255);};
        image->pixels.push_back(0xff000000u|(channel(16)<<16)|(channel(8)<<8)|channel(0));
    }
    cached=image;
    return cached;
}
ui::TileItems snapshot(bool reversed) {
    ui::TileItems result;
    for (auto& a : assets) result.items.push_back({a.id,a.name,a.type});
    if (reversed) std::reverse(result.items.begin(),result.items.end());
    result.thumbnail=preview;
    return result;
}
}

int runExample() {
    using namespace xn;
    enum : ui::Id { collection=1, refreshList, changeSize, status };
    dock::Workspace work(L"Content Browser");
    bool reversed=false,large=false;
    ui::Form form;
    form.content=ui::column({
        ui::toolbar({{refreshList,L"Обновить список",{},L"Изменить порядок ассетов"},
                     {changeSize,L"Размер плиток",{},L"Изменить ширину плиток"}}),
        ui::label(L"Выберите ассет",status),
        ui::tileView(collection,snapshot(false))
    });
    auto showSelection=[&](ui::FormView& view) {
        auto id=view.tiles(collection)->selectedId();
        auto* a=asset(id);
        view.setText(status,a ? std::wstring(a->name)+L" · "+a->type+L" · ID "+std::to_wstring(id) : L"Выберите ассет");
    };
    form.onChange=[&](ui::FormView& view,ui::Id id){ if (id==collection) showSelection(view); };
    auto refresh=[&](ui::FormView& view) {
        reversed=!reversed;
        view.tiles(collection)->setItems(snapshot(reversed));
        showSelection(view);
    };
    form.onAction=[&](ui::FormView& view,ui::Id id) {
        auto* tiles=view.tiles(collection);
        if (id==refreshList) {
            refresh(view);
            view.focus(collection);
        }
        if (id==changeSize) {
            large=!large;
            tiles->setTileWidth(large ? 184 : 128);
            view.focus(collection);
        }
        if (id==collection) {
            if (auto* a=asset(tiles->selectedId()))
                work.setCaptions({std::wstring(a->name)+L" — Content Browser",{},{},{}});
        }
    };
    if (!work.addPanel({1,L"Ассеты",std::move(form)})) return 1;
    if (!work.setCommands({{{L'R'},[&]{refresh(*work.form(1));}}})) return 1;
    return work.run({{1}});
}
