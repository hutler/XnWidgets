#include "automation_scenario.hpp"
#include "xn/dock.hpp"
#include "xn/extensions/multi_edit.hpp"
#include "xn/extensions/search_field.hpp"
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
constexpr ui::Id chooseGroup = 11, single = 12, applyName = 13;
constexpr ui::Id layerField = 14, identitySection = 15, displaySection = 16;
constexpr auto searchCaption = L"&Search by name";
constexpr ui::Id rootId = 10, cameraId = 40, lightId = 70;

Objects sceneObjects() {
    constexpr ui::Id set = 100, foreground = 110, background = 210;
    Objects objects{{cameraId, {L"Camera", true}}, {lightId, {L"Key light", false}},
                    {set, {L"Set dressing", true}}, {foreground, {L"Foreground", true, set}},
                    {background, {L"Background", true, set}}};
    objects.at(lightId).layer=L"Lighting";
    objects.at(set).layer=L"Environment";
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

std::wstring validateName(const std::wstring& name) {
    if (name.size() > inspector::nameLimit || name.find_first_of(L"\r\n\0",0,3) != name.npos)
        return L"Use a single line of up to 256 characters.";
    return {};
}

std::vector<ui::Id> pickGroup(ui::FormView& owner,const Objects& objects,
                              const std::vector<ui::Id>& current,ui::Id primary) {
    // The sample's object IDs start at 40. Reserve low IDs for dialog controls.
    constexpr ui::Id accept=1, cancel=2, count=3;
    std::vector<ui::Widget> boxes;
    std::vector<ui::Id> ids;
    for (const auto& [id,object] : objects) {
        const bool included=current.empty() ? id==primary :
            std::find(current.begin(),current.end(),id)!=current.end();
        if (included) ids.push_back(id);
        boxes.push_back(ui::checkBox(id,std::to_wstring(id)+L"   "+object.name,included));
    }
    auto label=[&]{ return std::to_wstring(ids.size())+L" selected  (choose at least 2)"; };
    ui::Form dialog;
    dialog.title=L"Choose objects";
    dialog.height=440;
    auto edit=ui::button(accept,L"Edit group",ui::ButtonRole::accept);
    edit.enabled=ids.size()>=2;
    dialog.content=ui::column({ui::label(label(),count),ui::scrollArea(ui::column(std::move(boxes))),
        ui::row({ui::space(),ui::button(cancel,L"Cancel",ui::ButtonRole::cancel),std::move(edit)})});
    dialog.onChange=[&](ui::FormView& view,ui::Id id) {
        if (!objects.count(id)) return;
        if (view.checked(id)) ids.push_back(id);
        else ids.erase(std::remove(ids.begin(),ids.end(),id),ids.end());
        view.setText(count,label());
        view.setEnabled(accept,ids.size()>=2);
    };
    dialog.onAction=[&](ui::FormView& view,ui::Id id) {
        if (id==cancel) view.closeWithResult(0);
        else if (id==accept && ids.size()>=2) view.closeWithResult(1);
    };
    if (owner.showDialog(std::move(dialog))!=1) ids.clear();
    return ids;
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
                 bool check, std::vector<ui::Id> initialGroup = {}) {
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
    auto layer = [&](ui::Id id, const std::wstring& value) {
        auto object=objects.find(id);
        if (object==objects.end() || !inspector::knownLayer(value)) return false;
        object->second.layer=value;
        propertiesChanged=true;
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
            validateName},inspector::nameLimit),
        ui::flagProperty(visibleField,L"&Visible",{
            [&]{ return objects.at(selected).visible; },
            [&](bool value){ return editValue(visibility,objects.at(selected).visible,value,0); }},L"Show object"),
        ui::choiceProperty(layerField,L"&Layer",{
            [&]{ return objects.at(selected).layer; },
            [&](const std::wstring& value){ return editValue(layer,objects.at(selected).layer,value,0); }
        },inspector::layers)
    });
    multi_edit::Editor group(history,{
        [&](ui::Id id,ui::Id field) -> std::optional<multi_edit::Value> {
            const auto it=objects.find(id);
            if (it==objects.end()) return {};
            if (field==nameField) return it->second.name;
            if (field==visibleField) return it->second.visible;
            if (field==layerField) return it->second.layer;
            return {};
        },
        [&](ui::Id field,const multi_edit::Changes& changes) {
            // Stage the small demo document and refresh the tree only once per rename.
            auto next=objects;
            for (const auto& change : changes) {
                auto& object=next.at(change.object);
                if (field==nameField) object.name=std::get<std::wstring>(change.after);
                else if (field==layerField) object.layer=std::get<std::wstring>(change.after);
                else if (field==visibleField) object.visible=std::get<bool>(change.after);
                else return false;
            }
            if (field==nameField) {
                auto* view=workspace.form(hierarchyPanel);
                auto rows=treeNodes(next);
                if (beforeSearch) rows=inspector::findByName(std::move(rows),query,selected,true).rows;
                if (!view || !view->setTreeNodes(tree,std::move(rows))) return false;
            }
            objects.swap(next);
            propertiesChanged=true;
            return true;
        },
        [](ui::Id,ui::Id field,const multi_edit::Value& value) {
            if (field==layerField && !inspector::knownLayer(std::get<std::wstring>(value)))
                return std::wstring(L"Choose an existing layer.");
            return field==nameField ? validateName(std::get<std::wstring>(value)) : std::wstring{};
        }
    });
    multi_edit::Snapshot names,flags,layers;
    bool nameDraft=false;
    auto loadInspector = [&] {
        auto* view=workspace.form(inspectorPanel);
        if (!view) return;
        const bool grouped=!group.selection().empty();
        nameDraft=false;
        view->setEnabled(single,grouped);
        view->setEnabled(applyName,false);
        if (!grouped) {
            properties.load(*view,objects.count(selected)!=0);
            view->setText(errorLabel,L"");
            return;
        }
        names=group.inspect(nameField);
        flags=group.inspect(visibleField);
        layers=group.inspect(layerField);
        names.load(*view,properties);
        flags.load(*view,properties);
        layers.load(*view,properties);
        auto hint=std::to_wstring(group.selection().size())+L" selected";
        const bool differentNames=names.state()==multi_edit::State::mixed;
        const bool differentLayers=layers.state()==multi_edit::State::mixed;
        if (differentNames && differentLayers) hint+=L", mixed names and layers";
        else if (differentNames) hint+=L", mixed names";
        else if (differentLayers) hint+=L", mixed layers";
        view->setText(errorLabel,hint);
    };
    auto selectGroup = [&](std::vector<ui::Id> ids) {
        if (group.select(std::move(ids))) loadInspector();
    };
    auto syncInspector = [&](ui::FormView& view) {
        const auto next = view.selectedTreeId(tree);
        if (next != selected) history.endGroup();
        selected = next;
        if (!group.selection().empty()) group.select({});
        loadInspector();
    };
    auto commitGroup = [&](ui::FormView& view,const multi_edit::Snapshot& snapshot) {
        auto* hierarchy=workspace.form(hierarchyPanel);
        if (!hierarchy) return;
        if (hierarchy->selectedTreeId(tree)!=selected) { syncInspector(*hierarchy); return; }
        const auto result=group.commit(snapshot,properties,view);
        if (!result) {
            view.setText(errorLabel,result.message.empty() ? L"Group edit rejected." : result.message);
            return; // Keep the draft and its original snapshot for correction.
        }
        loadInspector();
        updateButtons();
    };
    auto replay = [&](bool backwards) {
        if (backwards ? history.undo() : history.redo()) loadInspector();
        updateButtons();
    };
    commands::Catalog catalog({
        {{undo,L"Undo",{L'Z'},L"Undo document edit"},[&]{ replay(true); },
            [&]{ return ui::MenuState{history.canUndo(),false}; }},
        {{redo,L"Redo",{L'Y'},L"Redo document edit"},[&]{ replay(false); },
            [&]{ return ui::MenuState{history.canRedo(),false}; }}
    });
    if (!workspace.setCommands(catalog.shortcuts())) return 1;
    auto historyButtons = [&]{ return catalog.toolbar({undo,redo}); };
    ui::Form hierarchy;
    auto nodes = treeNodes(objects);
    const auto row = std::find_if(nodes.begin(), nodes.end(), [selected](const auto& node) { return node.id == selected; });
    const int selectedRow = row == nodes.end() ? -1 : static_cast<int>(row - nodes.begin());
    const SearchField search{searchField,clearSearch};
    hierarchy.content = ui::column({ui::label(searchCaption,searchLabel),search.widget(),
                                    ui::treeView(tree,std::move(nodes),selectedRow),historyButtons()});
    hierarchy.onChange = [&](ui::FormView& view, ui::Id control) {
        if (control == tree) { syncInspector(view); return; }
        if (!search.handleChange(view,control)) return;
        auto nextQuery = view.text(searchField);
        if (nextQuery == query) return;
        const auto currentId = view.selectedTreeId(tree);
        if (!beforeSearch) {
            auto viewport = view.treeViewport(tree);
            if (!viewport) { search.setSilently(view,query); return; }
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
            search.setSilently(view,query);
            return;
        }
        query = std::move(nextQuery);
        view.setSelectedTreeId(tree,target);
        view.setTreeViewport(tree,viewport);
        if (query.empty()) beforeSearch.reset();
        view.setText(searchLabel,noMatches ? L"&Search by name (no matches)" : searchCaption);
        syncInspector(view); // Programmatic changes to the keyed tree are silent.
    };
    auto actionHandler = [&](ui::FormView& view, ui::Id action) {
        if (search.handleAction(view,action)) return;
        if (action==chooseGroup) {
            auto ids=pickGroup(view,objects,group.selection(),selected);
            if (!ids.empty()) selectGroup(std::move(ids));
        } else if (action==single) selectGroup({});
        else if (action==applyName && nameDraft) {
            if (view.text(nameField).find_first_not_of(L" \t")==std::wstring::npos) {
                view.setText(errorLabel,L"Enter a shared name.");
                return;
            }
            commitGroup(view,names);
        }
        else catalog.invoke(action);
    };
    hierarchy.onAction = actionHandler;
    int queryChanges=0;
    if (check) {
        hierarchy.onChange=[&,filter=hierarchy.onChange](ui::FormView& view,ui::Id id) {
            if (id==searchField) ++queryChanges;
            filter(view,id);
        };
    }

    ui::Form inspector;
    auto fields=properties.categories({
        {identitySection,L"Identity",{nameField}},
        {displaySection,L"Display",{visibleField,layerField}}
    },84);
    inspector.content = ui::column({ui::scrollArea(ui::column({
        ui::flow({ui::button(chooseGroup,L"Group..."),ui::button(single,L"Single"),ui::button(applyName,L"Apply name")}),
        ui::label(L"",errorLabel),std::move(fields)
    }),28),historyButtons()});
    inspector.onAction = actionHandler;
    auto inspectorChanged = [&](ui::FormView& view, ui::Id control) {
        if (!group.selection().empty()) {
            if (control==nameField) {
                nameDraft=true;
                view.setEnabled(applyName,true);
                view.setEnabled(visibleField,false);
                view.setEnabled(layerField,false);
                view.setText(errorLabel,L"Apply name to "+std::to_wstring(group.selection().size())+L" objects");
            } else if (control==visibleField && !nameDraft && view.checkState(control)!=ui::CheckState::mixed) {
                commitGroup(view,flags);
            } else if (control==layerField && !nameDraft) {
                commitGroup(view,layers);
            }
            return;
        }
        if (!objects.count(selected)) return;
        if (auto error = properties.edit(view,control)) view.setText(errorLabel,*error);
    };
    inspector.onChange=inspectorChanged;

    if (!workspace.addPanel({hierarchyPanel, L"Objects", std::move(hierarchy)}) ||
        !workspace.addPanel({inspectorPanel, L"Inspector", std::move(inspector)})) return 1;
    const auto savedViewport = check ? std::optional<ui::TreeViewport>{} : inspector::loadViewport(viewFile);
    std::optional<ui::TreeViewport> finalViewport;
    events.onOpened = [&] {
        workspace.setCaptions({L"Object Inspector",{},{},{},
            dock::WorkspaceCaptions::DockHint{L"Drag a tab to dock   |   Esc to cancel",L"Esc to cancel"}});
        if (auto* view = workspace.form(hierarchyPanel)) {
            if (savedViewport) view->setTreeViewport(tree,*savedViewport);
            syncInspector(*view);
            if (!initialGroup.empty()) selectGroup(std::move(initialGroup));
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
                selectGroup({cameraId,lightId,100});
                auto mixed=[&] {
                    return inspectorView->checkState(visibleField)==ui::CheckState::mixed &&
                           !inspectorView->checked(visibleField) && objects.at(cameraId).visible &&
                           !objects.at(lightId).visible && objects.at(100).visible;
                };
                if (!outcome && (!mixed() || !inspectorView->text(nameField).empty() || history.canUndo())) outcome=23;
                auto originalLayers=[&] {
                    return objects.at(cameraId).layer==L"Default" && objects.at(lightId).layer==L"Lighting" &&
                           objects.at(100).layer==L"Environment" && inspectorView->selectedIndex(layerField)==-1;
                };
                inspectorView->setChecked(displaySection,false);
                if (!outcome && (!originalLayers() || history.canUndo())) outcome=28;
                inspectorView->setChecked(displaySection,true);
                inspectorView->setSelectedIndex(layerField,3);
                inspectorChanged(*inspectorView,layerField);
                if (!outcome && (objects.at(cameraId).layer!=L"Overlay" || objects.at(lightId).layer!=L"Overlay" ||
                    objects.at(100).layer!=L"Overlay" || !catalog.invoke(undo) || !originalLayers() || history.canUndo())) outcome=29;
                inspectorView->setText(nameField,L"   ");
                actionHandler(*inspectorView,applyName);
                if (!outcome && (inspectorView->text(nameField)!=L"   " || !nameDraft || history.canUndo() ||
                    objects.at(cameraId).name!=L"Camera" || objects.at(lightId).name!=L"Key light")) outcome=30;
                selectGroup({cameraId,lightId,100});
                inspectorView->setChecked(visibleField,true);
                inspectorChanged(*inspectorView,visibleField);
                if (!outcome && (!objects.at(lightId).visible || !inspectorView->checked(visibleField) ||
                    !catalog.invoke(undo) || !mixed() || history.canUndo() ||
                    !catalog.invoke(redo) || !objects.at(lightId).visible)) outcome=24;
                inspectorView->setText(nameField,L"Shared");
                actionHandler(*inspectorView,applyName);
                if (!outcome && (objects.at(cameraId).name!=L"Shared" || objects.at(lightId).name!=L"Shared" ||
                    objects.at(100).name!=L"Shared" || !catalog.invoke(undo) ||
                    objects.at(cameraId).name!=L"Camera" || objects.at(lightId).name!=L"Key light" ||
                    objects.at(100).name!=L"Set dressing" || !inspectorView->text(nameField).empty())) outcome=25;
                hierarchyView->setText(searchField,L"Camera");
                if (!outcome && (queryChanges!=1 || selected!=cameraId)) outcome=26;
                actionHandler(*hierarchyView,clearSearch);
                actionHandler(*hierarchyView,clearSearch);
                if (!outcome && (queryChanges!=2 || selected!=lightId || !query.empty() ||
                    !hierarchyView->text(searchField).empty())) outcome=27;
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
