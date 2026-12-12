#include "xn/dock.hpp"
#include "xn/extensions/thumbnails.hpp"
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
#include <algorithm>
#include <array>
#include <iterator>
#include <unordered_set>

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
constexpr ui::Id generatedBase=100000;
constexpr int librarySize=10000;
constexpr size_t previewBudget=8*1024*1024;

// Synthetic source. A production tool can submit the same key to its asset service.
thumbnails::Image preview(thumbnails::Key key) {
    const auto id=key.id;
    auto* a=asset(id);
    const auto index=a ? int(a-assets) : id-generatedBase;
    auto image=std::make_shared<ui::Icon>();
    const int size=std::min(256,key.pixels);
    image->width=image->height=size;
    image->pixels.resize(size_t(size)*size);
    const ui::Color base=std::array<ui::Color,5>{0x506273,0xa9835a,0x82949c,0xa89475,0xc3a482}[index%5];
    for (int y=0;y<size;++y) for (int x=0;x<size;++x) {
        const auto grain=(unsigned(x)*1973u+unsigned(y)*9277u+id+unsigned(key.version))*26699u;
        int shade=int((grain^(grain>>8))%25)-12;
        if (index%4==1) shade+=(x+(y/13)%3)%9<2 ? -25 : 4;
        if (index%4==2) shade+=24-std::abs((x+y)%90-45);
        auto channel=[&](int shift){return std::clamp(int((base>>shift)&255)+shade,0,255);};
        image->pixels[size_t(y)*size+x]=0xff000000u|(channel(16)<<16)|(channel(8)<<8)|channel(0);
    }
    return image;
}
ui::TileItems initialItems() {
    ui::TileItems result;
    for (auto& a : assets) result.items.push_back({a.id,a.name,a.type});
    return result;
}
auto findItem(ui::TileItems& catalog,ui::Id id) {
    return std::find_if(catalog.items.begin(),catalog.items.end(),[&](const auto& item){return item.id==id;});
}
std::wstring assetNames(ui::TileItems& catalog,const std::vector<ui::Id>& ids) {
    if (ids.size()>8) return std::to_wstring(ids.size())+L" ассетов";
    std::wstring names;
    for (auto id : ids) {
        if (!names.empty()) names+=L", ";
        names+=findItem(catalog,id)->name;
    }
    return names;
}
}

