#include "repaint.hpp"

#ifdef _WIN32
int runExample() {
#else
int main() {
#endif
    using namespace xn::dock;
    Workspace app(L"XnRepaint");
    if (!app.addPanel({1,L"Холст A",demo::repaintSurface(app,1,0x65e1c6)}) ||
        !app.addPanel({2,L"Холст B",demo::repaintSurface(app,2,0xffb475)})) return 1;
    WorkspaceEvents events;
    events.onOpened=[&]{app.dockPanel(2,1,Placement::right);};
    return app.run({{1,2}},events);
}
