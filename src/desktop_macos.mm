#include "files_macos.hpp"
#import <AppKit/AppKit.h>
#include "desktop_host.hpp"
#include "collection_macos.hpp"
#include "skin_macos.hpp"
#include "xn/ui.hpp"
#include "xn/native_panel.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>

@interface XNCloseDelegate : NSObject <NSWindowDelegate>
@property(nonatomic) BOOL closed;
@end
@implementation XNCloseDelegate
- (void)windowWillClose:(NSNotification*)notification {
    self.closed = YES;
    if (NSApp.modalWindow==notification.object) [NSApp stopModal];
    // Closing from a timer or action can run inside nextEventMatchingMask:.
    // Wake the outer event loop even if no more user input arrives.
    [NSApp postEvent:[NSEvent otherEventWithType:NSEventTypeApplicationDefined location:NSZeroPoint
        modifierFlags:0 timestamp:0 windowNumber:0 context:nil subtype:0 data1:0 data2:0] atStart:NO];
}
@end

static bool routeEditorKey(NSView* sender,NSInteger index,NSEvent* event,bool navigate);
@interface XNFormText : NSTextView
@property BOOL multiline;
@property BOOL steppable;
@property BOOL navigateText;
@property BOOL clearOnEscape;
@property NSInteger limit;
@property NSInteger itemIndex;
@end
@implementation XNFormText
- (BOOL)clearSearch:(NSEvent*)event {
    const auto modifiers=NSEventModifierFlagCommand|NSEventModifierFlagControl|NSEventModifierFlagShift|NSEventModifierFlagOption;
    if (!self.clearOnEscape || event.keyCode!=53 || !self.string.length || self.hasMarkedText ||
        self.window.firstResponder!=self || (event.modifierFlags&modifiers)) return NO;
    [self setSelectedRange:NSMakeRange(0,self.string.length)];
    [self deleteBackward:nil];
    return YES;
}
- (void)keyDown:(NSEvent*)event {
    if ([self clearSearch:event]) return;
    const auto modifiers=NSEventModifierFlagCommand|NSEventModifierFlagControl|NSEventModifierFlagShift|NSEventModifierFlagOption;
    if ((self.steppable || (self.navigateText && !self.hasMarkedText && !(event.modifierFlags&modifiers))) &&
        routeEditorKey(self,self.itemIndex,event,self.navigateText)) return;
    if (!routeFormTab(self,event)) [super keyDown:event];
}
- (BOOL)becomeFirstResponder {
    BOOL accepted = [super becomeFirstResponder];
    self.enclosingScrollView.superview.needsDisplay = YES;
    return accepted;
}
- (BOOL)resignFirstResponder {
    BOOL accepted = [super resignFirstResponder];
    self.enclosingScrollView.superview.needsDisplay = YES;
    return accepted;
}
- (void)insertTab:(id)sender { [self.window selectNextKeyView:self]; }
- (void)insertBacktab:(id)sender { [self.window selectPreviousKeyView:self]; }
- (void)insertNewline:(id)sender { if (self.multiline) [super insertNewline:sender]; }
- (void)paste:(id)sender {
    NSString* text = [NSPasteboard.generalPasteboard stringForType:NSPasteboardTypeString];
    if (text) [self insertText:text replacementRange:self.selectedRange];
}
- (void)insertText:(id)value replacementRange:(NSRange)range {
    NSString* text = [value isKindOfClass:NSAttributedString.class] ? [value string] : value;
    if (!self.multiline) text = [[text componentsSeparatedByCharactersInSet:NSCharacterSet.newlineCharacterSet]
                                 componentsJoinedByString:@" "];
    [super insertText:text replacementRange:range];
}
- (BOOL)shouldChangeTextInRange:(NSRange)range replacementString:(NSString*)text {
    if (text.length && self.limit > 0 && range.length <= self.string.length &&
        self.string.length - range.length + text.length > (NSUInteger)self.limit) return NO;
    return [super shouldChangeTextInRange:range replacementString:text];
}
- (BOOL)performKeyEquivalent:(NSEvent*)e {
    if ([self clearSearch:e]) return YES;
    const auto flags = e.modifierFlags & NSEventModifierFlagDeviceIndependentFlagsMask;
    if ((flags & (NSEventModifierFlagCommand|NSEventModifierFlagShift|NSEventModifierFlagOption|NSEventModifierFlagControl))
        == NSEventModifierFlagCommand && self.window.firstResponder == self) {
        NSString* key = e.charactersIgnoringModifiers.lowercaseString;
        if ([key isEqualToString:@"c"]) { [self copy:nil]; return YES; }
        if ([key isEqualToString:@"x"]) { [self cut:nil]; return YES; }
        if ([key isEqualToString:@"v"]) { [self paste:nil]; return YES; }
        if ([key isEqualToString:@"a"]) { [self selectAll:nil]; return YES; }
    }
    return [super performKeyEquivalent:e];
}
@end

