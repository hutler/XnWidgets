#include "xn/ui.hpp"
#include <iostream>
#include <stdexcept>
xn::ui::Form galleryForm();
namespace {
using namespace xn::ui;
Id control(const Widget& w,Type type,std::wstring_view caption={}) {
    if (w.type==type && (caption.empty() || w.text==caption)) return w.id;
    for (const auto& c:w.children) if (auto id=control(c,type,caption)) return id;
    return 0;
}
}
int galleryProbe() {
    using namespace xn::ui;
    auto f=galleryForm();
    auto table=control(f.content,Type::table),tabsId=control(f.content,Type::tabs);
    auto add=control(f.content,Type::button,L"Добавить…"),edit=control(f.content,Type::button,L"Изменить…");
    auto remove=control(f.content,Type::button,L"Удалить");
    if (!table || !tabsId || !add || !edit || !remove) return 1;
    auto action=std::move(f.onAction);
    f.menus.push_back({L"Test",{{900,L"Next",{L'G'}}}});
    f.title=L"Gallery probe";
    int step=0;
    bool passed=false;
    f.onAction=[&](FormView& v,Id id) {
        if (id!=900) {action(v,id); return;}
        switch (++step) {
        case 1:
            v.setSelectedIndex(tabsId,1);
            if (!v.setSelectedTableRowId(table,99990)) break;
            action(v,add);
            if (v.selectedTableRowId(table)!=99990 || !v.setSelectedTableRowId(table,100001) || v.selectedIndex(table)!=99990) break;
            v.setTitle(L"Added"); return;
        case 2:
            action(v,edit);
            if (v.selectedTableRowId(table)!=100001) break;
            v.focus(table);
            v.setTitle(L"Renamed"); return;
        case 3:
            if (!v.setSelectedTableRowId(table,100001)) break;
            action(v,edit); // The driver verifies the saved name and cancels this edit.
            action(v,remove);
            passed=v.selectedTableRowId(table)==99991 && v.selectedIndex(table)==99990;
            break;
        }
        if (!passed) std::cerr<<"Gallery failed at step "<<step<<'\n';
        v.close();
    };
    return run(std::move(f)) || !passed;
}
#ifndef __APPLE__
int main() { return galleryProbe(); }
#endif
