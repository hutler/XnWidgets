#include "tile_grid.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>
using namespace xn::ui;
using namespace xn::ui::detail;
void require(bool ok,const char* why){ if (!ok) throw std::runtime_error(why); }
int main() {
    try {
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
        grid.click(145,20,false);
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
        grid.click(15,15,true);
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
