#include "xn/dock.hpp"
#include "object_store.hpp"
#include <string>
#include <utility>
#include <vector>

namespace {
using namespace xn;
using inspector::Objects;
constexpr dock::PanelId hierarchyPanel = 1, inspectorPanel = 2;
constexpr ui::Id tree = 1, nameField = 2, visibleField = 3;
constexpr ui::Id rootId = 10, cameraId = 40, lightId = 70;

std::vector<ui::TreeNode> treeNodes(const Objects& objects) {
    std::vector<ui::TreeNode> nodes{{-1, L"Scene", {}, {}, rootId}};
    for (const auto& [id, object] : objects) {
        nodes.push_back({0, object.name.empty() ? L"(unnamed)" : object.name, {}, {}, id});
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
    Objects objects{{cameraId, {L"Camera", true}}, {lightId, {L"Key light", false}}};
    inspector::loadObjects(propertiesFile, objects);
    bool propertiesChanged = false;
    ui::Id selected = cameraId;
    dock::Workspace workspace(L"Object Inspector");
    if (!workspace.setLayoutFile(directory / L"layout.xndock")) return 1;

    ui::Form hierarchy;
    hierarchy.content = ui::column({ui::treeView(tree, treeNodes(objects), 1)});
    hierarchy.onChange = [&](ui::FormView& view, ui::Id control) {
        if (control != tree) return;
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

    ui::Form inspector;
    const auto& initial = objects.at(selected);
    inspector.content = ui::propertyGrid({
        {L"&Name", ui::textField(nameField, initial.name, inspector::nameLimit)},
        {L"&Visible", ui::checkBox(visibleField, L"Show object", initial.visible)}
    });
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
        if (hierarchyView && hierarchyView->setTreeNodes(tree, treeNodes(next))) {
            objects.swap(next);
            propertiesChanged = true;
        } else {
            view.setText(nameField, object->second.name);
        }
    };

    if (!workspace.addPanel({hierarchyPanel, L"Objects", std::move(hierarchy)}) ||
        !workspace.addPanel({inspectorPanel, L"Inspector", std::move(inspector)})) return 1;
    const int result = workspace.run({{hierarchyPanel}, {inspectorPanel}});
    if (propertiesChanged && !inspector::saveObjects(propertiesFile, objects)) {
        MessageBoxW(nullptr, L"Could not save object properties.", L"Object Inspector", MB_ICONERROR);
        return 1;
    }
    if (result != 0) {
        MessageBoxW(nullptr, L"The workspace could not open or save its window layout.", L"Object Inspector", MB_ICONERROR);
    }
    return result;
}
