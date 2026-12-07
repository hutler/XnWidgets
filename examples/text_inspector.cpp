#include "xn/dock.hpp"

#ifdef _WIN32
int runExample() {
#else
int main() {
#endif
    using namespace xn;
    enum : dock::PanelId { object = 1, inspector };
    enum : ui::Id { caption = 1, name, notes };
    dock::Workspace work(L"Text inspector");
    ui::Form summary, fields;
    summary.content = ui::column({ui::label(L"Object"), ui::label(L"Camera",caption)});
    fields.content = ui::column({ui::label(L"Name"), ui::textField(name,L"Camera"),
                                 ui::label(L"Description"), ui::multilineField(notes,L"Camera settings")});
    fields.onChange = [&](ui::FormView& form, ui::Id id) {
        if (id == name) if (auto* view = work.form(object))
            view->setText(caption,form.text(name));
    };
    if (!work.addPanel({object,L"Object",std::move(summary)}) ||
        !work.addPanel({inspector,L"Inspector",std::move(fields)})) return 1;
    dock::WorkspaceEvents events;
    events.onOpened = [&] {
        work.dockPanel(inspector,object,dock::Placement::right);
        work.form(inspector)->focus(name);
    };
    return work.run({{object,inspector}},events);
}
