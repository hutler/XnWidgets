#pragma once
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace xn::ui {
// Native desktop coordinates: physical pixels on Windows/X11, screen points on macOS.
struct MenuPoint { int x, y; };
struct MenuEntry {
    int id = 0;
    std::wstring caption;
    std::vector<MenuEntry> children;
    static MenuEntry command(int id, std::wstring caption) { return {id,std::move(caption),{}}; }
    static MenuEntry submenu(std::wstring caption, std::vector<MenuEntry> items) {
        return {0,std::move(caption),std::move(items)};
    }
    static MenuEntry separator() { return {}; }
};
using MenuItems = std::vector<MenuEntry>;
struct MenuState { bool enabled = true, checked = false; };
struct MenuActions {
    std::function<void(int)> invoke;
    std::function<MenuState(int)> state; // Optional. Queried on opening and before execution.
};
}
