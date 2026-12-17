#include "content_macos.hpp"
#import <AppKit/AppKit.h>
#import <CoreGraphics/CoreGraphics.h>
#include "workspace_desktop_host.hpp"
#include "skin_macos.hpp"
#include "icon_macos.hpp"
#include "surface_keys.hpp"
#include "surface_damage.hpp"
#include <algorithm>
#include <map>
#include <cmath>

namespace {
using namespace xn;
using namespace xn::dock::detail;
using namespace xn::dock;
Key surfacePosition(unsigned code) {
    switch (code) {
        case 33: return Key::leftBracket;
        case 30: return Key::rightBracket;
        case 27: return Key::minus;
        case 24: return Key::equal;
        case 69: return Key::keypadAdd;
        case 78: return Key::keypadSubtract;
        case 49: return Key::space;
        default: return Key::none;
    }
}
NSString* nsText(const std::wstring& text) {
    return [[NSString alloc] initWithBytes:text.data() length:text.size()*sizeof(wchar_t)
                                  encoding:NSUTF32LittleEndianStringEncoding] ?: @"";
}
NSColor* surfaceColor(ui::Color c) {
    return [NSColor colorWithSRGBRed:(c>>16&255)/255. green:(c>>8&255)/255. blue:(c&255)/255. alpha:1];
}
class CocoaCanvas final : public Canvas {
public:
    using Canvas::overlay;
    explicit CocoaCanvas(double scale=1,std::optional<SurfaceRect> dirty={}):scale_(scale),dirty_(dirty) {}
    std::optional<SurfaceRect> dirtyRect() const override { return dirty_; }
    double pixelScale() const override { return scale_; }
    bool overlay(int x,int y,int w,int h,const ui::IconRaster& raster) override {
        if (!raster.valid() || w<=0 || h<=0) return false;
        auto* rep=rasterRep(raster);
        return rep && [rep drawInRect:NSMakeRect(x,y,w,h) fromRect:NSZeroRect operation:NSCompositingOperationSourceOver
            fraction:1 respectFlipped:YES hints:nil];
    }
    bool blit(int x,int y,int w,int h,const ui::IconRaster& raster) override {
        if (!raster.valid() || w<=0 || h<=0) return false;
        NSBitmapImageRep* rep=rasterRep(raster);
        if (!rep) return false;
        return [rep drawInRect:NSMakeRect(x,y,w,h) fromRect:NSZeroRect operation:NSCompositingOperationCopy
            fraction:1 respectFlipped:YES hints:nil];
    }
    void fill(int x,int y,int w,int h,ui::Color c) override {
        [surfaceColor(c) setFill]; NSRectFill(NSMakeRect(x,y,w,h));
    }
    void text(int x,int y,int w,int h,std::wstring_view value,ui::Color c) override {
        [nsText(std::wstring(value)) drawInRect:NSMakeRect(x,y+std::max(0,(h-17)/2),w,h)
            withAttributes:@{NSForegroundColorAttributeName:surfaceColor(c),NSFontAttributeName:[NSFont systemFontOfSize:13]}];
    }
    void line(int x,int y,int xx,int yy,ui::Color c) override {
        [surfaceColor(c) setStroke]; [NSBezierPath strokeLineFromPoint:NSMakePoint(x,y) toPoint:NSMakePoint(xx,yy)];
    }
private:
    double scale_;
    std::optional<SurfaceRect> dirty_;
};
}
@interface XNWorkspaceMenuItem : NSMenuItem {
@public std::function<void()> invoke;
    std::function<ui::MenuState()> commandState;
}
- (void)choose:(id)sender;
@end
@implementation XNWorkspaceMenuItem
- (void)choose:(id)sender { auto action = invoke; if (action) action(); }
- (BOOL)validateMenuItem:(NSMenuItem*)sender {
    if (!commandState) return bool(invoke);
    const auto value=commandState();
    self.state=value.checked ? NSControlStateValueOn : NSControlStateValueOff;
    return value.enabled;
}
@end

namespace {
void appendMenuItem(NSMenu* menu, SurfaceAction action, bool checked = false) {
    auto* item = [[XNWorkspaceMenuItem alloc] initWithTitle:nsText(action.title)
        action:@selector(choose:) keyEquivalent:@""];
    item->invoke = std::move(action.invoke);
    if (action.icon) item.image = desktop::iconImage(*action.icon,16);
    item.target = item;
    item.enabled = bool(item->invoke);
    item.state = checked ? NSControlStateValueOn : NSControlStateValueOff;
    [menu addItem:item];
}
}

