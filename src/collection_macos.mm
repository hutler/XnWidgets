#include "collection_macos.hpp"

static NSString* cellText(const std::wstring& s) {
    return [[NSString alloc] initWithBytes:s.data() length:s.size()*sizeof(wchar_t) encoding:NSUTF32LittleEndianStringEncoding];
}

@interface XNRowCollection : XNTileView <NSTextFieldDelegate> {
    NSControl* field;
    NSTextField* reason;
    id monitor;
    std::shared_ptr<xn::ui::detail::CollectionPeer> collection;
}
@end

@implementation XNRowCollection
- (void)dealloc {
    if (monitor) [NSEvent removeMonitor:monitor];
}
- (void)removeCell {
    if (monitor) { [NSEvent removeMonitor:monitor];monitor=nil; }
    if ([field isKindOfClass:NSTextField.class]) {
        ((NSTextField*)field).delegate=nil;
        if (field.currentEditor && self.window.firstResponder==field.currentEditor) [field abortEditing];
    }
    [field removeFromSuperview];field=nil;
    [reason removeFromSuperview];reason=nil;
}
- (void)positionCell {
    if (!field) return;
    if (!collection->editor.id) { [self removeCell];return; }
    auto r=collection->cellBounds();
    field.frame=NSMakeRect(r.x,r.y,r.w,r.h);
    reason.frame=NSMakeRect(0,r.y+2*r.h>NSHeight(self.bounds) ? r.y-r.h : r.y+r.h,NSWidth(self.bounds),r.h);
}
- (void)finishCell:(NSEvent*)e {
    bool tab=e.keyCode==48;
    auto& edit=collection->editor;
    if (e.keyCode==53) edit.cancel();
    else {
        std::wstring value;
        if (edit.cell.kind==xn::ui::CellKind::choice) {
            NSInteger index=[(NSPopUpButton*)field indexOfSelectedItem];
            if (index>=0) value=edit.cell.options.at(index);
        } else if (edit.cell.kind==xn::ui::CellKind::check)
            value=[(NSButton*)field state]==NSControlStateValueOn ? L"1" : L"0";
        else {
            NSString* s=field.currentEditor ? field.currentEditor.string : field.stringValue;
            NSData* data=[s dataUsingEncoding:NSUTF32LittleEndianStringEncoding];
            value.resize(data.length/sizeof(wchar_t));
            [data getBytes:value.data() length:data.length];
        }
        if (!collection->submitCell(value,tab ? (e.modifierFlags&NSEventModifierFlagShift ? -1 : 1) : 0)) {
            if (!reason) {
                reason=[NSTextField labelWithString:@""];
                reason.backgroundColor=NSColor.systemRedColor;reason.textColor=NSColor.whiteColor;reason.drawsBackground=YES;
                [self addSubview:reason];
            }
            reason.stringValue=cellText(edit.error);[self positionCell];return;
        }
    }
    [self removeCell];
    if (edit.id) [self openCell];
    else { [self.window makeFirstResponder:self];if (tab) routeFormTab(self,e); }
}
- (void)controlTextDidEndEditing:(NSNotification*)note {
    if (note.object==field) {
        // AppKit is already ending the editing session in this callback.
        auto* previous=field;
        field=nil;
        collection->editor.cancel();
        [self removeCell];
        [previous removeFromSuperview];
    }
}
- (void)openCell {
    [self removeCell];
    auto& edit=collection->editor;
    if (edit.cell.kind==xn::ui::CellKind::choice) {
        NSPopUpButton* popup=[[NSPopUpButton alloc] initWithFrame:NSZeroRect pullsDown:NO];
        for (auto& s:edit.cell.options) [popup addItemWithTitle:cellText(s)];
        [popup selectItemWithTitle:cellText(edit.value)];
        field=popup;
    } else if (edit.cell.kind==xn::ui::CellKind::check) {
        NSButton* check=[NSButton checkboxWithTitle:@"" target:nil action:nil];
        check.state=edit.value==L"1" ? NSControlStateValueOn : NSControlStateValueOff;
        field=check;
    } else {
        NSTextField* input=[[NSTextField alloc] initWithFrame:NSZeroRect];
        input.stringValue=cellText(edit.value);
        input.bezeled=NO;input.cell.usesSingleLineMode=YES;field=input;
    }
    field.font=font;field.toolTip=cellText(edit.cell.tooltip);
    [self addSubview:field];[self positionCell];
    if ([field isKindOfClass:NSTextField.class]) {
        // AppKit shares a field editor. Establish its selection before observing
        // end-edit notifications, just like the tile rename control.
        auto* input=(NSTextField*)field;
        if (![self.window makeFirstResponder:input]) {
            collection->editor.cancel();[self removeCell];return;
        }
        [input selectText:nil];
        input.delegate=self;
    } else if (![self.window makeFirstResponder:field]) {
        [self.window makeFirstResponder:self];
    }
    __weak XNRowCollection* weakSelf=self;
    monitor=[NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskKeyDown|NSEventMaskLeftMouseDown handler:^NSEvent*(NSEvent* e){
        XNRowCollection* v=weakSelf;
        if (!v || !v->field || e.window!=v.window) return e;
        if (e.type==NSEventTypeLeftMouseDown) {
            if (!NSPointInRect([v convertPoint:e.locationInWindow fromView:nil],v->field.frame)) {
                v->collection->editor.cancel();[v removeCell];
            }
            return e;
        }
        NSTextView* text=(NSTextView*)v->field.currentEditor;
        if (text.hasMarkedText) return e;
        if (e.keyCode==36 || e.keyCode==76 || e.keyCode==53 || e.keyCode==48) {
            [v finishCell:e];return nil;
        }
        return e;
    }];
}
- (BOOL)transferKey:(NSEvent*)e {
    if (!enabled || field || self.window.firstResponder!=self || !collection->ranges() ||
        !(e.modifierFlags&NSEventModifierFlagCommand) ||
        (e.modifierFlags&(NSEventModifierFlagControl|NSEventModifierFlagOption))) return NO;
    auto* key=e.charactersIgnoringModifiers.lowercaseString;
    NSPasteboard* board=NSPasteboard.generalPasteboard;
    if ([key isEqualToString:@"c"]) {
        if (auto value=collection->copyCells()) {
            auto* text=cellText(*value);
            if (text) { [board clearContents]; [board setString:text forType:NSPasteboardTypeString]; }
        }
        return YES;
    }
    if ([key isEqualToString:@"v"]) {
        auto* text=[board stringForType:NSPasteboardTypeString];
        auto* data=[text dataUsingEncoding:NSUTF32LittleEndianStringEncoding];
        if (data) {
            std::wstring value(data.length/sizeof(wchar_t),0);
            if (data.length) [data getBytes:value.data() length:data.length];
            collection->pasteCells(value);
        }
        return YES;
    }
    return NO;
}
- (BOOL)performKeyEquivalent:(NSEvent*)e {
    return [self transferKey:e] || [super performKeyEquivalent:e];
}
- (void)keyDown:(NSEvent*)e {
    if ([self transferKey:e]) return;
    if (e.keyCode==53 && collection->cancelPress()) return;
    if (e.keyCode==120 && collection->editCell(collection->selectedId(),-1)) { [self openCell];return; }
    [super keyDown:e];
}