int runBrowser(bool check) {
    using namespace xn;
    enum : ui::Id { collection=1, refreshList, changeSize, status, rename, folder };
    dock::Workspace work(L"Content Browser");
    thumbnails::Cache cache(previewBudget);
    auto catalog=initialItems();
    std::uint64_t version=1;
    int hits=0;
    catalog.thumbnail=[&](ui::Id id,int pixels) -> thumbnails::Image {
        auto* a=asset(id);
        if (a && std::wstring_view(a->type)==L"Mesh") return {};
        auto image=cache.lookup({id,version,pixels});
        if (check && image) ++hits;
        return image;
    };
    bool large=false,library=false;
    ui::Form form;
    auto showSelection=[&](ui::FormView& view) {
        const auto ids=view.tiles(collection)->selectedIds();
        if (ids.size()>8) {
            view.setText(status,L"Выбрано: "+std::to_wstring(ids.size()));
            return;
        }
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
    std::vector<ui::TileItem> extraAssets;
    auto switchFolder=[&](ui::FormView& view) {
        library=!library;
        cache.clear();
        auto& items=catalog.items;
        if (library) {
            items.reserve(librarySize);
            for (auto& item : extraAssets) items.push_back(std::move(item));
            extraAssets.clear();
            for (int i=int(items.size())+1;i<=librarySize;++i)
                items.push_back({generatedBase+i,L"Swatch "+std::to_wstring(i),L"Texture"});
        } else {
            // Keep renamed entries and their relative order for the next folder visit.
            auto first=std::stable_partition(items.begin(),items.end(),[](const auto& item) {
                return item.id<=generatedBase;
            });
            extraAssets.assign(std::make_move_iterator(first),std::make_move_iterator(items.end()));
            items.erase(first,items.end());
        }
        view.tiles(collection)->setItems(catalog);
        view.setText(status,library ? L"Библиотека · 10 000 ассетов" : L"Образцы · 20 ассетов");
        view.focus(collection);
    };
    auto resizeTiles=[&](ui::TileView& tiles) {
        large=!large;
        cache.clear();
        tiles.setTileWidth(large ? 184 : 128);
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
            const std::unordered_set<ui::Id> moving(event.ids.begin(),event.ids.end());
            auto& items=catalog.items;
            auto moved=std::remove_if(items.begin(),items.end(),[&](const ui::TileItem& item) {
                if (!moving.count(item.id)) return false;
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
                     {rename,L"Имя",{},L"Переименовать выбранный ассет"},
                     {folder,L"10 000",{},L"Переключить образцы и библиотеку из 10 000 ассетов (Ctrl+L)"}}),
        ui::label(hint,status),
        ui::tileView(collection,catalog,128,std::move(options))
    });
    form.onAction=[&](ui::FormView& view,ui::Id id) {
        auto* tiles=view.tiles(collection);
        if (id==rename) editName(tiles->selectedId());
        if (id==folder) switchFolder(view);
        if (id==refreshList) {
            refresh(view);
            view.focus(collection);
        }
        if (id==changeSize) {
            resizeTiles(*tiles);
            view.focus(collection);
        }
        if (id==collection) {
            auto item=findItem(catalog,tiles->selectedId());
            if (item!=catalog.items.end())
                work.setCaptions({item->name+L" — Content Browser",{},{},{}});
        }
    };
    if (!work.addPanel({1,L"Ассеты",std::move(form)})) return 1;
    if (!work.setCommands({{{L'R'},[&]{refresh(*work.form(1));}},
                           {{L'E'},[&]{editName(work.form(1)->tiles(collection)->selectedId());}},
                           {{L'L'},[&]{switchFolder(*work.form(1));}}})) return 1;
    dock::WorkspaceEvents events;
    events.onClosing=[&]{ cache.clear(); };
    std::vector<thumbnails::Request> batch;
    events.onTick=[&] {
        // This demo defers a small batch by one tick, with no filesystem or worker pool.
        // Return results in reverse order and refresh the view just once per batch.
        bool changed=false;
        for (auto it=batch.rbegin();it!=batch.rend();++it)
            if (it->complete(preview(it->key))) changed=true;
        batch.clear();
        if (changed) work.form(1)->tiles(collection)->refresh();
        while (batch.size()<4) {
            auto job=cache.take();
            if (!job) break;
            batch.push_back(std::move(*job));
        }
    };
    if (!check) return work.run({{1}},events);

    // Drive the mounted control by stable IDs and wait for actual paint requests.
    auto requestFor=[&](ui::Id id) -> std::optional<thumbnails::Request> {
        while (auto job=cache.take()) {
            if (job->key.id==id) return job;
            job->complete({});
        }
        return {};
    };
    int step=0, ticks=0, result=1;
    std::optional<thumbnails::Request> held;
    events.onTick=[&] {
        auto& view=*work.form(1);
        auto& tiles=*view.tiles(collection);
        auto finish=[&](int code) { result=code; work.requestClose(); };
        if (++ticks>400 || cache.stats().bytes>previewBudget) return finish(10+step);
        if (step==0) {
            held=cache.take();
            if (!held) return;
            tiles.select(412);
            switchFolder(view);
            if (catalog.items.size()!=librarySize || tiles.selectedId()!=412 ||
                held->complete(preview(held->key))) return finish(21);
            tiles.select(generatedBase+2000);
        } else if (step<=5) {
            const auto target=generatedBase+step*2000;
            if (tiles.selectedId()!=target) return finish(22);
            auto current=requestFor(target);
            if (!current) return;
            if (step<5) {
                current->complete({});
                tiles.select(target+2000);
            } else {
                held=std::move(current);
                refresh(view);
                resizeTiles(tiles);
                if (tiles.selectedId()!=target) return finish(23);
            }
        } else if (step==6 || step==7) {
            auto current=requestFor(held->key.id);
            if (!current) return;
            if (step==6) {
                if (current->key.pixels<=held->key.pixels || held->complete(preview(held->key))) return finish(24);
                held=std::move(current);
                ++version;
            } else {
                if (current->key.version!=version || !current->complete(preview(current->key)) ||
                    held->complete(preview(held->key))) return finish(25);
            }
            tiles.refresh();
        } else if (step==8) {
            if (!hits) return;
            if (tiles.selectedId()!=generatedBase+librarySize || !tiles.select(412)) return finish(26);
            switchFolder(view);
            if (tiles.selectedId()!=412 || catalog.items.size()!=std::size(assets)) return finish(27);
        } else {
            held=cache.take();
            if (held) finish(0);
            return;
        }
        ++step;
    };
    const int exitCode=work.run({{1}},events);
    if (exitCode || result) return exitCode ? exitCode : result;
    return held && !held->complete(preview(held->key)) ? 0 : 28;
}

#ifdef XN_BROWSER_TEST_ENTRY
int runExample() { return runBrowser(false); }
#elif defined(_WIN32)
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR args,int) {
    return runBrowser(std::wstring_view(args)==L"--thumbnail-check");
}
#else
int main(int argc,char** argv) {
    return runBrowser(argc==2 && std::string_view(argv[1])=="--thumbnail-check");
}
#endif