namespace {
void installCommands(NSMenu* menu,const ui::MenuItems& rows,const ui::MenuActions& actions) {
    for (const auto& row : rows) {
        if (row.caption.empty()) { [menu addItem:NSMenuItem.separatorItem]; continue; }
        if (!row.children.empty()) {
            auto* entry=[menu addItemWithTitle:nsText(row.caption) action:NULL keyEquivalent:@""];
            if (row.icon) entry.image=desktop::iconImage(*row.icon,16);
            entry.submenu=[[NSMenu alloc] initWithTitle:entry.title];
            installCommands(entry.submenu,row.children,actions);
        } else {
            auto* item=[[XNWorkspaceMenuItem alloc] initWithTitle:nsText(row.caption) action:@selector(choose:) keyEquivalent:@""];
            const int id=row.id;
            if (row.icon) item.image=desktop::iconImage(*row.icon,16);
            item->invoke=[actions,id]{invokeMenu(actions,id);};
            item->commandState=[actions,id]{return menuState(actions,id);};
            item.target=item;
            [menu addItem:item];
        }
    }
}
void populateMenu(NSMenu* menu,DesktopMenu items) {
    menu.autoenablesItems=NO;
    [menu removeAllItems];
    for (auto& row : items) {
        if (row.separator) [menu addItem:NSMenuItem.separatorItem];
        else if (!row.children.empty()) {
            auto* entry=[menu addItemWithTitle:nsText(row.action.title) action:NULL keyEquivalent:@""];
            if (row.action.icon) entry.image=desktop::iconImage(*row.action.icon,16);
            entry.submenu=[[NSMenu alloc] initWithTitle:entry.title];
            populateMenu(entry.submenu,std::move(row.children));
        } else appendMenuItem(menu,std::move(row.action),row.checked);
    }
}
}
@interface XNViewMenuController : NSObject <NSMenuDelegate> {
@public DesktopHost* host;
@private NSMenuItem* entry;
    NSMutableArray<NSMenuItem*>* headings;
    NSMenu* ownedBar;
    NSMenu* previousBar;
    NSHashTable<NSWindow*>* windows;
}
- (void)track:(NSWindow*)window;
- (void)syncChecks;
- (void)install;
- (void)remove;
@end
@implementation XNViewMenuController
- (void)track:(NSWindow*)window {
    if (!windows) {
        windows = [NSHashTable weakObjectsHashTable];
        [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(keyWindowChanged:)
            name:NSWindowDidBecomeKeyNotification object:nil];
    }
    [windows addObject:window];
}
- (void)keyWindowChanged:(NSNotification*)notification {
    NSWindow* window=notification.object;
    // A modal form saves the owner's menu bar, displays its own and restores
    // the saved bar on return. Keep the workspace items on that saved bar.
    for (NSWindow* parent=window.parentWindow; parent; parent=parent.parentWindow)
        if ([windows containsObject:parent]) return;
    if ([windows containsObject:window]) [self install]; else [self remove];
}
- (void)install {
    if (!host || !host->hasMenus() || headings) return;
    NSMenu* bar = NSApp.mainMenu;
    if (!bar.numberOfItems) {
        previousBar = bar;
        ownedBar = bar = [NSMenu new];
        auto* app = [bar addItemWithTitle:@"" action:NULL keyEquivalent:@""];
        app.submenu = [NSMenu new];
        [app.submenu addItemWithTitle:@"Quit" action:@selector(requestWorkspaceQuit:) keyEquivalent:@"q"];
        NSApp.mainMenu = bar;
    }
    headings=[NSMutableArray new];
    for (const auto& model : host->appMenus) {
        auto* heading=[bar addItemWithTitle:nsText(model.caption) action:NULL keyEquivalent:@""];
        heading.submenu=[[NSMenu alloc] initWithTitle:heading.title];
        installCommands(heading.submenu,model.children,host->menuActions);
        [headings addObject:heading];
    }
    if (!host->viewMenu) return;
    entry = [bar addItemWithTitle:nsText(host->menuTitle) action:NULL keyEquivalent:@""];
    entry.submenu = [[NSMenu alloc] initWithTitle:entry.title];
    entry.submenu.autoenablesItems = NO;
    entry.submenu.delegate = self;
    [self menuNeedsUpdate:entry.submenu];
}
- (void)menuNeedsUpdate:(NSMenu*)menu {
    if (!host) return;
    if (!host->viewMenu || menu!=entry.submenu) return;
    auto items = host->viewMenu();
    if (menu.numberOfItems == NSInteger(items.size())) {
        for (size_t i=0; i<items.size(); ++i) {
            NSMenuItem* item=[menu itemAtIndex:NSInteger(i)];
            if (!items[i].separator) {
                NSString* title=nsText(items[i].action.title);
                if (![item.title isEqual:title]) item.title=title;
            }
            item.state=items[i].checked ? NSControlStateValueOn : NSControlStateValueOff;
        }
        return;
    }
    [menu removeAllItems];
    for (auto& item : items) {
        if (item.separator) [menu addItem:NSMenuItem.separatorItem];
        else appendMenuItem(menu, std::move(item.action), item.checked);
    }
}
- (void)syncChecks {
    if (!entry.submenu) return;
    NSString* title=nsText(host->menuTitle);
    if (![entry.title isEqual:title]) {
        entry.title=title;
        entry.submenu.title=title;
    }
    [self menuNeedsUpdate:entry.submenu];
}
- (void)remove {
    for (NSMenuItem* item in headings) {
        item.submenu.delegate=nil;
        if (item.menu) [item.menu removeItem:item];
    }
    headings=nil;
    entry.submenu.delegate = nil;
    if (entry.menu) [entry.menu removeItem:entry];
    entry = nil;
    if (ownedBar && NSApp.mainMenu == ownedBar && ownedBar.numberOfItems == 1) NSApp.mainMenu = previousBar;
    ownedBar = previousBar = nil;
}
@end

