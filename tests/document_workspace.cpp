#include "xn/extensions/document_tabs.hpp"
#ifdef _WIN32
#include "win32_demo.hpp"
#endif
#include <iostream>

namespace {
using namespace xn;
using document_tabs::Choice;
bool exercise() {
    dock::Workspace work(L"Document workspace");
    Choice response=Choice::cancel;
    int asked=0;
    document_tabs::Tabs tabs({
        [&](int id) { ++asked; return id==71 ? response : Choice::cancel; },
        [](int){ return false; },
        [&](int id){ return work.form(id)->setTextSilently(1,L"original"); }
    });
    for (int id:{71,23,42}) {
        ui::Form page;
        page.content=ui::column({ui::textField(1,L"original")});
        if (!tabs.add(work,{id,L"Page",std::move(page),{}})) return false;
    }
    bool passed=false;
    dock::WorkspaceEvents events;
    events.onOpened=[&] {
        auto check=[&] {
            auto* field=work.form(71);
            const auto group=[&](int active,std::vector<int> order) {
                const auto snapshot=work.tabGroup(71);
                return snapshot.active==active && snapshot.tabs==order;
            };
            if (!field || !group(71,{71,23,42}) || work.moveTab(71,71) || work.moveTab(42,123)) return false;
            field->focus(1);
            if (!field->setTextSilently(1,L"draft") || !tabs.setModified(71)) return false;
            if (!work.moveTab(42,71) || !group(71,{42,71,23}) ||
                !work.moveTab(71,23) || !group(71,{42,23,71})) return false;
            if (work.setPanelVisible(71,false) || asked!=1 || !group(71,{42,23,71}) ||
                work.form(71)!=field || field->text(1)!=L"draft" || !tabs.modified(71)) return false;
            response=Choice::save;
            if (work.setPanelVisible(71,false) || asked!=2 || !work.isPanelVisible(71)) return false;
            response=Choice::discard;
            if (!work.setPanelVisible(71,false) || asked!=3 || tabs.modified(71) || work.moveTab(71,42) ||
                !group(23,{42,23}) || !work.setPanelVisible(71,true)) return false;
            return group(71,{42,23,71}) && work.form(71)==field && field->text(1)==L"original";
        };
        passed=check();
        work.requestClose();
    };
    return work.run({{71,23,42}},events)==0 && passed;
}
}

int main() {
#ifdef _WIN32
    return win32test::onDesktop([](std::wstring&){
        win32test::require(exercise(),"document workspace");
    });
#else
    return exercise() ? 0 : 1;
#endif
}
