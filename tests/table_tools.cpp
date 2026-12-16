#include <xn/extensions/table_tools.hpp>
#include "desktop_collection.hpp"
#include <iostream>
#include <map>
#include <stdexcept>

namespace {
using namespace xn;
using namespace xn::table_tools;
using Rows=std::map<ui::Id,std::vector<std::wstring>>;
void check(bool ok,const char* message) { if (!ok) throw std::runtime_error(message); }
void run() {
    Rows rows{{90,{L"90",L"Первый",L"Готов",L"1",L"0"}},{10,{L"10",L"Second",L"Черновик",L"2.5",L"1"}},
              {41,{L"41",L"Third",L"Черновик",L"3",L"1"}}};
    int queries=0,transactions=0,singles=0;
    auto get=[&](ui::Id id,int col){++queries;return rows.at(id).at(col);};
    auto model=ui::TableModel::keyed({{L"ID",40},{L"Name",90},{L"Status",100},{L"Number",80},{L"Flag",60}},
                                      {{90,10,41},get});
    auto cells=std::make_shared<ui::TableCells>();
    cells->describe=[](ui::Id,int c) {
        ui::TableCell cell;
        cell.kind=c==1 ? ui::CellKind::text : c==2 ? ui::CellKind::choice :
                  c==3 ? ui::CellKind::number : c==4 ? ui::CellKind::check : ui::CellKind::readOnly;
        cell.options={L"Готов",L"Черновик"};
        return cell;
    };
    cells->commit=[&](auto...){++singles;return L"";};
    model.cells=cells;
    Options handlers;
    handlers.validate=[](const Edit& e){return e.value==L"deny" ? L"Reserved" : L"";};
    bool veto=false;
    handlers.commit=[&](const std::vector<Edit>& changes)->std::optional<Error> {
        ++transactions;
        if (veto) return Error{changes.back().row,changes.back().column,L"Conflict"};
        auto next=rows;
        for (const auto& e:changes) next.at(e.id).at(e.column)=e.value;
        rows.swap(next);
        return {};
    };
    const Range block{0,1,1,2},anchor{0,1,0,1};
    check(copy(model,block)==L"Первый\tГотов\r\nSecond\tЧерновик" && queries==4,"TSV display order");
    check(!copy(model,{0,-1,0,1}) && !copy(model,{0,0,3,1}),"invalid copy");
    const auto original=rows;
    auto reject=[&](Range destination,std::wstring_view text,int row,int column) {
        auto result=paste(model,destination,text,handlers);
        check(!result && result.error->row==row && result.error->column==column && rows==original,
              "error must identify destination and leave data intact");
    };
    reject(block,L"New\tЧерновик\nOther\tUnknown",1,2);
    reject(anchor,L"New\tЧерновик\r\ndeny\tГотов",1,1);
    reject(anchor,L"New\tЧерновик\nOther",1,2);
    reject(anchor,L"\"unclosed",0,1);
    reject(anchor,L"\"name\"extra",0,1);
    reject({0,0,0,0},L"0",0,0);
    reject({2,1,2,1},L"x\ny",3,1);
    reject({0,4,0,4},L"1\t0",0,5);
    reject(block,L"x\tГотов",1,1);
    reject({0,3,0,3},L"2.4\nNaN",1,3);
    reject({0,3,0,3},L"2.4\ttrue",0,4);
    check(!transactions && !singles,"never write during validation");
    veto=true;
    reject(anchor,L"x\tГотов\ny\tЧерновик",1,2);
    veto=false;
    check(transactions==1 && !singles,"one atomic veto");
    auto ok=paste(model,anchor,L"\"a\tb \"\"q\"\"\"\tЧерновик\r\n\"line\nbreak\"\tГотов\r\n",handlers);
    check(ok && ok.range.bottom==1 && ok.range.right==2 && rows.at(90)[1]==L"a\tb \"q\"" &&
          rows.at(10)[1]==L"line\nbreak" && transactions==2,"quotes, tabs, CRLF and stable IDs");
    const auto quoted=copy(model,block);
    check(quoted && paste(model,block,*quoted,handlers) && copy(model,block)==quoted,"lossless round trip");
    check(paste(model,anchor,L"\n",handlers) && rows.at(90)[1].empty(),"empty name");
    check(paste(model,anchor,L"single\tГотов",handlers) && !singles,"valid batch");
    check(paste(model,{0,3,0,3},L" +2.5e1 ",handlers) && !paste(model,{0,3,0,3},L"+-2",handlers),
          "classic numeric syntax");
    enable(model,handlers);
    ui::detail::DesktopCollection table;
    check(table.initialize(ui::tableView(12,model,0)),"initialize");
    table.resize(400,165,1);
    table.press(170,55); table.move(33,60); table.release(60,33);
    check(table.copyCells()==copy(model,block) && table.selectedId()==90,"reverse drag");
    auto before=rows;
    check(!table.pasteCells(L"Alpha\tЧерновик\nBeta\tbad") && rows==before &&
          table.copyCells()==copy(model,block),"mounted atomic rejection");
    check(table.pasteCells(L"Alpha\tЧерновик\nBeta\tГотов") && table.copyCells()==L"Alpha\tЧерновик\r\nBeta\tГотов",
          "mounted transaction");
    table.press(60,33);table.release(60,33);
    table.key(ui::detail::TileKey::right,true);
    table.key(ui::detail::TileKey::down,true);
    check(table.copyCells()==copy(model,block),"Shift arrows");
    table.press(62,77,false,false,true); table.release(62,77);
    check(table.copyCells()==copy(model,{0,1,2,1}),"Shift click");
    check(table.setRows({{41,10,90},get}) && table.selectedId()==41 &&
          table.copyCells()==L"Third","structural refresh resets rectangle to surviving key");
    check(table.pasteCells(L"X\tГотов\nY\tЧерновик") && rows.at(41)[1]==L"X" && rows.at(10)[1]==L"Y" &&
          table.copyCells()==L"X\tГотов\r\nY\tЧерновик","fresh row mapping and pasted rectangle");
    table.select(-1);
    check(!table.copyCells() && !table.pasteCells(L"x"),"empty selection");
}
}
int main() try { run(); } catch (const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
