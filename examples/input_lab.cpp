#include "input_lab.hpp"
#ifdef _WIN32
int runExample() {
#else
int main() {
#endif
    using namespace xn;
    dock::Workspace app(L"XnInputLab");
    ui::Form form;
    form.content=ui::column({ui::label(L"Drop files here or on a tab"),ui::multilineField(1,L"")});
    dock::WorkspaceEvents events;
    events.onFiles=[&](const FileEvent& e) {
        if (e.phase==FilePhase::drop) {
            std::wstring names;
            for (auto& path:e.paths) names+=path+L"\n";
            if (auto* view=app.form(2)) view->setText(1,names);
        }
        return true;
    };
    if (!app.addPanel({1,L"Canvas",demo::inputSurface(app),demo::toolIcon(demo::ToolIcon::material)}) ||
        !app.addPanel({2,L"Paths",std::move(form),demo::toolIcon(demo::ToolIcon::edit)})) return 1;
    events.onOpened=[&]{app.dockPanel(2,1,dock::Placement::right);};
    return app.run({{1,2}},events);
}
