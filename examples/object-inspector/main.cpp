#include "automation_scenario.hpp"
#include "xn/dock.hpp"
#include "xn/history.hpp"
#include "xn/properties.hpp"
#include "object_store.hpp"
#include "tree_search.hpp"
#include <algorithm>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace {
using namespace xn;
using inspector::Objects;
constexpr dock::PanelId hierarchyPanel = 1, inspectorPanel = 2;
constexpr ui::Id tree = 1, nameField = 2, visibleField = 3;
constexpr ui::Id searchField = 4, clearSearch = 5, searchLabel = 6;
constexpr ui::Id undo = 7, redo = 8, errorLabel = 9;
constexpr auto searchCaption = L"&Search by name";
constexpr ui::Id rootId = 10, cameraId = 40, lightId = 70;

Objects sceneObjects() {
    constexpr ui::Id set = 100, foreground = 110, background = 210;
    Objects objects{{cameraId, {L"Camera", true}}, {lightId, {L"Key light", false}},
                    {set, {L"Set dressing", true}}, {foreground, {L"Foreground", true, set}},
                    {background, {L"Background", true, set}}};
    for (auto group : {foreground, background}) {
        for (int i = 1; i <= 48; ++i)
            objects.emplace(group + i, inspector::Object{L"Prop " + std::to_wstring(i), true, group});
    }
    return objects;
}

std::vector<ui::TreeNode> treeNodes(const Objects& objects) {
    std::vector<ui::TreeNode> nodes{{-1, L"Scene", {}, {}, rootId}};
    std::map<ui::Id,int> rows{{rootId,0}};
    for (const auto& [id, object] : objects) {
        rows.emplace(id,static_cast<int>(nodes.size()));
        nodes.push_back({rows.at(object.parent ? object.parent : rootId),
                         object.name.empty() ? L"(unnamed)" : object.name, {}, {}, id});
    }
    return nodes;
}
}

