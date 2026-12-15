#include "xn/dock.hpp"
#include <iostream>
#include <stdexcept>
#ifdef __APPLE__
#import <AppKit/AppKit.h>
#else
#include <X11/Xlib.h>
#include <X11/keysym.h>
#endif

int runInspector(xn::dock::Workspace&,const std::filesystem::path&,xn::dock::WorkspaceEvents,bool,
                 std::vector<xn::ui::Id>);
namespace {
void require(bool ok,const char* message) { if (!ok) throw std::runtime_error(message); }
enum class Key { down, space, escape, undo };
void press(Key key) {
    const bool down=key==Key::down, escape=key==Key::escape, undo=key==Key::undo;
#ifdef __APPLE__
    NSWindow* w=nil;
    for (NSWindow* candidate in NSApp.windows) {
        const auto cls=down ? NSClassFromString(@"XNTileView") : (escape || undo) ? NSTextView.class : NSButton.class;
        if (candidate.visible && [candidate.firstResponder isKindOfClass:cls]) {w=candidate; break;}
    }
    require(w,"focused native window");
    if (undo) {
        [NSApp postEvent:[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint
            modifierFlags:NSEventModifierFlagControl timestamp:NSProcessInfo.processInfo.systemUptime
            windowNumber:w.windowNumber context:nil characters:@"z" charactersIgnoringModifiers:@"z"
            isARepeat:NO keyCode:6] atStart:NO];
        return;
    }
    unichar ch=down ? NSDownArrowFunctionKey : escape ? 27 : ' ';
    NSString* s=[NSString stringWithCharacters:&ch length:1];
    if (!down && [w.firstResponder isKindOfClass:NSButton.class]) { [(NSButton*)w.firstResponder performClick:nil]; return; }
    [w sendEvent:[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0
        timestamp:0 windowNumber:w.windowNumber context:nil characters:s charactersIgnoringModifiers:s isARepeat:NO keyCode:down ? 125 : escape ? 53 : 49]];
#else
    Display* d=XOpenDisplay(nullptr);
    require(d,"X display");
    Window w; int revert;
    XGetInputFocus(d,&w,&revert);
    if (w==None || w==PointerRoot) {XCloseDisplay(d); throw std::runtime_error("native control has no focus");}
    XEvent e{}; e.xkey.type=KeyPress; e.xkey.display=d; e.xkey.window=w; e.xkey.root=DefaultRootWindow(d);
    e.xkey.state=undo ? ControlMask : 0;
    e.xkey.same_screen=True; e.xkey.keycode=XKeysymToKeycode(d,down ? XK_Down : escape ? XK_Escape : undo ? XK_z : XK_space);
    XSendEvent(d,w,False,KeyPressMask,&e); XSync(d,False); XCloseDisplay(d);
#endif
}
}
int main(int argc,char** argv) {
    if (argc!=3) return 2;
    const bool group=std::string(argv[2])=="group";
    const bool reopen=std::string(argv[2])=="reopen";
    xn::dock::Workspace workspace(L"Object Inspector");
    xn::dock::WorkspaceEvents events;
    int step=0;
    bool passed=false;
    const std::wstring name=L"Свет сцены";
    events.onTick=[&] {
        try {
            auto* h=workspace.form(1); auto* inspector=workspace.form(2);
            require(h && inspector,"both native forms are mounted");
            auto viewport=[&]{return h->treeViewport(1).value();};
            if (group) {
                switch (step++) {
                case 0:
                    require(inspector->text(2).empty() && inspector->selectedIndex(14)==-1 &&
                            inspector->checkState(3)==xn::ui::CheckState::mixed,"three distinct objects");
                    inspector->setText(2,L"Shared");
                    inspector->focus(13); return;
                case 1: press(Key::space); return;
                case 2:
                    require(inspector->text(2)==L"Shared","apply group name");
                    inspector->focus(2); return;
                case 3: press(Key::undo); return;
                case 4:
                    require(inspector->text(2).empty() && inspector->checkState(3)==xn::ui::CheckState::mixed,
                            "one Ctrl+Z restores mixed names");
                    inspector->focus(8); return;
                case 5: press(Key::space); return;
                case 6:
                    require(inspector->text(2)==L"Shared","one redo restores group name");
                    passed=true; workspace.requestClose(); return;
                }
            }
            if (reopen) {
                require(h->selectedTreeId(1)==70 && inspector->text(2)==name,"selection and saved Unicode name after relaunch");
                require(viewport().firstVisibleId==129 && viewport().expandedIds==std::vector<int>({10,100,110}),"restored tree position");
                require(!workspace.floatPanel(2) && workspace.isPanelVisible(2),"inspector reopens floating");
                passed=true; workspace.requestClose(); return;
            }
            switch (step++) {
            case 0:
                require(h->selectedTreeId(1)==40,"default selection");
                require(workspace.dockPanel(2,1,xn::dock::Placement::right),"dock the inspector to the right");
                h->focus(1); return;
            case 1: press(Key::down); return;
            case 2:
                require(h->selectedTreeId(1)==70 && inspector->text(2)==L"Key light","native Down selects light and loads properties");
                require(workspace.floatPanel(2) && workspace.form(2)==inspector,"float keeps form");
                inspector->setCheckState(3,xn::ui::CheckState::mixed);
                require(!inspector->checked(3) && inspector->checkState(3)==xn::ui::CheckState::mixed,
                        "mixed checkbox loaded without a model change");
                inspector->focus(3); return;
            case 3: press(Key::space); return;
            case 4:
                require(inspector->checkState(3)==xn::ui::CheckState::checked,"native activation checks a mixed box");
                inspector->focus(7); return;
            case 5: press(Key::space); return;
            case 6:
                require(inspector->checkState(3)==xn::ui::CheckState::unchecked,"undo restores original light visibility");
                inspector->setText(2,name);
                inspector->focus(7); return;
            case 7: press(Key::space); return;
            case 8:
                require(inspector->text(2)==L"Key light","undo restores name in floating inspector");
                inspector->focus(8); return;
            case 9: press(Key::space); return;
            case 10:
                require(inspector->text(2)==name,"redo restores Unicode name");
                require(h->setTreeViewport(1,{{10,100,110},129,0}) && viewport().firstVisibleId==129,"scrolled branch");
                h->setText(4,L"СВЕТ");
                require(h->selectedTreeId(1)==70 && inspector->text(2)==name,"case-insensitive Unicode search");
                h->focus(4); return;
            case 11: press(Key::escape); return;
            case 12:
                require(h->text(4).empty() && h->selectedTreeId(1)==70,"Escape clears the query and restores the selection");
                require(viewport().firstVisibleId==129 && viewport().expandedIds==std::vector<int>({10,100,110}),"clear restores previous viewport");
                passed=true; workspace.requestClose(); break;
            }
        } catch (const std::exception& e) {std::cerr<<"Step "<<step<<": "<<e.what()<<'\n'; workspace.requestClose();}
    };
    std::vector<xn::ui::Id> ids;
    if (group) ids={40,70,100};
    return runInspector(workspace,argv[1],events,false,std::move(ids)) || !passed;
}
