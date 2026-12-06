#import <AppKit/AppKit.h>
#include "xn/ui.hpp"

int main() {
    @autoreleasepool {
        using namespace xn::ui;
        [NSApplication sharedApplication];
        Form form;
        form.title = L"Basic form test";
        form.content = column({label(L"Initial", 1), button(2, L"Update"), button(3, L"Close")});
        form.onAction = [](FormView& view, Id id) {
            if (id == 2) {
                view.setText(1, L"Updated");
                view.setEnabled(2, false);
                view.setTitle(L"Updated title");
            } else if (id == 3) view.closeWithResult(7);
        };
        __block bool verified = false;
        NSTimer* timer = [NSTimer scheduledTimerWithTimeInterval:0.03 repeats:YES block:^(NSTimer* t) {
            for (NSWindow* window in NSApp.windows) {
                if (![window.title isEqualToString:@"Basic form test"]) continue;
                NSArray* controls = window.contentView.subviews;
                if (controls.count != 3) continue;
                [t invalidate];
                NSButton* update = controls[1];
                [update performClick:nil];
                NSTextField* label = controls[0];
                verified = [label.stringValue isEqualToString:@"Updated"] && !update.enabled &&
                           [window.title isEqualToString:@"Updated title"];
                [(NSButton*)controls[2] performClick:nil];
                return;
            }
        }];
        int result = run(std::move(form));
        [timer invalidate];
        return result == 7 && verified ? 0 : 1;
    }
}
