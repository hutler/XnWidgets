#include "xn/extensions/command_palette.hpp"
#include "toolbar_icons.hpp"
#include <algorithm>

int runExample() {
    using namespace xn;
    using Entry=ui::MenuEntry;
    using demo::ToolIcon;
    enum { browser=1, details=2 };
    enum { tiles=10, toolsButton, selectedLabel, prefix };
    enum { material=76001, texture, removeAsset, largeTiles, floatBrowser, quit, palette };
    ui::Theme theme;
    theme.mode=ui::ThemeMode::dark;
    dock::Workspace studio(L"Studio Menus",[&]{return theme;});
    ui::TileItems assets{{{101,L"Crate",L"Mesh"},{205,L"Oak",L"Texture"}}};
    int nextId=300;
    bool large=false;
    auto selection=[&] {
        auto* view=studio.form(browser);
        return view ? view->tiles(tiles)->selectedId() : 0;
    };
    auto report=[&](std::wstring text) {
        studio.form(details)->setText(selectedLabel,text);
        studio.setCaptions({text+L" — Studio Menus",L"View",L"Reset Layout",{}});
    };
    auto create=[&](const std::wstring& type) {
        auto* form=studio.form(browser);
        auto* grid=form->tiles(tiles);
        const auto text=form->text(prefix);
        const int key=++nextId;
        auto name=(text.empty() ? type : text)+L" "+std::to_wstring(key);
        assets.items.push_back({key,name,type});
        grid->setItems(assets); grid->select(key); report(name);
    };
    const std::vector<ui::Id> toolbarIds{texture,largeTiles};
    std::function<void()> refreshToolbar, openPalette;
    const commands::Catalog catalog({
        {{material,L"Material",{},{},toolIcon(ToolIcon::material)},[&]{create(L"Material");},{},L"assets"},
        {{texture,L"Texture",{L'T'},L"New texture (Ctrl+T)",toolIcon(ToolIcon::texture)},[&]{create(L"Texture");},{},L"assets"},
        {{removeAsset,L"Delete Asset",{},{},toolIcon(ToolIcon::trash)},[&]{
            const auto key=selection();
            assets.items.erase(std::remove_if(assets.items.begin(),assets.items.end(),
                [key](const auto& asset){return asset.id==key;}),assets.items.end());
            studio.form(browser)->tiles(tiles)->setItems(assets);
            report(L"Asset deleted");
        },[&]{return ui::MenuState{selection()!=0,false};},L"assets"},
        {{largeTiles,L"Large Tiles",{},{},toolIcon(ToolIcon::tiles)},[&]{
            large=!large;
            auto& view=*studio.form(browser);
            view.tiles(tiles)->setTileWidth(large ? 180 : 120);
            refreshToolbar();
        },[&]{return ui::MenuState{true,large};},L"view"},
        {{floatBrowser,L"Float Content Browser"},[&]{studio.floatPanel(browser);},{},L"view"},
        {{quit,L"Quit"},[&]{studio.requestClose();}},
        {{palette,L"Command Palette (Ctrl+P)",{L'P'}},[&]{openPalette();}}
    });
    openPalette=[&]{
        commands::PaletteOptions options;
        options.theme=theme;
        options.launcher=palette;
        options.entries={
            {material,L"New Asset",L"create material создать материал новый ресурс"},
            {texture,L"New Asset",L"create texture создать текстуру текстура новый ресурс"},
            {removeAsset,L"Edit",L"remove удалить ресурс правка"},
            {largeTiles,L"View",L"big icons вид крупные плитки миниатюры"},
            {floatBrowser,L"View",L"detach undock вид отстыковать браузер ресурсов"},
            {quit,L"File",L"exit close файл выход закрыть"}
        };
        commands::showPalette(*studio.form(browser),catalog,options);
    };
    refreshToolbar=[&]{catalog.refreshToolbar(*studio.form(browser),toolbarIds);};
    const auto actions=catalog.menuActions();
    const auto newAsset=Entry::submenu(L"New Asset",{catalog.menuItem(material),catalog.menuItem(texture)},
                                       toolIcon(ToolIcon::add));
    const ui::MenuItems tools{catalog.menuItem(largeTiles),catalog.menuItem(floatBrowser),
                              Entry::separator(),catalog.menuItem(palette)};
    const ui::MenuItems context{newAsset,Entry::separator(),catalog.menuItem(removeAsset)};
    ui::TileOptions options;
    options.onContext=[&](const ui::TileEvent& e) {
        studio.showMenu(browser,{e.pointer.screenX,e.pointer.screenY},context,actions);
    };
    ui::Form content,inspector;
    auto nameField=ui::textField(prefix,L"",48);
    nameField.grow=true;
    content.content=ui::column({
        ui::row({ui::button(toolsButton,L"Tools"),catalog.toolbar(toolbarIds),
                 ui::label(L"Name prefix"),std::move(nameField)}),
        ui::tileView(tiles,assets,120,options)});
    content.onAction=[&](ui::FormView& form,ui::Id id) {
        if (id==toolsButton) {
            if (auto anchor=form.menuAnchor(id)) studio.showMenu(browser,*anchor,tools,actions);
        } else catalog.invoke(id);
    };
    inspector.content=ui::column({ui::label(L"Choose an asset command",selectedLabel)});
    if (!studio.addPanel({browser,L"Content Browser",std::move(content)}) ||
        !studio.addPanel({details,L"Details",std::move(inspector)}) ||
        !studio.setMenuBar({Entry::submenu(L"File",{newAsset,Entry::separator(),catalog.menuItem(quit)}),
                            Entry::submenu(L"Edit",{catalog.menuItem(removeAsset)}),
                            Entry::submenu(L"Tools",tools)},actions) ||
        !studio.setCommands(catalog.shortcuts()) ||
        !studio.setViewMenu(L"View",{details},L"Reset Layout")) return 1;
    return studio.run({{browser,details}});
}
