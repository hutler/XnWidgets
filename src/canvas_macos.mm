#include "collection_macos.hpp"

@implementation XNTileView
- (BOOL)xnHandlesReturn { return NO; }
- (BOOL)xnCollectionEnabled { return enabled; }
- (void)configure:(const xn::desktop::Item&)item scale:(double)density font:(NSFont*)face accent:(xn::ui::Color)accent {
    scale=density; font=face; enabled=item.enabled;
    palette={item.background,item.surface,item.surface,item.selection,item.foreground,item.muted,
             item.border,accent,item.foreground,item.onSelection};
    self.needsDisplay=YES;
    [self resizeModel];
}
- (void)setFrameSize:(NSSize)size {
    [super setFrameSize:size];
    if (scale>0) [self resizeModel];
}
- (void)resizeModel {}
- (void)paintModel:(const xn::ui::detail::TilePainter&)painter {}
- (void)sendKey:(xn::ui::detail::TileKey)key range:(BOOL)range {}
- (BOOL)contextKey { return NO; }
- (BOOL)isFlipped { return YES; }
- (BOOL)acceptsFirstResponder { return enabled; }
- (BOOL)becomeFirstResponder { self.needsDisplay=YES; return [super becomeFirstResponder]; }
- (BOOL)resignFirstResponder {
    self.needsDisplay=YES;
    return [super resignFirstResponder];
}
- (void)drawRect:(NSRect)dirty {
    using namespace xn::ui::detail;
    [self resizeModel];
    auto rect=[](TileRect r){return NSMakeRect(r.x,r.y,r.w,r.h);};
    TilePainter painter;
    painter.fill=[&](TileRect r,xn::ui::Color ink){ [color(ink) setFill]; NSRectFill(rect(r)); };
    painter.text=[&](TileRect r,const std::wstring& value,xn::ui::Color ink) {
        NSString* str=[[NSString alloc] initWithBytes:value.data() length:value.size()*sizeof(wchar_t)
                                             encoding:NSUTF32LittleEndianStringEncoding];
        NSMutableParagraphStyle* style=[NSMutableParagraphStyle new];
        style.lineBreakMode=NSLineBreakByTruncatingTail;
        [str drawInRect:rect(r) withAttributes:@{NSFontAttributeName:font, NSForegroundColorAttributeName:color(ink),
                                               NSParagraphStyleAttributeName:style}];
    };
    painter.image=[&](TileRect r,const xn::ui::IconRaster& raster,xn::ui::Color) {
        auto* rep=rasterRep(raster);
        if (!rep) return;
        NSImage* image=[[NSImage alloc] initWithSize:NSMakeSize(r.w,r.h)];
        rep.size=image.size;
        [image addRepresentation:rep];
        [image drawInRect:rect(r) fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES hints:nil];
    };
    [self paintModel:painter];
}
- (xn::ui::TilePointer)pointerForEvent:(NSEvent*)e {
    NSPoint local=[self convertPoint:e.locationInWindow fromView:nil];
    NSPoint screen=[self.window convertPointToScreen:e.locationInWindow];
    return {int(local.x),int(local.y),int(screen.x),int(screen.y)};
}
- (void)keyDown:(NSEvent*)e {
    using K=xn::ui::detail::TileKey;
    NSString* chars=e.charactersIgnoringModifiers;
    if (!enabled || chars.length!=1) { [super keyDown:e]; return; }
    const bool range=e.modifierFlags & NSEventModifierFlagShift;
    if (routeFormTab(self,e)) return;
    if (range && [chars characterAtIndex:0]==NSF10FunctionKey && [self contextKey]) return;
    auto send=[&](K key){ [self sendKey:key range:range]; };
    switch([chars characterAtIndex:0]) {
    case NSLeftArrowFunctionKey: send(K::left); break;
    case NSRightArrowFunctionKey: send(K::right); break;
    case NSUpArrowFunctionKey: send(K::up); break;
    case NSDownArrowFunctionKey: send(K::down); break;
    case NSHomeFunctionKey: send(K::home); break;
    case NSEndFunctionKey: send(K::end); break;
    case NSPageUpFunctionKey: send(K::pageUp); break;
    case NSPageDownFunctionKey: send(K::pageDown); break;
    case NSCarriageReturnCharacter: case NSEnterCharacter: send(K::enter); break;
    default: [super keyDown:e]; break;
    }
}
@end
