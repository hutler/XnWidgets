#include "xn/extensions/command_palette.hpp"
#include "toolbar_icons.hpp"
#include <algorithm>

int runExample() {
    using namespace xn;
    using Entry=ui::MenuEntry;
    using demo::ToolIcon;
    enum { browser=1, details=2 };
    enum { tiles=10, toolsButton, selectedLabel, prefix };
    enum { material=76001, texture, removeAsset, largeTiles, floatBrowser, quit, palette,
           editDocument, referenceDocument, closeDocument };
    ui::Theme theme;
    theme.mode=ui::ThemeMode::dark;
    dock::Workspace studio(L"Studio Menus",[&]{return theme;});
    struct Document {
        std::wstring name;
        ui::TileItems assets;
        bool writable,large;
        ui::Id selected=0;
        std::wstring draft;
    };
    Document workshop{L"Workshop",{{{101,L"Crate",L"Mesh"},{205,L"Oak",L"Texture"}}},true,false};
    Document reference{L"Reference (read-only)",{{{401,L"Slate",L"Material"},{402,L"Stone",L"Texture"}}},false,true};
    Document* active=&workshop;
    int nextId=300;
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
        active->assets.items.push_back({key,name,type});
        grid->setItems(active->assets); grid->select(key); report(name);
    };
    auto writable=[&]{return ui::MenuState{active && active->writable,false};};
    // This command belongs to one document. Rebind the existing ID on a switch.
    auto toggleSize=[&](Document& doc) {
        return [&] {
            doc.large=!doc.large;
            studio.form(browser)->tiles(tiles)->setTileWidth(doc.large ? 180 : 120);
            report(doc.name+(doc.large ? L" / Large tiles" : L" / Small tiles"));
        };
    };
    auto sizeState=[](Document& doc) {
        return [&]{return ui::MenuState{true,doc.large};};
    };
    const std::vector<ui::Id> toolbarIds{texture,largeTiles};
    const std::vector<ui::Id> documentIds{editDocument,referenceDocument,closeDocument};
    std::function<void()> openPalette;
    std::function<void(Document*)> activate;
    commands::Catalog catalog({
        {{material,L"Material",{},{},toolIcon(ToolIcon::material)},[&]{create(L"Material");},writable,L"assets"},
        {{texture,L"Texture",{L'T'},L"New texture (Ctrl+T)",toolIcon(ToolIcon::texture)},[&]{create(L"Texture");},writable,L"assets"},
        {{removeAsset,L"Delete Asset",{},{},toolIcon(ToolIcon::trash)},[&]{
            auto& assets=active->assets;
            const auto key=selection();
            assets.items.erase(std::remove_if(assets.items.begin(),assets.items.end(),
                [key](const auto& asset){return asset.id==key;}),assets.items.end());
            studio.form(browser)->tiles(tiles)->setItems(assets);
            report(L"Asset deleted");
        },[&]{return ui::MenuState{writable().enabled && selection()!=0,false};},L"assets"},
        {{largeTiles,L"Large Tiles",{L'L'},L"Toggle tile size",toolIcon(ToolIcon::tiles)},
            toggleSize(workshop),sizeState(workshop),L"view"},
        {{floatBrowser,L"Float Content Browser"},[&]{studio.floatPanel(browser);},{},L"view"},
        {{quit,L"Quit"},[&]{studio.requestClose();}},
        {{palette,L"Command Palette (Ctrl+P)",{L'P'}},[&]{openPalette();}},
        {{editDocument,workshop.name,{L'1'},L"Open Workshop"},[&]{activate(&workshop);},
            [&]{return ui::MenuState{true,active==&workshop};},L"Document"},
        {{referenceDocument,reference.name,{L'2'},L"Open Reference"},[&]{activate(&reference);},
            [&]{return ui::MenuState{true,active==&reference};},L"Document"},
        {{closeDocument,L"Close Document",{L'0'}},[&]{activate(nullptr);},
            [&]{return ui::MenuState{active!=nullptr,false};},L"Document"}
    });
    activate=[&](Document* next) {
        auto& form=*studio.form(browser);
        auto* grid=form.tiles(tiles);
        if (active) {
            active->selected=grid->selectedId();
            active->draft=form.text(prefix);
        }
        active=next;
        if (next) catalog.bind(largeTiles,toggleSize(*next),sizeState(*next));
        else catalog.unbind(largeTiles);
        grid->setItems(next ? next->assets : ui::TileItems{});
        grid->select(next ? next->selected : 0);
        grid->setTileWidth(next && next->large ? 180 : 120);
        form.setTextSilently(prefix,next ? next->draft : L"");
        form.setEnabled(prefix,writable().enabled);
        report(next ? next->name : L"No document");
    };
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
    auto updates=catalog.observe([&] {
        if (auto* form=studio.form(browser)) {
            catalog.refreshToolbar(*form,toolbarIds);
            catalog.refreshToolbar(*form,documentIds);
        }
    });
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
    auto collection=ui::tileView(tiles,active->assets,120,options);
    collection.minViewportHeight=64; // Leave both toolbars accessible in a short floating window.
    content.content=ui::column({
        ui::row({ui::button(toolsButton,L"Tools"),catalog.toolbar(toolbarIds),
                 ui::label(L"Name prefix"),std::move(nameField)}),
        std::move(collection),
        ui::row({ui::label(L"Document"),catalog.toolbar(documentIds),ui::space()})});
    content.onAction=[&](ui::FormView& form,ui::Id id) {
        if (id==toolsButton) {
            if (auto anchor=form.menuAnchor(id)) studio.showMenu(browser,*anchor,tools,actions);
        } else catalog.invoke(id);
    };
    inspector.content=ui::column({ui::label(L"Choose an asset command",selectedLabel)});
    if (!studio.addPanel({browser,L"Content Browser",std::move(content)}) ||
        !studio.addPanel({details,L"Details",std::move(inspector)}) ||
        !studio.setMenuBar({Entry::submenu(L"File",{newAsset,Entry::separator(),
                                catalog.menuItem(editDocument),catalog.menuItem(referenceDocument),
                                catalog.menuItem(closeDocument),Entry::separator(),catalog.menuItem(quit)}),
                            Entry::submenu(L"Edit",{catalog.menuItem(removeAsset)}),
                            Entry::submenu(L"Tools",tools)},actions) ||
        !studio.setCommands(catalog.shortcuts()) ||
        !studio.setViewMenu(L"View",{details},L"Reset Layout")) return 1;
    return studio.run({{browser,details}});
}
