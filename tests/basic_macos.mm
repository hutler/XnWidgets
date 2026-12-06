#import <AppKit/AppKit.h>
#include "xn/ui.hpp"

int main() {
    @autoreleasepool {
        using namespace xn::ui;
        [NSApplication sharedApplication];
        Form form;
        form.title = L"Basic form test";
        auto icon = std::make_shared<Icon>(Icon{1,1,{0xff3377aa}});
        form.content = column({label(L"Initial", 1), toolbar({
            {2,L"Update",{L'U'},L"Update count",icon}, {3,L"Close"}}, ToolbarDisplay::iconsOnly)});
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
                NSButton* close = controls[2];
                const bool compact = update.image.representations.count > 0 && update.imagePosition == NSImageOnly &&
                    [update.toolTip isEqualToString:@"Update count"] && [update.accessibilityLabel isEqualToString:@"Update"] &&
                    [update.keyEquivalent isEqualToString:@"u"] && update.frame.size.width == update.frame.size.height &&
                    close.frame.origin.x >= NSMaxX(update.frame) && [close.title isEqualToString:@"Close"];
                [update performClick:nil];
                NSTextField* label = controls[0];
                verified = compact && [label.stringValue isEqualToString:@"Updated"] && !update.enabled &&
                           [window.title isEqualToString:@"Updated title"];
                if (!verified) NSLog(@"reps=%lu position=%ld expected=%ld tip=%@ name=%@ key=%@ frame=%@ close=%@ frame=%@ label=%@ enabled=%d title=%@",
                    (unsigned long)update.image.representations.count, (long)update.imagePosition, (long)NSImageOnly,
                    update.toolTip, update.accessibilityLabel, update.keyEquivalent, NSStringFromRect(update.frame),
                    close.title, NSStringFromRect(close.frame), label.stringValue, update.enabled, window.title);
                [(NSButton*)controls[2] performClick:nil];
                return;
            }
        }];
        int result = run(std::move(form));
        [timer invalidate];
        return result == 7 && verified ? 0 : 1;
    }
}
