#include "xn/dock.hpp"
#include "xn/extensions/skins.hpp"
#include <iostream>
#include <stdexcept>
#ifdef __APPLE__
#import <AppKit/AppKit.h>
#else
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#endif

namespace {
using namespace xn;
void check(bool value, const char* message) {
    if (!value) throw std::runtime_error(message);
}

#ifdef __APPLE__
NSView* child(dock::NativeHandle h) { return (__bridge NSView*)h.view; }
bool hasInk(dock::NativeHandle h, ui::Color rgb) {
    auto* view = child(h).window.contentView;
    NSRect rect = NSMakeRect(0,0,NSWidth(view.bounds),28);
    auto* rep = [view bitmapImageRepForCachingDisplayInRect:rect];
    [view cacheDisplayInRect:rect toBitmapImageRep:rep];
    for (NSInteger y=0; y<rep.pixelsHigh; ++y) {
        for (NSInteger x=4; x<rep.pixelsWide; x+=8) {
            auto* c = [[rep colorAtX:x y:y] colorUsingColorSpace:NSColorSpace.sRGBColorSpace];
            if (std::abs(c.redComponent*255-(rgb>>16&255)) < 2 &&
                std::abs(c.greenComponent*255-(rgb>>8&255)) < 2 &&
                std::abs(c.blueComponent*255-(rgb&255)) < 2) return true;
        }
    }
    [[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:@"skin-dock.png" atomically:YES];
    NSLog(@"Missing %06x in %@, cache %ld x %ld",rgb, view,(long)rep.pixelsWide,(long)rep.pixelsHigh);
    return false;
}
struct NativeInput {
    NSTextField* field = nil;
    void mount(dock::NativeHandle h) {
        field = [[NSTextField alloc] initWithFrame:NSMakeRect(0,0,120,24)];
        [child(h) addSubview:field];
    }
    void type(dock::NativeHandle h) {
        check(field.superview == child(h), "native text field was lost");
        [field.window makeKeyAndOrderFront:nil];
        [field.window makeFirstResponder:field];
        auto* editor = (NSTextView*)field.currentEditor;
        check(editor != nil, "native text focus");
        [editor insertText:@"x" replacementRange:NSMakeRange(editor.string.length,0)];
        check([editor.string hasSuffix:@"x"], "native text entry");
    }
};
#else
bool hasInk(dock::NativeHandle h, ui::Color rgb) {
    auto* d = static_cast<Display*>(h.display);
    Window root, parent, *children=nullptr;
    unsigned n;
    check(XQueryTree(d,h.xid,&root,&parent,&children,&n), "native parent");
    if (children) XFree(children);
    XWindowAttributes attr{};
    XGetWindowAttributes(d,parent,&attr);
    auto* image = XGetImage(d,parent,0,0,attr.width,28,AllPlanes,ZPixmap);
    check(image != nullptr,"dock snapshot");
    bool found=false;
    for (int y=0; !found && y<image->height; ++y)
        for (int x=4; !found && x<image->width; x+=8) found=XGetPixel(image,x,y)==rgb;
    XDestroyImage(image);
    return found;
}
// A native panel's client owns its input connection and widget.
struct NativeInput {
    Display* display = XOpenDisplay(nullptr);
    Window field = None;
    ~NativeInput() { if (display) XCloseDisplay(display); }
    void mount(dock::NativeHandle h) {
        check(display != nullptr,"text input connection");
        XSync(static_cast<Display*>(h.display),False);
        field = XCreateSimpleWindow(display,h.xid,0,0,120,24,0,0,0);
        XSelectInput(display,field,KeyPressMask);
        XMapWindow(display,field);
        XSync(display,False);
    }
    void type(dock::NativeHandle h) {
        XSync(static_cast<Display*>(h.display),False);
        XSetInputFocus(display,field,RevertToParent,CurrentTime);
        XEvent key{};
        key.xkey.type=KeyPress; key.xkey.display=display; key.xkey.window=field;
        key.xkey.keycode=XKeysymToKeycode(display,XK_x);
        XSendEvent(display,InputFocus,False,KeyPressMask,&key);
        XSync(display,False);
        char text[8]{};
        check(XCheckTypedWindowEvent(display,field,KeyPress,&key) &&
              XLookupString(&key.xkey,text,sizeof(text),nullptr,nullptr)==1 && text[0]=='x',"native text entry");
    }
};
#endif

int run(const char* directory) {
    const auto pack=skins::load(directory);
    ui::Theme theme;
    theme.artwork=pack.artwork;
    dock::Workspace workspace(L"Dock skin test",[&]{ return theme; });
    dock::NativeHandle handle;
    dock::NativePanel panel;
    panel.onCreate=[&](auto v){handle=v.handle;};
    check(workspace.addPanel({1,L"Inspector",panel}) && workspace.addPanel({2,L"Scene",dock::NativePanel{}}),
          "register native panels");
    NativeInput input;
    int step=0;
    bool passed=false;
    dock::WorkspaceEvents events;
    events.frameIntervalMs=40;
    events.onTick=[&] {
        try {
            switch (++step) {
            case 2:
                check(hasInk(handle,0x87ebe7) && hasInk(handle,0x2a4554),"Cobalt dock tab and strip");
                input.mount(handle);
                input.type(handle);
                check(workspace.floatPanel(1),"float");
                break;
            case 4:
                check(hasInk(handle,0x87ebe7) && hasInk(handle,0x2a4554),"floating host artwork");
                input.type(handle);
                theme.artwork.reset(); workspace.repaint();
                break;
            case 6:
                check(!hasInk(handle,0x87ebe7) && !hasInk(handle,0x2a4554),"remove skin");
                theme.artwork=pack.artwork;
                check(workspace.dockPanel(1,2,dock::Placement::tabs),"redock");
                break;
            case 8:
                check(hasInk(handle,0x87ebe7),"restored skin");
                input.type(handle);
                passed=true; workspace.requestClose();
            }
        } catch (const std::exception& e) { std::cerr << e.what() << '\n'; workspace.requestClose(); }
    };
    return workspace.run({},events) || !passed;
}
}
int main(int argc,char** argv) {
    if (argc!=2) return 2;
#ifdef __APPLE__
    @autoreleasepool { return run(argv[1]); }
#else
    return run(argv[1]);
#endif
}
