#include "xn/dock.hpp"
#include <algorithm>

int runExample() {
    using namespace xn;
    using Entry=ui::MenuEntry;
    enum { browser=1, details=2 };
    enum { tiles=10, toolsButton, selectedLabel };
    enum { material=76001, texture, removeAsset, largeTiles, floatBrowser, quit };
    ui::Theme theme;
    theme.mode=ui::ThemeMode::dark;
    dock::Workspace studio(L"Studio Menus",[&]{return theme;});
    ui::TileItems assets{{{101,L"Crate",L"Mesh"},{205,L"Oak",L"Texture"}}};
    int nextId=300;
    bool large=false;
    const auto newAsset=Entry::submenu(L"New Asset",{
        Entry::command(material,L"Material"),Entry::command(texture,L"Texture")});
    const ui::MenuItems tools{Entry::command(largeTiles,L"Large Tiles"),Entry::command(floatBrowser,L"Float Content Browser")};
    const ui::MenuItems context{newAsset,Entry::separator(),Entry::command(removeAsset,L"Delete Asset")};
    auto selection=[&] {
        auto* view=studio.form(browser);
        return view ? view->tiles(tiles)->selectedId() : 0;
    };
    auto report=[&](std::wstring text) {
        studio.form(details)->setText(selectedLabel,text);
        studio.setCaptions({text+L" — Studio Menus",L"View",L"Reset Layout",{}});
    };
    ui::MenuActions actions;
    actions.state=[&](int id) {
        return ui::MenuState{id!=removeAsset || selection()!=0,id==largeTiles && large};
    };
    actions.invoke=[&](int id) {
        auto* grid=studio.form(browser)->tiles(tiles);
        if (id==material || id==texture) {
            const std::wstring type=id==material ? L"Material" : L"Texture";
            const int key=++nextId;
            auto name=type+L" "+std::to_wstring(key);
            assets.items.push_back({key,name,type});
            grid->setItems(assets); grid->select(key); report(name);
        } else if (id==removeAsset) {
            const auto key=selection();
            assets.items.erase(std::remove_if(assets.items.begin(),assets.items.end(),
                [key](const auto& asset){return asset.id==key;}),assets.items.end());
            grid->setItems(assets); report(L"Asset deleted");
        } else if (id==largeTiles) {
            large=!large; grid->setTileWidth(large ? 180 : 120);
        } else if (id==floatBrowser) studio.floatPanel(browser);
        else if (id==quit) studio.requestClose();
    };
    ui::TileOptions options;
    options.onContext=[&](const ui::TileEvent& e) {
        studio.showMenu(browser,{e.pointer.screenX,e.pointer.screenY},context,actions);
    };
    ui::Form content,inspector;
    content.content=ui::column({ui::button(toolsButton,L"Tools"),ui::tileView(tiles,assets,120,options)});
    content.onAction=[&](ui::FormView& form,ui::Id id) {
        if (id==toolsButton) if (auto anchor=form.menuAnchor(id)) studio.showMenu(browser,*anchor,tools,actions);
    };
    inspector.content=ui::column({ui::label(L"Choose an asset command",selectedLabel)});
    if (!studio.addPanel({browser,L"Content Browser",std::move(content)}) ||
        !studio.addPanel({details,L"Details",std::move(inspector)}) ||
        !studio.setMenuBar({Entry::submenu(L"File",{newAsset,Entry::separator(),Entry::command(quit,L"Quit")}),
                            Entry::submenu(L"Edit",{Entry::command(removeAsset,L"Delete Asset")}),
                            Entry::submenu(L"Tools",tools)},actions) ||
        !studio.setViewMenu(L"View",{details},L"Reset Layout")) return 1;
    return studio.run({{browser,details}});
}
