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
ui::TileItems initialItems() {
    ui::TileItems result;
    for (auto& a : assets) result.items.push_back({a.id,a.name,a.type});
    result.thumbnail=preview;
    return result;
}
auto findItem(ui::TileItems& catalog,ui::Id id) {
    return std::find_if(catalog.items.begin(),catalog.items.end(),[&](const auto& item){return item.id==id;});
}
std::wstring assetNames(ui::TileItems& catalog,const std::vector<ui::Id>& ids) {
    std::wstring names;
    for (auto id : ids) {
        if (!names.empty()) names+=L", ";
        names+=findItem(catalog,id)->name;
    }
    return names;
}
}

int runExample() {
    using namespace xn;
    enum : ui::Id { collection=1, refreshList, changeSize, status, rename };
    dock::Workspace work(L"Content Browser");
    auto catalog=initialItems();
    bool large=false;
    ui::Form form;
    auto showSelection=[&](ui::FormView& view) {
        const auto ids=view.tiles(collection)->selectedIds();
        if (ids.size()>1) {
            view.setText(status,L"Выбрано: "+std::to_wstring(ids.size())+L" · "+assetNames(catalog,ids));
            return;
        }
        auto id=view.tiles(collection)->selectedId();
        auto item=findItem(catalog,id);
        view.setText(status,item!=catalog.items.end() ? item->name+L" · "+item->caption+L" · ID "+std::to_wstring(id) : L"Выберите ассет");
    };
    form.onChange=[&](ui::FormView& view,ui::Id id){ if (id==collection) showSelection(view); };
    auto refresh=[&](ui::FormView& view) {
        std::reverse(catalog.items.begin(),catalog.items.end());
        view.tiles(collection)->setItems(catalog);
        showSelection(view);
    };
    ui::TileOptions options;
    auto editName=[&](ui::Id target) {
        auto* tiles=work.form(1)->tiles(collection);
        auto item=findItem(catalog,target);
        if (item==catalog.items.end()) return;
        tiles->beginRename(item->id,item->name,{
            [&](ui::Id id,const std::wstring& draft) {
                if (draft.find_first_not_of(L" \t")==std::wstring::npos ||
                    std::any_of(catalog.items.begin(),catalog.items.end(),[&](const auto& other) {
                        return other.id!=id && other.name==draft;
                    })) {
                    work.form(1)->setText(status,L"Введите непустое уникальное имя");
                    return false;
                }
                findItem(catalog,id)->name=draft;
                auto& mounted=*work.form(1);
                mounted.tiles(collection)->setItems(catalog);
                showSelection(mounted);
                return true;
            },
            [&](ui::Id){showSelection(*work.form(1));}
        });
    };
    options.multiple=true;
    options.onRenameRequest=editName;
    options.onDrag=[&](ui::TileDragPhase phase,const ui::TileEvent& event) {
        auto& view=*work.form(1);
        if (phase==ui::TileDragPhase::begin) {
            view.setText(status,L"Перенос: "+assetNames(catalog,event.ids)+L" · Отпустите на плитке, чтобы вставить перед ней");
            return;
        }
        if (phase==ui::TileDragPhase::drop && event.target &&
            std::find(event.ids.begin(),event.ids.end(),event.target)==event.ids.end()) {
            std::vector<ui::TileItem> group;
            auto& items=catalog.items;
            auto moved=std::remove_if(items.begin(),items.end(),[&](const ui::TileItem& item) {
                if (std::find(event.ids.begin(),event.ids.end(),item.id)==event.ids.end()) return false;
                group.push_back(item);
                return true;
            });
            items.erase(moved,items.end());
            auto destination=std::find_if(items.begin(),items.end(),[&](const auto& item){return item.id==event.target;});
            items.insert(destination,group.begin(),group.end());
            view.tiles(collection)->setItems(catalog);
            work.setCaptions({assetNames(catalog,event.ids)+L" → "+findItem(catalog,event.target)->name+L" — Content Browser",{},{},{}});
        }
        showSelection(view);
    };
#ifdef __APPLE__
    const wchar_t* hint=L"Тяните с фона для выделения рамкой · ⌘/Shift — изменить выбор";
#else
    const wchar_t* hint=L"Тяните с фона для выделения рамкой · Ctrl/Shift — изменить выбор";
#endif
    form.content=ui::column({
        ui::toolbar({{refreshList,L"Обновить список",{},L"Изменить порядок ассетов"},
                     {changeSize,L"Размер плиток",{},L"Изменить ширину плиток"},
                     {rename,L"Имя",{},L"Переименовать выбранный ассет"}}),
        ui::label(hint,status),
        ui::tileView(collection,catalog,128,std::move(options))
    });
    form.onAction=[&](ui::FormView& view,ui::Id id) {
        auto* tiles=view.tiles(collection);
        if (id==rename) editName(tiles->selectedId());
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
            auto item=findItem(catalog,tiles->selectedId());
            if (item!=catalog.items.end())
                work.setCaptions({item->name+L" — Content Browser",{},{},{}});
        }
    };
    if (!work.addPanel({1,L"Ассеты",std::move(form)})) return 1;
    if (!work.setCommands({{{L'R'},[&]{refresh(*work.form(1));}},{{L'E'},[&]{editName(work.form(1)->tiles(collection)->selectedId());}}})) return 1;
    return work.run({{1}});
}
