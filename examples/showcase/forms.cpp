#include "catalog.hpp"
#include "notes_catalogs.hpp"
#include "../object_properties.hpp"
#include "../toolbar_icons.hpp"
#ifdef XN_SHOWCASE_SKINS
#include "xn/extensions/skins.hpp"
#endif
#include <algorithm>
#include <stdexcept>

namespace showcase {
using namespace ui;
namespace {
Form inputs() {
    using namespace input;
    Form f;
    auto slide=slider(amount,0,100,65);
    slide.grow=true;
    auto restore=button(reset,L"Сбросить значение");
    restore.tooltip=L"Вернуть ползунок и поле к 65";
    auto fields=column({
        groupBox(L"Ввод",column({
            propertyGrid({{L"Имя",textField(title,L"Лесная сцена")},
                          {L"Режим",comboBox(mode,{L"Обычный",L"Каркас",L"Без освещения"},0)}},78),
            row({std::move(slide),numberField(numeric,65,{0,100,1})}),
            progressBar(meter,65),
            flow({std::move(restore),toggleButton(enabled,L"Включено",true)})
        },10)),
        groupBox(L"Выбор",column({
            flow({checkBox(mixed,L"Смешанное значение",CheckState::mixed),
                  checkBox(shadows,L"Тени",true)}),
            row({radioButton(small,L"Мелкие",true,true),radioButton(large,L"Крупные",false)})
        })),
        groupBox(L"Оформление",column({comboBox(theme,{L"Системная",L"Тёмная",L"Светлая"},0),
            colorPicker(accent,L"Акцент",darkPalette.accent)}))
    },12);
    f.content=scrollArea(std::move(fields));
    f.onAction=[](FormView& v,Id id) {
        if (id!=reset) return;
        v.setTextSilently(numeric,L"65");v.setSliderValue(amount,65);v.setProgressValue(meter,65);
    };
    f.onChange=[](FormView& v,Id id) {
        if (id==amount) {
            auto value=v.sliderValue(amount).value_or(0);
            v.setTextSilently(numeric,std::to_wstring(value));
            v.setProgressValue(meter,value);
        } else if (id==numeric) {
            if (auto value=v.number(numeric);value && *value>=0 && *value<=100) {
                int n=int(std::lround(*value));
                v.setSliderValue(amount,n); v.setProgressValue(meter,n);
            }
        } else if (id==enabled) {
            for (auto field:{amount,numeric,reset}) v.setEnabled(field,v.checked(enabled));
            v.setText(enabled,v.checked(enabled)?L"Включено":L"Выключено");
        } else if (id==theme || id==accent) {
            Theme style;
            auto i=v.selectedIndex(theme);
            style.mode=i==1 ? ThemeMode::dark : i==2 ? ThemeMode::light : ThemeMode::system;
            if (auto color=v.colorValue(accent)) style.dark.accent=style.light.accent=*color;
            v.setTheme(style);
        }
    };
    return f;
}

Form inspector() {
    namespace props=demo::properties;
    std::vector<demo::ObjectProperties> objects{{L"Камера",1,true,0x55b89a},{L"Свет",2,true,0xffbe66},
                                              {L"Фон",.5,false,0x8c88ef}};
    std::vector<TreeNode> nodes;
    for (const auto& obj:objects) nodes.push_back({-1,obj.name,demo::toolIcon(demo::ToolIcon::material),{},int(nodes.size())+1});
    Form f;
    f.content=splitter(0,Axis::vertical,treeView(1,std::move(nodes),0),
        scrollArea(column({props::editors(objects[0],110),label(L"",2)})),{.3,72,100});
    f.onChange=[objects=std::move(objects),loading=false](FormView& v,Id field) mutable {
        const auto key=v.selectedTreeId(1);
        if (!key || loading) return;
        auto& object=objects.at(key-1);
        if (field==1) {
            loading=true;props::load(v,object);loading=false;v.setText(2,L"");
        } else {
            auto change=props::edit(object,v,field);
            v.setText(2,change==props::Edit::invalidScale?props::scaleHint:L"");
            if (field==props::name) v.setTreeText(1,key,object.name.empty()?L"Без имени":object.name);
        }
    };
    return f;
}

Form note(bool translate) {
    Form f;
    i18n::Catalog tr("ru");
    std::string error;
    if (!tr.add("ru",notes::ru,error) || !tr.add("en",notes::en,error)) throw std::runtime_error(error);
    auto body=multilineField(4,translate?tr.text("notes.initialBody"):L"Параметры камеры");
    body.grow=true;
    f.content=column({label(translate?tr.text("notes.title"):L"Имя объекта",1),
        textField(2,translate?tr.text("notes.initialTitle"):L"Камера"),
        label(translate?tr.text("notes.text"):L"Описание",3),std::move(body),
        translate?button(5,tr.text("notes.language")):label(L"Камера",5)});
    if (translate) f.onAction=[tr=std::move(tr)](FormView& v,Id) mutable {
        tr.setLanguage(tr.language()=="ru"?"en":"ru");
        v.setText(1,tr.text("notes.title"));v.setText(3,tr.text("notes.text"));v.setText(5,tr.text("notes.language"));
    };
    else f.onChange=[](FormView& v,Id id){ if (id==2) v.setText(5,v.text(id)); };
    return f;
}

Form browsers() {
    Form f;
    TileItems items;
    for (auto& item:examples) items.items.push_back({item.page,item.name,categories[item.category]});
    items.thumbnail=[](int id,int){return illustration(entry(id)->page);};
    TileOptions options;
    options.multiple=true;
    f.content=column({tileView(1,std::move(items),112,std::move(options)),label(L"Выберите плитки",2),
        row({button(3,L"Мельче"),button(4,L"Крупнее")})});
    f.onChange=[](FormView& v,Id id) {
        if (id==1) v.setText(2,L"Выбрано  ·  "+std::to_wstring(v.tiles(1)->selectedIds().size()));
    };
    f.onAction=[](FormView& v,Id id) {
        auto* grid=v.tiles(1);
        if (id==1) {
            if (auto* item=entry(grid->selectedId())) v.setText(2,std::wstring(L"Открыто  ·  ")+item->name);
        } else grid->setTileWidth(id==3?90:152);
    };
    return f;
}

Form countForm(bool bar) {
    Form f;
    auto actions=bar ? toolbar({{1,L"Добавить",{},L"Прибавить единицу",demo::toolIcon(demo::ToolIcon::add)},
        {2,L"Сброс",{},L"Обнулить",demo::toolIcon(demo::ToolIcon::reset)}},ToolbarDisplay::iconsOnly)
        : row({button(1,L"+1"),button(2,L"Сбросить")});
    f.content=column({std::move(actions),label(L"Счётчик  ·  0",3)});
    f.onAction=[count=0](FormView& v,Id id) mutable {
        count=id==1 ? count+1 : 0;
        v.setText(3,L"Счётчик  ·  "+std::to_wstring(count));
    };
    return f;
}
}

Form formFor(Page page,dock::Workspace& app,const std::filesystem::path& directory) {
    Form f;
    switch(page) {
    case controls:return inputs();
    case collections: {
        auto gallery=galleryForm();
        gallery.menus.clear();
        return gallery;
    }
    case properties:return inspector();
    case split:return demo::splitterPreview();
    case text:case localized:return note(page==localized);
    case tiles:return browsers();
    case tools:case counter:return countForm(page==tools);
    case documents:
        f.content=column({label(L"Черновики"),tabs(1,{
            {L"Сцена",multilineField(2,L"Утро в порту"),{}},
            {L"Свет",multilineField(3,L"Солнце над горизонтом"),{}},
            {L"Звук",multilineField(4,L"Шум прибоя"),{}}}),
            label(L"Перетаскивание и закрытие доступны в полном демо.")});
        return f;
    case docking:
        f.content=column({label(L"Перетяните вкладку в другое окно."),
            button(1,L"Отстыковать панель"),button(2,L"Вернуть справа от каталога"),
            label(L"Полное демо открывает сцену и инспектор.")});
        f.onAction=[&app](FormView&,Id id) {
            if (id==1) app.floatPanel(docking);
            else app.dockPanel(docking,library,dock::Placement::right);
        };
        return f;
    case layout: {
        auto a=column({label(L"Папка"),textField(1,L"Models")});
        auto b=column({label(L"Имя"),textField(2,L"Crate")});a.grow=b.grow=true;
        f.content=scrollArea(column({groupBox(L"Строки и колонки",row({a,b})),
            section(3,L"Сетка",grid(2,{button(4,L"Oak"),button(5,L"Metal"),button(6,L"Glass"),button(7,L"Brick")})),
            groupBox(L"Перенос",flow({button(8,L"Scenes"),button(9,L"Textures"),button(10,L"Materials"),button(11,L"Models")})),
            label(L"Models / Crate",12)}));
        f.onAction=[](FormView& v,Id id){
            constexpr const wchar_t* names[]={L"Oak",L"Metal",L"Glass",L"Brick",L"Scenes",L"Textures",L"Materials",L"Models"};
            if(id>=4 && id<=11) v.setText(id<8?2:1,names[id-4]);
        };
        f.onChange=[](FormView& v,Id){v.setText(12,v.text(1)+L" / "+v.text(2));};
        return f;
    }
#ifdef XN_SHOWCASE_SKINS
    case cobalt: {
        f.theme.artwork=skins::load(directory/"extensions/skins/packs/cobalt").artwork;
        f.content=column({textField(1,L"Cobalt"),button(2,L"Основная кнопка"),
            button(3,L"Отключено"),toggleButton(4,L"Скин Cobalt",true)});
        f.content.children[2].enabled=false;
        f.onChange=[theme=f.theme](FormView& v,Id id){ if(id==4) v.setTheme(v.checked(4)?theme:Theme{}); };
        f.onAction=[n=0](FormView& v,Id id) mutable {if(id==2)v.setText(1,L"Cobalt  /  "+std::to_wstring(++n));};
        return f;
    }
#endif
#ifndef _WIN32
    case platform:
        f.content=column({label(L"Размер и масштаб окна"),label(L"100 %",1),slider(2,75,150,100)});
        f.onChange=[](FormView& v,Id){int n=*v.sliderValue(2);v.setScale(n);v.setText(1,std::to_wstring(n)+L" %");};
        return f;
#endif
    default:throw std::logic_error("No form for this page");
    }
}
} // namespace showcase
