#include "workspace_desktop_host.hpp"
#include "window_x11.hpp"
#include "surface_keys.hpp"
#include "surface_damage.hpp"
#include "files_x11.hpp"
#include "text_x11.hpp"
#include "popup_x11.hpp"
#include "skin_x11.hpp"
#include "contrast_x11.hpp"
#include "workspace_layout_x11.hpp"
#include "x11_connection.hpp"
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xft/Xft.h>
#include <X11/keysym.h>
#include <X11/XKBlib.h>
#include <poll.h>
#include <algorithm>
#include <codecvt>
#include <locale>
#include <utility>
#include <map>
#include <climits>
#include <cstdlib>

void xn::desktop::X11Window::restorePanelFocus() {
    if (canFocus(focus_)) { focus(focus_); return; }
    for (int i=0;i<int(content_.items.size());++i) {
        const auto& item=content_.items[i];
        if (canFocus(i) && !item.stepButton && (!item.tab || item.selected)) { focus(i); return; }
    }
}

namespace xn::dock::detail {
namespace {
class X11Host final : public DesktopHost {
    struct Host {
        ::Window window;
        std::vector<DesktopTab> tabs;
        bool shown=false;
        X11FrameState frame;
        PanelId focusedForm=0;
        std::array<::Window,9> overlay{};
        std::unique_ptr<desktop::Xdnd> files;
    };
    struct Child {
        ::Window window; int host; Surface* surface; ui::Palette palette; Time down=0; int downX=0,downY=0;
        MouseButton lastButton=MouseButton::none;
        SurfaceKeys keys;
        std::unique_ptr<desktop::TextServices> text;
        std::optional<Rect> damage;
        size_t repaintSerial=0;
    };
    Display* display_;
    X11Placement placement_;
    int dpi() const { return std::clamp(int(std::lround(96*scale_)),48,960); }
    int screen_;
    Atom close_, protocol_;
    GC gc_;
    XftFont* font_;
    X11Popup popup_;
    ui::Palette menuPalette_ = ui::darkPalette;
    int menuPress_ = 0, headingPress_=-1;
    bool trackingView_=false;
    std::map<int,Host> hosts_;
    std::map<PanelId,Child> children_;
    double scale_=1;
    std::array<Key,256> positions_{};

