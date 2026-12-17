#include <xn/extensions/table_tools.hpp>
#include <xn/extensions/testing.hpp>
#include <cstdio>
#include <map>

#define CHECK(x) do { if (!(x)) {std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);return false;} } while (false)

namespace {
using namespace xn;
using namespace xn::table_tools;
using Records=std::map<int,std::vector<std::wstring>>;
constexpr int grid=7;
constexpr Range block{1,1,2,2},anchor{1,1,1,1};

bool same(const std::optional<Range>& a,Range b) {
    return a && a->top==b.top && a->bottom==b.bottom && a->left==b.left && a->right==b.right;
}

bool transactions() {
    Records data{{91,{L"91",L"Other",L"9"}},{80,{L"80",L"Первый",L"1"}},
                 {12,{L"12",L"Second",L"2"}},{44,{L"44",L"Last",L"4"}}};
    auto read=[&](int id,int column){return data.at(id).at(column);};
    auto model=ui::TableModel::keyed({{L"ID",50},{L"Name",120},{L"Count",80}},{{91,80,12,44},read});
    int commits=0,writes=0,singles=0,reports=0,changes=0;
    bool veto=false,replace=false,correctOwner=true;
    std::optional<Result> reported;
    ui::FormView* mounted=nullptr;
    auto cells=std::make_shared<ui::TableCells>();
    cells->describe=[](int,int col) {
        ui::TableCell cell;
        if (col==1) cell.kind=ui::CellKind::text;
        if (col==2) cell.kind=ui::CellKind::number;
        return cell;
    };
    cells->commit=[&](int,int,const std::wstring&){++singles;return L"";};
    model.cells=cells;
    Options options;
    options.validate=[](const Edit& e){return e.value==L"Reserved" ? L"Duplicate name" : L"";};
    options.commit=[&](const std::vector<Edit>& edits)->std::optional<Error> {
        ++commits;
        if (veto) return Error{edits.back().row,edits.back().column,L"Conflict"};
        auto next=data;
        for (const auto& e:edits) next.at(e.id).at(e.column)=e.value;
        data.swap(next);
        ++writes;
        return {};
    };
    options.onPaste=[&](ui::FormView& owner,int id,const Result& result) {
        ++reports;
        correctOwner &= &owner==mounted && id==grid;
        reported=result;
        if (replace && result)
            correctOwner &= owner.setTableRows(id,{{12,44,91,80},read});
    };
    enable(model,std::move(options));
    ui::Form form;
    form.content=ui::tableView(grid,std::move(model),0);
    form.onChange=[&](ui::FormView&,int id){if (id==grid) ++changes;};
    testing::WorkspaceSession app;
    CHECK(app.addPanel({10,L"Catalog",std::move(form)}) && app.open() && app.focusPanel(10));
    auto& s=*app.form(10);
    mounted=&s.view();
    CHECK(s.selectTableRange(grid,block) && changes==1 && s.focus()==grid);
    CHECK(s.view().selectedTableRowId(grid)==12 && same(s.tableRange(grid),block));
    const auto original=data;
    const auto before=s.copyTableTsv(grid);
    CHECK(before==L"Первый\t1\r\nSecond\t2");
    for (Range bad:{Range{},Range{-1,1,1,2},Range{2,1,1,2},Range{1,2,2,1},Range{1,1,4,2},Range{1,1,2,3}})
        CHECK(!s.selectTableRange(grid,bad) && same(s.tableRange(grid),block));
    // The last cell is invalid. No write can escape from the first three.
    auto invalid=s.pasteTableTsv(grid,L"Alpha\t10\nBeta\tbad");
    CHECK(invalid && invalid->error && invalid->error->row==2 && invalid->error->column==2);
    CHECK(reports==1 && reported && reported->error && reported->error->message==invalid->error->message);
    CHECK(!commits && !writes && !singles && data==original && s.copyTableTsv(grid)==before);
    CHECK(same(s.tableRange(grid),block) && changes==1 && correctOwner);
    auto denied=s.pasteTableTsv(grid,L"Alpha\t10\nReserved\t20");
    CHECK(denied && denied->error && denied->error->row==2 && denied->error->column==1 &&
          denied->error->message==L"Duplicate name" && reports==2 && !commits && data==original);
    auto shortRow=s.pasteTableTsv(grid,L"Alpha\t10\nBeta");
    CHECK(shortRow && shortRow->error && shortRow->error->column==2 && reports==3 && !commits);
    const auto valid=L"\"Альфа\tA\"\t10\r\n\"Beta\nB\"\t20";
    auto ok=s.pasteTableTsv(grid,valid);
    CHECK(ok && *ok && same(ok->range,block) && reported && *reported && same(reported->range,block));
    CHECK(commits==1 && reports==4 && writes==1 && !singles && correctOwner);
    CHECK(s.copyTableTsv(grid)==valid && data.at(80)[1]==L"Альфа\tA" && data.at(12)[2]==L"20");
    CHECK(data.at(91)==original.at(91) && data.at(44)==original.at(44));
    veto=true;
    auto conflict=s.pasteTableTsv(grid,*before);
    CHECK(conflict && conflict->error && conflict->error->message==L"Conflict" && reports==5);
    CHECK(commits==2 && writes==1 && s.copyTableTsv(grid)==valid && same(s.tableRange(grid),block));
    veto=false;
    CHECK(s.selectTableRange(grid,anchor));
    CHECK(app.send({dock::KeyboardKind::press,dock::Key::right,0,false,true}));
    CHECK(app.send({dock::KeyboardKind::press,dock::Key::down,0,false,true}));
    CHECK(same(s.tableRange(grid),block) && s.copyTableTsv(grid)==valid);

    // Paste into one cell after a reorder. The current snapshot maps row 1 to ID 44.
    CHECK(s.view().setTableRows(grid,{{91,44,12,80},read}));
    CHECK(same(s.tableRange(grid),{2,2,2,2}) && s.selectTableRange(grid,anchor));
    auto expanded=s.pasteTableTsv(grid,L"X\t5\nY\t6");
    CHECK(expanded && *expanded && same(s.tableRange(grid),block) && s.copyTableTsv(grid)==L"X\t5\r\nY\t6");
    CHECK(data.at(44)[1]==L"X" && data.at(12)[1]==L"Y" && data.at(80)[1]==L"Альфа\tA");
    // A structural change inside onPaste wins over automatic range expansion.
    replace=true;
    CHECK(s.selectTableRange(grid,anchor));
    auto refreshed=s.pasteTableTsv(grid,L"P\t8\nQ\t9");
    CHECK(refreshed && *refreshed && same(refreshed->range,block) && same(s.tableRange(grid),anchor));
    CHECK(s.view().selectedTableRowId(grid)==44 && s.copyTableTsv(grid)==L"P");
    CHECK(correctOwner && commits==4 && writes==3 && reports==7 && !singles);
    return true;
}

bool unavailable() {
    auto model=ui::TableModel::keyed({{L"Value",90}},{{30,10},[](int id,int){return std::to_wstring(id);}});
    auto cells=std::make_shared<ui::TableCells>();
    cells->describe=[](int,int){ui::TableCell cell;cell.kind=ui::CellKind::text;return cell;};
    cells->commit=[](int,int,const std::wstring&){return L"";};
    model.cells=cells;
    auto plain=ui::tableView(1,model,0);
    enable(model); // Copy-only. A missing transaction handler rejects a paste.
    ui::Form f;
    f.content=ui::column({std::move(plain),ui::tableView(grid,std::move(model),-1),ui::textField(8,L"Other")});
    testing::Session s(std::move(f));
    s.view().focus(8);
    const Range first{0,0,0,0};
    for (int id:{1,8,999}) {
        CHECK(!s.selectTableRange(id,first) && !s.tableRange(id));
        CHECK(!s.copyTableTsv(id) && !s.pasteTableTsv(id,L"X") && s.focus()==8);
    }
    CHECK(!s.tableRange(grid) && !s.copyTableTsv(grid) && !s.pasteTableTsv(grid,L"X"));
    CHECK(s.selectTableRange(grid,first) && s.copyTableTsv(grid)==L"30");
    auto rejected=s.pasteTableTsv(grid,L"X");
    CHECK(rejected && rejected->error && s.copyTableTsv(grid)==L"30");
    CHECK(s.beginCell(grid,30,0) && !s.selectTableRange(grid,{1,0,1,0}));
    CHECK(!s.copyTableTsv(grid) && !s.pasteTableTsv(grid,L"X") && s.draft(grid)->value==L"30");
    s.cancelCell(grid);
    s.view().setEnabled(grid,false);
    CHECK(!s.copyTableTsv(grid) && !s.pasteTableTsv(grid,L"X") && !s.selectTableRange(grid,first));
    return true;
}
}
int main() {return transactions() && unavailable() ? 0 : 1;}