@interface XNWorkspaceSurface : XNFileReceiver <NSTextInputClient> {
@public Surface* surface; ui::Palette palette;
    size_t repaintSerial;
    NSTrackingArea* mouseArea;
    SurfaceKeys keys;
    NSString* marked;
}
- (BOOL)key:(NSEvent*)e mapped:(Key)k released:(BOOL)up;
@end
@implementation XNWorkspaceSurface
- (BOOL)isFlipped { return YES; }
- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)isOpaque { return YES; }
- (void)updateTrackingAreas {
    [super updateTrackingAreas];
    if (mouseArea) [self removeTrackingArea:mouseArea];
    mouseArea=[[NSTrackingArea alloc] initWithRect:NSZeroRect
        options:NSTrackingMouseMoved|NSTrackingActiveInActiveApp|NSTrackingInVisibleRect owner:self userInfo:nil];
    [self addTrackingArea:mouseArea];
}
- (void)drawRect:(NSRect)dirty {
    dirty=NSIntersectionRect(self.bounds,dirty);
    if (NSIsEmptyRect(dirty)) return;
    NSRectClip(dirty);
    [surfaceColor(palette.surface) setFill]; NSRectFill(dirty);
    auto r=NSIntegralRect(dirty);
    CocoaCanvas canvas(self.window.backingScaleFactor,
        SurfaceRect{int(r.origin.x),int(r.origin.y),int(r.size.width),int(r.size.height)});
    surface->paint(canvas,int(self.bounds.size.width),int(self.bounds.size.height),palette);
}
- (void)sendInput:(InputKind)kind event:(NSEvent*)e button:(MouseButton)button {
    auto p=[self convertPoint:e.locationInWindow fromView:nil];
    SurfaceInput input{kind,int(p.x),int(p.y),int(self.bounds.size.width),int(self.bounds.size.height),button};
    input.ctrl=(e.modifierFlags&(NSEventModifierFlagControl|NSEventModifierFlagCommand))!=0;
    input.shift=(e.modifierFlags&NSEventModifierFlagShift)!=0;
    if (kind==InputKind::wheel) input.wheel=e.hasPreciseScrollingDeltas ? e.scrollingDeltaY/12. : e.scrollingDeltaY;
    if (kind==InputKind::key && e.charactersIgnoringModifiers.length) {
        auto ch=shortcutLetter([e.charactersIgnoringModifiers.uppercaseString characterAtIndex:0]);
        if ((ch>='A' && ch<='Z') || (ch>='0' && ch<='9')) input.key=static_cast<Key>(ch);
        else if (ch>=NSF1FunctionKey && ch<=NSF12FunctionKey) input.key=static_cast<Key>(int(Key::f1)+ch-NSF1FunctionKey);
        else switch(ch) {
            case '[': case '{': input.key=Key::leftBracket; break;
            case ']': case '}': input.key=Key::rightBracket; break;
            case '-': case '_': input.key=e.keyCode==78 ? Key::keypadSubtract : Key::minus; break;
            case '=': case '+': input.key=e.keyCode==69 ? Key::keypadAdd : Key::equal; break;
            case 27: input.key=Key::escape; break; case NSDeleteFunctionKey: input.key=Key::erase; break;
            case NSLeftArrowFunctionKey: input.key=Key::left; break; case NSRightArrowFunctionKey: input.key=Key::right; break;
            case NSUpArrowFunctionKey: input.key=Key::up; break; case NSDownArrowFunctionKey: input.key=Key::down; break;
            case NSHomeFunctionKey: input.key=Key::home; break; case NSEndFunctionKey: input.key=Key::end; break;
            case NSPageUpFunctionKey: input.key=Key::pageUp;break;case NSPageDownFunctionKey: input.key=Key::pageDown;break;
            case 13: input.key=Key::enter; break; case NSInsertFunctionKey: input.key=Key::insert; break;
            case 127: input.key=Key::backspace; break; case 32: input.key=Key::space; break; case 9: input.key=Key::tab; break;
        }
    }
    if (kind==InputKind::key) {
        bool used=[self key:e mapped:input.key released:e.type==NSEventTypeKeyUp];
        if (used || e.type==NSEventTypeKeyUp) return;
    }
    if (kind==InputKind::down && e.clickCount==2) input.kind=InputKind::doubleClick;
    if (kind==InputKind::down) {
        input.spaceDown=CGEventSourceKeyState(kCGEventSourceStateCombinedSessionState,49);
        [self.window makeFirstResponder:self];
        keys.pointerDown(input.spaceDown);
    }
    const auto before=repaintSerial;
    bool handled=surface->onInput && surface->onInput(input);
    if (!handled && kind==InputKind::down && button==MouseButton::primary && surface->onPress) {
        surface->onPress(input.x,input.y,input.width,input.height); handled=true;
    }
    if (handled && before==repaintSerial) self.needsDisplay=YES;
}
- (BOOL)key:(NSEvent*)e mapped:(Key)k released:(BOOL)up {
    const auto before=repaintSerial;
    bool used=keys.send({up?KeyboardKind::release:KeyboardKind::press,k,e.keyCode,
        bool(e.modifierFlags&NSEventModifierFlagControl),bool(e.modifierFlags&NSEventModifierFlagShift),
        bool(e.modifierFlags&NSEventModifierFlagOption),bool(e.modifierFlags&NSEventModifierFlagCommand),
        {},surfacePosition(e.keyCode)});
    if (used && before==repaintSerial) self.needsDisplay=YES;
    return used;
}
- (void)lostKeys:(NSNotification*)note {
    if (keys.focus(nullptr)) self.needsDisplay=YES;
    marked=nil;
    const auto before=repaintSerial;
    if (surface && surface->onInput && surface->onInput({InputKind::cancel}) && before==repaintSerial)
        self.needsDisplay=YES;
}
- (void)gotKeys:(NSNotification*)note {
    if (self.window.firstResponder==self && keys.focus(surface)) self.needsDisplay=YES;
}
- (void)viewDidMoveToWindow {
    [super viewDidMoveToWindow];
    auto* center=NSNotificationCenter.defaultCenter;
    [center removeObserver:self name:NSWindowDidBecomeKeyNotification object:nil];
    [center removeObserver:self name:NSWindowDidResignKeyNotification object:nil];
    if (self.window) {
        [center addObserver:self selector:@selector(lostKeys:) name:NSWindowDidResignKeyNotification object:self.window];
        [center addObserver:self selector:@selector(gotKeys:) name:NSWindowDidBecomeKeyNotification object:self.window];
    } else keys.focus(nullptr);
}
- (BOOL)becomeFirstResponder {
    if (![super becomeFirstResponder]) return NO;
    if (keys.focus(surface)) self.needsDisplay=YES;
    return YES;
}
- (BOOL)resignFirstResponder {
    [self lostKeys:nil];
    return [super resignFirstResponder];
}
- (NSMenu*)menuForEvent:(NSEvent*)e {
    if (!surface || !surface->contextMenu) return nil;
    auto at = [self convertPoint:e.locationInWindow fromView:nil];
    auto actions = surface->contextMenu(int(at.x), int(at.y));
    if (actions.empty()) return nil;
    NSMenu* menu = [NSMenu new];
    menu.autoenablesItems = NO;
    __weak XNWorkspaceSurface* view = self;
    for (auto& action : actions) {
        if (action.invoke) action.invoke = [view, fn = std::move(action.invoke)] {
            auto* target=view;
            const auto before=target ? target->repaintSerial : 0;
            fn();
            if (target && before==target->repaintSerial) [target setNeedsDisplay:YES];
        };
        appendMenuItem(menu, std::move(action));
    }
    return menu;
}
- (BOOL)openContextMenu:(NSEvent*)e {
    NSMenu* menu = [self menuForEvent:e];
    if (!menu) return NO;
    [self.window makeFirstResponder:self];
    [NSMenu popUpContextMenu:menu withEvent:e forView:self];
    return YES;
}
- (void)mouseDown:(NSEvent*)e {
    if ((e.modifierFlags & NSEventModifierFlagControl) && [self openContextMenu:e]) return;
    [self sendInput:InputKind::down event:e button:MouseButton::primary];
}
- (void)mouseUp:(NSEvent*)e { [self sendInput:InputKind::up event:e button:MouseButton::primary]; }
- (void)mouseMoved:(NSEvent*)e { [self sendInput:InputKind::move event:e button:MouseButton::none]; }
- (void)mouseDragged:(NSEvent*)e { [self sendInput:InputKind::move event:e button:MouseButton::primary]; }
- (void)rightMouseDown:(NSEvent*)e {
    if (![self openContextMenu:e]) [self sendInput:InputKind::down event:e button:MouseButton::secondary];
}
- (void)rightMouseUp:(NSEvent*)e { [self sendInput:InputKind::up event:e button:MouseButton::secondary]; }
- (void)otherMouseDown:(NSEvent*)e { [self sendInput:InputKind::down event:e button:MouseButton::middle]; }
- (void)otherMouseDragged:(NSEvent*)e { [self sendInput:InputKind::move event:e button:MouseButton::middle]; }
- (void)otherMouseUp:(NSEvent*)e { [self sendInput:InputKind::up event:e button:MouseButton::middle]; }
- (void)keyDown:(NSEvent*)e {
    [self sendInput:InputKind::key event:e button:MouseButton::none];
    if (keys.active() && !(e.modifierFlags&(NSEventModifierFlagCommand|NSEventModifierFlagControl)))
        [self interpretKeyEvents:@[e]];
}
- (void)keyUp:(NSEvent*)e { [self sendInput:InputKind::key event:e button:MouseButton::none]; }
- (void)flagsChanged:(NSEvent*)e {
    Key k;
    switch(e.keyCode) {
        case 56: case 60:k=Key::shift;break;
        case 59: case 62:k=Key::control;break;
        case 58: case 61:k=Key::alt;break;
        case 54: case 55:k=Key::meta;break;
        default:return;
    }
    [self key:e mapped:k released:keys.held(e.keyCode)];
}
- (void)insertText:(id)value replacementRange:(NSRange)range {
    NSString* s=[value isKindOfClass:NSAttributedString.class] ? [value string] : value;
    marked=nil;
    NSData* bytes=[s dataUsingEncoding:NSUTF32LittleEndianStringEncoding];
    KeyboardEvent text{KeyboardKind::text};
    if (bytes.length) text.text.assign((const wchar_t*)bytes.bytes,bytes.length/4);
    const auto before=repaintSerial;
    if (keys.send(std::move(text)) && before==repaintSerial) self.needsDisplay=YES;
}
- (void)setMarkedText:(id)value selectedRange:(NSRange)sel replacementRange:(NSRange)range {
    marked=[value isKindOfClass:NSAttributedString.class] ? [value string] : [value copy];
}
- (void)unmarkText {marked=nil;}
- (BOOL)hasMarkedText {return marked.length>0;}
- (NSRange)markedRange {return NSMakeRange(marked.length?0:NSNotFound,marked.length);}
- (NSRange)selectedRange {return NSMakeRange(marked.length,0);}
- (NSArray*)validAttributesForMarkedText {return @[];}
- (NSUInteger)characterIndexForPoint:(NSPoint)point {return NSNotFound;}
- (NSAttributedString*)attributedSubstringForProposedRange:(NSRange)range actualRange:(NSRangePointer)actual {return nil;}
- (NSRect)firstRectForCharacterRange:(NSRange)range actualRange:(NSRangePointer)actual {
    return [self.window convertRectToScreen:[self convertRect:NSMakeRect(0,0,1,18) toView:nil]];
}
- (void)doCommandBySelector:(SEL)selector {}
- (void)scrollWheel:(NSEvent*)e { [self sendInput:InputKind::wheel event:e button:MouseButton::none]; }
@end
// The slot moves with its embedded form. Never retain a replaced editor.
@interface XNWorkspaceSlot : NSView
@property(nonatomic,weak) NSView* lastResponder;
@property(nonatomic) NSRange selection;
@end
@implementation XNWorkspaceSlot
- (BOOL)acceptsFirstResponder { return YES; }
@end

