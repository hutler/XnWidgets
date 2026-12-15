#include "xn/extensions/document_tabs.hpp"
#include "dock_tab.hpp"
#include <iostream>
#include <stdexcept>

namespace {
using namespace xn;
using namespace xn::document_tabs;
void check(bool ok,const char* why) { if (!ok) throw std::runtime_error(why); }

void order() {
    Node group;
    group.tabs={7,99,4,8};
    group.hidden={99};
    group.active=4;
    dock::detail::TabPolicy policy;
    for (int id:{7,99,4,8,11}) policy.actions[id].reorderable=true;
    check(policy.reordered(group,7,8)==std::vector<int>({4,99,8,7}) &&
          group.tabs.front()==7,"preview is reversible");
    check(policy.move(group,7,8) && group.active==4 && group.tabs[1]==99,"move a background tab");
    check(policy.move(group,7,4) && group.active==4 && group.tabs.front()==7,"move left");
    check(policy.move(group,4,7) && group.active==4 && group.tabs.front()==4,"move active");
    check(!policy.move(group,4,4) && !policy.move(group,99,7) && !policy.move(group,4,11) &&
          !policy.move(group,4,99),"no-op, missing and hidden slots");
    policy.actions[7].reorderable=false;
    check(!policy.move(group,4,7) && !policy.move(group,7,4),"ordinary panels do not opt in");
    auto snapshot=dock::detail::visibleGroup(&group);
    check(snapshot.active==4 && snapshot.tabs==std::vector<int>({4,7,8}),"visible order");
}

void decisions() {
    int asked=0,saved=0,discarded=0;
    bool ok=false;
    Choice choice=Choice::cancel;
    Tabs* current=nullptr;
    Tabs t({
        [&](Id id) {
            ++asked;
            check(!current->confirmClose(id) && !current->confirmExit() && !current->save(id),"nested request");
            return id==30 ? Choice::cancel : choice;
        },
        [&](Id id){ ++saved; return id==17 && ok; },
        [&](Id){ ++discarded; return ok; }
    });
    current=&t;
    check(!t.add(0,L"A") && !t.add(17,L"") && t.add(17,L"A") && !t.add(17,L"B") &&
          t.add(30,L"A") && !t.setModified(31) && !t.confirmClose(31),"stable keys");
    check(t.confirmClose(17) && !asked && t.caption(17)==L"A","clean");
    check(t.setModified(17) && t.caption(17)==L"* A" && t.caption(30)==L"A","dirty marker by ID");
    check(!t.confirmClose(17) && t.modified(17) && !saved && !discarded,"veto");
    choice=Choice::save;
    check(!t.confirmClose(17) && saved==1 && t.modified(17),"failed save");
    ok=true;
    check(t.confirmClose(17) && saved==2 && !t.modified(17) && t.caption(17)==L"A","saved");
    choice=Choice::discard;
    t.setModified(17); t.setModified(30);
    check(!t.confirmExit() && !discarded && t.modified(17) && t.modified(30),"exit cancelled later");
    ok=false;
    check(!t.confirmClose(17) && t.modified(17),"failed restore");
    ok=true;
    check(t.confirmClose(17) && discarded==2 && !t.modified(17),"discard");
    Tabs unbound({});
    check(unbound.add(1,L"A") && unbound.setModified(1) && !unbound.confirmClose(1) &&
          !unbound.confirmExit() && !unbound.save(1),"no implicit data loss");
}
}
int main() try { order(); decisions(); }
catch (const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
