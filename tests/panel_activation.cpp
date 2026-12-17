#include "xn/extensions/document_tabs.hpp"
#include <cstdio>
#ifdef _WIN32
#include "win32_demo.hpp"
#include <commctrl.h>
#elif defined(__APPLE__)
#import <AppKit/AppKit.h>
#else
#include <X11/Xlib.h>
#include <X11/keysym.h>
#endif

namespace {
using namespace xn;
using namespace xn::dock;

// The navigation and both edits use actual native controls. Replace a selection
// after returning to the editor so a reset caret also fails the test.
#ifdef _WIN32
using Focus=HWND;
Focus focused() {return GetFocus();}
bool selectText() {
    if (!focused()) return false;
    SendMessageW(focused(),EM_SETSEL,2,4);
    return SendMessageW(focused(),EM_GETSEL,0,0)==MAKELONG(2,4);
}
bool navigate(bool down) {
    wchar_t cls[64]{};
    GetClassNameW(focused(),cls,64);
    if (std::wstring(cls)!=WC_TREEVIEWW) return false;
    SendMessageW(focused(),WM_KEYDOWN,down?VK_DOWN:VK_UP,1);
    SendMessageW(focused(),WM_KEYUP,down?VK_DOWN:VK_UP,1);
    return true;
}
bool replaceSelection() {
    if (SendMessageW(focused(),EM_GETSEL,0,0)!=MAKELONG(2,4)) return false;
    SendMessageW(focused(),WM_CHAR,'X',1);
    return true;
}
#elif defined(__APPLE__)
using Focus=NSResponder*;
NSWindow* frontWindow() {
    // Background AppKit test processes can have a first responder but no key window.
    if (NSApp.keyWindow) return NSApp.keyWindow;
    for (NSWindow* w in NSApp.orderedWindows)
        if (w.visible && [w.title isEqual:@"Document activation"]) return w;
    return nil;
}
Focus focused() {return frontWindow().firstResponder;}
bool selectText() {
    if (![focused() isKindOfClass:NSTextView.class]) return false;
    [(NSTextView*)focused() setSelectedRange:NSMakeRange(2,2)];
    return true;
}
bool navigate(bool down) {
    if (![focused() isKindOfClass:NSClassFromString(@"XNRowCollection")]) return false;
    NSString* chars=[NSString stringWithFormat:@"%C",unichar(down?NSDownArrowFunctionKey:NSUpArrowFunctionKey)];
    [focused() keyDown:[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint
        modifierFlags:NSEventModifierFlagFunction timestamp:NSProcessInfo.processInfo.systemUptime
        windowNumber:frontWindow().windowNumber context:nil characters:chars
        charactersIgnoringModifiers:chars isARepeat:NO keyCode:(down?125:126)]];
    return true;
}
bool replaceSelection() {
    auto* text=(NSTextView*)focused();
    if (![text isKindOfClass:NSTextView.class] || !NSEqualRanges(text.selectedRange,NSMakeRange(2,2))) return false;
    [text insertText:@"X" replacementRange:NSMakeRange(NSNotFound,0)];
    return true;
}
#else
using Focus=::Window;
Display* display=nullptr;
Focus focused() {
    ::Window w{}; int revert;
    XGetInputFocus(display,&w,&revert);
    return w;
}
bool key(KeySym symbol,unsigned state=0) {
    auto w=focused();
    if (w==None || w==PointerRoot) return false;
    XEvent event{};
    event.xkey.type=KeyPress; event.xkey.window=w; event.xkey.display=display;
    event.xkey.root=DefaultRootWindow(display); event.xkey.same_screen=True;
    event.xkey.keycode=XKeysymToKeycode(display,symbol); event.xkey.state=state;
    const auto sent=XSendEvent(display,w,False,KeyPressMask,&event);
    XSync(display,False);
    return sent;
}
bool selectText() {
    return key(XK_Home) && key(XK_Right) && key(XK_Right) &&
           key(XK_Right,ShiftMask) && key(XK_Right,ShiftMask);
}
bool navigate(bool down) {return key(down?XK_Down:XK_Up);}
bool replaceSelection() {return key(XK_x,ShiftMask);}
#endif

bool exercise() {
    Workspace app(L"Document activation");
    int prompts=0,saves=0,discards=0,selections=0;
    bool ok=true,armed=false,done=false;
    document_tabs::Tabs tabs({
        [&](int){++prompts;return document_tabs::Choice::cancel;},
        [&](int){++saves;return false;},
        [&](int){++discards;return false;}
    });
    for (int id:{10,20}) {
        ui::Form page;
        page.content=ui::column({ui::textField(1,L"First"),ui::textField(2,L"Initial")});
        if (!tabs.add(app,{id,L"Page",std::move(page)})) return false;
    }
    ui::Form tree;
    tree.content=ui::treeView(7,{{-1,L"B",{},{},20},{-1,L"A",{},{},10}},0);
    tree.onChange=[&](ui::FormView& view,int field) {
        if (!armed || field!=7) return;
        ++selections;
        ok &= app.activatePanel(view.selectedTreeId(7));
    };
    if (!app.addPanel({1,L"Documents",std::move(tree)}) || app.activatePanel(10)) return false;
    WorkspaceEvents events;
    int tick=0;
    Focus editor{},navigator{};
    ui::FormView* page=nullptr;
    auto active=[&](int id) {
        const auto group=app.tabGroup(10);
        return group.active==id && group.tabs==std::vector<int>({10,20});
    };
    events.onOpened=[&] {
        page=app.form(10);
        ok=page && app.dockPanel(1,10,Placement::left);
    };
    events.onTick=[&] {
        if (++tick%5 || tick<10) return;
        const int phase=tick/5-2;
        const bool floating=phase>=10;
        auto step=[&]() -> bool {
            switch (phase%10) {
            case 0:
                armed=false;
                if (floating && !(app.floatPanel(10) && app.dockPanel(20,10,Placement::tabs))) return false;
                if (!app.activatePanel(10,FocusPolicy::restore) || !active(10)) return false;
                if (!page->setTextSilently(2,L"abcdef") || !tabs.setModified(10,true)) return false;
                page->focus(2);
                return app.form(1)->setSelectedTreeId(7,20);
            case 1:
                editor=focused();
                return editor && selectText();
            case 2:
                return app.activatePanel(20,FocusPolicy::restore) && active(20);
            case 3:
                if (!app.activatePanel(1,FocusPolicy::restore)) return false;
                app.form(1)->focus(7);
                return true;
            case 4:
                navigator=focused();
                armed=true;
                selections=0;
                return navigator && navigator!=editor && navigate(true);
            case 5:
                if (selections!=1 || !active(10) || focused()!=navigator ||
                    !app.activatePanel(10) || app.activatePanel(0) ||
                    app.activatePanel(999,FocusPolicy::restore) || focused()!=navigator) return false;
                return navigate(false);
            case 6:
                return selections==2 && active(20) && focused()==navigator && navigate(true);
            case 7:
                return selections==3 && active(10) && focused()==navigator &&
                    app.isPanelFloating(10)==floating && app.form(10)==page &&
                    page->text(2)==L"abcdef" && tabs.modified(10) &&
                    app.activatePanel(10,FocusPolicy::restore);
            case 8:
                return focused()==editor && replaceSelection();
            case 9:
                if (page->text(2)!=L"abXef" || !tabs.modified(10) || !active(10)) return false;
                if (floating) {
                    done=true;
                    return app.setPanelVisible(20,false) && !app.activatePanel(20,FocusPolicy::restore) &&
                           !app.isPanelVisible(20) && focused()==editor;
                }
                return true;
            }
            return false;
        };
        const bool passed=ok && step();
        ok=ok && passed && !prompts && !saves && !discards;
        if (!ok) std::fprintf(stderr,"activation step=%d active=%d selections=%d tree=%d edit=%d close/save/discard=%d/%d/%d\n",
            phase,app.tabGroup(10).active,selections,int(focused()==navigator),int(focused()==editor),prompts,saves,discards);
#ifdef __APPLE__
        if (!ok) NSLog(@"key=%@ windows=%@ focus=%@", NSApp.keyWindow,NSApp.orderedWindows,focused());
#endif
        if (!ok || done) app.requestClose();
    };
    return app.run({{10,20,1}},events)==0 && ok && done && !app.activatePanel(10);
}
}

int main() {
#ifdef _WIN32
    return win32test::onDesktop([](std::wstring&){win32test::require(exercise(),"document activation");});
#elif defined(__APPLE__)
    @autoreleasepool {return exercise()?0:1;}
#else
    display=XOpenDisplay(nullptr);
    if (!display) return 77;
    const auto passed=exercise();
    XCloseDisplay(display);
    return passed?0:1;
#endif
}