@interface XNEditorBox : NSView {
@public
    xn::desktop::MacAtlas skin;
    double skinScale;
}
@property(nonatomic,strong) XNFormText* editor;
@property(nonatomic,strong) NSScrollView* scroll;
@property(nonatomic,strong) NSColor* border;
@property(nonatomic,strong) NSColor* foreground;
@property(nonatomic,strong) NSColor* background;
@end
@implementation XNEditorBox
- (void)viewDidMoveToWindow {
    [super viewDidMoveToWindow];
    auto* center = NSWorkspace.sharedWorkspace.notificationCenter;
    [center removeObserver:self name:NSWorkspaceAccessibilityDisplayOptionsDidChangeNotification object:nil];
    if (self.window) [center addObserver:self selector:@selector(contrastChanged:)
        name:NSWorkspaceAccessibilityDisplayOptionsDidChangeNotification object:nil];
}
- (void)contrastChanged:(NSNotification*)note { self.needsDisplay = YES; }
- (void)drawRect:(NSRect)dirty {
    int row = !self.editor.editable ? 3 : self.window.firstResponder == self.editor ? 2 : 0;
    bool skinned = skin.draw(self.bounds,row,skinScale);
    if (!skinned) { [self.border setFill]; NSRectFill(dirty); }
    auto* ink = skinned ? color(skin.text(row)) : self.foreground;
    auto* fill = skinned ? color(skin.center(row)) : self.background;
    if (![self.editor.textColor isEqual:ink]) self.editor.textColor = ink;
    if (![self.editor.backgroundColor isEqual:fill]) self.editor.backgroundColor = fill;
    self.editor.insertionPointColor = ink;
}
@end

