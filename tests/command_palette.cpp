#include "xn/extensions/command_palette.hpp"

using namespace xn;

int main() {
    enum { openProject=75001, openAsset, browser, grid, launcher };
    int calls=0;
    bool enabled=true, russian=false;
    commands::Catalog catalog({
        {{openProject,L"Open"},[]{},{},L"Project"},
        {{openAsset,L"Open",{L'O'}},[&]{++calls;},[&]{return ui::MenuState{enabled,false};},L"Asset"},
        {{browser,L"Open Browser"},[]{}},
        {{grid,L"Grid"},[]{},[]{return ui::MenuState{true,true};}},
        {{launcher,L"Palette"},[]{}}
    },[&](ui::Id id){return russian && id==openAsset ? L"Открыть" : L"";});
    commands::PaletteOptions options;
    options.launcher=launcher;
    options.entries={{openProject,L"",L"открыть проект"},
                     {openAsset,L"Assets",L"open открыть ресурс"},
                     {grid,L"View",L"решётка сетка вид"}};
    auto search=[&](std::wstring_view query){return commands::findCommands(catalog,query,options);};
    auto matches=search(L"  ");
    if (matches.size()!=4 || matches.front().section!=L"Project" || !matches.back().checked) return 1;
    matches=search(L"OpEn");
    if (matches.size()!=3 || matches[0].id!=openProject || matches[1].id!=openAsset ||
        matches[2].id!=browser || matches[1].shortcut.key!=L'O') return 2;
    matches=search(L" bRoWs ");
    if (matches.size()!=1 || matches.front().id!=browser) return 3;
    if (!search(L"project browser").empty()) return 4;
    matches=search(L"  ASSetS   откР ");
    if (matches.size()!=1 || matches.front().id!=openAsset) return 5;
    matches=search(L"РЕШЕТ");
    if (matches.size()!=1 || matches.front().id!=grid || !search(L"zzz").empty()) return 6;
    russian=true;
    matches=search(L"отКРыть");
    if (matches.size()!=2 || matches.front().caption!=L"Открыть" || matches.front().id!=openAsset) return 7;
    const auto selected=matches.front().id;
    enabled=false;
    if (catalog.invoke(selected) || calls || !search(L"Assets").empty()) return 8;
    enabled=true;
    if (!catalog.invoke(selected) || calls!=1) return 9;
    if (!catalog.unbind(openAsset) || !search(L"Assets").empty() || catalog.invoke(selected)) return 10;
    if (!catalog.bind(openAsset,[&]{calls+=3;}) || search(L"Assets").size()!=1 ||
        !catalog.invoke(selected) || calls!=4) return 11;
    return 0;
}
