#include "../input_lab.hpp"
#include "../repaint.hpp"
#include "../vector_art.hpp"
#include "catalog.hpp"
#include "editors.hpp"
#include "xn/extensions/command_palette.hpp"
#include "xn/extensions/search_field.hpp"
#include <algorithm>

namespace showcase {
void reapDemos();
namespace {
using namespace ui;
using namespace dock;
enum { query=101, clearQuery, filter, cards, hint, open, summary, choose, restore };
constexpr SearchField search{query,clearQuery};

int gallery(Workspace& app,WorkspaceEvents& labEvents,const std::filesystem::path& directory,bool check) {
    Editors editors;
    demo::VectorPreview vectorArt;
    Page current=controls;
    std::vector<commands::Action> actions;
    commands::PaletteOptions options;
    options.title=L"Галерея XnWidgets";
    options.command=L"Пример";options.section=L"Раздел";options.shortcut=L"Клавиша";
    options.empty=L"Совпадений нет";options.run=L"Показать";options.cancel=L"Отмена";
    options.hint=L"Введите запрос    ·    ↑ ↓ Выбор    ·    Enter Открыть    ·    Esc Отмена";
    std::function<void(Page)> reveal;
    for (auto& item:examples) {
        const auto id=item.page;
        actions.push_back({{id,item.name},[&,id]{reveal(id);}});
        const std::string name=item.program;
        options.entries.push_back({id,categories[item.category],item.aliases+std::wstring(L" ")+
            std::wstring(name.begin(),name.end())});
    }
    commands::Catalog catalog(std::move(actions));
    auto results=[&](std::wstring_view q,int category) {
        TileItems items;
        items.thumbnail=[](Id id,int){return illustration(entry(id)->page);};
        for (auto& match:commands::findCommands(catalog,q,options)) {
            const auto* item=entry(match.id);
            if (category==all || item->category==category)
                items.items.push_back({item->page,item->name,categories[item->category]});
        }
        return items;
    };
    auto filtered=results(L"",all);
    auto view=[&]()->FormView& { return *app.form(library); };
    auto show=[&](Page page) {
        if (page!=current) {
            if (current==lab || current==image) labEvents.onShortcut({27});
            if (app.isPanelVisible(page)) app.setPanelVisible(page,false);
            app.setPanelVisible(page,true);
            app.setPanelVisible(current,false);
            current=page;
        }
        // Control Lab's Run button moves to the image and displays progress.
        if (page!=lab && page!=image) {
            app.setPanelVisible(lab,false);app.setPanelVisible(image,false);
        }
        const auto& item=*entry(page);
        view().setText(hint,item.hint);
        view().setEnabled(open,true);
        const std::string name=item.program;
        view().setText(summary,L"Найдено "+std::to_wstring(filtered.items.size())+L"    /    "+std::wstring(name.begin(),name.end()));
        app.repaint();
    };
    auto refresh=[&](Page preferred) {
        auto& form=view();
        filtered=results(form.text(query),form.selectedIndex(filter));
        auto* grid=form.tiles(cards);
        grid->setItems(filtered);
        if (filtered.items.empty()) {
            form.setEnabled(open,false);
            form.setText(summary,L"Нет совпадений");
            form.setText(hint,L"Измените запрос или выберите «Все разделы».");
            return;
        }
        if (!grid->select(preferred)) grid->select(filtered.items.front().id);
        show(entry(grid->selectedId())->page);
    };
    reveal=[&](Page page) {
        search.setSilently(view(),L"");
        view().setSelectedIndex(filter,all);
        refresh(page);
    };
    auto original=[&] {
        auto* item=entry(view().tiles(cards)->selectedId());
        if (item && !launch(directory,*item)) view().setText(hint,L"Не удалось открыть приложение из папки демо.");
    };
    auto palette=[&] { commands::showPalette(view(),catalog,options); };
    auto position=[&] {
        for (auto& item:examples) if (item.page!=current) app.setPanelVisible(item.page,false);
        return app.dockPanel(library,current,Placement::left);
    };
    auto reset=[&] { if (app.resetLayout()) position(); };
    Form browser;
    browser.padding=12;
    auto choices=comboBox(filter,categories,0);
    choices.grow=true;
    auto inspect=button(choose,L"Палитра   Ctrl+P");
    auto searchBox=search.widget(L"Сброс");
    searchBox.grow=true;
    searchBox.children[0].tooltip=L"Искать по названию, имени компонента или приложения";
    auto grid=tileView(cards,filtered,120);
    grid.minViewportHeight=120;
    auto launchButton=button(open,L"Открыть демо");
    launchButton.tooltip=L"Открыть полный пример в отдельном окне";
    auto primary=std::make_shared<ControlStyle>();
    primary->normal.background=0x187666;primary->normal.text=0xffffff;
    primary->hover.background=0x218879;primary->hover.text=0xffffff;
    primary->pressed.background=0x135e51;primary->pressed.text=0xffffff;
    primary->cornerRadius=5;launchButton.style=primary;
    browser.content=column({
        row({label(L"Поиск"),std::move(searchBox)}),
        row({std::move(choices),std::move(inspect)}),
        std::move(grid),label(L"",hint),
        row({label(L"",summary),space(),std::move(launchButton)})
    },10);
    browser.onChange=[&](FormView& v,Id id) {
        if (search.handleChange(v,id) || id==filter) refresh(current);
        else if (id==cards) {
            if (auto* item=entry(v.tiles(cards)->selectedId())) show(item->page);
            else v.setEnabled(open,false);
        }
    };
    browser.onTextNavigate=[&](FormView& v,Id,int delta) {
        auto& rows=filtered.items;
        if (rows.empty()) return;
        auto it=std::find_if(rows.begin(),rows.end(),[&](auto& row){return row.id==current;});
        const auto index=std::clamp(int(it-rows.begin())+delta,0,int(rows.size())-1);
        auto id=rows[index].id; v.tiles(cards)->select(id);show(entry(id)->page);
    };
    browser.onAction=[&](FormView& v,Id id) {
        if (search.handleAction(v,id)) return;
        if (id==cards || id==open) original();
        if (id==choose) palette();
    };
    if (!app.addPanel({library,L"Каталог",std::move(browser)})) return 1;
    auto repaint=[&]{app.repaint();};
    auto menuPage=[&] {
        Form f;
        f.content=column({label(L"Палитра команд"),button(1,L"Выбрать пример    Ctrl+P"),
            button(2,L"Разделы галереи"),label(L"Esc закрывает меню без выбора.")});
        f.onAction=[&](FormView& v,Id id) {
            if (id==1) palette();
            else if (auto pt=v.menuAnchor(id)) {
                MenuItems groups;
                for (int category=forms;category<=windows;++category) {
                    MenuItems items;
                    for (auto& item:examples) if (item.category==category) items.push_back(catalog.menuItem(item.page));
                    groups.push_back(MenuEntry::submenu(categories[category],std::move(items)));
                }
                app.showMenu(menus,*pt,std::move(groups),catalog.menuActions());
            }
        };
        return f;
    };
    auto add=[&](const Example& item) {
        auto panel=[&](auto content){return app.addPanel({item.page,item.name,std::move(content),illustration(item.page)});};
        switch(item.page) {
        case lab: case image:return true; // Already mounted by withLab.
        case menus:return panel(menuPage());
        case vectors:return panel(vectorArt.surface());
        case repaintDemo:return panel(demo::repaintSurface(app,item.page,0x65e1c6));
        case inputLab:return panel(demo::inputSurface(app));
        case graph:return panel(demo::withHistory(editors.nodes.surface(),editors.graphs,repaint));
        case timeline:return panel(demo::withHistory(editors.timelineEditor.surface(),editors.clips,repaint));
        case gizmo:return panel(demo::gizmoPreview());
        case curve:return panel(editors.bezier.surface());
        case colors:return panel(editors.gradient.surface());
        case rangeBar:return panel(editors.interval());
        default:return panel(formFor(item.page,app,directory));
        }
    };
    std::vector<int> panels{library};
    for (auto& item:examples) {
        if (!add(item)) return 1;
        panels.push_back(item.page);
    }
    using M=MenuEntry;
    if (!app.setMenuBar({M::submenu(L"Галерея",{
            M::command(choose,L"Палитра команд    Ctrl+P"),M::command(open,L"Открыть демо"),
            M::separator(),M::command(restore,L"Сбросить раскладку")})},
            {[&](int id){if(id==choose) palette();else if(id==open) original();else if(id==restore) reset();},
             [&](int id){return MenuState{id!=open || (app.form(library) && view().tiles(cards)->selectedId()!=0),false};}}) ||
        !app.setCommands({{{L'P'},palette},{{L'F'},[&]{view().focus(query);}}})) return 1;
    int result=check?2:0;
    WorkspaceEvents events;
    events.onOpened=[&] {
        if (!position()) {result=3;app.requestClose();return;}
        app.setCaptions({L"XnWidgets  /  Галерея",L"",L"",{{lab,L"Control Lab"},{image,L"Изображение"}},
            WorkspaceCaptions::DockHint{L"Ctrl+F   Поиск     ·     Ctrl+P   Палитра     ·     Двойной щелчок по плитке открывает полное демо",L"Ctrl+F   Поиск"}});
        labEvents.onOpened();
        reveal(controls);
    };
    events.onShortcut=[&](Shortcut key) {
        return (current==lab || current==image) && labEvents.onShortcut(key);
    };
    events.frameIntervalMs=labEvents.frameIntervalMs;
    events.onTick=[&] {
        reapDemos();
        if (current==lab && app.isPanelVisible(image)) reveal(image);
        labEvents.onTick();
        if (!check) return;
        auto verify=[&] {
            auto* grid=view().tiles(cards);
            if (filtered.items.size()!=std::size(examples) || grid->selectedId()!=controls) return 4;
            for (auto& item:examples) {
                if (!std::filesystem::is_regular_file(binary(directory,item))) return 5;
                if (!catalog.invoke(item.page) || !app.isPanelVisible(item.page) ||
                    grid->selectedId()!=item.page || !illustration(item.page)->valid()) return 6;
            }
            view().setText(query,L"кРиВаЯ");
            if (current!=curve || filtered.items.size()!=1) return 7;
            view().setText(query,L"nonsense-test-no-match");
            if (!filtered.items.empty() || grid->selectedId()) return 8;
            view().setText(query,L"gIZmo");
            if (current!=gizmo || grid->selectedId()!=gizmo) return 9;
            reveal(controls);
            auto* fields=app.form(controls);
            fields->setText(input::numeric,L"37");
            if (fields->sliderValue(input::amount)!=37 || fields->progressValue(input::meter)!=37) return 10;
            reveal(docking);
            if (!app.floatPanel(docking) || !app.isPanelFloating(docking)) return 11;
            reset();reveal(controls);
            if (app.isPanelFloating(docking) || app.form(controls)->number(input::numeric)!=37) return 12;
            return 0;
        };
        result=verify();
        app.requestClose();
    };
    return app.run({panels},events) ? 1 : result;
}
}

int run(const std::filesystem::path& directory,bool check) {
    return demo::withLab([&](auto& app,auto& events){return gallery(app,events,directory,check);});
}
} // namespace showcase