@interface XNContentView : XNFileReceiver <NSTextViewDelegate> {
@public
    xn::desktop::Window* owner;
}
@property(nonatomic, strong) NSColor* fill;
@property(nonatomic, copy) NSArray<NSView*>* tabStops;
- (void)pressed:(NSButton*)sender;
- (void)formCommand:(NSMenuItem*)sender;
@end
static XNContentView* formRoot(NSView* sender) {
    NSView* parent=sender;
    while (parent && ![parent isKindOfClass:XNContentView.class]) parent=parent.superview;
    return (XNContentView*)parent;
}
static bool routeEditorKey(NSView* sender,NSInteger index,NSEvent* event,bool navigate) {
    auto* root=formRoot(sender);
    if (!root || !root->owner) return false;
    // NSTextView can consume Escape and Return before the dialog buttons see them.
    if (navigate && root->owner->dialogKey && (event.keyCode==53 || event.keyCode==36 || event.keyCode==76))
        return root->owner->dialogKey(event.keyCode==53 ? xn::ui::ButtonRole::cancel : xn::ui::ButtonRole::accept);
    if (!root->owner->stepEditor || (event.keyCode!=126 && event.keyCode!=125)) return false;
    root->owner->stepEditor(int(index),event.keyCode==126 ? -1 : 1);
    return true;
}
bool xn::desktop::routeFormTab(NSView* sender,NSEvent* event) {
    if (event.keyCode!=48 || (event.modifierFlags &
        (NSEventModifierFlagCommand|NSEventModifierFlagOption|NSEventModifierFlagControl))) return false;
    NSArray<NSView*>* stops=formRoot(sender).tabStops;
    if (!stops.count) return false;
    NSUInteger i=[stops indexOfObjectIdenticalTo:(id)sender.window.firstResponder];
    if (i==NSNotFound) return false;
    const NSUInteger step=(event.modifierFlags & NSEventModifierFlagShift) ? stops.count-1 : 1;
    NSView* target=stops[(i+step)%stops.count];
    if (![sender.window makeFirstResponder:target]) return false;
    NSView* box=[target isKindOfClass:XNFormText.class] ? target.enclosingScrollView.superview : target;
    [box scrollRectToVisible:box.bounds];
    return true;
}
@interface XNFormDivider : NSControl {
@public
    xn::desktop::DividerState state;
    NSColor* line;
    NSColor* accent;
@private
    bool tracking;
    double initialRatio;
    CGFloat inset;
}
@end
@implementation XNFormDivider
- (BOOL)isFlipped { return YES; }
- (BOOL)acceptsFirstResponder { return self.enabled; }
- (void)resetCursorRects {
    if (self.enabled) [self addCursorRect:self.bounds cursor:state.horizontal ? NSCursor.resizeLeftRightCursor : NSCursor.resizeUpDownCursor];
}
- (void)drawRect:(NSRect)dirty {
    [(self.window.firstResponder==self ? accent : line) setFill];
    auto r=self.bounds;
    if (state.horizontal) { r.origin.x=std::floor(NSMidX(r)); r.size.width=1; }
    else { r.origin.y=std::floor(NSMidY(r)); r.size.height=1; }
    NSRectFill(r);
}
- (void)setRatio:(double)value {
    auto* root=formRoot(self);
    if (root && root->owner && root->owner->divide) root->owner->divide(int(self.tag),value);
}
- (CGFloat)axisPosition:(NSEvent*)e {
    NSPoint p=[self convertPoint:e.locationInWindow fromView:nil];
    return state.horizontal ? p.x : p.y;
}
- (void)mouseDown:(NSEvent*)e {
    if (!self.enabled) return;
    [self.window makeFirstResponder:self];
    initialRatio=state.ratio; inset=[self axisPosition:e]; tracking=true;
}
- (void)mouseDragged:(NSEvent*)e {
    if (tracking) [self setRatio:state.moved(int(std::lround([self axisPosition:e]-inset)))];
}
- (void)mouseUp:(NSEvent*)e { [self mouseDragged:e]; tracking=false; }
- (void)cancelOperation:(id)sender {
    if (tracking) { tracking=false; [self setRatio:initialRatio]; }
}
- (BOOL)becomeFirstResponder { self.needsDisplay=YES; return [super becomeFirstResponder]; }
- (BOOL)resignFirstResponder {
    [self cancelOperation:nil]; self.needsDisplay=YES;
    return [super resignFirstResponder];
}
- (void)keyDown:(NSEvent*)e {
    if (routeFormTab(self,e)) return;
    if (e.keyCode==53 && tracking) { [self cancelOperation:nil]; return; }
    int dir=e.keyCode==(state.horizontal ? 123 : 126) ? -1 : e.keyCode==(state.horizontal ? 124 : 125) ? 1 : 0;
    if (dir) [self setRatio:state.moved(dir*std::max(1,state.range.handle))];
    else [super keyDown:e];
}
@end
@interface XNFormCombo : NSPopUpButton
@end
@implementation XNFormCombo
- (BOOL)acceptsFirstResponder { return self.enabled; }
- (void)keyDown:(NSEvent*)e {
    if (!routeFormTab(self,e)) [super keyDown:e];
}
@end
@interface XNFormSlider : NSSlider
@end
@implementation XNFormSlider
- (BOOL)acceptsFirstResponder { return self.enabled; }
- (void)keyDown:(NSEvent*)e {
    if (routeFormTab(self,e)) return;
    const xn::desktop::SliderState range{int(self.minValue),int(self.maxValue),int(self.integerValue)};
    int value;
    switch (e.keyCode) {
    case 123: case 126: value=range.moved(-1); break;
    case 124: case 125: value=range.moved(1); break;
    case 116: value=range.moved(-1,true); break;
    case 121: value=range.moved(1,true); break;
    case 115: value=range.minimum; break;
    case 119: value=range.maximum; break;
    default: [super keyDown:e]; return;
    }
    self.integerValue=value;
    [self sendAction:self.action to:self.target];
}
@end
@implementation XNContentView
- (void)comboChanged:(NSPopUpButton*)sender {
    if (owner && owner->choose) owner->choose(int(sender.tag),int(sender.indexOfSelectedItem));
}
- (void)viewDidChangeEffectiveAppearance {
    [super viewDidChangeEffectiveAppearance];
    if (!self.appearance && owner && owner->appearanceChanged) owner->appearanceChanged();
}
- (void)sliderChanged:(NSSlider*)sender {
    const int value=int(std::lround(sender.doubleValue));
    sender.integerValue=value;
    if (owner && owner->slide) owner->slide(int(sender.tag),value);
}
- (BOOL)performKeyEquivalent:(NSEvent*)event {
    // A default NSButton must not also claim Return from the focused collection.
    auto* responder=self.window.firstResponder;
    if ([responder respondsToSelector:@selector(xnHandlesReturn)] && [(NSView*)responder isDescendantOf:self] &&
        !(event.modifierFlags & (NSEventModifierFlagCommand|NSEventModifierFlagOption|NSEventModifierFlagControl)) &&
        event.charactersIgnoringModifiers.length==1) {
        auto key=[event.charactersIgnoringModifiers characterAtIndex:0];
        auto* view=(XNTileView*)responder;
        if ([view xnHandlesReturn] && (key==NSCarriageReturnCharacter || key==NSEnterCharacter)) {
            [view keyDown:event];
            return YES;
        }
    }
    return routeFormTab(self,event) || [super performKeyEquivalent:event];
}
- (BOOL)isFlipped { return YES; }
- (void)resizeSubviewsWithOldSize:(NSSize)oldSize {
    if (owner) owner->resized();
}
- (void)drawRect:(NSRect)rect {
    [self.fill setFill];
    NSRectFill(rect);
}
- (void)formCommand:(NSMenuItem*)sender {
    if (owner && owner->command) owner->command(int(sender.tag));
}
- (void)pressed:(NSButton*)sender {
    if (owner && owner->activate) owner->activate(static_cast<int>(sender.tag));
}
- (void)textDidChange:(NSNotification*)note {
    XNFormText* text = note.object;
    if (owner && owner->edited) owner->edited(int(text.itemIndex), text.string.UTF8String ?: "");
}
- (void)textDidBeginEditing:(NSNotification*)note { ((NSView*)note.object).enclosingScrollView.superview.needsDisplay=YES; }
- (void)textDidEndEditing:(NSNotification*)note {
    XNFormText* text=note.object;
    text.enclosingScrollView.superview.needsDisplay=YES;
    if (owner && owner->editFinished) owner->editFinished(int(text.itemIndex));
}
@end

