#include "command_menu.hpp"
#include "xn/ui.hpp"
#include <cstdlib>

int main() {
    using namespace xn;
    using namespace dock::detail;
    using E=ui::MenuEntry;
    auto add=std::make_shared<ui::Icon>(), swatch=std::make_shared<ui::Icon>();
    ui::MenuItems menu{E::submenu(L"New Asset",{E::command(1,L"Locked",swatch),
        E::separator(),E::command(76001,L"Material",swatch)},add)};
    int invoked=0; bool enabled=true;
    ui::MenuActions actions{[&](int id){invoked=id;},[&](int id){return ui::MenuState{id!=1 && enabled,id==76001};}};
    if (!validMenu(menu,true) || validMenu({E::command(0,L"Bad")}) || validMenu({E::separator()},true)) return 1;
    MenuCursor cursor;
    cursor.reset(resolveMenu(menu,actions));
    if (cursor.rows[0].action.icon!=add) return 6;
    cursor.step(1);
    if (!cursor.enter() || cursor.selected!=2 || !cursor.rows[2].checked) return 2;
    if (cursor.rows[0].action.icon!=swatch || cursor.rows[1].action.icon ||
        cursor.rows[2].action.icon!=swatch) return 7;
    cursor.step(-1);
    if (cursor.selected!=2 || !cursor.back() || cursor.selected!=0 || !cursor.enter()) return 3;
    cursor.reset(); // Escape in a nested menu discards the whole stack.
    if (invoked || cursor.back() || !cursor.rows.empty()) return 4;
    cursor.reset(resolveMenu(menu,actions)); cursor.step(1); cursor.enter();
    auto choose=cursor.rows[cursor.selected].action.invoke;
    enabled=false; choose();
    if (invoked || resolveMenu(menu,actions)[0].children[2].selectable()) return 5;
    enabled=true; choose();
    return invoked==76001 ? EXIT_SUCCESS : EXIT_FAILURE;
}
