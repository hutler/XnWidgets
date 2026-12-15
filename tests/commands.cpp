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
    if (saves != 4) return 11;

    // Real adapters are built just once. A copied catalog controls all of them.
    auto copy = catalog;
    int updates = 0;
    auto listener = copy.observe([&] {
        ++updates;
        bar = catalog.toolbar({save, toggle});
    });
    auto owner = std::make_shared<int>(0);
    std::weak_ptr<int> weakInvoke = owner;
    auto status = std::make_shared<ui::MenuState>(ui::MenuState{false, true});
    std::weak_ptr<ui::MenuState> weakState = status;
    if (!copy.bind(save, [owner] { ++*owner; }, [status] { return *status; })) return 12;
    if (!catalog.isBound(save) || !menu.state(save).checked || bar.children[0].enabled ||
        bar.children[0].text != L"\u2713 Save" || updates != 1) return 13;
    keys[0].invoke();
    menu.invoke(save);
    if (*owner || updates != 1 || catalog.invoke(save)) return 14;
    status->enabled = true;
    catalog.refresh();
    if (!bar.children[0].enabled || updates != 2) return 15;
    keys[0].invoke();
    menu.invoke(save);
    if (!copy.invoke(bar.children[0].id) || *owner != 3 || updates != 5) return 16;
    status.reset();
    owner.reset();
    if (!catalog.unbind(save) || catalog.isBound(save) || !weakInvoke.expired() || !weakState.expired()) return 17;
    if (menu.state(save).enabled || menu.state(save).checked || bar.children[0].enabled ||
        bar.children[0].text != L"Save" || updates != 6 || copy.unbind(save)) return 18;
    keys[0].invoke();
    menu.invoke(save);
    if (copy.invoke(save) || copy.bind(0, [] {}) || copy.unbind(99) || updates != 6) return 19;
    if (!catalog.bind(save, [&] { ++saves; }) || copy.bind(save, {}) ||
        !menu.state(save).enabled || menu.state(save).checked || !bar.children[0].enabled) return 21;
    keys[0].invoke();
    if (saves != 5 || updates != 8 || catalog.context(save) != L"document") return 22;
    listener.reset();
    catalog.refresh();
    if (updates != 8) return 23;

    // Self-removal keeps the current callback alive until return. Nested
    // replacements are observed together after the outer command completes.
    bool ran = false;
    auto captured = std::make_shared<int>(7);
    weakInvoke = captured;
    copy.bind(save, [&, captured] {
        copy.unbind(save);
        catalog.bind(toggle, [&] { ++saves; });
        ran = !weakInvoke.expired() && *captured == 7 && !catalog.isBound(save);
    });
    captured.reset();
    auto subscription = catalog.observe([&] { ++updates; });
    keys[0].invoke();
    if (!ran || !weakInvoke.expired() || updates != 9) return 24;
    keys[1].invoke();
    if (saves != 6 || updates != 10) return 25;

    // A listener can leave or join while processing a notification.
    int first = 0, second = 0;
    std::shared_ptr<commands::Catalog::Subscription> other;
    auto observed = catalog.observe([&] {
        ++first;
        other.reset();
        other = catalog.observe([&] { ++second; });
    });
    other = catalog.observe([&] { ++second; });
    catalog.refresh();
    if (first != 1 || second != 0) return 26;
    observed.reset();
    catalog.refresh();
    if (first != 1 || second != 1) return 27;

    // Replacing a live binding releases both captures, even when adapters survive.
    owner = std::make_shared<int>(0);
    weakInvoke = owner;
    status = std::make_shared<ui::MenuState>();
    weakState = status;
    catalog.bind(toggle, [owner] { ++*owner; }, [status] { return *status; });
    owner.reset();
    status.reset();
    if (!copy.bind(toggle, [] {}) || !weakInvoke.expired() || !weakState.expired()) return 28;
    return 0;
}