- (BOOL)xnHandlesReturn { return enabled; }
- (void)configure:(const xn::desktop::Item&)item scale:(double)density font:(NSFont*)face accent:(xn::ui::Color)accent {
    collection=item.collection;
    __weak XNRowCollection* weakSelf=self;
    collection->syncEditor=[weakSelf]{[weakSelf positionCell];};
    collection->openEditor=[weakSelf]{[weakSelf openCell];};
    [super configure:item scale:density font:face accent:accent];
}
- (NSString*)view:(NSView*)view stringForToolTip:(NSToolTipTag)tag point:(NSPoint)p userData:(void*)data {
    if (!collection) return nil;
    auto tip=collection->cellTip(int(p.x),int(p.y));
    return tip.empty() ? nil : cellText(tip);
}
- (void)resizeModel {
    if (collection) collection->resize(int(NSWidth(self.bounds)),int(NSHeight(self.bounds)),scale);
    [self removeAllToolTips];
    [self addToolTipRect:self.bounds owner:self userData:nullptr];
    [self positionCell];
}
- (void)paintModel:(const xn::ui::detail::TilePainter&)painter {
    if (collection) collection->paint(painter,palette,self.window.firstResponder==self,self.window.backingScaleFactor);
}
- (BOOL)resignFirstResponder {
    if (collection) collection->cancelPress();
    return [super resignFirstResponder];
}
- (void)mouseDown:(NSEvent*)e {
    if (!enabled) return;
    [self.window makeFirstResponder:self];
    auto p=[self pointerForEvent:e];
    if (e.modifierFlags & NSEventModifierFlagControl) collection->context(p);
    else {
        collection->press(p.x,p.y,e.clickCount==2,e.modifierFlags&NSEventModifierFlagCommand,
                          e.modifierFlags&NSEventModifierFlagShift);
        if (collection->editor.id) [self openCell];
    }
}
- (void)mouseDragged:(NSEvent*)e {
    if (!enabled) return;
    auto p=[self pointerForEvent:e];
    collection->move(p.y,p.x);
}
- (void)mouseUp:(NSEvent*)e {
    if (!enabled) return;
    auto p=[self pointerForEvent:e];
    collection->release(p.x,p.y);
}
- (void)rightMouseDown:(NSEvent*)e {
    if (!enabled) return;
    if (self.menu) { [super rightMouseDown:e]; return; }
    [self.window makeFirstResponder:self];
    collection->context([self pointerForEvent:e]);
}
- (void)scrollWheel:(NSEvent*)e {
    if (!enabled) return;
    double unit=e.hasPreciseScrollingDeltas ? 32. : 1.;
    collection->scroll(-e.scrollingDeltaY/unit,-e.scrollingDeltaX/unit);
    [self positionCell];
}
- (void)sendKey:(xn::ui::detail::TileKey)key range:(BOOL)range {
    collection->key(key,range);
}
- (BOOL)contextKey {
    if (!collection->onContext) return NO;
    auto point=[self.window convertPointToScreen:[self convertPoint:NSMakePoint(0,NSHeight(self.bounds)) toView:nil]];
    collection->context({0,0,int(point.x),int(point.y)},true);
    return YES;
}
@end

namespace xn::ui::detail {
void enableCollections() {
    desktop::rowViewFactory.store([]() -> NSView* { return [XNRowCollection new]; }, std::memory_order_relaxed);
    collectionFactory.store(mountCollection, std::memory_order_relaxed);
}
}