@interface XNSkinButton : NSButton {
@public
    xn::desktop::MacAtlas skin;
    double skinScale;
@private
    NSTrackingArea* hoverArea;
    BOOL hovering;
}
@property BOOL tabHeader;
@end
@implementation XNSkinButton
- (void)keyDown:(NSEvent*)e {
    if (self.tabHeader && (e.keyCode==123 || e.keyCode==124)) {
        XNContentView* root=(XNContentView*)self.target;
        if (root->owner && root->owner->stepTab) root->owner->stepTab(int(self.tag),e.keyCode==123 ? -1 : 1);
        return;
    }
    [super keyDown:e];
}
- (BOOL)canBecomeKeyView { return self.enabled && !self.hiddenOrHasHiddenAncestor; }
- (BOOL)wantsUpdateLayer { return NO; }
- (void)updateTrackingAreas {
    [super updateTrackingAreas];
    if (hoverArea) [self removeTrackingArea:hoverArea];
    hoverArea = [[NSTrackingArea alloc] initWithRect:NSZeroRect options:NSTrackingInVisibleRect |
        NSTrackingActiveInKeyWindow | NSTrackingMouseEnteredAndExited owner:self userInfo:nil];
    [self addTrackingArea:hoverArea];
}
- (void)mouseEntered:(NSEvent*)e { hovering = YES; self.needsDisplay = YES; [super mouseEntered:e]; }
- (void)mouseExited:(NSEvent*)e { hovering = NO; self.needsDisplay = YES; [super mouseExited:e]; }
- (void)viewDidMoveToWindow {
    [super viewDidMoveToWindow];
    auto* center = NSWorkspace.sharedWorkspace.notificationCenter;
    [center removeObserver:self name:NSWorkspaceAccessibilityDisplayOptionsDidChangeNotification object:nil];
    if (self.window) [center addObserver:self selector:@selector(contrastChanged:)
        name:NSWorkspaceAccessibilityDisplayOptionsDidChangeNotification object:nil];
}
- (void)contrastChanged:(NSNotification*)note { self.needsDisplay = YES; }
- (void)drawRect:(NSRect)dirty {
    int row = !self.enabled ? 3 : ([self.cell isHighlighted] || self.state==NSControlStateValueOn) ? 2 : hovering ? 1 : 0;
    if (!skin.draw(self.bounds, row, skinScale)) { [super drawRect:dirty]; return; }
    NSRect body = NSInsetRect(self.bounds, 4*skinScale, 0);
    if (self.image) {
        auto size = self.image.size;
        const auto x = self.imagePosition == NSImageOnly ? NSMidX(body)-size.width/2 : NSMinX(body);
        [self.image drawInRect:NSMakeRect(x, NSMidY(body)-size.height/2, size.width, size.height) fromRect:NSZeroRect
            operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES hints:nil];
        const CGFloat inset = size.width + 4*skinScale;
        body.origin.x += inset; body.size.width = std::max<CGFloat>(0, body.size.width-inset);
    }
    if (self.imagePosition != NSImageOnly && body.size.width > 0) {
        const auto c = skin.text(row);
        auto* color = [NSColor colorWithSRGBRed:(c>>16&255)/255. green:(c>>8&255)/255. blue:(c&255)/255. alpha:1];
        auto* style = [[NSMutableParagraphStyle alloc] init];
        style.alignment = NSTextAlignmentCenter; style.lineBreakMode = NSLineBreakByTruncatingTail;
        NSDictionary* attrs = @{NSFontAttributeName:self.font, NSForegroundColorAttributeName:color,
                                NSParagraphStyleAttributeName:style};
        const auto h = [self.title sizeWithAttributes:attrs].height;
        [self.title drawInRect:NSMakeRect(body.origin.x, NSMidY(body)-h/2, body.size.width, h) withAttributes:attrs];
    }
    if (self.window.firstResponder == self) {
        [NSColor.keyboardFocusIndicatorColor setStroke];
        [NSBezierPath strokeRect:NSInsetRect(self.bounds, 2, 2)];
    }
}
@end

@interface XNScrollDocument : NSView
@end
@implementation XNScrollDocument
- (BOOL)isFlipped { return YES; }
@end

