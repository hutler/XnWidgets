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
        c.resize(45,44,1);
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
        for (int height : {100,110}) {
            DesktopCollection rows;
            const std::vector<Id> keys{11,22,33,44,55,66,77};
            require(rows.initialize(tableView(3,TableModel::keyed({{L"Number",120}},{keys,getCell}))),"pointer table");
            rows.resize(250,height,1);
            std::vector<Id> opened;
            rows.activated=[&]{opened.push_back(rows.selectedId());};
            auto click=[&](bool twice){rows.press(55,93,twice);rows.release();};
            click(false); click(true);
            require(opened==std::vector<Id>{44},"partial row activates the clicked ID");
            click(false);
            require(rows.setRows({{11,22,33,55,44,66,77},getCell}),"sort between clicks");
            click(true);
            require(opened.size()==1 && rows.selectedId()==44,"do not activate sorted neighbour");
            click(false);
            require(rows.setRows({{11,22,33,44,66,77},getCell}),"delete between clicks");
            click(true);
            require(opened.size()==1,"do not activate replacement row");
        }
        DesktopCollection tree;
        require(tree.initialize(treeView(4,{node(-1,1),node(0,2)})),"pointer tree");
        tree.resize(200,100,1);
        int actions=0;
        tree.activated=[&]{++actions;};
        auto twice=[&](int y){tree.press(80,y); tree.release(); tree.press(80,y,true); tree.release();};
        twice(10);
        require(!actions && tree.viewport()->expandedIds==std::vector<Id>{1},"branch double-click expands");
        twice(32);
        require(actions==1 && tree.selectedId()==2,"leaf double-click activates");
        tree.key(TileKey::enter);
        require(actions==2,"Enter activates selection");
        return 0;
    } catch (const std::exception& e) {std::cerr<<e.what()<<'\n'; return 1;}
}
