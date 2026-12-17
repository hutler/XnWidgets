#include "xn/extensions/document_tabs.hpp"

namespace {
using namespace xn;
using document_tabs::Choice;
using document_tabs::Id;

Choice confirm(ui::FormView& owner,const std::wstring& name) {
    enum { save=101, discard, cancel };
    ui::Form dialog;
    dialog.title=L"Закрыть «"+name+L"»?";
    dialog.width=460;
    dialog.content=ui::column({
        ui::label(L"Сохранить изменения в документе «"+name+L"»?"),
        ui::label(L"Копия будет доступна до выхода из демо."),
        ui::row({ui::space(),ui::button(cancel,L"Отмена",ui::ButtonRole::cancel),
                 ui::button(discard,L"Не сохранять"),
                 ui::button(save,L"Сохранить",ui::ButtonRole::accept)})});
    dialog.onAction=[](ui::FormView& view,ui::Id id){ view.closeWithResult(id); };
    switch (owner.showDialog(std::move(dialog))) {
    case save: return Choice::save;
    case discard: return Choice::discard;
    default: return Choice::cancel;
    }
}
}

int runExample() {
    enum { text=1, save, status, tree, go };
    constexpr Id navigator=40;
    struct Page { std::wstring title, saved; };
    std::map<Id,Page> pages{
        {10,{L"Сцена",L"Утро в порту"}},
        {20,{L"Свет",L"Солнце над горизонтом"}},
        {30,{L"Звук",L"Шум прибоя"}}};
    dock::Workspace work(L"XnDocumentTabs");
    auto sync=[&](Id id,bool dirty) {
        auto& view=*work.form(id);
        view.setText(status,dirty ? L"Есть изменения" : L"Сохранено в памяти");
        view.setEnabled(save,dirty);
    };
    document_tabs::Tabs tabs({
        [&](Id id) {
            // A background tab must not take focus, even for its own confirmation.
            return confirm(*work.form(work.tabGroup(id).active),pages.at(id).title);
        },
        [&](Id id) {
            pages.at(id).saved=work.form(id)->text(text);
            sync(id,false);
            return true;
        },
        [&](Id id) {
            if (!work.form(id)->setTextSilently(text,pages.at(id).saved)) return false;
            sync(id,false);
            return true;
        }
    });
    std::vector<Id> ids;
    for (const auto& entry:pages) {
        const Id id=entry.first;
        ids.push_back(id);
        ui::Form form;
        form.title=entry.second.title;
        auto editor=ui::multilineField(text,entry.second.saved);
        editor.grow=true;
        form.content=ui::column({
            ui::label(L"Текст документа"),std::move(editor),
            ui::row({ui::label(L"Сохранено в памяти",status),ui::space(),ui::button(save,L"Сохранить")})});
        form.onChange=[&,id](ui::FormView& view,ui::Id field) {
            if (field!=text) return;
            const bool dirty=view.text(text)!=pages.at(id).saved;
            if (dirty!=tabs.modified(id) && tabs.setModified(id,dirty)) sync(id,dirty);
        };
        form.onAction=[&,id](ui::FormView& view,ui::Id action) {
            if (action==save && tabs.save(id)) view.focus(text);
        };
        if (!tabs.add(work,{id,entry.second.title,std::move(form),{}})) return 1;
    }
    std::vector<ui::TreeNode> nodes;
    for (auto id:ids) nodes.push_back({-1,pages.at(id).title,{},{},id});
    ui::Form list;
    list.title=L"Документы";
    list.content=ui::column({ui::treeView(tree,std::move(nodes),0),
                             ui::button(go,L"Перейти к документу")});
    list.onChange=[&](ui::FormView& view,ui::Id field) {
        // Arrow keys preview open tabs without leaving the tree.
        if (field==tree) work.activatePanel(view.selectedTreeId(tree));
    };
    list.onAction=[&](ui::FormView& view,ui::Id action) {
        if (action!=go) return;
        const auto id=view.selectedTreeId(tree);
        if (!work.isPanelVisible(id) && !work.setPanelVisible(id,true)) return;
        work.activatePanel(id,dock::FocusPolicy::restore);
    };
    if (!work.addPanel({navigator,L"Документы",std::move(list)})) return 1;
    auto panels=ids;
    panels.push_back(navigator);
    if (!work.setViewMenu(L"Вид",panels,L"Сбросить раскладку")) return 1;
    dock::WorkspaceEvents events;
    events.onOpened=[&] {
        work.dockPanel(navigator,ids.front(),dock::Placement::right);
        for (auto id:ids) sync(id,false);
        work.form(ids.front())->focus(text);
    };
    events.onCloseRequest=[&](dock::CloseRequest request) {
        return !request.exitsWorkspace || tabs.confirmExit()
            ? dock::CloseDecision::proceed : dock::CloseDecision::cancel;
    };
    return work.run({panels},events);
}
