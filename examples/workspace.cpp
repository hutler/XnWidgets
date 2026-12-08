#include "xn/dock.hpp"
#include "object_properties.hpp"
#include "preferences.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <set>

namespace {
using namespace xn;
enum Panel { scene = 1, hierarchy, inspector };
constexpr ui::Id inspectorMessage = 1;

struct Editor {
    enum : ui::Id { tree = 10, addObject, renameObject, deleteObject };
    static constexpr ui::Id sceneRoot = 1;
    struct Shape { int x, y, w, h; };
    struct Object { ui::Id parent; demo::ObjectProperties properties; Shape shape; };
    using Objects = std::map<ui::Id,Object>;
    Objects objects{
        {2, {sceneRoot,{L"Платформа",1,true,0x428bca},{-80,0,160,16}}},
        {3, {sceneRoot,{L"Точка старта",1,true,0x47a88a},{-54,-22,16,22}}},
        {4, {sceneRoot,{L"Источник света",1,true,0xffc857},{45,-51,12,12}}}
    };
    ui::Id selected = 2, nextId = 5;
    bool loading = false;
    dock::Workspace workspace{L"XnWidgets", [] {
        const auto prefs = demo::loadSettings();
        return demo::makeTheme(prefs.choice, prefs.accent);
    }};

    dock::Surface sceneView() {
        return {[this](dock::Canvas& canvas, int width, int height, const ui::Palette& p) {
            canvas.fill(0, 0, width, height, p.background);
            for (int x = 16; x < width; x += 24) canvas.fill(x, 0, 1, height, p.raised);
            for (int y = 16; y < height; y += 24) canvas.fill(0, y, width, 1, p.raised);
            for (const auto& [id,object] : objects) {
                const auto& obj = object.properties;
                if (!obj.visible) continue;
                const auto& s = object.shape;
                const int w = std::max(1L, std::lround(s.w * obj.scale));
                const int h = std::max(1L, std::lround(s.h * obj.scale));
                const int x = width / 2 + s.x + (s.w - w) / 2, y = height / 2 + s.y + (s.h - h) / 2;
                if (id == selected) canvas.fill(x - 2, y - 2, w + 4, h + 4, p.accent);
                canvas.fill(x, y, w, h, obj.color);
            }
        }, {}};
    }

    static std::vector<ui::TreeNode> treeNodes(const Objects& model) {
        std::vector<ui::TreeNode> rows{{-1,L"Сцена",{},{},sceneRoot}};
        std::map<ui::Id,int> indices{{sceneRoot,0}};
        for (const auto& [id,obj] : model) {
            indices.emplace(id,static_cast<int>(rows.size()));
            const auto& name = obj.properties.name;
            rows.push_back({indices.at(obj.parent),name.empty() ? L"Без имени" : name,{},{},id});
        }
        return rows;
    }

    void selectObject(ui::FormView& hierarchyForm) {
        selected = hierarchyForm.selectedTreeId(tree);
        const auto obj = objects.find(selected);
        const bool editable = obj != objects.end();
        hierarchyForm.setEnabled(renameObject,editable);
        hierarchyForm.setEnabled(deleteObject,editable);
        if (auto* inspectorForm = workspace.form(inspector)) {
            loading = true;
            if (editable) demo::properties::load(*inspectorForm,obj->second.properties);
            else demo::properties::load(*inspectorForm,{L"",1,false,0});
            inspectorForm->setEnabled(demo::properties::general,editable);
            inspectorForm->setEnabled(demo::properties::appearance,editable);
            inspectorForm->setText(inspectorMessage,editable ? L"" : L"Выберите объект в иерархии");
            loading = false;
        }
        workspace.repaint();
    }

    bool setName(ui::FormView& hierarchyForm, ui::Id target, std::wstring name) {
        auto& current = objects.at(target).properties.name;
        current.swap(name);
        if (hierarchyForm.setTreeNodes(tree,treeNodes(objects))) return true;
        current.swap(name);
        return false;
    }

