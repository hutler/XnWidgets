#include "xn/dock.hpp"
#include "object_store.hpp"
#include "tree_search.hpp"
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace {
using namespace xn;
using inspector::Objects;
constexpr dock::PanelId hierarchyPanel = 1, inspectorPanel = 2;
constexpr ui::Id tree = 1, nameField = 2, visibleField = 3;
constexpr ui::Id searchField = 4, clearSearch = 5, searchLabel = 6;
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

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    const auto directory = inspector::profileDirectory();
    if (directory.empty()) {
        MessageBoxW(nullptr, L"Could not locate the local user profile.", L"Object Inspector", MB_ICONERROR);
        return 1;
    }
    const auto propertiesFile = directory / L"objects.ini";
    const auto viewFile = directory / L"view.ini";
    Objects objects = sceneObjects();
    inspector::loadObjects(propertiesFile, objects);
    bool propertiesChanged = false;
    const ui::Id saved = inspector::loadSelection(viewFile, cameraId);
    ui::Id selected = saved == 0 || saved == rootId || objects.count(saved) ? saved : cameraId;
    dock::Workspace workspace(L"Object Inspector");
    if (!workspace.setLayoutFile(directory / L"layout.xndock")) return 1;

    std::optional<inspector::TreeLocation> beforeSearch;
    std::wstring query;
    ui::Form hierarchy;
    auto nodes = treeNodes(objects);
    const auto row = std::find_if(nodes.begin(), nodes.end(), [selected](const auto& node) { return node.id == selected; });
    const int selectedRow = row == nodes.end() ? -1 : static_cast<int>(row - nodes.begin());
    auto searchBox = ui::textField(searchField,L"");
    searchBox.grow = true;
    auto clear = ui::button(clearSearch,L"Clear");
    clear.enabled = false;
    hierarchy.content = ui::column({ui::label(searchCaption,searchLabel), ui::row({std::move(searchBox),std::move(clear)}),
                                    ui::treeView(tree,std::move(nodes),selectedRow)});
    auto syncInspector = [&](ui::FormView& view) {
        selected = view.selectedTreeId(tree);
        auto* inspector = workspace.form(inspectorPanel);
        if (!inspector) return;
        const auto object = objects.find(selected);
        const bool editable = object != objects.end();
        inspector->setEnabled(nameField, editable);
        inspector->setEnabled(visibleField, editable);
        inspector->setText(nameField, editable ? object->second.name : L"");
        inspector->setChecked(visibleField, editable && object->second.visible);
    };
    hierarchy.onChange = [&](ui::FormView& view, ui::Id control) {
        if (control == tree) { syncInspector(view); return; }
        if (control != searchField) return;
        auto nextQuery = view.text(searchField);
        if (nextQuery == query) return;
        const auto currentId = view.selectedTreeId(tree);
        if (!beforeSearch) {
            auto viewport = view.treeViewport(tree);
            if (!viewport) { view.setText(searchField,query); return; }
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
            view.setText(searchField,query);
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
    hierarchy.onAction = [&](ui::FormView& view, ui::Id action) {
        if (action == clearSearch) {
            view.setText(searchField,L"");
            view.focus(searchField);
        }
    };

    ui::Form inspector;
    const auto initial = objects.find(selected);
    const bool editable = initial != objects.end();
    auto nameEditor = ui::textField(nameField, editable ? initial->second.name : L"", inspector::nameLimit);
    auto visibilityEditor = ui::checkBox(visibleField, L"Show object", editable && initial->second.visible);
    nameEditor.enabled = editable;
    visibilityEditor.enabled = editable;
    inspector.content = ui::propertyGrid({{L"&Name", std::move(nameEditor)}, {L"&Visible", std::move(visibilityEditor)}});
    inspector.onChange = [&](ui::FormView& view, ui::Id control) {
        auto object = objects.find(selected);
        if (object == objects.end()) return;
        if (control == visibleField && object->second.visible != view.checked(visibleField)) {
            object->second.visible = view.checked(visibleField);
            propertiesChanged = true;
        }
        if (control != nameField) return;
        auto name = view.text(nameField);
        if (name == object->second.name) return; // Loading the selected object can notify the text field.
        auto next = objects;
        next.at(selected).name = std::move(name);
        auto* hierarchyView = workspace.form(hierarchyPanel);
        auto rows = treeNodes(next);
        if (beforeSearch) rows = inspector::findByName(std::move(rows),query,selected,true).rows;
        if (hierarchyView && hierarchyView->setTreeNodes(tree,std::move(rows))) {
            objects.swap(next);
            propertiesChanged = true;
        } else {
            view.setText(nameField, object->second.name);
        }
    };

    if (!workspace.addPanel({hierarchyPanel, L"Objects", std::move(hierarchy)}) ||
        !workspace.addPanel({inspectorPanel, L"Inspector", std::move(inspector)})) return 1;
    const auto savedViewport = inspector::loadViewport(viewFile);
    std::optional<ui::TreeViewport> finalViewport;
    dock::WorkspaceEvents events;
    events.onOpened = [&] {
        if (auto* view = workspace.form(hierarchyPanel); view && savedViewport)
            view->setTreeViewport(tree,*savedViewport);
    };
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
        MessageBoxW(nullptr, !propertiesSaved ? L"Could not save object properties." : L"Could not save the tree view.",
                    L"Object Inspector", MB_ICONERROR);
        return 1;
    }
    if (result != 0) {
        MessageBoxW(nullptr, L"The workspace could not open or save its window layout.", L"Object Inspector", MB_ICONERROR);
    }
    return result;
}
