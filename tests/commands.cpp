#include "xn/extensions/commands.hpp"
#include <stdexcept>
#include <string>

using namespace xn;

template<class F> bool rejects(F operation, const char* diagnostic) {
    try { operation(); }
    catch (const std::invalid_argument& error) {
        return std::string(error.what()).find(diagnostic) != std::string::npos;
    }
    return false;
}

int main() {
    enum { save = 76001, toggle, quit };
    int saves = 0;
    bool document = false, checked = false, russian = false;
    commands::Action write{{save, L"Save", {L's'}}, [&] { ++saves; },
        [&] { return ui::MenuState{document, false}; }, L"document"};
    write.item.icon = std::make_shared<ui::Icon>();
    commands::Catalog catalog({write,
        {{toggle, L"Grid", {L'S', true, false, true}}, [&] { checked = !checked; },
            [&] { return ui::MenuState{true, checked}; }, L"view"},
        {{quit, L"Quit"}, [] {}}}, [&](int id) {
            return russian && id == save ? L"\u0421\u043e\u0445\u0440\u0430\u043d\u0438\u0442\u044c" : L"";
        });
    auto menu = catalog.menuActions();
    const auto keys = catalog.shortcuts();
    auto bar = catalog.toolbar({save, toggle});
    if (catalog.menuItem(save).icon != write.item.icon || bar.children[0].icon != write.item.icon) return 20;
    if (catalog.list().size() != 3 || catalog.list(L"document").size() != 1 ||
        catalog.list(L"view").front().id != toggle || !catalog.list(L"absent").empty()) return 1;
    if (keys.size() != 2 || keys[0].shortcut.key != L'S' || !keys[1].shortcut.shift ||
        bar.children[0].shortcut.key || bar.children[0].enabled || menu.state(save).enabled) return 2;
    document = true;
    if (!menu.state(save).enabled || catalog.menuItem(save).caption != L"Save") return 3;
    // The document disappears while a popup is being tracked.
    document = false;
    menu.invoke(save);
    keys[0].invoke();
    if (catalog.invoke(save) || catalog.invoke(0) || menu.state(99).enabled || saves) return 4;
    document = true;
    menu.invoke(save);
    if (saves != 1 || !catalog.invoke(bar.children[0].id) || saves != 2) return 5;
    keys[0].invoke();
    if (saves != 3 || menu.state(toggle).checked) return 6;
    keys[1].invoke();
    russian = true;
    bar = catalog.toolbar({save, toggle});
    if (!menu.state(toggle).checked || bar.children[1].text != L"\u2713 Grid" ||
        catalog.menuItem(save).caption != L"\u0421\u043e\u0445\u0440\u0430\u043d\u0438\u0442\u044c" ||
        bar.children[0].text != catalog.menuItem(save).caption || !bar.children[0].enabled) return 7;
    russian = false;
    if (catalog.list().front().caption != L"Save") return 8;
    if (!rejects([&] { commands::Catalog c({write, write}); }, "Duplicate command ID 76001") ||
        !rejects([&] { commands::Catalog c({write, {{toggle, L"Conflict", {L'S'}}, [] {}}}); },
                 "76001 and 76002")) return 9;
    if (!rejects([] { commands::Catalog c({{{0, L"No ID"}, [] {}}}); }, "Invalid command") ||
        !rejects([] { commands::Catalog c({{{1, L"Missing"}, {}}}); }, "Invalid command") ||
        !rejects([] { commands::Catalog c({{{1, L"Typing", {L'A', false}}, [] {}}}); }, "shortcut") ||
        !rejects([] { commands::Catalog c({{{1, L"Invalid", {L'!'}}, [] {}}}); }, "shortcut") ||
        !rejects([&] { catalog.toolbar({save, save}); }, "Duplicate toolbar") ||
        !rejects([&] { catalog.menuItem(99); }, "Unknown menu")) return 10;
    auto detached = commands::Catalog({write}).menuActions();
    detached.invoke(save);
    return saves == 4 ? 0 : 11;
}