@interface XNWorkspaceWindow : NSWindow {
@public DesktopEvents* workspaceEvents;
}
@property NSRect normalFrame;
@end
@implementation XNWorkspaceWindow
- (BOOL)makeFirstResponder:(NSResponder*)next {
    NSResponder* old=self.firstResponder;
    if (old!=next && [old isKindOfClass:NSView.class]) {
        for (NSView* parent=((NSView*)old).superview; parent; parent=parent.superview) {
            if (![parent isKindOfClass:XNWorkspaceSlot.class]) continue;
            auto* slot=(XNWorkspaceSlot*)parent;
            slot.lastResponder=(NSView*)old;
            if ([old isKindOfClass:NSTextView.class]) slot.selection=((NSTextView*)old).selectedRange;
            break;
        }
    }
    return [super makeFirstResponder:next];
}
- (void)requestWorkspaceQuit:(id)sender {
    if (workspaceEvents && workspaceEvents->quit) workspaceEvents->quit();
}
- (void)zoom:(id)sender {
    if (!self.zoomed) self.normalFrame=self.frame;
    [super zoom:sender];
}
@end
@interface XNDockOverlayPart : NSView {
@public OverlayPart part; ui::Palette palette;
}
@end
@implementation XNDockOverlayPart
- (BOOL)isFlipped { return YES; }
- (NSView*)hitTest:(NSPoint)point { return nil; }
- (void)drawRect:(NSRect)dirty { CocoaCanvas canvas; paintOverlayPart(canvas,part,palette); }
@end
@interface XNWorkspaceView : XNFileReceiver <NSWindowDelegate> {
@public
    DesktopEvents* events;
    int host;
    PanelId pressedClose;
    std::vector<DesktopTab> headers;
    XNDockOverlayPart* pieces[9];
    desktop::MacAtlas tabSkin, headerSkin;
}
@end
@implementation XNWorkspaceView
- (void)viewDidMoveToWindow {
    [super viewDidMoveToWindow];
    auto* center = NSWorkspace.sharedWorkspace.notificationCenter;
    [center removeObserver:self name:NSWorkspaceAccessibilityDisplayOptionsDidChangeNotification object:nil];
    if (self.window) [center addObserver:self selector:@selector(contrastChanged:)
        name:NSWorkspaceAccessibilityDisplayOptionsDidChangeNotification object:nil];
}
- (void)contrastChanged:(NSNotification*)note { self.needsDisplay = YES; }
- (BOOL)isFlipped { return YES; }
- (BOOL)acceptsFirstResponder { return NO; } // Dragging chrome keeps the active field as first responder.
- (BOOL)acceptsFirstMouse:(NSEvent*)e { return YES; }
- (BOOL)mouseDownCanMoveWindow { return NO; }
- (void)drawRect:(NSRect)dirty {
    [[NSColor windowBackgroundColor] setFill]; NSRectFill(dirty);
    for (const auto& tab:headers) {
        const auto r=tab.bounds;
        NSRect rect=NSMakeRect(r.x,r.y,r.w,r.h);
        const auto strip = tab.strip;
        if (strip.w > 0) headerSkin.draw(NSMakeRect(strip.x,strip.y,strip.w,strip.h),0);
        const int row = tab.active ? 2 : 0;
        const bool skinned = tabSkin.draw(rect, row);
        if (!skinned) {
            [(tab.active ? NSColor.selectedControlColor : NSColor.controlBackgroundColor) setFill];
            NSRectFill(rect);
        }
        NSColor* text = skinned ? surfaceColor(tabSkin.text(row)) : NSColor.labelColor;
        if (tab.close.w) rect.size.width=tab.close.x-r.x;
        if (tab.icon && rect.size.width>=32) {
            [desktop::iconImage(*tab.icon,16) drawInRect:NSMakeRect(r.x+5,r.y+(r.h-16)/2,16,16)];
            rect.origin.x+=20;rect.size.width-=20;
        }
        if (rect.size.width>10) [nsText(tab.title) drawInRect:NSInsetRect(rect,5,4) withAttributes:@{NSForegroundColorAttributeName:text}];
        [text setStroke];
        drawCloseMark(tab.close,pressedClose==tab.panel,[](int x,int y,int xx,int yy){
            [NSBezierPath strokeLineFromPoint:NSMakePoint(x+.5,y+.5) toPoint:NSMakePoint(xx+.5,yy+.5)];
        });
    }
}
- (void)mouseDown:(NSEvent*)e {
    auto p=[self convertPoint:e.locationInWindow fromView:nil];
    if (events && events->press) events->press(host,{int(p.x),int(p.y)});
}
- (void)mouseDragged:(NSEvent*)e {
    auto p=[self convertPoint:e.locationInWindow fromView:nil];
    auto screen=[self.window convertPointToScreen:e.locationInWindow];
    if (events && events->motion) events->motion(host,{int(std::floor(p.x)),int(std::floor(p.y))},{screen.x,screen.y});
}
- (void)mouseUp:(NSEvent*)e {
    auto p=[self.window convertPointToScreen:e.locationInWindow];
    auto local=[self convertPoint:e.locationInWindow fromView:nil];
    if (events && events->release) events->release(host,{int(std::floor(local.x)),int(std::floor(local.y))},{p.x,p.y});
}
- (void)cancelOperation:(id)sender { if (events && events->cancel) events->cancel(); }
- (BOOL)windowShouldClose:(id)sender {
    if (events && events->close) events->close(host);
    return NO;
}
- (void)windowDidResize:(NSNotification*)notification { if (events && events->resized) events->resized(host); }
- (void)windowDidMove:(NSNotification*)notification { if (events && events->resized) events->resized(host); }
@end

