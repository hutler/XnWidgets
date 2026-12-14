#pragma once
#import <AppKit/AppKit.h>
#include "file_drag.hpp"

@interface XNFileReceiver : NSView <NSDraggingDestination> {
@private
    xn::FileHandler handler;
    xn::detail::FileDrag gesture;
}
- (void)acceptFiles:(const xn::FileHandler&)callback;
@end
