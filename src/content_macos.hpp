#pragma once
#include "files_macos.hpp"
#include "desktop_host.hpp"

@interface XNContentView : XNFileReceiver <NSTextViewDelegate> {
@public
    xn::desktop::Window* owner;
}
@property(nonatomic, strong) NSColor* fill;
@property(nonatomic, copy) NSArray<NSView*>* tabStops;
- (void)pressed:(NSButton*)sender;
- (void)formCommand:(NSMenuItem*)sender;
@end