namespace {
void reportError(const wchar_t* message) {
#ifdef _WIN32
    MessageBoxW(nullptr,message,L"Object Inspector",MB_ICONERROR);
#else
    std::fwprintf(stderr,L"Object Inspector: %ls\n",message);
#endif
}
}
int runInspector(xn::dock::Workspace& workspace,const std::filesystem::path& directory,xn::dock::WorkspaceEvents events,
                 bool check) {
    if (!check && directory.empty()) {
        reportError(L"Could not locate the local user profile.");
        return 1;
    }
    const auto propertiesFile = directory / L"objects.ini";
    const auto viewFile = directory / L"view.ini";
    Objects objects = sceneObjects();
    if (!check) inspector::loadObjects(propertiesFile, objects);
    bool propertiesChanged = false;
    const ui::Id saved = check ? cameraId : inspector::loadSelection(viewFile, cameraId);
    ui::Id selected = saved == 0 || saved == rootId || objects.count(saved) ? saved : cameraId;
    if (!check && !workspace.setLayoutFile(directory / L"layout.xndock")) return 1;

    std::optional<inspector::TreeLocation> beforeSearch;
    std::wstring query;
    History history;
    auto updateButtons = [&] {
        for (auto panel : {hierarchyPanel, inspectorPanel}) {
            if (auto* view = workspace.form(panel)) {
                view->setEnabled(undo,history.canUndo());
                view->setEnabled(redo,history.canRedo());
            }
        }
    };
    auto rename = [&](ui::Id id, const std::wstring& name) {
        auto* view = workspace.form(hierarchyPanel);
        auto object = objects.find(id);
        if (!view || object == objects.end()) return false;
        const auto label = name.empty() ? L"(unnamed)" : name;
        if (beforeSearch) {
            auto rows = treeNodes(objects);
            for (auto& node : rows) if (node.id == id) { node.text = label; break; }
            auto matches = inspector::findByName(std::move(rows),query,selected,true);
            if (!view->setTreeNodes(tree,std::move(matches.rows))) return false;
        } else if (!view->setTreeText(tree,id,label)) return false;
        object->second.name = name;
        propertiesChanged = true;
        return true;
    };
    auto visibility = [&](ui::Id id, bool value) {
        auto object = objects.find(id);
        if (object == objects.end()) return false;
        object->second.visible = value;
        propertiesChanged = true;
        return true;
    };
    auto editValue = [&](const auto& apply, auto old, auto next, int group) {
        const ui::Id id = selected;
        if (!apply(id,next)) return false;
        history.record([apply,id,old]{ return apply(id,old); },
                       [apply,id,next]{ return apply(id,next); },group);
        updateButtons();
        return true;
    };
    ui::PropertySet properties({
        ui::textProperty(nameField,L"&Name",{
            [&]{ return objects.at(selected).name; },
            [&](const std::wstring& name){ return editValue(rename,objects.at(selected).name,name,nameField); },
            [](const std::wstring& name) -> std::wstring {
                if (name.size() > inspector::nameLimit || name.find_first_of(L"\r\n") != name.npos)
                    return L"Use a single line of up to 256 characters.";
                return {};
            }},inspector::nameLimit),
        ui::flagProperty(visibleField,L"&Visible",{
            [&]{ return objects.at(selected).visible; },
            [&](bool value){ return editValue(visibility,objects.at(selected).visible,value,0); }},L"Show object")
    });
    auto syncInspector = [&](ui::FormView& view) {
        const auto next = view.selectedTreeId(tree);
        if (next != selected) history.endGroup();
        selected = next;
        auto* inspector = workspace.form(inspectorPanel);
        if (!inspector) return;
        properties.load(*inspector,objects.count(selected) != 0);
        inspector->setText(errorLabel,L"");
    };
    auto replay = [&](bool backwards) {
        if (backwards ? history.undo() : history.redo()) {
            if (auto* view = workspace.form(hierarchyPanel)) syncInspector(*view);
        }
        updateButtons();
    };
    commands::Catalog catalog({
        {{undo,L"Undo",{L'Z'},L"Undo document edit"},[&]{ replay(true); },
            [&]{ return ui::MenuState{history.canUndo(),false}; }},
        {{redo,L"Redo",{L'Y'},L"Redo document edit"},[&]{ replay(false); },
            [&]{ return ui::MenuState{history.canRedo(),false}; }}
    });
    auto historyButtons = [&]{ return ui::toolbar(catalog.list()); };
    ui::Form hierarchy;
    auto nodes = treeNodes(objects);
    const auto row = std::find_if(nodes.begin(), nodes.end(), [selected](const auto& node) { return node.id == selected; });
    const int selectedRow = row == nodes.end() ? -1 : static_cast<int>(row - nodes.begin());
    auto searchBox = ui::textField(searchField,L"");
    searchBox.grow = true;
    auto clear = ui::button(clearSearch,L"Clear");
    clear.enabled = false;
    hierarchy.content = ui::column({ui::label(searchCaption,searchLabel), ui::row({std::move(searchBox),std::move(clear)}),
                                    ui::treeView(tree,std::move(nodes),selectedRow),historyButtons()});
    hierarchy.onChange = [&](ui::FormView& view, ui::Id control) {
        if (control == tree) { syncInspector(view); return; }
        if (control != searchField) return;
        auto nextQuery = view.text(searchField);
        if (nextQuery == query) return;
        const auto currentId = view.selectedTreeId(tree);
        if (!beforeSearch) {
            auto viewport = view.treeViewport(tree);
            if (!viewport) { view.setTextSilently(searchField,query); return; }
            beforeSearch = inspector::TreeLocation{currentId,std::move(*viewport)};
        }
        auto rows = treeNodes(objects);
        bool noMatches = false;
        ui::Id target = beforeSearch->selected;
        auto viewport = beforeSearch->viewport;
        if (!nextQuery.empty()) {
            auto matches = inspector::findByName(std::move(rows),nextQuery,currentId);
            target = matches.selected;
            viewport = std::move(matches.viewport);
            rows = std::move(matches.rows);
            noMatches = rows.empty();
        }
        if (!view.setTreeNodes(tree,std::move(rows))) {
            if (query.empty()) beforeSearch.reset();
            view.setTextSilently(searchField,query);
            return;
        }
        query = std::move(nextQuery);
        view.setSelectedTreeId(tree,target);
        view.setTreeViewport(tree,viewport);
        if (query.empty()) beforeSearch.reset();
        view.setEnabled(clearSearch,!query.empty());
        view.setText(searchLabel,noMatches ? L"&Search by name (no matches)" : searchCaption);
        syncInspector(view); // Programmatic changes to the keyed tree are silent.
    };
    auto actionHandler = [&](ui::FormView& view, ui::Id action) {
        if (action == clearSearch) {
            view.setText(searchField,L"");
            view.focus(searchField);
        } else catalog.invoke(action);
    };
    hierarchy.onAction = actionHandler;

    ui::Form inspector;
    inspector.content = ui::column({properties.grid(),ui::label(L"",errorLabel),historyButtons()});
    inspector.onAction = actionHandler;
    inspector.onChange = [&](ui::FormView& view, ui::Id control) {
        if (!objects.count(selected)) return;
        if (auto error = properties.edit(view,control)) view.setText(errorLabel,*error);
    };

    if (!workspace.addPanel({hierarchyPanel, L"Objects", std::move(hierarchy)}) ||
        !workspace.addPanel({inspectorPanel, L"Inspector", std::move(inspector)})) return 1;
    const auto savedViewport = check ? std::optional<ui::TreeViewport>{} : inspector::loadViewport(viewFile);
    std::optional<ui::TreeViewport> finalViewport;
    events.onOpened = [&] {
        if (auto* view = workspace.form(hierarchyPanel)) {
            if (savedViewport) view->setTreeViewport(tree,*savedViewport);
            syncInspector(*view);
        }
        updateButtons();
    };
    if (check) {
        // Use the real mounted forms, with no user profile, persistence or input transport.
        int outcome = 1;
        events.onTick = [&] {
            auto* hierarchyView = workspace.form(hierarchyPanel);
            auto* inspectorView = workspace.form(inspectorPanel);
            if (hierarchyView && inspectorView &&
                workspace.dockPanel(inspectorPanel,hierarchyPanel,dock::Placement::right)) {
                automation::Session app({
                    automation::panel(workspace,hierarchyPanel,L"Objects"),
                    automation::tree(*hierarchyView,{hierarchyPanel,tree},L"Scene",[&] {
                        std::vector<ui::Id> ids;
                        for (const auto& pair : objects) ids.push_back(pair.first);
                        return ids;
                    },syncInspector),
                    automation::panel(workspace,inspectorPanel,L"Inspector",true),
                    automation::text(*inspectorView,{inspectorPanel,nameField},L"Name",properties,
                                     [&]{ return objects.count(selected) ? selected : 0; }),
                    automation::command(catalog,undo)
                });
                outcome = inspector::checkAutomation(app);
                if (!outcome && (workspace.form(inspectorPanel) != inspectorView || selected != lightId ||
                    objects.at(lightId).name != L"Key light" || !history.canRedo())) outcome = 21;
                // An outstanding draft in an unexposed control must survive an automated edit.
                inspectorView->setChecked(visibleField,true);
                if (!outcome && (!app.perform(app.snapshot(),{inspectorPanel,nameField},automation::Edit{L"Fill"}) ||
                    !inspectorView->checked(visibleField) || objects.at(lightId).visible ||
                    !app.perform(app.snapshot(),{0,undo},automation::Invoke{}))) outcome = 22;
            }
            workspace.requestClose();
        };
        const int result = workspace.run({{hierarchyPanel},{inspectorPanel}},events);
        return result ? result : outcome;
    }
    events.onClosing = [&] {
        if (beforeSearch) {
            selected = beforeSearch->selected;
            finalViewport = beforeSearch->viewport;
        } else if (auto* view = workspace.form(hierarchyPanel)) {
            selected = view->selectedTreeId(tree);
            finalViewport = view->treeViewport(tree);
        }
    };
    const int result = workspace.run({{hierarchyPanel}, {inspectorPanel}},events);
    const bool propertiesSaved = !propertiesChanged || inspector::saveObjects(propertiesFile, objects);
    const bool viewChanged = finalViewport && (!savedViewport || selected != saved ||
        finalViewport->expandedIds != savedViewport->expandedIds || finalViewport->firstVisibleId != savedViewport->firstVisibleId ||
        finalViewport->horizontalOffset != savedViewport->horizontalOffset);
    const bool viewSaved = !viewChanged || inspector::saveTreeView(viewFile,selected,*finalViewport);
    if (!propertiesSaved || !viewSaved) {
        reportError(!propertiesSaved ? L"Could not save object properties." : L"Could not save the tree view.");
        return 1;
    }
    if (result != 0) {
        reportError(L"The workspace could not open or save its window layout.");
    }
    return result;
}

#ifndef XN_INSPECTOR_TEST_ENTRY
int runExample(bool check) {
    xn::dock::Workspace workspace(L"Object Inspector");
    return runInspector(workspace,check ? std::filesystem::path{} : inspector::profileDirectory(),{},check);
}
#ifdef _WIN32
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR args,int) { return runExample(std::wstring_view(args) == L"--automation-check"); }
#else
int main(int argc,char** argv) { return runExample(argc == 2 && std::string_view(argv[1]) == "--automation-check"); }
#endif
#endif