namespace xn::desktop {
namespace {

class AppKitWindow final : public Window {
    Content model;
    NSMutableArray<NSView*>* controls=[NSMutableArray array];
    NSMutableArray<NSScrollView*>* ports=[NSMutableArray array];
    NSView* parentFor(int port) { return port<0 ? content : ports[port].documentView; }
    void layoutViews() {
        for (size_t i=0;i<model.ports.size();++i) {
            const auto& p=model.ports[i];
            NSScrollView* scroll=ports[i];
            scroll.hidden=!p.visible;
            if (!p.visible) continue;
            NSView* parent=parentFor(p.parent);
            if (scroll.superview!=parent) [parent addSubview:scroll];
            scroll.frame=NSMakeRect(p.bounds.x,p.bounds.y,p.bounds.w,p.bounds.h);
            scroll.hasVerticalScroller=p.limit()>0;
            scroll.documentView.frame=NSMakeRect(0,0,scroll.contentSize.width,p.documentHeight);
        }
        for (size_t i=0;i<model.items.size() && i<controls.count;++i) {
            const auto& item=model.items[i];
            NSView* ctrl=controls[i];
            ctrl.hidden=!item.visible;
            if (item.divider) ((XNFormDivider*)ctrl)->state=*item.divider;
            if (!item.visible) continue;
            auto* parent=parentFor(item.port);
            if (ctrl.superview!=parent) {
                if (item.group) [parent addSubview:ctrl positioned:NSWindowBelow relativeTo:nil];
                else [parent addSubview:ctrl];
            }
            ctrl.frame=NSMakeRect(item.left,item.top,item.width,item.height);
        }
    }
public:
    XNContentView* content;
    NSView* pendingFocus = nil;
    NSRange selection{};
    explicit AppKitWindow(NSWindow* window, NSView* parent = nil) {
        content = [[XNContentView alloc] initWithFrame:parent ? parent.bounds : window.contentView.bounds];
        content.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
        content.fill = NSColor.windowBackgroundColor;
        content->owner = this;
        if (parent) [parent addSubview:content]; else window.contentView = content;
    }
    ~AppKitWindow() override { content->owner = nullptr; [content removeFromSuperview]; }
    void rememberFocus() override {
        auto* current = content.window.firstResponder;
        if (![current isKindOfClass:NSView.class] || ![(NSView*)current isDescendantOf:content]) return;
        pendingFocus = (NSView*)current;
        if ([current isKindOfClass:NSTextView.class]) selection = ((NSTextView*)current).selectedRange;
    }
    void resumeFocus() override {
        if (!pendingFocus) return;
        auto* target = pendingFocus; pendingFocus = nil;
        if (content.hiddenOrHasHiddenAncestor || !content.window.visible) return;
        [content.window makeKeyAndOrderFront:nil];
        [content.window makeFirstResponder:target];
        if ([target isKindOfClass:NSTextView.class]) {
            NSTextView* text = (NSTextView*)target;
            if (NSMaxRange(selection) <= text.string.length) text.selectedRange = selection;
            [text scrollRangeToVisible:text.selectedRange];
        }
    }
    void setTitle(const std::string& title) override {
        if (!closePanel) content.window.title = [NSString stringWithUTF8String:title.c_str()] ?: @"";
    }
    static NSString* menuCaption(const std::wstring& label) {
            std::wstring text;
            for (size_t i=0;i<label.size();++i) {
                if (label[i]==L'&' && i+1<label.size()) {
                    if (label[i+1]!=L'&') continue;
                    ++i;
                }
                text+=label[i];
            }
            return [[NSString alloc] initWithBytes:text.data() length:text.size()*sizeof(wchar_t)
                        encoding:NSUTF32LittleEndianStringEncoding];
    }
    NSMenu* commandMenu(NSString* title,const std::vector<ui::Command>& commands) {
        auto* menu=[[NSMenu alloc] initWithTitle:title];
        for (const auto& cmd:commands) {
            if (!cmd.id) { [menu addItem:NSMenuItem.separatorItem]; continue; }
            NSString* key=cmd.shortcut.key ? [menuCaption(std::wstring(1,cmd.shortcut.key)) lowercaseString] : @"";
            auto* item=[menu addItemWithTitle:menuCaption(cmd.caption) action:@selector(formCommand:) keyEquivalent:key];
            if (cmd.icon) item.image=iconImage(*cmd.icon,16);
            item.tag=cmd.id; item.target=content;
            item.keyEquivalentModifierMask=(cmd.shortcut.ctrl ? NSEventModifierFlagCommand : 0) |
                (cmd.shortcut.shift ? NSEventModifierFlagShift : 0) | (cmd.shortcut.alt ? NSEventModifierFlagOption : 0);
        }
        return menu;
    }
    void setMenus(const std::vector<ui::Menu>& menus) override {
        if (menus.empty()) return;
        auto* bar=[[NSMenu alloc] initWithTitle:@""];
        auto* app=[bar addItemWithTitle:@"" action:NULL keyEquivalent:@""];
        app.submenu=[[NSMenu alloc] initWithTitle:NSProcessInfo.processInfo.processName];
        for (const auto& m:menus) {
            auto* entry=[bar addItemWithTitle:menuCaption(m.title) action:NULL keyEquivalent:@""];
            entry.submenu=commandMenu(entry.title,m.commands);
        }
        NSApp.mainMenu=bar;
    }
    void close() override { [content.window close]; }
    void topmost(bool enabled) override { if (!closePanel) content.window.level = enabled ? NSFloatingWindowLevel : NSNormalWindowLevel; }
    void redrawItem(int i) override {
        if (i>=0 && size_t(i)<controls.count) [controls[i] setNeedsDisplay:YES];
    }
    bool menuAnchor(int index,int& x,int& y) const override {
        if (index<0 || NSUInteger(index)>=controls.count) return false;
        NSView* v=controls[index];
        auto r=v.visibleRect;
        if (!v.window.visible || v.hiddenOrHasHiddenAncestor || NSIsEmptyRect(r)) return false;
        auto p=[v.window convertPointToScreen:[v convertPoint:NSMakePoint(NSMinX(r),v.flipped ? NSMaxY(r) : NSMinY(r)) toView:nil]];
        x=int(std::lround(p.x)); y=int(std::lround(p.y)); return true;
    }
    int focusedItem() const override {
        auto* responder=content.window.firstResponder;
        if (![responder isKindOfClass:NSView.class]) return -1;
        for (size_t i=0;i<controls.count;++i)
            if (controls[i]==responder || [(NSView*)responder isDescendantOf:controls[i]]) return int(i);
        return -1;
    }
    void focus(int i) override {
        if (i < 0 || static_cast<size_t>(i) >= controls.count || !model.items[i].visible) return;
        NSView* v = controls[i];
        [v scrollRectToVisible:v.bounds];
        if ([v isKindOfClass:XNEditorBox.class]) v = ((XNEditorBox*)v).editor;
        if (([v respondsToSelector:@selector(xnCollectionEnabled)] && [(XNTileView*)v xnCollectionEnabled]) ||
            ([v isKindOfClass:NSControl.class] && ((NSControl*)v).enabled) ||
            ([v isKindOfClass:NSTextView.class] && ((NSTextView*)v).editable)) [content.window makeFirstResponder:v];
    }
    void restorePanelFocus() override {
        if (auto* first=content.tabStops.firstObject) [content.window makeFirstResponder:first];
    }
    void focusTextEnd(int index) override {
        focus(index);
        auto* editor=((XNEditorBox*)controls[index]).editor;
        editor.selectedRange=NSMakeRange(editor.string.length,0);
    }
    void resized() override {
        model.arrange(int(NSWidth(content.bounds)),int(NSHeight(content.bounds)));
        layoutViews();
    }
    bool systemDark() override {
        NSAppearance* inherited=content.superview.effectiveAppearance ?: content.window.effectiveAppearance ?: NSApp.effectiveAppearance;
        return [[inherited bestMatchFromAppearancesWithNames:@[NSAppearanceNameAqua,NSAppearanceNameDarkAqua]]
                isEqual:NSAppearanceNameDarkAqua];
    }
    void present(const Content& source) override {
        if (onFiles) [content acceptFiles:onFiles];
        model=source;
        while (ports.count<model.ports.size()) {
            auto* scroll=[NSScrollView new];
            scroll.drawsBackground=NO;
            scroll.scrollerStyle=NSScrollerStyleOverlay;
            scroll.documentView=[XNScrollDocument new];
            [ports addObject:scroll];
        }
        NSFont* font = [NSFont systemFontOfSize:model.fontSize];
        model.measure(model.root,[&](const std::string& text) {
            NSString* caption = [NSString stringWithUTF8String:text.c_str()];
            return int(std::ceil([caption sizeWithAttributes:@{NSFontAttributeName:font}].width));
        });
        if (model.fitInitialHeight && content==content.window.contentView) {
            const int width=int(NSWidth(content.bounds));
            [content.window setContentSize:NSMakeSize(width,std::max(1,model.preferredHeight(width)))];
        }
        if (content==content.window.contentView && !model.ports.empty())
            content.window.contentMinSize=NSMakeSize(model.root.naturalWidth+2*model.padding,
                model.root.naturalHeight-model.root.compressHeight+2*model.padding);
        NSAppearance* appearance=model.darkAppearance ? [NSAppearance appearanceNamed:
            *model.darkAppearance ? NSAppearanceNameDarkAqua : NSAppearanceNameAqua] : nil;
        if (content.appearance!=appearance) content.appearance=appearance;
        content.fill = color(model.background);
        model.arrange(int(NSWidth(content.bounds)),int(NSHeight(content.bounds)));
        content.needsDisplay = YES;
        NSMutableArray<NSView*>* stops=[NSMutableArray array];
        for (size_t i = 0; i < model.items.size(); ++i) {
            const auto& item = model.items[i];
            NSView* ctrl;
            if (i < controls.count) {
                ctrl = controls[i];
            } else {
                if (item.group || item.swatch) {
                    auto* box=[NSBox new];
                    if (item.swatch) {
                        box.boxType=NSBoxCustom;
                        box.titlePosition=NSNoTitle;
                        box.borderWidth=1;
                    }
                    ctrl=box;
                } else if (item.combo) {
                    auto* combo=[[XNFormCombo alloc] initWithFrame:NSZeroRect pullsDown:NO];
                    combo.autoenablesItems=NO;
                    // NSPopUpButton installs the selection action and de-duplicates matching titles.
                    // Give each item a distinct title during insertion, then set the display labels.
                    for (size_t j=0;j<item.combo->options.size();++j)
                        [combo addItemWithTitle:[NSString stringWithFormat:@"%zu",j]];
                    for (size_t j=0;j<item.combo->options.size();++j)
                        [combo itemAtIndex:j].title=[NSString stringWithUTF8String:item.combo->options[j].c_str()];
                    combo.target=content; combo.action=@selector(comboChanged:);
                    ctrl=combo;
                } else if (item.progress>=0) {
                    auto* bar=[NSProgressIndicator new];
                    bar.indeterminate=NO; bar.minValue=0; bar.maxValue=100;
                    ctrl=bar;
                } else if (item.checkbox || item.radio) {
                    auto* button=[NSButton new];
                    [button setButtonType:item.radio ? NSButtonTypeRadio : NSButtonTypeSwitch];
                    button.target=content; button.action=@selector(pressed:);
                    ctrl=button;
                } else if (item.divider) {
                    ctrl=[XNFormDivider new];
                } else if (item.slider) {
                    auto* slider=[XNFormSlider new];
                    slider.continuous=YES;
                    slider.target=content; slider.action=@selector(sliderChanged:);
                    ctrl=slider;
                } else if (item.tiles || item.collection) {
                    auto create=(item.tiles ? tileViewFactory : rowViewFactory).load(std::memory_order_relaxed);
                    ctrl=create();
                } else if (item.button) {
                    XNSkinButton* button = [[XNSkinButton alloc] initWithFrame:NSZeroRect];
                    [button setButtonType:NSButtonTypeMomentaryPushIn];
                    button.bezelStyle = NSBezelStyleRounded;
                    button.target = content; button.action = @selector(pressed:);
                    ctrl = button;
                } else if (item.editable) {
                    XNEditorBox* box = [[XNEditorBox alloc] initWithFrame:NSMakeRect(0,0,100,item.height)];
                    box.scroll = [[NSScrollView alloc] initWithFrame:NSInsetRect(box.bounds,2,2)];
                    box.scroll.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
                    box.scroll.hasVerticalScroller = item.multiline;
                    box.scroll.autohidesScrollers = YES;
                    XNFormText* editor = [[XNFormText alloc] initWithFrame:box.scroll.contentView.bounds];
                    editor.itemIndex = i; editor.multiline = item.multiline; editor.limit = item.maxLength;
                    editor.richText = NO; editor.importsGraphics = NO; editor.allowsUndo = YES;
                    editor.automaticQuoteSubstitutionEnabled = NO; editor.automaticDashSubstitutionEnabled = NO;
                    editor.verticallyResizable = item.multiline; editor.horizontallyResizable = !item.multiline;
                    editor.textContainer.containerSize = NSMakeSize(item.multiline ? NSWidth(editor.bounds) : CGFLOAT_MAX, CGFLOAT_MAX);
                    editor.textContainer.widthTracksTextView = item.multiline;
                    editor.autoresizingMask = item.multiline ? NSViewWidthSizable : NSViewHeightSizable;
                    editor.delegate = content;
                    box.editor = editor; box.scroll.documentView = editor;
                    [box addSubview:box.scroll]; ctrl = box;
                } else ctrl = [NSTextField labelWithString:@""];
                if ([ctrl isKindOfClass:NSControl.class]) ((NSControl*)ctrl).tag = static_cast<NSInteger>(i);
                if (!item.contextMenu.empty()) {
                    auto* menu=commandMenu(@"",item.contextMenu);
                    ctrl.menu=menu;
                    if (item.editable) ((XNEditorBox*)ctrl).editor.menu=menu;
                }
                [controls addObject:ctrl];
            }
            NSString* caption = [NSString stringWithUTF8String:item.text.c_str()] ?: @"";
            if ([ctrl isKindOfClass:NSControl.class]) {
                ((NSControl*)ctrl).enabled = item.enabled;
                ((NSControl*)ctrl).font = font;
            }
            ctrl.frame=NSMakeRect(item.left,item.top,item.width,item.height);
            if (item.group) {
                NSBox* box=(NSBox*)ctrl; box.title=caption; box.titleFont=font;
            } else if (item.swatch) {
                auto* box=(NSBox*)ctrl;
                box.fillColor=color(item.background);
                box.borderColor=color(item.border);
            } else if (item.combo) {
                auto* combo=(NSPopUpButton*)ctrl;
                if (item.combo->index<0) [combo selectItem:nil];
                else [combo selectItemAtIndex:item.combo->index];
                combo.bezelColor=color(item.background);
            } else if (item.progress>=0) {
                ((NSProgressIndicator*)ctrl).doubleValue=item.progress;
            } else if (item.checkbox || item.radio) {
                auto* button=(NSButton*)ctrl;
                button.title=caption;
                button.allowsMixedState=item.mixed;
                button.state=item.mixed ? NSControlStateValueMixed :
                             item.selected ? NSControlStateValueOn : NSControlStateValueOff;
            } else if (item.divider) {
                auto* divider=(XNFormDivider*)ctrl;
                divider->line=color(item.border);
                divider->accent=color(model.accent);
                divider.needsDisplay=YES;
            } else if (item.slider) {
                auto* slider=(NSSlider*)ctrl;
                slider.minValue=item.slider->minimum;
                slider.maxValue=item.slider->maximum;
                slider.integerValue=item.slider->value;
                slider.trackFillColor=color(item.selection);
                if (caption.length) [slider setAccessibilityLabel:caption];
            } else if (item.tiles || item.collection) {
                [(XNTileView*)ctrl configure:item scale:model.scale font:font accent:model.accent];
            } else if (item.button) {
                XNSkinButton* button = (XNSkinButton*)ctrl;
                button.tabHeader=item.tab;
                if (item.tab || item.toggle) {
                    [button setButtonType:item.toggle ? NSButtonTypePushOnPushOff : NSButtonTypeOnOff];
                    button.state=item.selected ? NSControlStateValueOn : NSControlStateValueOff;
                }
                button->skin.set(model.artwork, item.tab ? &ui::SkinArtwork::tabs : &ui::SkinArtwork::buttons);
                button->skinScale = model.scale;
                button.needsDisplay = YES;
                button.bezelColor = color(item.background);
                button.attributedTitle = [[NSAttributedString alloc] initWithString:caption
                    attributes:@{NSForegroundColorAttributeName: color(item.foreground),
                                 NSFontAttributeName: font}];
                button.image = item.icon ? iconImage(*item.icon, item.iconSize) : nil;
                button.imagePosition = item.iconOnly ? NSImageOnly : item.icon ? NSImageLeading : NSNoImage;
                button.toolTip = item.tooltip.empty() ? nil : [NSString stringWithUTF8String:item.tooltip.c_str()];
                [button setAccessibilityLabel:caption];
                if (item.role!=ui::ButtonRole::normal) {
                    button.keyEquivalent=item.role==ui::ButtonRole::accept ? @"\r" : @"\033";
                    button.keyEquivalentModifierMask=0;
                } else if (item.shortcut) {
                    unichar key = static_cast<unichar>(std::tolower(item.shortcut));
                    button.keyEquivalent = [NSString stringWithCharacters:&key length:1];
                    button.keyEquivalentModifierMask = (item.ctrl ? NSEventModifierFlagCommand : 0) |
                        (item.shift ? NSEventModifierFlagShift : 0) | (item.alt ? NSEventModifierFlagOption : 0);
                }
            } else if (item.editable) {
                XNEditorBox* box = (XNEditorBox*)ctrl;
                auto* editor = box.editor;
                editor.steppable=item.steppable;
                editor.navigateText=item.navigateText;
                editor.clearOnEscape=item.clearOnEscape;
                box->skin.set(model.artwork, &ui::SkinArtwork::fields); box->skinScale = model.scale;
                box.border = color(item.border); box.needsDisplay = YES;
                editor.editable = item.enabled; editor.selectable = item.enabled;
                editor.font = font;
                box.foreground = color(item.foreground); box.background = color(item.background);
                if (![editor.string isEqualToString:caption]) editor.string = caption;
            } else {
                NSTextField* field = (NSTextField*)ctrl;
                field.stringValue = caption;
                field.textColor = color(item.foreground);
                field.drawsBackground = YES;
                field.backgroundColor = color(item.background);
            }
            if (item.visible && item.enabled && !item.stepButton && (!item.tab || item.selected) && (item.button || item.combo || item.divider || item.slider || item.editable || item.tiles || item.collection)) {
                NSView* target=item.editable ? ((XNEditorBox*)ctrl).editor : ctrl;
                stops.lastObject.nextKeyView=target;
                [stops addObject:target];
            }
        }
        stops.lastObject.nextKeyView=stops.firstObject;
        content.tabStops=stops;
        layoutViews();
    }
};
}

std::unique_ptr<Window> embed(dock::NativeHandle parent) {
    return std::make_unique<AppKitWindow>(nil, (__bridge NSView*)parent.view);
}

int open(const std::string& title, int width, int height, const std::function<void(Window&)>& opened,
         Window* owner,std::optional<ui::MenuPoint> anchor) {
    @autoreleasepool {
        if (![NSThread isMainThread]) return 1;
        NSApplication* app = [NSApplication sharedApplication];
        [app setActivationPolicy:NSApplicationActivationPolicyRegular];
        [app finishLaunching];
        auto style = NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                     NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable;
        if (owner && anchor) style=NSWindowStyleMaskTitled | NSWindowStyleMaskFullSizeContentView;
        NSWindow* handle = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0,
            std::max(1, width), std::max(1, height)) styleMask:style
            backing:NSBackingStoreBuffered defer:NO];
        if (!handle) return 1;
        handle.releasedWhenClosed = NO;
        XNCloseDelegate* delegate = [XNCloseDelegate new];
        handle.delegate = delegate;
        AppKitWindow window(handle);
        window.setTitle(title);
        [handle center];
        if (owner && anchor) {
            handle.titleVisibility=NSWindowTitleHidden;
            handle.titlebarAppearsTransparent=YES;
            const auto point=NSMakePoint(anchor->x,anchor->y);
            NSScreen* screen=NSScreen.mainScreen;
            for (NSScreen* candidate in NSScreen.screens)
                if (NSPointInRect(point,candidate.frame)) {screen=candidate; break;}
            auto area=screen.visibleFrame;
            [handle setFrameTopLeftPoint:NSMakePoint(
                std::max(NSMinX(area),std::min(point.x,NSMaxX(area)-handle.frame.size.width)),
                std::min(NSMaxY(area),std::max(point.y,NSMinY(area)+handle.frame.size.height)))];
        }
        auto* parent=dynamic_cast<AppKitWindow*>(owner);
        NSWindow* ownerWindow=parent ? parent->content.window : nil;
        if (ownerWindow) [ownerWindow addChildWindow:handle ordered:NSWindowAbove];
        [handle makeKeyAndOrderFront:nil];
        NSMenu* previousMenu=NSApp.mainMenu;
        if (ownerWindow) NSApp.mainMenu=[[NSMenu alloc] initWithTitle:@""];
        if (opened) opened(window);
        if (ownerWindow && !delegate.closed) [app runModalForWindow:handle];
        if (ownerWindow) { [ownerWindow removeChildWindow:handle]; [ownerWindow makeKeyAndOrderFront:nil]; }
        while (!delegate.closed) {
            @autoreleasepool {
                NSEvent* event = [app nextEventMatchingMask:NSEventMaskAny untilDate:[NSDate distantFuture]
                    inMode:NSDefaultRunLoopMode dequeue:YES];
                if (event) [app sendEvent:event];
                [app updateWindows];
            }
        }
        NSApp.mainMenu=previousMenu;
        return 0;
    }
}
}
