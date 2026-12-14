#include "files_macos.hpp"

@implementation XNFileReceiver
- (void)acceptFiles:(const xn::FileHandler&)callback {
    handler=callback;
    if (handler) [self registerForDraggedTypes:@[NSPasteboardTypeFileURL]];
    else [self unregisterDraggedTypes];
}
- (NSDragOperation)draggingEntered:(id<NSDraggingInfo>)sender {
    gesture.leave();
    return [self draggingUpdated:sender];
}
- (NSDragOperation)draggingUpdated:(id<NSDraggingInfo>)sender {
    if (!(sender.draggingSourceOperationMask&NSDragOperationCopy) ||
        ![sender.draggingPasteboard.types containsObject:NSPasteboardTypeFileURL]) {
        gesture.leave();
        return NSDragOperationNone;
    }
    NSPoint p=[self convertPoint:sender.draggingLocation fromView:nil];
    return gesture.move({&handler,int(p.x),int(p.y)},{NSPasteboardTypeFileURL.UTF8String}) ?
        NSDragOperationCopy : NSDragOperationNone;
}
- (void)draggingExited:(id<NSDraggingInfo>)sender { gesture.leave(); }
- (BOOL)prepareForDragOperation:(id<NSDraggingInfo>)sender {return gesture.accepted();}
- (BOOL)performDragOperation:(id<NSDraggingInfo>)sender {
    return gesture.drop([&]{
        std::vector<std::wstring> paths;
        NSArray* urls=[sender.draggingPasteboard readObjectsForClasses:@[NSURL.class]
            options:@{NSPasteboardURLReadingFileURLsOnlyKey:@YES}];
        for (NSURL* url in urls) if (url.fileURL && url.path.length) {
            NSData* bytes=[url.path dataUsingEncoding:NSUTF32LittleEndianStringEncoding];
            std::wstring name(bytes.length/sizeof(wchar_t),L'\0');
            [bytes getBytes:name.data() length:bytes.length];
            paths.push_back(std::move(name));
        }
        return paths;
    });
}
@end
