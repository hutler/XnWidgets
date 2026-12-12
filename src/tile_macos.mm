#include "collection_macos.hpp"

@interface XNAssetTiles : XNTileView <NSTextFieldDelegate> {
    std::shared_ptr<xn::ui::detail::TilePeer> grid;
    NSTextField* nameField;
    BOOL endingFocus;
}
@end

@implementation XNAssetTiles
- (void)bindRename {
    __weak XNAssetTiles* weakView=self;
    grid->openEditor=[weakView](xn::ui::detail::TileRect r,const std::wstring& value) {
        XNAssetTiles* view=weakView;
        if (!view || !view->enabled || !view.window || view.isHiddenOrHasHiddenAncestor) return false;
        auto* field=[[NSTextField alloc] initWithFrame:NSMakeRect(r.x,r.y,r.w,r.h)];
        field.stringValue=[[NSString alloc] initWithBytes:value.data() length:value.size()*sizeof(wchar_t)
                                                  encoding:NSUTF32LittleEndianStringEncoding];
        field.font=view->font;
        field.bezeled=NO;
        field.cell.usesSingleLineMode=YES;
        field.textColor=color(view->palette.text);
        field.backgroundColor=color(view->palette.background);
        field.drawsBackground=YES;
        view->nameField=field;
        [view addSubview:field];
        if (![view.window makeFirstResponder:field]) {
            [field removeFromSuperview]; view->nameField=nil; return false;
        }
        [field selectText:nil];
        field.delegate=view;
        [NSNotificationCenter.defaultCenter addObserver:view selector:@selector(nameWindowResigned:)
            name:NSWindowDidResignKeyNotification object:view.window];
        return true;
    };
    grid->positionEditor=[weakView](xn::ui::detail::TileRect r) {
        XNAssetTiles* view=weakView;
        if (view) view->nameField.frame=NSMakeRect(r.x,r.y,r.w,r.h);
    };
    grid->closeEditor=[weakView] {
        XNAssetTiles* view=weakView;
        if (!view) return;
        [NSNotificationCenter.defaultCenter removeObserver:view name:NSWindowDidResignKeyNotification object:nil];
        auto* field=view->nameField;
        field.delegate=nil;
        if (!view->endingFocus && field.currentEditor && view.window.firstResponder==field.currentEditor)
            [view.window makeFirstResponder:view];
        [field removeFromSuperview];
        view->nameField=nil;
    };
}
- (void)nameWindowResigned:(NSNotification*)note { grid->cancelRename(); }
- (void)controlTextDidEndEditing:(NSNotification*)note {
    endingFocus=YES; grid->cancelRename(); endingFocus=NO;
}
- (BOOL)control:(NSControl*)control textView:(NSTextView*)editor doCommandBySelector:(SEL)command {
    if (editor.hasMarkedText) return NO;
    if (command==@selector(cancelOperation:)) { grid->cancelRename(); return YES; }
    if (command!=@selector(insertNewline:)) return NO;
    NSData* bytes=[editor.string dataUsingEncoding:NSUTF32LittleEndianStringEncoding];
    std::wstring value(bytes.length/sizeof(wchar_t),L'\0');
    [bytes getBytes:value.data() length:bytes.length];
    grid->submitRename(value);
    return YES;
}
- (void)configure:(const xn::desktop::Item&)item scale:(double)density font:(NSFont*)face accent:(xn::ui::Color)accent {
    if (grid!=item.tiles) {
        grid=item.tiles;
        [self bindRename];
    }
    nameField.font=face;
    [super configure:item scale:density font:face accent:accent];
}
- (void)resizeModel { if (grid) grid->resize(int(NSWidth(self.bounds)),int(NSHeight(self.bounds)),scale); }
- (void)paintModel:(const xn::ui::detail::TilePainter&)painter {
    if (grid) grid->paint(painter,palette,self.window.firstResponder==self,self.window.backingScaleFactor);
}
- (BOOL)resignFirstResponder {
    if (grid) grid->cancel();
    return [super resignFirstResponder];
}
- (void)mouseDown:(NSEvent*)e {
    if (!enabled) return;
    [self.window makeFirstResponder:self];
    grid->resize(int(NSWidth(self.bounds)),int(NSHeight(self.bounds)),scale);
    if (e.modifierFlags & NSEventModifierFlagControl) {
        grid->context([self pointerForEvent:e]);
        return;
    }
    grid->press([self pointerForEvent:e],e.modifierFlags & NSEventModifierFlagCommand,
                e.modifierFlags & NSEventModifierFlagShift,e.clickCount==2);
}
- (void)mouseDragged:(NSEvent*)e {
    if (!enabled) return;
    auto p=[self pointerForEvent:e];
    grid->move(p);
}
- (void)mouseUp:(NSEvent*)e {
    if (enabled) grid->release([self pointerForEvent:e]);
}
- (void)rightMouseDown:(NSEvent*)e {
    if (!enabled) return;
    if (self.menu) { [super rightMouseDown:e]; return; }
    [self.window makeFirstResponder:self];
    grid->context([self pointerForEvent:e]);
}
- (void)scrollWheel:(NSEvent*)e {
    if (!enabled) return;
    double unit=e.hasPreciseScrollingDeltas ? 32. : 1.;
    grid->scroll(-e.scrollingDeltaY/unit);
}
- (void)sendKey:(xn::ui::detail::TileKey)key range:(BOOL)range {
    grid->key(key,range);
}
- (void)keyDown:(NSEvent*)event {
    auto chars=event.charactersIgnoringModifiers;
    if (enabled && chars.length==1 && [chars characterAtIndex:0]==0x1b) grid->cancel();
    else [super keyDown:event];
}
- (BOOL)contextKey {
    return grid->keyboardContext([self](int x,int y) {
        auto point=[self.window convertPointToScreen:[self convertPoint:NSMakePoint(x,y) toView:nil]];
        return xn::ui::MenuPoint{int(std::lround(point.x)),int(std::lround(point.y))};
    });
}
@end

namespace xn::ui::detail {
void enableTiles() {
    desktop::tileViewFactory.store([]() -> NSView* { return [XNAssetTiles new]; }, std::memory_order_relaxed);
}
}
