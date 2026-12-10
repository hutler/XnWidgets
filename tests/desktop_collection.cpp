#include "desktop_collection.hpp"
#include <iostream>
#include <numeric>
#include <stdexcept>
using namespace xn::ui;
using namespace xn::ui::detail;
namespace {
void require(bool ok,const char* message) { if (!ok) throw std::runtime_error(message); }
TreeNode node(int parent,int id) { return {parent,std::to_wstring(id),{},{},id}; }
}
int main() {
    try {
        DesktopCollection c;
        require(c.initialize(treeView(1,{node(-1,10),node(0,20),node(1,30),node(0,40),node(-1,50)},2)),"initial tree");
        c.resize(100,44,1);
        require(c.selectedId()==30,"initial tree ID");
        require(c.restore({{10,20},40,12}),"restore viewport");
        auto before=c.viewport();
        require(c.setLabel(50,L"Changed") && c.viewport()->firstVisibleId==before->firstVisibleId,"editing hidden row preserves anchor");
        require(c.setNodes({node(-1,50),node(-1,10),node(1,20),node(1,40)}),"replace tree");
        require(c.selectedId()==20 && c.viewport()->horizontalOffset==12,"nearest ancestor survives");
        require(!c.setNodes({node(-1,10),node(0,10)}) && c.selectedId()==20,"duplicate keys are atomic");
        int queries=0;
        auto getCell=[&](Id id,int col){++queries; return std::to_wstring(id+col);};
        std::vector<Id> ids(100000); std::iota(ids.begin(),ids.end(),1);
        DesktopCollection table;
        require(table.initialize(tableView(2,TableModel::keyed({{L"Number",120},{L"Name",120}},{ids,getCell}))),"100000 rows");
        table.resize(250,110,1); table.selectId(50000);
        int changes=0; table.changed=[&]{++changes;};
        ids.insert(ids.begin(),100001);
        require(table.setRows({ids,getCell}) && table.selectedId()==50000 && !changes && !queries,"insertion preserves selection lazily");
        require(table.refreshRow(50000),"keyed row refresh");
        TilePainter p;
        p.fill=[](auto,auto){}; p.text=[](auto,const auto&,auto){};
        table.paint(p,lightPalette,true);
        require(queries==8,"only visible cells queried");
        ids.erase(ids.begin()+50000);
        require(table.setRows({ids,getCell}) && table.selectedId()==50001,"deletion selects next surviving row");
        table.key(TileKey::end);
        require(table.selectedId()==100000 && changes==1,"native navigation notifies once");
        return 0;
    } catch (const std::exception& e) {std::cerr<<e.what()<<'\n'; return 1;}
}