namespace xn::dock::detail {
namespace {
std::string screenKey(NSScreen* screen) {
    NSNumber* number=screen.deviceDescription[@"NSScreenNumber"];
    CFUUIDRef uuid=CGDisplayCreateUUIDFromDisplayID(number.unsignedIntValue);
    if (!uuid) return std::to_string(number.unsignedIntValue);
    NSString* key=CFBridgingRelease(CFUUIDCreateString(nullptr,uuid));
    CFRelease(uuid);
    return key.UTF8String;
}
class AppKitHost final : public DesktopHost {
    XNViewMenuController* menus_ = [XNViewMenuController new];
    std::map<int,XNWorkspaceWindow*> hosts_;
    std::map<PanelId,NSView*> children_;
    XNWorkspaceView* root(int id) const { return (XNWorkspaceView*)hosts_.at(id).contentView; }
    bool shortcut(NSEvent* event) {
        if (event.type != NSEventTypeKeyDown) return false;
        if (std::none_of(hosts_.begin(),hosts_.end(),[&](const auto& entry){return entry.second==event.window;})) return false;
        NSString* chars=event.charactersIgnoringModifiers.uppercaseString;
        if (chars.length!=1) return false;
        if ([chars characterAtIndex:0]==0x1b && events.cancel && events.cancel()) return true;
        const auto flags=event.modifierFlags;
        ui::Shortcut key{shortcutLetter([chars characterAtIndex:0]),
                         bool(flags&(NSEventModifierFlagCommand|NSEventModifierFlagControl)),
                         bool(flags&NSEventModifierFlagOption),bool(flags&NSEventModifierFlagShift)};
        if (events.command && events.command(key)) return true;
        if (key.key==L'Q' && (flags&NSEventModifierFlagCommand) && !key.alt && !key.shift && events.quit) {
            events.quit(); return true;
        }
        return false;
    }
public:
    AppKitHost() { menus_->host = this; }
    ~AppKitHost() override { [menus_ remove]; menus_->host = nullptr; }
    void syncViewMenu() override { [menus_ syncChecks]; }
    void setHostTitle(int id,const std::wstring& title) override { hosts_.at(id).title=nsText(title); }
    bool createHost(int id,const std::wstring& title) override {
        const auto style=NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskResizable|NSWindowStyleMaskMiniaturizable;
        auto* window=[[XNWorkspaceWindow alloc] initWithContentRect:NSMakeRect(70+(id%6)*35,80+(id%6)*32,760,520)
            styleMask:style backing:NSBackingStoreBuffered defer:NO];
        if (!window) return false;
        if (menuMode!=ui::ThemeMode::system)
            window.appearance=[NSAppearance appearanceNamed:menuMode==ui::ThemeMode::dark ? NSAppearanceNameDarkAqua : NSAppearanceNameAqua];
        window.acceptsMouseMovedEvents=YES;
        window.releasedWhenClosed=NO; window.title=nsText(title); window->workspaceEvents=&events;
        auto* view=[[XNWorkspaceView alloc] initWithFrame:window.contentView.bounds];
        view->host=id; view->events=&events; window.contentView=view; window.delegate=view;
        if (onFiles) [view acceptFiles:onFiles];
        if (hasMenus()) [menus_ track:window];
        hosts_[id]=window; return true;
    }
    void destroyHost(int id) override {
        auto* window=hosts_.at(id);
        root(id)->events=nullptr; window->workspaceEvents=nullptr; window.delegate=nil; [window close]; hosts_.erase(id);
    }
    void showHost(int id,bool shown) override {
        auto* w=hosts_.at(id);
        if (shown && !w.visible && !w.miniaturized) {
            if (!NSApp.keyWindow && id == 1) {
                if (hasMenus()) [menus_ install];
                [w makeKeyAndOrderFront:nil];
            }
            else [w orderFront:nil];
        }
        if (!shown && w.visible) [w orderOut:nil];
    }
    std::optional<WindowFrame> captureFrame(int id) const override {
        auto* w=hosts_.at(id);
        const bool zoomed=w.zoomed && !NSIsEmptyRect(w.normalFrame);
        NSRect r=zoomed ? w.normalFrame : w.frame;
        // An ordered-out floating window can have no current screen.
        NSScreen* screen=NSScreen.screens.firstObject;
        CGFloat largest=0;
        for (NSScreen* candidate in NSScreen.screens) {
            NSRect overlap=NSIntersectionRect(r,candidate.frame);
            CGFloat area=NSWidth(overlap)*NSHeight(overlap);
            if (area>largest) {largest=area; screen=candidate;}
        }
        if (!screen) return {};
        NSRect work=screen.visibleFrame;
        const auto px=[scale=screen.backingScaleFactor](CGFloat v){return int(std::lround(v*scale));};
        return WindowFrame{screenKey(screen),px(96),px(NSWidth(work)),px(NSHeight(work)),
            {px(NSMinX(r)-NSMinX(work)),px(NSMaxY(work)-NSMaxY(r)),px(NSWidth(r)),px(NSHeight(r))},zoomed};
    }
    bool positionHost(int id,const WindowFrame& frame) override {
        NSScreen* screen=NSScreen.screens.firstObject;
        for (NSScreen* candidate in NSScreen.screens)
            if (screenKey(candidate)==frame.monitor) {screen=candidate; break;}
        if (!screen) return false;
        NSRect work=screen.visibleFrame;
        const auto scale=screen.backingScaleFactor;
        const Rect r=restoredBounds(frame,screenKey(screen),int(std::lround(96*scale)),
                                    int(std::lround(NSWidth(work)*scale)),int(std::lround(NSHeight(work)*scale)));
        auto* w=hosts_.at(id);
        if (w.zoomed) [w zoom:nil];
        [w setFrame:NSMakeRect(NSMinX(work)+r.x/scale,NSMaxY(work)-(r.y+r.h)/scale,
                               r.w/scale,r.h/scale) display:NO];
        if (frame.maximized && !w.zoomed) [w zoom:nil];
        return true;
    }
    void positionFloat(int id,ScreenPoint p) override {
        auto* w=hosts_.at(id);
        for (NSScreen* screen in NSScreen.screens) if (NSPointInRect(NSMakePoint(p.x,p.y),screen.frame)) {
            auto work=screen.visibleFrame;
            auto r=w.frame;
            r.size.width=std::min(NSWidth(r),NSWidth(work));
            r.size.height=std::min(NSHeight(r),NSHeight(work));
            r.origin.x=std::clamp(CGFloat(p.x-24),NSMinX(work),NSMaxX(work)-NSWidth(r));
            r.origin.y=std::clamp(CGFloat(p.y+32)-NSHeight(r),NSMinY(work),NSMaxY(work)-NSHeight(r));
            [w setFrame:r display:YES];
            break;
        }
    }
    Rect bounds(int id) const override {
        auto size=root(id).bounds.size; return {0,0,int(size.width),int(size.height)};
    }
    Point fromScreen(int id,ScreenPoint screen) const override {
        auto p=[hosts_.at(id) convertPointFromScreen:NSMakePoint(screen.x,screen.y)];
        p=[root(id) convertPoint:p fromView:nil]; return {int(std::floor(p.x)),int(std::floor(p.y))};
    }
    int hostAt(ScreenPoint screen,int floatingSource) const override {
        const NSPoint point=NSMakePoint(screen.x,screen.y);
        const auto number=[NSWindow windowNumberAtPoint:point belowWindowWithWindowNumber:0];
        for (const auto& entry:hosts_) if (entry.second.windowNumber==number) {
            if (entry.first==floatingSource) {
                const auto below=[NSWindow windowNumberAtPoint:point belowWindowWithWindowNumber:number];
                for (const auto& receiver:hosts_) if (receiver.second.windowNumber==below &&
                    bounds(receiver.first).contains(fromScreen(receiver.first,screen))) {
                    [receiver.second orderWindow:NSWindowAbove relativeTo:number];
                    return receiver.first;
                }
            }
            return entry.first;
        }
        return 0;
    }
    void overlay(int id,const DockOverlay& parts,const ui::Palette& palette) override {
        auto* parent=root(id);
        for (size_t i=0;i<parts.size();++i) {
            auto* view=parent->pieces[i];
            const auto r=parts[i].bounds;
            if (r.w<=0 || r.h<=0) {
                [view removeFromSuperview]; parent->pieces[i]=nil; continue;
            }
            if (!view) {
                view=[XNDockOverlayPart new];
                view.identifier=[NSString stringWithUTF8String:overlayNames[i]];
                view.wantsLayer=YES;
                parent->pieces[i]=view;
            }
            view->part=parts[i]; view->palette=palette;
            view.frame=NSMakeRect(r.x,r.y,r.w,r.h);
            [parent addSubview:view positioned:NSWindowAbove relativeTo:nil];
            view.needsDisplay=YES;
        }
    }
    void redrawTabs(int id) override {
        auto* view=root(id); view->pressedClose=pressedClose; view.needsDisplay=YES;
    }
    void tabs(int id,const std::vector<DesktopTab>& tabs) override {
        auto* view=root(id);
        view->tabSkin.set(artwork, &ui::SkinArtwork::tabs);
        view->headerSkin.set(artwork, &ui::SkinArtwork::headers);
        view->headers=tabs; redrawTabs(id);
    }
    bool createChild(PanelId panel,int host,Surface* surface,ui::Palette palette) override {
        NSView* view;
        if (surface) {
            auto* drawn=[[XNWorkspaceSurface alloc] initWithFrame:NSZeroRect];
            if (surface->onFiles) [drawn acceptFiles:surface->onFiles];
            drawn->surface=surface; drawn->palette=palette; view=drawn;
        } else view=[[XNWorkspaceSlot alloc] initWithFrame:NSZeroRect];
        if (!view) return false;
        view.hidden=YES;
        [root(host) addSubview:view]; children_[panel]=view; return true;
    }
    void place(PanelId panel,int host,Rect r,bool show) override {
        auto* view=children_.at(panel); auto* parent=root(host);
        if (view.superview!=parent) {
            if (show && formWindows.count(panel)) formWindows.at(panel)->rememberFocus();
            [view removeFromSuperview]; [parent addSubview:view];
        }
        if (show) view.frame=NSMakeRect(r.x,r.y,r.w,r.h);
        view.hidden=!show || r.w<=0 || r.h<=0;
        if ([view isKindOfClass:XNWorkspaceSurface.class]) view.needsDisplay=YES;
    }
    bool popup(PanelId panel,ui::MenuPoint screen,DesktopMenu items) override {
        auto* view=children_.at(panel);
        NSMenu* menu=[NSMenu new];
        populateMenu(menu,std::move(items));
        auto location=[view.window convertPointFromScreen:NSMakePoint(screen.x,screen.y)];
        [view.effectiveAppearance performAsCurrentDrawingAppearance:^{
            [menu popUpMenuPositioningItem:nil atLocation:[view convertPoint:location fromView:nil] inView:view];
        }];
        return true;
    }
    void focusChild(PanelId panel) override {
        auto* view=children_.at(panel);
        NSWindow* window=view.window;
        if (view.hiddenOrHasHiddenAncestor) return;
        [window makeKeyAndOrderFront:nil];
        if ([window.firstResponder isKindOfClass:NSView.class] &&
            [(NSView*)window.firstResponder isDescendantOf:view]) return;
        auto form=formWindows.find(panel);
        if (form==formWindows.end()) { [window makeFirstResponder:view]; return; }
        auto* slot=(XNWorkspaceSlot*)view;
        NSView* target=slot.lastResponder;
        const NSRange range=slot.selection;
        if (target && [target isDescendantOf:view] && !target.hiddenOrHasHiddenAncestor &&
            (![target isKindOfClass:NSControl.class] || ((NSControl*)target).enabled) &&
            [window makeFirstResponder:target]) {
            if ([target isKindOfClass:NSTextView.class] && NSMaxRange(range)<=((NSTextView*)target).string.length)
                ((NSTextView*)target).selectedRange=range;
        } else {
            // Use the form's current tab order, including disabled and hidden control filtering.
            for (NSView* child in view.subviews) {
                if (![child isKindOfClass:XNContentView.class]) continue;
                if (auto* first=((XNContentView*)child).tabStops.firstObject) [window makeFirstResponder:first];
                break;
            }
        }
    }
    bool repaintSurface(PanelId panel,std::optional<SurfaceRect> region) override {
        auto* view=(XNWorkspaceSurface*)children_.at(panel);
        if (!view.window.visible || view.window.miniaturized || view.hiddenOrHasHiddenAncestor ||
            NSIsEmptyRect(view.bounds)) return false;
        if (region) {
            const auto rect=clipSurface(*region,int(view.bounds.size.width),int(view.bounds.size.height));
            if (!rect) return false;
            [view setNeedsDisplayInRect:NSMakeRect(rect->x,rect->y,rect->width,rect->height)];
        } else view.needsDisplay=YES;
        ++view->repaintSerial;
        return true;
    }
    NativeViewport state(PanelId panel) const override {
        auto* view=children_.at(panel);
        auto size=[view convertRectToBacking:view.bounds].size;
        return {{NativeBackend::appKit,(__bridge void*)view},int(std::lround(size.width)),int(std::lround(size.height)),
                view.window.backingScaleFactor,!view.hiddenOrHasHiddenAncestor && view.window.visible &&
                !view.window.miniaturized && size.width>0 && size.height>0};
    }
    void destroyChild(PanelId id) override { [children_.at(id) removeFromSuperview]; children_.erase(id); }
    void dispatchUntil(std::chrono::steady_clock::time_point deadline) override {
        using namespace std::chrono;
        for (unsigned handled=0;canDispatch(handled,deadline);++handled) {
            @autoreleasepool {
                auto remaining=duration<double>(deadline-steady_clock::now()).count();
                NSDate* until=remaining>0 ? [NSDate dateWithTimeIntervalSinceNow:remaining] : [NSDate distantPast];
                auto* e=[NSApp nextEventMatchingMask:NSEventMaskAny untilDate:until inMode:NSDefaultRunLoopMode dequeue:YES];
                if (!e) break;
                if (!shortcut(e)) [NSApp sendEvent:e];
                [NSApp updateWindows];
            }
        }
    }
};
}
std::unique_ptr<DesktopHost> openDesktopHost() {
    if (![NSThread isMainThread]) return {};
    auto* app=[NSApplication sharedApplication];
    [app setActivationPolicy:NSApplicationActivationPolicyRegular]; [app finishLaunching];
    return std::make_unique<AppKitHost>();
}
}
