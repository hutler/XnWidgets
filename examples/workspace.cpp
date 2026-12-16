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
        {4, {sceneRoot,{L"Источник света",1,true,0xffc857},{45,-51,12,12}}},
        {5, {sceneRoot,{L"Окружение",1,true,0x829cc6},{}}},
        {6, {5,{L"Камень",1,true,0x809394},{90,-8,23,16}}}
    };
    ui::Id selected = 2, nextId = 7;
    std::vector<ui::Id> selection{2};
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
                if (!obj.visible || !object.shape.w) continue;
                const auto& s = object.shape;
                const int w = std::max(1L, std::lround(s.w * obj.scale));
                const int h = std::max(1L, std::lround(s.h * obj.scale));
                const int x = width / 2 + s.x + (s.w - w) / 2, y = height / 2 + s.y + (s.h - h) / 2;
                if (std::find(selection.begin(),selection.end(),id)!=selection.end())
                    canvas.fill(x - 2, y - 2, w + 4, h + 4, p.accent);
                canvas.fill(x, y, w, h, obj.color);
            }
        }, {}};
    }

    static std::vector<ui::TreeNode> treeNodes(const Objects& model) {
        std::vector<ui::TreeNode> rows{{-1,L"Сцена",{},{},sceneRoot}};
        // Parent IDs can be greater than their children's IDs after reparenting.
        std::map<ui::Id,std::vector<ui::Id>> children;
        for (const auto& [id,obj]:model) children[obj.parent].push_back(id);
        std::vector<std::pair<ui::Id,int>> stack{{sceneRoot,0}};
        while (!stack.empty()) {
            const auto [parent,index]=stack.back();
            stack.pop_back();
            for (auto id:children[parent]) {
                const auto& name=model.at(id).properties.name;
                stack.emplace_back(id,int(rows.size()));
                rows.push_back({index,name.empty() ? L"Без имени" : name,{},{},id});
            }
        }
        return rows;
    }

    void selectObject(ui::FormView& hierarchyForm) {
        selection=hierarchyForm.tree(tree)->selectedIds();
        selected=selection.size()==1 ? selection.front() : 0;
        hierarchyForm.setEnabled(addObject,selection.size()<=1);
        const auto obj = objects.find(selected);
        const bool editable = obj != objects.end();
        hierarchyForm.setEnabled(renameObject,editable);
        hierarchyForm.setEnabled(deleteObject,!selection.empty() &&
            std::find(selection.begin(),selection.end(),sceneRoot)==selection.end());
        if (auto* inspectorForm = workspace.form(inspector)) {
            loading = true;
            if (editable) demo::properties::load(*inspectorForm,obj->second.properties);
            else demo::properties::load(*inspectorForm,{L"",1,false,0});
            inspectorForm->setEnabled(demo::properties::general,editable);
            inspectorForm->setEnabled(demo::properties::appearance,editable);
            inspectorForm->setText(inspectorMessage,selection.size()>1 ?
                L"Выбрано объектов — "+std::to_wstring(selection.size()) :
                editable ? L"" : L"Выберите объект в иерархии");
            loading = false;
        }
        workspace.repaint();
    }

    bool setName(ui::FormView& hierarchyForm, ui::Id target, std::wstring name) {
        if (!hierarchyForm.setTreeText(tree,target,name.empty()?L"Без имени":name)) return false;
        objects.at(target).properties.name=std::move(name);
        return true;
    }

    // Selecting both a parent and its child moves the subtree only once.
    std::vector<ui::Id> roots(const std::vector<ui::Id>& ids) const {
        std::set<ui::Id> picked(ids.begin(),ids.end());
        std::vector<ui::Id> result;
        for (auto id:ids) {
            if (!objects.count(id)) return {};
            auto parent=objects.at(id).parent;
            while (parent!=sceneRoot && !picked.count(parent)) parent=objects.at(parent).parent;
            if (parent==sceneRoot) result.push_back(id);
        }
        return result;
    }
    void publish(ui::FormView& view,Objects next) {
        if (!view.setTreeNodes(tree,treeNodes(next))) return;
        objects.swap(next);
        if (view.tree(tree)->selectedIds()!=selection) selectObject(view);
        else workspace.repaint();
    }
    ui::Form hierarchyView() {
        ui::Form form;
        form.title = L"Объекты сцены";
        form.padding = 8;
        auto add = ui::button(addObject,L"Добавить");
        add.tooltip = L"Добавить дочерний объект в выбранную ветку";
        auto remove = ui::button(deleteObject,L"Удалить");
        remove.tooltip = L"Удалить выбранный объект и его дочерние объекты";
        ui::TreeOptions options;
        options.multiple=true;
        options.canRename=[this](ui::Id id){ return objects.count(id) && id==selected; };
        options.rename=[this](ui::Id id,const std::wstring& name)->std::wstring {
            if (name.find_first_not_of(L" \t\r\n")==std::wstring::npos) return L"Введите имя";
            objects.at(id).properties.name=name;
            if (auto* fields=workspace.form(inspector))
                fields->setTextSilently(demo::properties::name,name);
            return {};
        };
        options.allowDrop=[this](const auto& ids,ui::Id target) {
            // The tree has already excluded self and descendants. Veto a no-op here.
            for (auto id:roots(ids)) if (objects.at(id).parent!=target) return true;
            return false;
        };
        options.onDrop=[this](ui::TreeView&,const auto& ids,ui::Id target) {
            auto next=objects;
            for (auto id:roots(ids)) next.at(id).parent=target;
            publish(*workspace.form(hierarchy),std::move(next));
        };
#ifdef __APPLE__
        auto hint=ui::label(L"⌘ / Shift — выбор    ·    F2 — имя");
#else
        auto hint=ui::label(L"Ctrl / Shift — выбор    ·    F2 — имя");
#endif
        form.content = ui::column({ui::flow({std::move(add),ui::button(renameObject,L"Переименовать"),std::move(remove)}),
                                   ui::treeView(tree,treeNodes(objects),1,std::move(options)),std::move(hint)});
        form.onChange = [this](ui::FormView& view, ui::Id id) {
            if (id == tree) selectObject(view);
        };
        form.onAction = [this](ui::FormView& view, ui::Id action) {
            const auto target = view.selectedTreeId(tree);
            if (action == renameObject) { view.tree(tree)->beginRename(target); return; }
            Objects updated = objects;
            if (action == addObject && nextId < std::numeric_limits<ui::Id>::max()) {
                const int offset = nextId % 9;
                updated.emplace(nextId,Object{target ? target : sceneRoot,
                    {L"Объект " + std::to_wstring(nextId-6),1,true,0x829cc6},{-95+22*offset,25+14*(offset%3),16,16}});
            } else if (action == deleteObject && objects.count(target)) {
                const auto chosen=view.tree(tree)->selectedIds();
                std::set<ui::Id> removed(chosen.begin(),chosen.end());
                if (removed.count(sceneRoot)) return;
                const auto rows=treeNodes(objects);
                for (const auto& row:rows) if (row.parent>=0) {
                    if (removed.count(rows[row.parent].id)) removed.insert(row.id);
                    if (removed.count(row.id)) updated.erase(row.id);
                }
            } else return;
            publish(view,std::move(updated));
            if (action==addObject && objects.count(nextId)) ++nextId;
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
