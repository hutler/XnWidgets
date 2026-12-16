#include <xn/dock.hpp>
#include <xn/version.hpp>
#include "gestures.hpp"

static_assert(xn::version::abiRevision==2, "Review the application ABI before upgrading");

int main(int argc,char** argv) {
    using namespace xn;
    const bool check=argc==2 && std::string_view(argv[1])=="--check";
    dock::Workspace app(L"Workspace input");
    demo::CanvasTools tools;
    dock::Surface canvas;
    canvas.onKeyboard=[&](const auto& e) {return tools.keyboard(e);};
    canvas.onInput=[&](const auto& e) {return tools.pointer(e);};
    canvas.paint=[&](dock::Canvas& c,int w,int h,const ui::Palette& p) {
        c.fill(0,0,w,h,p.background);
        int r=tools.radius*tools.zoom/100;
        c.fill(w/2+tools.x-r,h/2+tools.y-r,2*r,2*r,tools.panning ? p.selection : p.accent);
        c.text(12,12,w-24,28,L"[ ] size    - + zoom    Space + drag to pan",p.text);
    };
    ui::Form paths;
    paths.content=ui::multilineField(1,L"Type here or drop files anywhere");
    auto show=[&](const FileEvent& e,std::wstring caption) {
        if (e.phase==FilePhase::drop) {
            for (const auto& name:e.paths) caption+=L"\n"+name;
            if (auto* view=app.form(2)) view->setText(1,caption);
        }
        return true;
    };
    canvas.onFiles=[&](const FileEvent& e){return show(e,L"Canvas");};
    dock::WorkspaceEvents events;
    events.onFiles=[&](const FileEvent& e){return show(e,L"Window");};
    if (!app.addPanel({1,L"Canvas",canvas}) || !app.addPanel({2,L"Paths",paths})) return 1;
    bool ok=false;
    events.onOpened=[&]{ok=app.dockPanel(2,1,dock::Placement::right);};
    if (check) events.onTick=[&] {
        ok=ok && app.floatPanel(2) && app.isPanelFloating(2) && app.form(2) &&
            app.dockPanel(2,1,dock::Placement::right) && !app.isPanelFloating(2);
        app.requestClose();
    };
    return app.run({{1,2}},events) || !ok;
}
