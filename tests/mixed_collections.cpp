#include "xn/dock.hpp"
#include <iostream>
#ifdef _WIN32
#include "win32_demo.hpp"
#endif

namespace {
bool check() {
    using namespace xn;
    dock::Workspace work(L"Mixed collections");
    auto cell=[](ui::Id id,int) { return std::to_wstring(id); };
    ui::Form form;
    form.content=ui::column({
        ui::row({ui::listBox(1,{L"A",L"B"},0),
                 ui::treeView(2,{{-1,L"Root",{},{},42}},0)}),
        ui::tableView(3,ui::TableModel::keyed({{L"ID",80}},{{7,8},cell})),
        ui::tileView(4,{{{21,L"Crate",L"Mesh"}},{}})});
    if (!work.addPanel({1,L"First",form}) || !work.addPanel({2,L"Copy",form})) return false;
    bool ok=false;
    dock::WorkspaceEvents events;
    events.onOpened=[&] {
        auto* a=work.form(1);
        auto* b=work.form(2);
        if (a && b && a->tiles(4) && b->tiles(4)) {
            a->setSelectedIndex(1,1);
            ok=a->selectedIndex(1)==1 && b->selectedIndex(1)==0 &&
               a->setSelectedTreeId(2,42) && a->setTreeText(2,42,L"Renamed") &&
               a->setSelectedTableRowId(3,8) && a->setTableRows(3,{{8,7},cell}) &&
               a->tiles(4)->select(21) && !b->tiles(4)->selectedId() &&
               !a->tiles(2) && a->selectedTreeId(2)==42 && a->selectedTableRowId(3)==8;
        }
    };
    events.onTick=[&] { work.requestClose(); };
    return work.run({{1,2}},events)==0 && ok;
}
}

int main() {
#ifdef _WIN32
    return win32test::onDesktop([](std::wstring&) {
        win32test::require(check(),"mixed collection form");
    });
#else
    if (check()) return 0;
    std::cerr<<"mixed collection form failed\n";
    return 1;
#endif
}
