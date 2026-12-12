#include "../examples/object-inspector/automation_scenario.hpp"
#include "xn/history.hpp"
#include <map>
#include <stdexcept>

int main() {
    using namespace xn;
    using namespace xn::automation;
    std::map<ui::Id,std::wstring> names{{40,L"Camera"},{70,L"Key light"}};
    ui::Id selected = 40;
    History history;
    bool floating = false, visible = true, showUndo = true;
    int reads = 0, writes = 0;
    ui::PropertySet properties({ui::textProperty(2,L"Name",{
        [&]{ return names.at(selected); },
        [&](const std::wstring& draft) {
            ++writes;
            auto& target = names.at(selected);
            auto old = target;
            target = draft;
            history.record([&,id=selected,old]{ names.at(id) = old; return true; },
                           [&,id=selected,draft]{ names.at(id) = draft; return true; });
            return true;
        },
        [](const std::wstring& draft) -> std::wstring { return draft.empty() ? L"Empty name" : L""; }})});
    commands::Catalog commands({
        {{7,L"Undo"},[&]{ history.undo(); },[&]{ return ui::MenuState{history.canUndo(),false}; }},
        {{8,L"Private"},[&]{ ++writes; }}
    });
    Session app({
        {{1,0},Kind::panel,L"Objects",[]{ return State{}; }},
        {{1,1},Kind::tree,L"Scene",
            [&]{ State s; s.object = selected; s.nodes = {40,70}; return s; },
            [&](const Action& a){ selected = std::get<Select>(a).node; return Result{}; }},
        {{2,0},Kind::panel,L"Inspector",
            [&]{ State s; s.visible = visible; s.floating = floating; return s; },
            [&](const Action&){ floating = true; return Result{}; }},
        {{2,2},Kind::text,L"Name",
            [&]{ ++reads; State s; s.object = selected; s.value = names.at(selected); return s; },
            [&](const Action& a){
                auto error = properties.editText(2,std::get<Edit>(a).value);
                return error && error->empty() ? Result{} : Result{Error::rejected,error.value_or(L"")};
            }},
        command(commands,7,[&]{ return showUndo; })
    });
    if (int failed = inspector::checkAutomation(app)) return failed;
    if (writes != 1 || names.at(40) != L"Camera" || names.at(70) != L"Key light") return 21;
    auto s = app.snapshot();
    if (s.find({0,8}) || app.perform(s,{0,8},Invoke{}).error != Error::unknown ||
        app.perform(s,{2,2},Invoke{}).error != Error::forbidden ||
        app.perform(s,{2,2},Edit{L""}).message != L"Empty name" ||
        app.perform(s,{2,2},Edit{std::wstring(L"A\0B",3)}).error != Error::rejected) return 22;
    // A user selected a different object, without going through the automation session.
    selected = 40;
    if (app.perform(s,{2,2},Edit{L"wrong"}).error != Error::stale) return 23;
    selected = 70;
    app.invalidate();
    if (app.perform(s,{2,2},Edit{L"wrong"}).error != Error::stale) return 24;
    auto current = app.snapshot();
    visible = showUndo = false;
    int before = reads;
    auto hidden = app.snapshot();
    if (hidden.find({2,0}) || hidden.find({2,2}) || hidden.find({0,7}) ||
        app.perform(current,{2,2},Edit{L"secret"}).error != Error::forbidden ||
        app.perform(current,{0,7},Invoke{}).error != Error::forbidden ||
        reads != before || writes != 1 || history.canUndo()) return 25;
    Binding p{{1,0},Kind::panel,L"Panel",[]{ return State{}; }};
    try { Session duplicate({p,p}); return 26; } catch (const std::invalid_argument&) {}
    try { Session orphan({{{2,1},Kind::tree,L"Tree",p.read}}); return 27; } catch (const std::invalid_argument&) {}
    return 0;
}
