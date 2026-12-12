#pragma once
#include "xn/extensions/automation.hpp"

namespace inspector {
// Same public contract for the mounted application and the display-free test model.
// Return the failed step as a process exit code. No platform events or coordinates.
inline int checkAutomation(xn::automation::Session& app) {
    using namespace xn::automation;
    constexpr Key objects{1,1}, panelKey{2,0}, name{2,2}, undoKey{0,7};
    constexpr xn::ui::Id light = 70;
    const std::wstring next = L"Rim light \u0411";
    auto initial = app.snapshot();
    if (initial.entries().size() != 5 || initial.find({2,3}) || initial.find({1,4}) ||
        !initial.find(panelKey) || initial.find(panelKey)->state.floating) return 10;
    if (app.perform(initial,{2,3},Edit{L"private"}).error != Error::unknown ||
        app.perform(initial,objects,Select{9999}).error != Error::unknown ||
        app.perform(initial,{1,0},Float{}).error != Error::forbidden ||
        app.perform(initial,undoKey,Invoke{}).error != Error::disabled) return 11;
    if (!app.perform(initial,objects,Select{light})) return 12;
    if (app.perform(initial,name,Edit{L"stale"}).error != Error::stale) return 13;
    auto selected = app.snapshot();
    const auto* field = selected.find(name);
    if (!field || field->state.object != light || field->state.value != L"Key light" ||
        !selected.find(objects) || selected.find(objects)->state.object != light) return 14;
    if (app.perform(selected,name,Edit{L"bad\nname"}).error != Error::rejected ||
        app.perform(selected,name,Edit{std::wstring(257,L'x')}).error != Error::rejected) return 15;
    if (!app.perform(selected,name,Edit{next})) return 16;
    auto edited = app.snapshot();
    if (!edited.find(name) || edited.find(name)->state.value != next ||
        !app.perform(edited,panelKey,Float{})) return 17;
    auto detached = app.snapshot();
    if (!detached.find(panelKey) || !detached.find(panelKey)->state.floating ||
        !detached.find(name) || detached.find(name)->state.object != light ||
        detached.find(name)->state.value != next) return 18;
    if (!app.perform(detached,undoKey,Invoke{})) return 19;
    auto restored = app.snapshot();
    if (!restored.find(name) || restored.find(name)->state.object != light ||
        restored.find(name)->state.value != field->state.value ||
        !restored.find(undoKey) || restored.find(undoKey)->actionable) return 20;
    return 0;
}
} // namespace inspector
