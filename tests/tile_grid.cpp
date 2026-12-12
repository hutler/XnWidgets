#include "tile_grid.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>
using namespace xn::ui;
using namespace xn::ui::detail;
void require(bool ok,const char* why){ if (!ok) throw std::runtime_error(why); }
void groupGestures() {
    auto options=std::make_shared<TileOptions>();
    options->multiple=true;
    std::vector<TileDragPhase> phases;
    TileEvent last,menu;
    options->onDrag=[&](TileDragPhase phase,const TileEvent& event){phases.push_back(phase);last=event;};
    options->onContext=[&](const TileEvent& event){menu=event;};
    TileGrid grid(options);
    grid.resize(850,240,1);
    TileItems rows;
    for (Id id : {11,22,33,44,55,66}) rows.items.push_back({id,L"Asset",{}});
    grid.setItems(rows);
    auto click=[&](int x,bool toggle=false,bool range=false) {
        grid.press({x,20},toggle,range);
        grid.release({x,20});
    };
    click(150); click(420,false,true); click(284,true);
    require(grid.selectedIds()==std::vector<Id>{22,44} && grid.anchorId()==33,"toggle out of Shift range");
    grid.context({150,20,800,400});
    require(menu.ids==grid.selectedIds() && menu.target==22 && menu.pointer.screenX==800,"context keeps group");
    grid.press({150,20}); grid.move({152,20});
    require(phases.empty(),"click jitter does not start drag");
    grid.move({570,20});
    require(phases==std::vector<TileDragPhase>{TileDragPhase::begin} && last.ids==menu.ids,"drag captures whole group");
    std::reverse(rows.items.begin(),rows.items.end());
    grid.setItems(rows);
    require(grid.selectedIds()==std::vector<Id>{44,22} && grid.anchorId()==33,"reorder preserves anchor and members");
    grid.release({20,20});
    require(phases.back()==TileDragPhase::drop && last.ids==menu.ids && last.target==66,"release uses original IDs and current target");
    grid.press({284,20}); grid.move({20,20}); grid.cancel(); grid.release({20,20});
    require(phases.size()==4 && phases.back()==TileDragPhase::cancel && grid.selectedIds().size()==2,"cancel suppresses drop");
    grid.press({284,20}); grid.move({20,20});
    rows.items.erase(rows.items.begin()+2); // 44, the pressed asset.
    rows.items.erase(rows.items.begin()+2); // 33, the range anchor.
    grid.setItems(rows);
    require(phases.back()==TileDragPhase::cancel && grid.selectedIds()==std::vector<Id>{22}
            && grid.selectedId()==22 && grid.anchorId()==22,"removal cancels stale drag and repairs selection");
    grid.context({150,20});
    require(menu.ids==std::vector<Id>{55} && grid.selectedId()==55,"context on unselected asset replaces selection");
    grid.key(TileKey::end,true);
    require(grid.anchorId()==55 && grid.selectedIds()==std::vector<Id>{55,22,11},"Shift+End extends from anchor");
    click(150);
    require(grid.selectedIds()==std::vector<Id>{55},"plain click on group member collapses on release");
}
void marqueeSelection() {
    auto options=std::make_shared<TileOptions>();
    options->multiple=true;
    TileGrid grid(options); // A form can select with a box without installing drag callbacks.
    TileItems items;
    for (Id id=1;id<=30;++id) items.items.push_back({id,L"Tile",{}});
    grid.resize(430,240,1);
    grid.setItems(items);
    int changes=0;
    grid.changed=[&]{ ++changes; };
    grid.select(2);
    const auto initialChanges=changes;
    grid.press({136,116}); // Start in a gap, then drag up and left.
    grid.move({8,8});
    bool outline=false,preview=false;
    TilePainter painter{[&](TileRect r,Color color) {
        if (r.x==8 && r.y==8 && r.w==129 && color==lightPalette.accent) outline=true;
        if (r.x==6 && r.y==6 && color==lightPalette.selection) preview=true;
    },[](auto,const auto&,auto){},[](auto,const auto&,auto){}};
    grid.paint(painter,lightPalette,true);
    require(outline && preview && changes==initialChanges,"visible box preview is silent");
    grid.move({141,126}); // Touch the second column and second row.
    grid.release({141,126});
    require(grid.selectedIds()==std::vector<Id>{2,5} && changes==initialChanges+1,"partial intersections commit once");
    grid.press({2,2},false,true); grid.move({9,8}); grid.release({9,8});
    require(grid.selectedIds()==std::vector<Id>{1,2,5},"Shift box adds to selection");
    grid.press({2,2},true); grid.move({141,8}); grid.release({141,8});
    require(grid.selectedIds()==std::vector<Id>{5},"Ctrl box toggles from the starting set");
    grid.press({2,2}); grid.move({400,220}); grid.cancel(); grid.release({400,220});
    require(grid.selectedIds()==std::vector<Id>{5} && !grid.tracking(),"cancel keeps the original selection");
    grid.press({2,2}); grid.move({40,180}); grid.setItems(items); grid.release({40,180});
    require(grid.selectedIds()==std::vector<Id>{5},"snapshot replacement abandons preview");
    grid.press({2,2}); grid.move({14,20}); grid.scroll(2); grid.release({14,20});
    require(grid.selectedIds()==std::vector<Id>{1,4,7},"scrolling keeps the origin attached to its content row");
    grid.press({2,2}); grid.release({3,2});
    require(grid.selectedIds().empty() && grid.anchorId()==0,"plain click on the background clears selection");
    TileGrid single;
    single.resize(430,240,1); single.setItems(items); single.select(9);
    single.press({2,2}); single.move({300,150}); single.release({300,150});
    require(single.selectedId()==9,"single selection keeps its existing behavior");
}
void inlineRename() {
    TileGrid grid;
    TileItems items;
    for (Id id : {11,22,33,44,55,66,77,88}) items.items.push_back({id,L"Tile",{}});
    grid.resize(600,600,1);
    grid.setItems(items);
    grid.select(11);
    TileRect bounds{};
    int opened=0,closed=0,cancelled=0,attempts=0;
    grid.openEditor=[&](TileRect r,const std::wstring& draft) {
        require(draft==L"Initial","initial text reaches native host");
        bounds=r; ++opened; return true;
    };
    grid.positionEditor=[&](TileRect r){bounds=r;};
    grid.closeEditor=[&]{++closed;};
    TileRename events{
        [&](Id id,const std::wstring& value) {
            require(id==33,"commit uses stable ID");
            ++attempts;
            if (value.empty()) return false;
            // Studio can replace a temporary ID with a permanent one from inside the transaction.
            grid.setItems({});
            return true;
        },
        [&](Id){++cancelled;}
    };
    require(!grid.beginRename(9,L"Initial",events) && !grid.beginRename(11,L"two\nlines",events),"reject invalid request");
    require(grid.beginRename(33,L"Initial",events) && !grid.beginRename(22,L"Initial",events),"only one editor");
    require(grid.selectedId()==11 && bounds.x>200,"arbitrary ID without changing selection");
    grid.submitRename(L"");
    require(grid.editingId()==33 && attempts==1 && !closed,"rejection keeps editor mounted");
    grid.resize(300,600,1);
    require(bounds.x<40 && bounds.y>120,"reflow follows edited tile");
    grid.resize(450,900,1.5);
    require(bounds.h==27 && bounds.y>200,"label uses scaled layout geometry");
    std::reverse(items.items.begin(),items.items.end());
    grid.setItems(items);
    require(opened==1 && grid.editingId()==33 && bounds.x>200,"snapshot reorder moves same editor");
    grid.submitRename(L"Renamed");
    require(!grid.editingId() && closed==1 && !cancelled && attempts==2,"successful replacement closes once");
    grid.setItems(items);
    grid.beginRename(44,L"Initial",events);
    grid.setItems({});
    require(cancelled==1 && closed==2 && !grid.editingId(),"removed target cancels once");
}
void nameDoubleClick() {
    // Exercise the public factory without enabling any other tile option.
    {
        int renamed=0,opened=0;
        TileOptions renameOnly;
        renameOnly.onRenameRequest=[&](Id id){renamed=id;};
        auto widget=tileView(1,{{{42,L"Crate",L"Texture"}},{}},128,renameOnly);
        auto mount=tileFactory.load();
        require(mount!=nullptr,"tileView supplies a native host factory");
        auto copy=widget;
        auto tiles=mount(widget);
        auto second=mount(copy);
        tiles->resize(300,240,1);
        tiles->activated=[&]{++opened;};
        tiles->press({20,80},false,false,true); tiles->release({20,80});
        require(renamed==42 && !opened,"factory preserves standalone rename callback");
        require(tiles->selectedId()==42 && !second->selectedId() && second->select(42),
                "copied descriptions mount independent selection on the same initial items");
        tiles->press({20,20},false,false,true); tiles->release({20,20});
        tiles->key(TileKey::enter);
        require(opened==2,"preview and Enter activate with rename-only options");
    }
    auto options=std::make_shared<TileOptions>();
    options->multiple=true;
    TileGrid grid(options);
    grid.resize(300,240,1);
    grid.setItems({{{11,L"One",{}},{22,L"Two",{}},{33,L"Three",{}}},{}});
    std::vector<Id> requests;
    int activations=0;
    grid.activated=[&]{++activations;};
    auto twice=[&](TilePointer point,bool toggle=false,bool range=false) {
        grid.press(point,toggle,range,true);
        grid.release(point);
    };
    twice({160,84});
    require(activations==1,"name activates by default");
    options->onRenameRequest=[&](Id id) {
        require(grid.selectedId()==id && !grid.tracking(),"request gets clicked selection without mouse capture");
        requests.push_back(id);
    };
    twice({160,84}); // Name of second tile.
    twice({160,20}); // Preview.
    twice({160,100}); // Type caption below the name.
    twice({136,84}); // Gap.
    twice({160,84},true);
    twice({160,84},false,true);
    grid.key(TileKey::enter);
    require(requests==std::vector<Id>{22} && activations==4,"only plain label double-click requests edit");
    grid.resize(390,600,1.5); // One column. The second name is now on row two.
    twice({30,298});
    require(requests==std::vector<Id>{22,22},"scaled and wrapped label targets stable ID");
}
int main() {
    try {
        groupGestures();
        marqueeSelection();
        inlineRename();
        nameDoubleClick();
        TileGrid grid;
        TileItems rows;
        std::vector<Id> requested;
        for (int i=1;i<=200;++i) rows.items.push_back({i*7,L"Name",L"Texture"});
        rows.thumbnail=[&](Id id,int pixels)->std::shared_ptr<const Icon>{
            require(pixels>0,"positive thumbnail size"); requested.push_back(id); return {};
        };
        int changes=0,opens=0;
        grid.changed=[&]{++changes;};
        grid.activated=[&]{++opens;};
        grid.resize(430,240,1);
        require(grid.setItems(rows) && requested.empty(),"loading is lazy");
        TilePainter p{[](auto,auto){},[](auto,const auto&,auto){},[](auto,const auto&,auto){}};
        grid.paint(p,lightPalette,false);
        require(requested.size()==6 && requested.front()==7,"only visible rows request images");
        grid.press({145,20});
        grid.release({145,20});
        require(grid.selectedId()==14 && changes==1 && !opens,"click selects second asset");
        grid.key(TileKey::down);
        require(grid.selectedId()==35,"three columns at wide width");
        grid.resize(285,240,1);
        grid.key(TileKey::down);
        require(grid.selectedId()==49,"two columns at narrower width");
        std::reverse(rows.items.begin(),rows.items.end());
        require(grid.setItems(rows) && grid.selectedId()==49 && changes==3,"silent stable selection after reorder");
        grid.key(TileKey::enter);
        require(opens==1,"Enter activates selection");
        require(!grid.setItems({{{1,L"A",{}},{1,L"B",{}}},{}}) && grid.selectedId()==49,"reject duplicate IDs atomically");
        grid.key(TileKey::home);
        grid.press({15,15},false,false,true);
        grid.release({15,15});
        require(opens==2 && grid.selectedId()==1400,"double click activates");
        grid.scroll(1000);
        require(grid.hit(15,15)!=1400,"wheel scrolls");
        grid.setTileWidth(220);
        grid.key(TileKey::end);
        require(grid.selectedId()==7,"End reaches last item after density change");
        require(!grid.setItems({{{0,L"Invalid",{}}},{}}) && grid.selectedId()==7,"zero ID rejected");
        rows.items.pop_back();
        require(grid.setItems(rows) && grid.selectedId()==0,"removing one selected asset clears its selection");
        grid.setItems({});
        require(!grid.selectedId() && !grid.hit(15,15),"clear removes selection");
        grid.resize(0,0,1.5);
        grid.paint(p,lightPalette,false);
    } catch (const std::exception& e){ std::cerr<<e.what()<<'\n'; return 1; }
}