    void rename(ui::FormView& parent, ui::Id target) {
        constexpr ui::Id field = 1, save = 2, cancel = 3;
        ui::Form dialog;
        dialog.title = L"Переименовать объект";
        dialog.content = ui::column({ui::label(L"&Имя"),ui::textField(field,objects.at(target).properties.name),
            ui::row({ui::space(),ui::button(cancel,L"Отмена",ui::ButtonRole::cancel),
                     ui::button(save,L"Сохранить",ui::ButtonRole::accept)})});
        std::optional<std::wstring> name;
        dialog.onAction = [&](ui::FormView& view, ui::Id action) {
            if (action == save) name = view.text(field);
            view.close();
        };
        parent.showDialog(std::move(dialog));
        if (name && setName(parent,target,std::move(*name))) selectObject(parent);
    }

    ui::Form hierarchyView() {
        ui::Form form;
        form.title = L"Объекты сцены";
        form.padding = 8;
        auto add = ui::button(addObject,L"Добавить");
        add.tooltip = L"Добавить дочерний объект в выбранную ветку";
        auto remove = ui::button(deleteObject,L"Удалить");
        remove.tooltip = L"Удалить выбранный объект и его дочерние объекты";
        form.content = ui::column({ui::flow({std::move(add),ui::button(renameObject,L"Переименовать…"),std::move(remove)}),
                                   ui::treeView(tree,treeNodes(objects),1)});
        form.onChange = [this](ui::FormView& view, ui::Id id) {
            if (id == tree) selectObject(view);
        };
        form.onAction = [this](ui::FormView& view, ui::Id action) {
            const auto target = view.selectedTreeId(tree);
            if (action == renameObject && objects.count(target)) { rename(view,target); return; }
            Objects updated = objects;
            if (action == addObject && nextId < std::numeric_limits<ui::Id>::max()) {
                const int offset = nextId % 9;
                updated.emplace(nextId,Object{target ? target : sceneRoot,
                    {L"Объект " + std::to_wstring(nextId-4),1,true,0x829cc6},{-95+22*offset,25+14*(offset%3),16,16}});
            } else if (action == deleteObject && objects.count(target)) {
                std::set<ui::Id> removed{target};
                for (const auto& [id,obj] : objects) {
                    if (removed.count(obj.parent)) removed.insert(id);
                    if (removed.count(id)) updated.erase(id);
                }
            } else return;
            if (!view.setTreeNodes(tree,treeNodes(updated))) return;
            if (action == addObject) ++nextId;
            objects.swap(updated);
            if (view.selectedTreeId(tree) != selected) selectObject(view);
            else workspace.repaint();
        };
        return form;
    }

    ui::Form inspectorFields() {
        ui::Form form;
        form.title = L"Свойства объекта";
        form.padding = 8;
        form.content = ui::scrollArea(ui::column({demo::properties::editors(objects.at(selected).properties, 78),
                                                  ui::label(L"", inspectorMessage)}));
        form.onChange = [this](ui::FormView& view, ui::Id id) {
            auto object = objects.find(selected);
            if (loading || object == objects.end()) return;
            auto& properties = object->second.properties;
            if (id == demo::properties::name) {
                auto* hierarchyForm = workspace.form(hierarchy);
                if (hierarchyForm && !setName(*hierarchyForm,selected,view.text(id))) {
                    loading = true;
                    view.setText(id,properties.name);
                    loading = false;
                }
                return;
            }
            auto edit = demo::properties::edit(properties, view, id);
            if (id == demo::properties::scale)
                view.setText(inspectorMessage, edit == demo::properties::Edit::invalidScale ? demo::properties::scaleHint : L"");
            if (edit == demo::properties::Edit::applied) workspace.repaint();
        };
        return form;
    }
};
}

int runExample() {
    Editor editor;
    auto& ws = editor.workspace;
    if (!ws.addPanel({scene, L"Сцена", editor.sceneView()}) ||
        !ws.addPanel({hierarchy, L"Иерархия", editor.hierarchyView()}) ||
        !ws.addPanel({inspector, L"Инспектор", editor.inspectorFields()}) ||
        !ws.setViewMenu(L"Вид",{scene,hierarchy,inspector},L"Сбросить раскладку")) return 1;
    return ws.run({{scene, hierarchy}, {inspector}});
}