    void readKeyNames() {
        // XKB names describe keyboard geometry even with a Russian-only map.
        auto* map=XkbGetMap(display_,XkbKeySymsMask,XkbUseCoreKbd);
        if (!map) return;
        if (XkbGetNames(display_,XkbKeyNamesMask,map)==Success && map->names && map->names->keys) {
            positions_.fill(Key::none);
            for (int i=map->min_key_code;i<=map->max_key_code;++i) {
                std::string_view name(map->names->keys[i].name,XkbKeyNameLength);
                if (name=="AD11") positions_[i]=Key::leftBracket;
                else if (name=="AD12") positions_[i]=Key::rightBracket;
                else if (name=="AE11") positions_[i]=Key::minus;
                else if (name=="AE12") positions_[i]=Key::equal;
                else if (name=="KPAD") positions_[i]=Key::keypadAdd;
                else if (name=="KPSU") positions_[i]=Key::keypadSubtract;
                else if (name=="SPCE") positions_[i]=Key::space;
            }
        }
        XkbFreeKeyboard(map,XkbAllComponentsMask,True);
    }
    desktop::X11Contrast contrast_;
    ::Window contextPress_ = 0;
    int menuHeight() const { return hasMenus() ? std::max(22,int(std::lround(24*scale_))) : 0; }
    int headingCount() const { return int(appMenus.size())+(viewMenu ? 1 : 0); }
    const std::wstring& heading(int i) const { return i==int(appMenus.size()) ? menuTitle : appMenus[i].caption; }
    int menuWidth(int i) const { return textWidth(display_,font_,heading(i)) + menuHeight(); }
    int headingAt(int x,int y) const {
        if (x<0 || y<0 || y>=menuHeight()) return -1;
        for (int i=0;i<headingCount();++i) if ((x-=menuWidth(i))<0) return i;
        return -1;
    }
    Point screenPoint(::Window window, int x, int y) const {
        ::Window ignored;
        XTranslateCoordinates(display_,window,DefaultRootWindow(display_),x,y,&x,&y,&ignored);
        return {x,y};
    }
    void openView(Host& host,int index=0) {
        int left=0;
        for (int i=0;i<index;++i) left+=menuWidth(i);
        auto at=screenPoint(host.window,left,menuHeight());
        trackingView_=index==int(appMenus.size());
        auto rows=trackingView_ ? viewMenu() : resolveMenu(appMenus[index].children,menuActions);
        popup_.open(host.window,at,placement_.workAt(at),menuHeight(),menuPalette_,std::move(rows),
            [this,&host,index](int direction){ openView(host,(index+headingCount()+direction)%headingCount()); });
    }
    void openContext(Child& child, int x, int y) {
        if (!child.surface->contextMenu) return;
        DesktopMenu menu;
        for (auto& action : child.surface->contextMenu(int(x/scale_),int(y/scale_))) {
            if (action.invoke) action.invoke = [this, &child, fn=std::move(action.invoke)] {
                const auto before=child.repaintSerial;
                fn();
                if (before==child.repaintSerial) requestPaint(child);
            };
            menu.push_back({std::move(action)});
        }
        auto at=screenPoint(child.window,x,y);
        popup_.open(child.window,at,placement_.workAt(at),std::max(22,int(std::lround(24*scale_))),child.palette,std::move(menu));
    }
    void queue(Child& child,Rect r) {
        if (child.damage) {
            const auto a=*child.damage;
            const int x=std::min(a.x,r.x),y=std::min(a.y,r.y);
            r={x,y,std::max(a.x+a.w,r.x+r.w)-x,std::max(a.y+a.h,r.y+r.h)-y};
        }
        child.damage=r;
    }
    bool requestPaint(Child& child,std::optional<SurfaceRect> request={}) {
        XWindowAttributes a{};
        if (!child.surface || !XGetWindowAttributes(display_,child.window,&a) || a.map_state!=IsViewable) return false;
        const Rect body{0,0,int(a.width/scale_),int(a.height/scale_)};
        const auto pixels=damagePixels(request,body,{0,0,a.width,a.height},scale_);
        if (!pixels) return false;
        queue(child,*pixels);
        ++child.repaintSerial;
        return true;
    }
    void paintPending() {
        for (auto& [id,child]:children_) {
            if (!child.damage) continue;
            auto r=*std::exchange(child.damage,std::nullopt);
            XWindowAttributes a{};
            if (!XGetWindowAttributes(display_,child.window,&a) || a.map_state!=IsViewable) continue;
            r.w=std::min(r.w,a.width-r.x); r.h=std::min(r.h,a.height-r.y);
            const Rect body{0,0,int(a.width/scale_),int(a.height/scale_)};
            if (r.w<=0 || r.h<=0 || body.w<=0 || body.h<=0) continue;
            auto buffer=XCreatePixmap(display_,child.window,r.w,r.h,a.depth);
            XCanvas canvas(display_,buffer,gc_,font_,scale_);
            canvas.setRegion(r,paintBounds(r,body,scale_));
            canvas.fill(0,0,int(std::ceil(a.width/scale_)),int(std::ceil(a.height/scale_)),child.palette.surface);
            child.surface->paint(canvas,body.w,body.h,child.palette);
            XCopyArea(display_,buffer,child.window,gc_,0,0,r.w,r.h,r.x,r.y);
            XFreePixmap(display_,buffer);
        }
        XFlush(display_);
    }
    void childEvent(Child& child,XEvent& e) {
        if (e.type==Expose) {
            const auto& r=e.xexpose;
            queue(child,{r.x,r.y,r.width,r.height});
            return;
        }
        SurfaceInput input{InputKind::cancel};
        XWindowAttributes a{}; XGetWindowAttributes(display_,child.window,&a);
        input.width=int(a.width/scale_); input.height=int(a.height/scale_);
        unsigned flags=0;
        if (child.text && (e.type==FocusIn || e.type==FocusOut || e.type==UnmapNotify)) {
            if (e.type!=UnmapNotify && e.xfocus.mode!=NotifyNormal) return;
            child.text->focus(e.type==FocusIn);
            if (child.keys.focus(e.type==FocusIn?child.surface:nullptr)) requestPaint(child);
            if (e.type==FocusIn) return;
            if (e.type==FocusOut) XUngrabPointer(display_,CurrentTime);
        }
        if (e.type==KeyPress && child.surface->contextMenu) {
            const auto key=XLookupKeysym(&e.xkey,0);
            if (key==XK_Menu || (key==XK_F10 && (e.xkey.state&ShiftMask))) {
                openContext(child,a.width/2,a.height/2); return;
            }
        }
        if (e.type==ButtonPress || e.type==ButtonRelease) {
            const auto& b=e.xbutton;
            if (b.button==Button3 && e.type==ButtonPress) contextPress_=child.window;
            flags=b.state; input.x=int(b.x/scale_); input.y=int(b.y/scale_);
            if (b.button==Button4 || b.button==Button5) {
                if (e.type==ButtonRelease) return;
                input.kind=InputKind::wheel; input.wheel=b.button==Button4 ? 1 : -1;
            } else {
                input.button=b.button==Button1 ? MouseButton::primary : b.button==Button2 ? MouseButton::middle : MouseButton::secondary;
                input.kind=e.type==ButtonPress ? InputKind::down : InputKind::up;
                if (e.type==ButtonPress) {
                    char held[32]{};
                    XQueryKeymap(display_,held);
                    const auto space=XKeysymToKeycode(display_,XK_space);
                    input.spaceDown=space && (held[space/8]&(1<<(space%8)));
                    XSetInputFocus(display_,child.window,RevertToParent,b.time);
                    if (child.text && child.keys.focus(child.surface)) requestPaint(child);
                    child.keys.pointerDown(input.spaceDown);
                    if (child.down && b.time-child.down<350 && child.lastButton==input.button &&
                        std::abs(input.x-child.downX)+std::abs(input.y-child.downY)<5) {
                        input.kind=InputKind::doubleClick; child.down=0;
                    } else child.down=b.time;
                    child.downX=input.x; child.downY=input.y; child.lastButton=input.button;
                }
            }
        } else if (e.type==MotionNotify) {
            input.kind=InputKind::move; flags=e.xmotion.state;
            input.x=int(e.xmotion.x/scale_); input.y=int(e.xmotion.y/scale_);
        } else if (e.type==KeyPress || e.type==KeyRelease) {
            if (e.type==KeyRelease && XEventsQueued(display_,QueuedAfterReading)) {
                XEvent next{};XPeekEvent(display_,&next);
                if (next.type==KeyPress && next.xkey.time==e.xkey.time && next.xkey.window==child.window &&
                    next.xkey.keycode==e.xkey.keycode) return;
            }
            flags=e.xkey.state; input.kind=InputKind::key;
            auto sym=bindingSymbol(e.xkey);
            if (sym>=XK_F1 && sym<=XK_F12) input.key=static_cast<Key>(int(Key::f1)+sym-XK_F1);
            else if (sym>=XK_0 && sym<=XK_9) input.key=static_cast<Key>(sym);
            else if (sym>=XK_a && sym<=XK_z) input.key=static_cast<Key>('A'+sym-XK_a);
            else switch(sym) {
                case XK_bracketleft: input.key=Key::leftBracket; break;
                case XK_bracketright: input.key=Key::rightBracket; break;
                case XK_minus: input.key=Key::minus; break;
                case XK_equal: input.key=Key::equal; break;
                case XK_KP_Add: input.key=Key::keypadAdd; break;
                case XK_KP_Subtract: input.key=Key::keypadSubtract; break;
                case XK_Escape: input.key=Key::escape; break; case XK_Delete: input.key=Key::erase; break;
                case XK_Left: input.key=Key::left; break; case XK_Right: input.key=Key::right; break;
                case XK_Up: input.key=Key::up; break; case XK_Down: input.key=Key::down; break;
                case XK_Home: input.key=Key::home; break; case XK_End: input.key=Key::end; break;
                case XK_Return: input.key=Key::enter; break; case XK_Insert: input.key=Key::insert; break;
                case XK_BackSpace: input.key=Key::backspace; break; case XK_space: input.key=Key::space; break;
                case XK_Tab: case XK_ISO_Left_Tab: input.key=Key::tab; break;
                case XK_Page_Up: input.key=Key::pageUp; break; case XK_Page_Down: input.key=Key::pageDown; break;
                case XK_Shift_L: case XK_Shift_R: input.key=Key::shift;break;
                case XK_Control_L: case XK_Control_R: input.key=Key::control;break;
                case XK_Alt_L: case XK_Alt_R: input.key=Key::alt;break;
                case XK_Super_L: case XK_Super_R: input.key=Key::meta;break;
            }
            const auto before=child.repaintSerial;
            bool used=child.keys.send({e.type==KeyPress?KeyboardKind::press:KeyboardKind::release,
                input.key,e.xkey.keycode,bool(flags&ControlMask),bool(flags&ShiftMask),bool(flags&Mod1Mask),bool(flags&Mod4Mask),
                {},positions_[e.xkey.keycode]});
            bool dirty=used;
            if (child.text && e.type==KeyPress && !(flags&ControlMask)) {
                KeyboardEvent text{KeyboardKind::text};
                auto value=child.text->lookup(e.xkey,sym);
                try { text.text=std::wstring_convert<std::codecvt_utf8<wchar_t>>{}.from_bytes(value); }
                catch (const std::range_error&) {}
                dirty|=child.keys.send(std::move(text));
            }
            if (dirty && before==child.repaintSerial) requestPaint(child);
            if (used || e.type==KeyRelease) return;
        } else if (e.type!=FocusOut && e.type!=UnmapNotify) return;
        input.ctrl=flags&ControlMask; input.shift=flags&ShiftMask;
        auto* surface=child.surface;
        const auto before=child.repaintSerial;
        bool handled=surface->onInput && surface->onInput(input);
        if (!handled && input.kind==InputKind::down && input.button==MouseButton::primary && surface->onPress) {
            surface->onPress(input.x,input.y,input.width,input.height); handled=true;
        }
        if (handled && before==child.repaintSerial) requestPaint(child);
        if (e.type==ButtonRelease && e.xbutton.button==Button3 && std::exchange(contextPress_,0)==child.window &&
            e.xbutton.x>=0 && e.xbutton.x<a.width && e.xbutton.y>=0 && e.xbutton.y<a.height)
            openContext(child,e.xbutton.x,e.xbutton.y);
    }
    void paint(Host& host) {
        if (hasMenus()) {
            XCanvas canvas(display_,host.window,gc_,font_,1);
            XWindowAttributes a{}; XGetWindowAttributes(display_,host.window,&a);
            canvas.fill(0,0,a.width,menuHeight(),menuPalette_.raised);
            canvas.fill(0,menuHeight()-1,a.width,1,menuPalette_.border);
            int x=0;
            for (int i=0;i<headingCount();++i) {
                canvas.text(x+8,0,menuWidth(i)-12,menuHeight(),heading(i),menuPalette_.text);
                x+=menuWidth(i);
            }
        }
        const auto* art = artwork && !contrast_.enabled() ? artwork.get() : nullptr;
        XCanvas canvas(display_, host.window, gc_, font_, 1);
        for (const auto& tab:host.tabs) {
            const auto r=tab.bounds;
            const auto strip = tab.strip;
            if (art && strip.w > 0) desktop::drawAtlas(display_, host.window, gc_, strip.x, strip.y,
                strip.w, strip.h, art->headers, 0, scale_);
            const int row = tab.active ? 2 : 0;
            const bool skinned = art && desktop::drawAtlas(display_, host.window, gc_, r.x, r.y, r.w, r.h, art->tabs, row, scale_);
            if (!skinned) canvas.fill(r.x, r.y, r.w, r.h, tab.active ? 0x356a70 : 0x36393e);
            const int inset = chromePixels(5);
            const auto ink=skinned ? art->tabs.text[row] : 0xffffff;
            const int end=tab.close.w ? tab.close.x : r.x+r.w;
            int left=r.x+inset;
            const int side=chromePixels(16);
            if (tab.icon && end-left>=side+2*inset && canvas.overlay(left,r.y+(r.h-side)/2,side,side,*tab.icon))
                left+=side+inset;
            if (end>left) canvas.text(left,r.y,end-left,r.h,tab.title,ink);
            drawCloseMark(tab.close,pressedClose==tab.panel,
                [&](int x,int y,int xx,int yy){ canvas.line(x,y,xx,yy,ink); });
        }
    }
    static KeySym bindingSymbol(XKeyEvent& event) {
        auto sym=XLookupKeysym(&event,0);
        // Prefer a Latin group for bindings without changing committed UTF-8.
        if (sym>=128 && sym<0xff00) {
            for (int group=1;group<=3;++group) {
                auto alternate=XLookupKeysym(&event,2*group);
                if (alternate>=XK_a && alternate<=XK_z) return alternate;
            }
        }
        return sym;
    }
    bool shortcut(XKeyEvent& event) {
        if (!events.command) return false;
        auto sym=bindingSymbol(event);
        if (sym>=XK_a && sym<=XK_z) sym+=XK_A-XK_a;
        if (sym==XK_Escape) sym=27;
        if (sym!=27 && !((sym>=XK_A && sym<=XK_Z) || (sym>=XK_0 && sym<=XK_9))) return false;
        auto window=event.window;
        while (window && window!=DefaultRootWindow(display_)) {
            for (const auto& entry:hosts_) if (entry.second.window==window)
                return events.command({static_cast<wchar_t>(sym),bool(event.state&ControlMask),
                                       bool(event.state&Mod1Mask),bool(event.state&ShiftMask)});
            ::Window root{},p{},*kids=nullptr;
            unsigned n=0;
            if (!XQueryTree(display_,window,&root,&p,&kids,&n)) return false;
            if (kids) XFree(kids);
            window=p;
        }
        return false;
    }
    void dispatch(XEvent& e) {
        if (e.type==MappingNotify) {
            XRefreshKeyboardMapping(&e.xmapping);
            if (e.xmapping.request==MappingKeyboard) readKeyNames();
            return;
        }
        if (XFilterEvent(&e,None)) return;
        for (auto& pair:hosts_) if (pair.second.files && pair.second.files->event(e)) return;
        if (contrast_.changed(e)) {
            for (auto& entry : hosts_) { XClearWindow(display_, entry.second.window); paint(entry.second); }
            for (auto& entry : formWindows) entry.second->event(e);
            return;
        }
        if (popup_.dispatch(e)) return;
        for (auto& entry : formWindows) if (entry.second->popupEvent(e)) return;
        if (e.type==KeyPress && XLookupKeysym(&e.xkey,0)==XK_Escape && events.cancel && events.cancel()) {
            XUngrabPointer(display_,e.xkey.time);
            return;
        }
        if (hasMenus() && e.type==KeyPress && XLookupKeysym(&e.xkey,0)==XK_F10 &&
            !(e.xkey.state & (ControlMask|ShiftMask|Mod1Mask))) {
            for (auto& entry : children_) if (entry.second.window==e.xkey.window) {
                openView(hosts_.at(entry.second.host)); return;
            }
            for (auto& entry : hosts_) if (entry.second.window==e.xkey.window) {openView(entry.second); return;}
        }
        if (e.type==KeyPress && shortcut(e.xkey)) return;
        if (e.type==FocusIn && e.xfocus.detail!=NotifyPointer && e.xfocus.detail!=NotifyInferior) {
            for (const auto& [panel,child]:children_) if (child.window==e.xfocus.window) {
                hosts_.at(child.host).focusedForm=formWindows.count(panel) ? panel : 0;
                break;
            }
        }
        for (auto& entry : formWindows) entry.second->event(e);
        for (auto& [id,child]:children_) if (child.window==e.xany.window && child.surface) {
            childEvent(child,e); return;
        }
        auto it=std::find_if(hosts_.begin(),hosts_.end(),[&](const auto& h){return h.second.window==e.xany.window;});
        if (it==hosts_.end()) return;
        const int id=it->first;
        // A reparenting WM may focus the new top-level *after* the child has
        // resumed its edit. Return keyboard input to that host's active editor.
        if (e.type==FocusIn && it->second.focusedForm) {
            ::Window current; int revert;
            XGetInputFocus(display_,&current,&revert);
            const auto& child=children_.at(it->second.focusedForm);
            XWindowAttributes attr{};
            if (current==it->second.window && child.host==id &&
                XGetWindowAttributes(display_,child.window,&attr) && attr.map_state==IsViewable)
                XSetInputFocus(display_,child.window,RevertToParent,CurrentTime);
            return;
        }
        if (hasMenus() && (e.type==ButtonPress || e.type==ButtonRelease) && e.xbutton.button==Button1) {
            const int hit=headingAt(e.xbutton.x,e.xbutton.y);
            if (e.type==ButtonPress && hit>=0) {menuPress_=id; headingPress_=hit; return;}
            if (e.type==ButtonRelease && std::exchange(menuPress_,0)==id) {
                if (hit>=0 && hit==headingPress_) openView(it->second,hit);
                return;
            }
        }
        if (e.type==ClientMessage && e.xclient.message_type==protocol_ && Atom(e.xclient.data.l[0])==close_) {
            if (events.close) events.close(id);
        } else if (e.type==ConfigureNotify) {
            placement_.rememberNormal(it->second.window,it->second.frame);
            if (events.resized) events.resized(id);
        }
        else if (e.type==Expose && !e.xexpose.count) paint(it->second);
        else if (e.type==ButtonPress && e.xbutton.button==Button1 && events.press) {
            if (events.press(id,{e.xbutton.x,e.xbutton.y}) &&
                XGrabPointer(display_,it->second.window,False,Button1MotionMask|ButtonReleaseMask,
                    GrabModeAsync,GrabModeAsync,None,None,e.xbutton.time)!=GrabSuccess && events.cancel) events.cancel();
        } else if (e.type==MotionNotify && events.motion)
            events.motion(id,{e.xmotion.x,e.xmotion.y},{double(e.xmotion.x_root),double(e.xmotion.y_root)});
        else if (e.type==ButtonRelease && e.xbutton.button==Button1 && events.release) {
            XUngrabPointer(display_,e.xbutton.time);
            events.release(id,{e.xbutton.x,e.xbutton.y},{double(e.xbutton.x_root),double(e.xbutton.y_root)});
        }
    }
public:
    explicit X11Host(Display* display) : display_(display),placement_(display),screen_(DefaultScreen(display)),
        close_(XInternAtom(display,"WM_DELETE_WINDOW",False)),protocol_(XInternAtom(display,"WM_PROTOCOLS",False)),
        gc_(XCreateGC(display,DefaultRootWindow(display),0,nullptr)),font_(XftFontOpenName(display,screen_,"sans:pixelsize=14")),
        popup_(display,gc_,font_), contrast_(display) {
        readKeyNames();
        if (const char* value=XGetDefault(display_,"Xft","dpi")) {
            double dpi=std::strtod(value,nullptr);
            if (dpi>0 && std::isfinite(dpi)) scale_=std::clamp(dpi/96.,0.5,10.);
        }
    }
    ~X11Host() override {
        popup_.close();
        if (font_) XftFontClose(display_,font_);
        XFreeGC(display_,gc_); XCloseDisplay(display_);
    }
    void syncViewMenu() override {
        if (!trackingView_ || !viewMenu) return;
        for (const auto& entry : hosts_) if (popup_.belongsTo(entry.second.window)) {
            popup_.syncChecks(viewMenu()); break;
        }
    }
    bool popup(PanelId panel,ui::MenuPoint screen, DesktopMenu items) override {
        Point at{screen.x,screen.y};
        auto& child=children_.at(panel);
        trackingView_=false;
        return popup_.open(child.window,at,placement_.workAt(at),chromePixels(24),child.palette,std::move(items));
    }
    int chromePixels(int logical) const override { return std::max(1,int(std::lround(logical*scale_))); }
    bool createHost(int id,const std::wstring& title) override {
        ::Window w=XCreateSimpleWindow(display_,DefaultRootWindow(display_),50+(id%6)*35,60+(id%6)*32,
                                        760,520,0,0,0x292c30);
        if (!w) return false;
        XSetWMProtocols(display_,w,&close_,1);
        XSelectInput(display_,w,StructureNotifyMask|ExposureMask|ButtonPressMask|ButtonReleaseMask|Button1MotionMask|KeyPressMask|FocusChangeMask);
        auto& host=hosts_.emplace(id,Host{w,{}}).first->second;
        host.files=std::make_unique<desktop::Xdnd>(display_,w,[this,id](int x,int y)->xn::detail::FileHit {
            xn::detail::FileHit hit;
            for (auto& [panel,child]:children_) if (child.host==id) {
                XWindowAttributes attr{};
                if (!XGetWindowAttributes(display_,child.window,&attr) || attr.map_state!=IsViewable) continue;
                int u=x-attr.x,v=y-attr.y;
                if (u<0 || v<0 || u>=attr.width || v>=attr.height) continue;
                if (child.surface) hit={&child.surface->onFiles,int(u/scale_),int(v/scale_)};
                else if (auto it=formWindows.find(panel);it!=formWindows.end()) hit={&it->second->onFiles,u,v};
                break;
            }
            return hit.withHost(onFiles,int(x/scale_),int(y/scale_));
        });
        setHostTitle(id,title);
        placement_.rememberNormal(w,host.frame);
        return true;
    }
    void setHostTitle(int id,const std::wstring& title) override {
        auto w=hosts_.at(id).window;
        auto label=utf8(title);
        XStoreName(display_,w,label.c_str());
        XChangeProperty(display_,w,XInternAtom(display_,"_NET_WM_NAME",False),XInternAtom(display_,"UTF8_STRING",False),
                        8,PropModeReplace,reinterpret_cast<const unsigned char*>(label.data()),label.size());
    }
    void captionsChanged() override { popup_.close(); }
    void destroyHost(int id) override {
        auto window=hosts_.at(id).window;
        popup_.closeFor(window); XDestroyWindow(display_,window); hosts_.erase(id);
    }
    void showHost(int id,bool shown) override {
        auto& host=hosts_.at(id);
        if (host.shown==shown) return;
        host.shown=shown;
        if (shown) {
            if (host.frame.hidden) placement_.position(host.window,host.frame,*host.frame.hidden,dpi(),false);
            host.frame.hidden.reset();
            XMapWindow(display_,host.window);
        } else {
            popup_.closeFor(host.window);
            host.frame.hidden=captureFrame(id);
            XUnmapWindow(display_,host.window);
        }
    }
    std::optional<WindowFrame> captureFrame(int id) const override {
        const auto& host=hosts_.at(id);
        return placement_.capture(host.window,host.frame,dpi());
    }
    bool positionHost(int id,const WindowFrame& frame) override {
        auto& host=hosts_.at(id);
        return placement_.position(host.window,host.frame,frame,dpi(),host.shown);
    }
    void positionFloat(int id,ScreenPoint screen) override {
        auto& host=hosts_.at(id);
        placement_.positionFloat(host.window,host.frame,{int(screen.x),int(screen.y)},dpi(),host.shown);
    }
    Rect bounds(int id) const override {
        XWindowAttributes a{}; XGetWindowAttributes(display_,hosts_.at(id).window,&a);
        return {0,menuHeight(),a.width,std::max(0,a.height-menuHeight())};
    }
    Point fromScreen(int id,ScreenPoint screen) const override {
        ::Window ignored;
        Point p{};
        XTranslateCoordinates(display_,DefaultRootWindow(display_),hosts_.at(id).window,int(screen.x),int(screen.y),&p.x,&p.y,&ignored);
        return p;
    }
    int hostAt(ScreenPoint screen,int floatingSource) const override {
        const Point p{int(screen.x),int(screen.y)};
        const auto root=DefaultRootWindow(display_);
        int x,y;
        ::Window top=None;
        XTranslateCoordinates(display_,root,root,p.x,p.y,&x,&y,&top);
        auto hostUnder=[&](::Window w) {
            while (w) {
                for (const auto& entry:hosts_) if (entry.second.window==w) return entry.first;
                ::Window child=None;
                if (!XTranslateCoordinates(display_,root,w,p.x,p.y,&x,&y,&child)) break;
                w=child;
            }
            return 0;
        };
        const int hit=hostUnder(top);
        if (!floatingSource || hit!=floatingSource) return hit;
        // Inspect the next viewable WM frame at this point. A foreign window occludes the workspace.
        ::Window parent{},ancestor{},*stack=nullptr;
        unsigned count=0;
        if (!XQueryTree(display_,root,&ancestor,&parent,&stack,&count)) return hit;
        bool below=false;
        int receiver=0;
        for (unsigned i=count;i>0;--i) {
            const auto frame=stack[i-1];
            if (frame==top) { below=true; continue; }
            if (!below) continue;
            XWindowAttributes a{};
            if (!XGetWindowAttributes(display_,frame,&a) || a.map_state!=IsViewable || a.c_class==InputOnly ||
                !Rect{a.x,a.y,a.width,a.height}.contains(p)) continue;
            receiver=hostUnder(frame);
            break;
        }
        if (stack) XFree(stack);
        if (receiver && bounds(receiver).contains(fromScreen(receiver,screen))) {
            XRaiseWindow(display_,hosts_.at(receiver).window);
            return receiver;
        }
        return hit;
    }
    void overlay(int id,const DockOverlay& parts,const ui::Palette& palette) override {
        auto& host=hosts_.at(id);
        for (size_t i=0;i<parts.size();++i) {
            auto& w=host.overlay[i];
            const auto r=parts[i].bounds;
            if (r.w<=0 || r.h<=0) {
                if (w) { XDestroyWindow(display_,w); w=None; }
                continue;
            }
            if (!w) {
                w=XCreateSimpleWindow(display_,host.window,r.x,r.y,r.w,r.h,0,0,0);
                XStoreName(display_,w,overlayNames[i]);
            }
            // The server repaints exposed guides directly from the backing pixmap.
            const auto pixmap=XCreatePixmap(display_,w,r.w,r.h,DefaultDepth(display_,screen_));
            {
                XCanvas canvas(display_,pixmap,gc_,font_,1);
                paintOverlayPart(canvas,parts[i],palette);
            }
            XSetWindowBackgroundPixmap(display_,w,pixmap);
            XFreePixmap(display_,pixmap);
            XMoveResizeWindow(display_,w,r.x,r.y,r.w,r.h);
            XClearWindow(display_,w);
            XMapRaised(display_,w);
        }
        XFlush(display_);
    }
    void redrawTabs(int id) override {
        auto& host=hosts_.at(id);
        XClearWindow(display_,host.window); paint(host);
    }
    void tabs(int id,const std::vector<DesktopTab>& tabs) override {
        hosts_.at(id).tabs=tabs; redrawTabs(id);
    }
    bool createChild(PanelId panel,int host,Surface* surface,ui::Palette palette) override {
        if (children_.empty()) menuPalette_=palette;
        const auto w=XCreateSimpleWindow(display_,hosts_.at(host).window,0,0,1,1,0,0,0);
        if (!w) return false;
        if (surface) XSelectInput(display_,w,ExposureMask|ButtonPressMask|ButtonReleaseMask|KeyPressMask|KeyReleaseMask|
                                   PointerMotionMask|FocusChangeMask|StructureNotifyMask);
        else XSelectInput(display_,w,KeyPressMask);
        auto& child=children_.emplace(panel,Child{w,host,surface,palette}).first->second;
        if (surface && surface->onKeyboard) child.text=std::make_unique<desktop::TextServices>(display_,w);
        return true;
    }
    void place(PanelId panel,int host,Rect r,bool show) override {
        auto& child=children_.at(panel);
        if (!show || child.host!=host) popup_.closeFor(child.window);
        if (child.host!=host) {
            if (auto form=formWindows.find(panel); form!=formWindows.end()) {
                auto& source=hosts_.at(child.host);
                ::Window current; int revert;
                XGetInputFocus(display_,&current,&revert);
                if (show && (current==child.window || (current==source.window && source.focusedForm==panel))) {
                    hosts_.at(host).focusedForm=panel;
                    form->second->rememberFocus();
                }
                if (source.focusedForm==panel) source.focusedForm=0;
            }
            XReparentWindow(display_,child.window,hosts_.at(host).window,r.x,r.y);
            child.host=host;
        }
        child.damage.reset();
        if (!show || r.w<=0 || r.h<=0) XUnmapWindow(display_,child.window);
        else {
            XMoveResizeWindow(display_,child.window,r.x,r.y,r.w,r.h); XMapWindow(display_,child.window);
            if (child.surface) queue(child,{0,0,r.w,r.h});
        }
    }
    void focusChild(PanelId panel) override {
        auto& child=children_.at(panel);
        auto& host=hosts_.at(child.host);
        XWindowAttributes attr{};
        if (!XGetWindowAttributes(display_,child.window,&attr) || attr.map_state!=IsViewable) return;
        XRaiseWindow(display_,host.window);
        auto form=formWindows.find(panel);
        host.focusedForm=form!=formWindows.end()?panel:0;
        XSetInputFocus(display_,child.window,RevertToParent,CurrentTime);
        // The X11 embed factory creates one X11Window per mounted form.
        if (form!=formWindows.end()) static_cast<desktop::X11Window&>(*form->second).restorePanelFocus();
        XFlush(display_);
    }
    bool repaintSurface(PanelId panel,std::optional<SurfaceRect> region) override {
        return requestPaint(children_.at(panel),region);
    }
    NativeViewport state(PanelId panel) const override {
        const auto w=children_.at(panel).window;
        XWindowAttributes a{};
        XGetWindowAttributes(display_,w,&a);
        return {{NativeBackend::x11,nullptr,display_,w},a.width,a.height,scale_,a.map_state==IsViewable};
    }
    void destroyChild(PanelId id) override {
        auto window=children_.at(id).window;
        children_.at(id).keys.focus(nullptr);
        popup_.closeFor(window); children_.erase(id); XDestroyWindow(display_,window);
    }
    void dispatchUntil(std::chrono::steady_clock::time_point deadline) override {
        using namespace std::chrono;
        for (unsigned handled=0;canDispatch(handled,deadline);++handled) {
            if (XPending(display_)) { XEvent e; XNextEvent(display_,&e); dispatch(e); }
            else {
                paintPending();
                if (XPending(display_)) continue;
                const auto ms=ceil<milliseconds>(deadline-steady_clock::now()).count();
                if (ms<=0) break;
                pollfd fd{ConnectionNumber(display_),POLLIN,0};
                if (poll(&fd,1,static_cast<int>(std::clamp<long long>(ms,0,INT_MAX)))<=0) break;
            }
        }
        paintPending();
    }
};
}
std::unique_ptr<DesktopHost> openDesktopHost() {
    Display* display=desktop::openX11Connection();
    if (!display) return {};
    return std::make_unique<X11Host>(display);
}
}
