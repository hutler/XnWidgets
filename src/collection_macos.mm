#include "collection_macos.hpp"

@interface XNRowCollection : XNTileView {
    std::shared_ptr<xn::ui::detail::CollectionPeer> collection;
}
@end

@implementation XNRowCollection
- (BOOL)xnHandlesReturn { return enabled; }
- (void)configure:(const xn::desktop::Item&)item scale:(double)density font:(NSFont*)face accent:(xn::ui::Color)accent {
    collection=item.collection;
    [super configure:item scale:density font:face accent:accent];
}
- (void)resizeModel { if (collection) collection->resize(int(NSWidth(self.bounds)),int(NSHeight(self.bounds)),scale); }
- (void)paintModel:(const xn::ui::detail::TilePainter&)painter {
    if (collection) collection->paint(painter,palette,self.window.firstResponder==self,self.window.backingScaleFactor);
}
- (BOOL)resignFirstResponder {
    if (collection) collection->release();
    return [super resignFirstResponder];
}
- (void)mouseDown:(NSEvent*)e {
    if (!enabled) return;
    [self.window makeFirstResponder:self];
    auto p=[self pointerForEvent:e];
    if (e.modifierFlags & NSEventModifierFlagControl) collection->context(p);
    else collection->press(p.x,p.y,e.clickCount==2);
}
- (void)mouseDragged:(NSEvent*)e {
    if (!enabled) return;
    auto p=[self pointerForEvent:e];
    collection->move(p.y);
}
- (void)mouseUp:(NSEvent*)e {
    if (enabled) collection->release();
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
}
- (void)sendKey:(xn::ui::detail::TileKey)key range:(BOOL)range {
    collection->key(key);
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
