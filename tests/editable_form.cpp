#include "xn/dock.hpp"
#include <iostream>
#include <string>
#ifdef __APPLE__
#import <AppKit/AppKit.h>
#endif

namespace {
using namespace xn;
enum : ui::Id { start = 1, name, notes, mirror, finish };
constexpr dock::PanelId inspector = 10, object = 20;

struct Fixture {
    bool docked, ok = true, finished = false, returned = false;
    int changes = 0;
    dock::Workspace work{L"Editable form test"};
    ui::FormView* mounted = nullptr;

    void expect(bool value, const char* message) {
        if (!value) { std::cerr << message << '\n'; ok = false; }
    }
    ui::Form definition() {
        ui::Form form;
        form.title = L"Editable form test";
        form.padding = 8;
        form.content = ui::column({ui::row({ui::button(start,L"Start"),ui::space()}), ui::textField(name,L"initial"),
            ui::multilineField(notes,L"\u0416\u732b"), ui::label(L"",mirror), ui::button(finish,L"Finish")},2);
        form.onChange = [&](ui::FormView& view,ui::Id id) {
            ++changes;
            if (id == name) view.setTextSilently(mirror,view.text(name));
        };
        form.onAction = [&](ui::FormView& view,ui::Id id) {
            if (id == start) {
                mounted = &view;
                expect(!docked || work.form(inspector) == mounted,"workspace form identity");
                expect(view.setTextSilently(name,L"silent") && changes == 0,"silent write notified");
                view.setText(name,L"ab");
                view.setText(name,L"ab");
                expect(changes == 1 && view.text(mirror) == L"ab","setText notification or readback");
                view.focus(notes);
            } else if (id == finish) {
                expect(mounted == &view && (!docked || (returned && work.form(inspector) == mounted)),
                       "form identity after docking");
                expect(view.text(name) == L"ab\u0416\u732bX" && view.text(mirror) == view.text(name),
                       "insertion point or selection lost during transfer");
                expect(view.text(notes) == L"\u0416\u732b\nY","multiline edit or clipboard failed");
                expect(changes >= 6,"missing change callbacks");
                finished = true;
                if (docked) work.requestClose(); else view.close();
            }
        };
        return form;
    }
    void redock() {
        expect(work.form(inspector) == mounted && mounted && mounted->text(name) == L"abX",
               "editing with active selection in the floating window");
        returned = work.dockPanel(inspector,object,dock::Placement::tabs);
        expect(returned,"redock failed");
    }
    int run() {
        int rc;
        if (docked) {
            expect(!work.form(inspector),"form before mount");
            auto invalid = definition();
            invalid.content = ui::row({ui::column({ui::checkBox(77,L"Unsupported control",false)})});
            expect(!work.addPanel({30,L"Invalid",invalid}),"unsupported form accepted");
            if (!work.addPanel({inspector,L"Inspector",definition()}) ||
                !work.addPanel({object,L"Object",ui::Form{}}) ||
                !work.setCommands({{{L'R'},[&]{ redock(); }}})) return 1;
            rc = work.run({{inspector,object}});
            expect(!work.form(inspector),"form after unmount");
        } else rc = ui::run(definition());
        return rc == 0 && ok && finished ? 0 : 1;
    }
};

#ifdef __APPLE__
NSButton* findButton(NSView* view,NSString* title) {
    if ([view isKindOfClass:NSButton.class] && [((NSButton*)view).title isEqual:title]) return (NSButton*)view;
    for (NSView* child in view.subviews) if (auto* button = findButton(child,title)) return button;
    return nil;
}
bool dragTabOutside(NSWindow* window) {
    NSView* root = window.contentView;
    auto event = [&](NSEventType type,NSPoint at) {
        return [NSEvent mouseEventWithType:type location:at modifierFlags:0 timestamp:NSProcessInfo.processInfo.systemUptime
            windowNumber:window.windowNumber context:nil eventNumber:1 clickCount:1 pressure:1];
    };
    auto down = [root convertPoint:NSMakePoint(40,12) toView:nil];
    auto corner = window.screen.visibleFrame.origin;
    auto outside = [window convertPointFromScreen:NSMakePoint(corner.x+2,corner.y+2)];
    NSView* target = [root hitTest:[root.superview convertPoint:down fromView:nil]];
    if (target != root) {
        NSLog(@"Tab hit %@ at %@; root %@",target,NSStringFromPoint(down),root);
        return false;
    }
    // AppKit sends the complete tracking sequence to the initial hit view.
    // Drive that responder on the hosted WindowServer without moving a user's
    // physical pointer. Keyboard events below still go through the NSWindow.
    [target mouseDown:event(NSEventTypeLeftMouseDown,down)];
    [target mouseDragged:event(NSEventTypeLeftMouseDragged,outside)];
    [target mouseUp:event(NSEventTypeLeftMouseUp,outside)];
    return true;
}
void typeCharacter(NSWindow* window,NSString* character,unsigned short code) {
    [window sendEvent:[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0
        timestamp:0 windowNumber:window.windowNumber context:nil characters:character charactersIgnoringModifiers:character
        isARepeat:NO keyCode:code]];
}
int exercise(Fixture& f) {
    [NSApplication sharedApplication];
    __block unsigned phase = 0;
    __block NSWindow* original = nil;
    __block NSTextView* field = nil;
    __block NSTextView* multiline = nil;
    NSTimer* timer = [NSTimer scheduledTimerWithTimeInterval:.06 repeats:YES block:^(NSTimer* t) {
        if (!original) {
            for (NSWindow* w in NSApp.windows) if (w.visible && findButton(w.contentView,@"Start")) { original=w; break; }
            if (!original) return;
        }
        switch (++phase) {
        case 1:
            [NSApp activateIgnoringOtherApps:YES];
            [original makeKeyAndOrderFront:nil];
            [findButton(original.contentView,@"Start") performClick:nil];
            multiline = (NSTextView*)original.firstResponder;
            if (![multiline isKindOfClass:NSTextView.class]) { f.expect(false,"initial multiline focus"); break; }
            [multiline selectAll:nil]; [multiline copy:nil];
            f.mounted->focus(name);
            field = (NSTextView*)original.firstResponder;
            if (![field isKindOfClass:NSTextView.class] || field == multiline) { f.expect(false,"name focus"); break; }
            [field setSelectedRange:NSMakeRange(2,0)];
            [field setMarkedText:@"cd" selectedRange:NSMakeRange(2,0) replacementRange:NSMakeRange(NSNotFound,0)];
            [field insertText:@"cd" replacementRange:field.markedRange];
            f.expect(f.mounted->text(name) == L"abcd","IME commit");
            field.selectedRange = NSMakeRange(2,2);
            if (f.docked) f.expect(dragTabOutside(original),"tab hit testing");
            return;
        case 2:
            f.expect((field.window != original) == f.docked && field.window.firstResponder == field &&
                     NSEqualRanges(field.selectedRange,NSMakeRange(2,2)),"float responder and selection");
            typeCharacter(field.window,@"X",7);
            field.selectedRange = NSMakeRange(2,0);
            if (f.docked) f.redock();
            return;
        case 3:
            f.expect(field.window == original && original.firstResponder == field &&
                     NSEqualRanges(field.selectedRange,NSMakeRange(2,0)),"redock responder and caret");
            [field paste:nil];
            f.mounted->focus(notes);
            multiline.selectedRange = NSMakeRange(multiline.string.length,0);
            [multiline insertNewline:nil];
            typeCharacter(original,@"Y",16);
            [t invalidate];
            if (auto* button = findButton(original.contentView,@"Finish")) [button performClick:nil];
            else { f.expect(false,"finished editor in original window"); f.work.requestClose(); }
            return;
        }
        [t invalidate];
        if (f.docked) f.work.requestClose(); else [original close];
    }];
    int result = f.run();
    [timer invalidate];
    return result;
}
#endif
}
int main(int argc,char** argv) {
    if (argc != 2) return 2;
    Fixture fixture{std::string(argv[1]) == "docked"};
#ifdef __APPLE__
    @autoreleasepool { return exercise(fixture); }
#else
    return fixture.run();
#endif
}
