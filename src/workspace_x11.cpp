#include "workspace_desktop_host.hpp"
#include "skin_x11.hpp"
#include "contrast_x11.hpp"
#include "workspace_layout_x11.hpp"
#include "x11_connection.hpp"
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xft/Xft.h>
#include <X11/keysym.h>
#include <poll.h>
#include <algorithm>
#include <codecvt>
#include <locale>
#include <utility>
#include <map>
#include <climits>
#include <cstdlib>

namespace xn::dock::detail {
namespace {
std::string utf8(const std::wstring& text) { return std::wstring_convert<std::codecvt_utf8<wchar_t>>{}.to_bytes(text); }
class XCanvas final : public Canvas {
    Display* d_; Drawable target_; GC gc_; XftDraw* draw_; XftFont* font_; double scale_;
    std::map<ui::Color,XftColor> colors_;
    int px(int value) const { return int(std::lround(value*scale_)); }
    XftColor& color(ui::Color value) {
        auto [it,added]=colors_.try_emplace(value);
        if (added) {
            XRenderColor c{static_cast<unsigned short>((value>>16&255)*257),
                           static_cast<unsigned short>((value>>8&255)*257),static_cast<unsigned short>((value&255)*257),65535};
            XftColorAllocValue(d_,DefaultVisual(d_,DefaultScreen(d_)),DefaultColormap(d_,DefaultScreen(d_)),&c,&it->second);
        }
        return it->second;
    }
public:
    XCanvas(Display* d,Drawable target,GC gc,XftFont* font,double scale) :
        d_(d),target_(target),gc_(gc),draw_(XftDrawCreate(d,target,DefaultVisual(d,DefaultScreen(d)),DefaultColormap(d,DefaultScreen(d)))),
        font_(font),scale_(scale) {}
    ~XCanvas() {
        if (draw_) XftDrawDestroy(draw_);
        for (auto& entry:colors_) XftColorFree(d_,DefaultVisual(d_,DefaultScreen(d_)),DefaultColormap(d_,DefaultScreen(d_)),&entry.second);
    }
    void fill(int x,int y,int w,int h,ui::Color c) override {
        if (w<=0 || h<=0) return;
        XSetForeground(d_,gc_,color(c).pixel);
        XFillRectangle(d_,target_,gc_,px(x),px(y),px(x+w)-px(x),px(y+h)-px(y));
    }
    void text(int x,int y,int w,int h,std::wstring_view value,ui::Color c) override {
        if (!draw_ || !font_ || w<=0 || h<=0) return;
        auto label=utf8(std::wstring(value));
        XRectangle clip{short(px(x)),short(px(y)),static_cast<unsigned short>(px(w)),static_cast<unsigned short>(px(h))};
        XftDrawSetClipRectangles(draw_,0,0,&clip,1);
        XftDrawStringUtf8(draw_,&color(c),font_,px(x),px(y)+(px(h)-font_->height)/2+font_->ascent,
                          reinterpret_cast<const FcChar8*>(label.data()),label.size());
    }
    void line(int x,int y,int endX,int endY,ui::Color c) override {
        XSetForeground(d_,gc_,color(c).pixel); XDrawLine(d_,target_,gc_,px(x),px(y),px(endX),px(endY));
    }
};
int textWidth(Display* display, XftFont* font, const std::wstring& text) {
    if (!font) return 0;
    const auto bytes = utf8(text);
    XGlyphInfo extent{};
    XftTextExtentsUtf8(display,font,reinterpret_cast<const FcChar8*>(bytes.data()),bytes.size(),&extent);
    return extent.xOff;
}

// A transient X11 menu shares the workspace event loop, including native viewport ticks.
class X11Popup {
    Display* display_;
    GC gc_;
    XftFont* font_;
    ::Window window_ = 0, owner_ = 0;
    MenuCursor cursor_;
    Point anchor_{};
    Rect work_{};
    std::function<void(int)> switchHeading_;
    ui::Palette palette_ = ui::darkPalette;
    int width_ = 0, row_ = 0, visible_ = 0, first_ = 0, pressed_ = -1;
    int hit(int x, int y) const {
        if (x < 0 || x >= width_ || y < 0 || y >= visible_ * row_) return -1;
        const int i = first_ + y / row_;
        return cursor_.rows[i].selectable() ? i : -1;
    }
    void paint() {
        XCanvas canvas(display_,window_,gc_,font_,1);
        for (int n=0; n<visible_; ++n) {
            const int i=first_+n, y=n*row_;
            const auto& item=cursor_.rows[i];
            canvas.fill(0,y,width_,row_,i==cursor_.selected ? palette_.selection : palette_.raised);
            if (item.separator) { canvas.fill(6,y+row_/2,width_-12,1,palette_.border); continue; }
            const auto ink=i==cursor_.selected ? palette_.onSelection : palette_.text;
            if (!item.children.empty()) canvas.text(width_-row_,y,row_,row_,L"›",ink);
            if (item.checked) canvas.text(5,y,row_-5,row_,L"✓",ink);
            canvas.text(row_,y,width_-row_-5,row_,item.action.title,item.selectable() ? ink : palette_.muted);
        }
    }
    Rect pageBounds() {
        visible_ = std::min(int(cursor_.rows.size()),work_.h/row_);
        width_ = row_;
        for (const auto& item : cursor_.rows)
            width_ = std::max(width_, textWidth(display_,font_,item.action.title)+2*row_+12);
        width_ = std::min(width_,work_.w);
        const int height = visible_*row_;
        const int x=std::clamp(anchor_.x,work_.x,work_.x+work_.w-width_);
        const int y=std::clamp(anchor_.y,work_.y,work_.y+work_.h-height);
        return {x,y,width_,height};
    }
    void resizePage() {
        const auto r=pageBounds();
        first_=std::max(0,cursor_.selected-visible_+1); pressed_=-1;
        XMoveResizeWindow(display_,window_,r.x,r.y,r.w,r.h);
        paint();
    }
    void choose(int i) {
        cursor_.selected=i;
        if (cursor_.enter()) { resizePage(); return; }
        auto action = i >= 0 ? std::move(cursor_.rows[i].action.invoke) : std::function<void()>{};
        close();
        if (action) action();
    }
public:
    X11Popup(Display* display, GC gc, XftFont* font) : display_(display), gc_(gc), font_(font) {}
    void close() {
        if (!window_) return;
        XUngrabPointer(display_,CurrentTime);
        XUngrabKeyboard(display_,CurrentTime);
        XDestroyWindow(display_,window_);
        window_=owner_=0;
        cursor_.reset(); switchHeading_={};
    }
    void closeFor(::Window owner) { if (owner_==owner) close(); }
    bool belongsTo(::Window owner) const { return owner_==owner; }
    void syncChecks(const DesktopMenu& items) {
        if (cursor_.rows.size()!=items.size()) return;
        for (size_t i=0;i<items.size();++i) cursor_.rows[i].checked=items[i].checked;
        paint();
    }
    bool open(::Window owner, Point anchor, Rect work, int row, const ui::Palette& palette, DesktopMenu items, std::function<void(int)> switchHeading={}) {
        close();
        if (items.empty() || work.w < 1 || work.h < 1) return false;
        row_ = std::clamp(row,1,work.h);
        cursor_.reset(std::move(items));
        anchor_=anchor; work_=work; switchHeading_=std::move(switchHeading);
        const auto bounds=pageBounds();
        const int x=bounds.x,y=bounds.y,height=bounds.h;
        XSetWindowAttributes attributes{};
        attributes.override_redirect=True;
        attributes.event_mask=ExposureMask|PointerMotionMask|ButtonPressMask|ButtonReleaseMask|KeyPressMask;
        window_=XCreateWindow(display_,DefaultRootWindow(display_),x,y,width_,height,0,CopyFromParent,
                              InputOutput,CopyFromParent,CWOverrideRedirect|CWEventMask,&attributes);
        XSetTransientForHint(display_,window_,owner);
        Atom type=XInternAtom(display_,"_NET_WM_WINDOW_TYPE_POPUP_MENU",False);
        XChangeProperty(display_,window_,XInternAtom(display_,"_NET_WM_WINDOW_TYPE",False),XA_ATOM,32,
                        PropModeReplace,reinterpret_cast<const unsigned char*>(&type),1);
        XMapRaised(display_,window_);
        if (XGrabPointer(display_,window_,False,PointerMotionMask|ButtonPressMask|ButtonReleaseMask,
                         GrabModeAsync,GrabModeAsync,None,None,CurrentTime)!=GrabSuccess) {
            XDestroyWindow(display_,window_); window_=0; return false;
        }
        if (XGrabKeyboard(display_,window_,False,GrabModeAsync,GrabModeAsync,CurrentTime)!=GrabSuccess) {
            XUngrabPointer(display_,CurrentTime); XDestroyWindow(display_,window_); window_=0; return false;
        }
        owner_=owner; palette_=palette; first_=0; cursor_.selected=pressed_=-1;
        paint(); return true;
    }
    bool dispatch(XEvent& e) {
        if (!window_ || e.xany.window!=window_) return false;
        if (e.type==Expose && !e.xexpose.count) paint();
        if (e.type==MotionNotify) {
            const int i=hit(e.xmotion.x,e.xmotion.y);
            if (cursor_.selected!=i) {cursor_.selected=i; paint();}
        }
        if (e.type==ButtonPress) {
            const auto& b=e.xbutton;
            if (b.button==Button4 || b.button==Button5) {
                first_=std::clamp(first_+(b.button==Button4?-1:1),0,int(cursor_.rows.size())-visible_);
                cursor_.selected=hit(b.x,b.y); paint();
            } else if (b.x<0 || b.x>=width_ || b.y<0 || b.y>=row_*visible_ || b.button!=Button1) close();
            else {cursor_.selected=pressed_=hit(b.x,b.y); paint();}
        } else if (e.type==ButtonRelease && e.xbutton.button==Button1) {
            const int i=hit(e.xbutton.x,e.xbutton.y);
            if (i>=0 && i==pressed_) choose(i);
            else pressed_=-1;
        } else if (e.type==KeyPress) {
            const auto key=XLookupKeysym(&e.xkey,0);
            if (key==XK_Escape) close();
            else if ((key==XK_Return || key==XK_KP_Enter || key==XK_space) && cursor_.selected>=0) choose(cursor_.selected);
            else if (key==XK_Right || key==XK_Left) {
                bool changed=key==XK_Right ? cursor_.enter() : cursor_.back();
                if (changed) resizePage();
                else if (switchHeading_ && cursor_.atRoot()) { auto next=switchHeading_; next(key==XK_Right ? 1 : -1); }
            } else if (key==XK_Down || key==XK_Up) {
                cursor_.step(key==XK_Down ? 1 : -1);
                if (cursor_.selected>=0) first_=std::clamp(first_,cursor_.selected-visible_+1,cursor_.selected);
                paint();
            }
        }
        return true;
    }
};

class X11Host final : public DesktopHost {
    struct Host {
        ::Window window;
        std::vector<DesktopTab> tabs;
        bool shown=false;
        X11FrameState frame;
        PanelId focusedForm=0;
        std::array<::Window,9> overlay{};
    };
    struct Child {
        ::Window window; int host; Surface* surface; ui::Palette palette; Time down=0; int downX=0,downY=0;
        MouseButton lastButton=MouseButton::none;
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
                fn(); paintChild(child);
            };
            menu.push_back({std::move(action)});
        }
        auto at=screenPoint(child.window,x,y);
        popup_.open(child.window,at,placement_.workAt(at),std::max(22,int(std::lround(24*scale_))),child.palette,std::move(menu));
    }
    void paintChild(Child& child) {
        XWindowAttributes a{};
        if (!child.surface || !XGetWindowAttributes(display_,child.window,&a) || a.map_state!=IsViewable) return;
        auto buffer=XCreatePixmap(display_,child.window,a.width,a.height,a.depth);
        XCanvas canvas(display_,buffer,gc_,font_,scale_);
        canvas.fill(0,0,int(std::ceil(a.width/scale_)),int(std::ceil(a.height/scale_)),child.palette.surface);
        child.surface->paint(canvas,int(a.width/scale_),int(a.height/scale_),child.palette);
        XCopyArea(display_,buffer,child.window,gc_,0,0,a.width,a.height,0,0); XFreePixmap(display_,buffer);
    }
    void childEvent(Child& child,XEvent& e) {
        if (e.type==Expose) {if (!e.xexpose.count) paintChild(child); return;}
        SurfaceInput input{InputKind::cancel};
        XWindowAttributes a{}; XGetWindowAttributes(display_,child.window,&a);
        input.width=int(a.width/scale_); input.height=int(a.height/scale_);
        unsigned flags=0;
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
                    XSetInputFocus(display_,child.window,RevertToParent,b.time);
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
        } else if (e.type==KeyPress) {
            flags=e.xkey.state; input.kind=InputKind::key;
            auto sym=XLookupKeysym(&e.xkey,0);
            if (sym>=XK_a && sym<=XK_z) input.key=static_cast<Key>('A'+sym-XK_a);
            else switch(sym) {
                case XK_Escape: input.key=Key::escape; break; case XK_Delete: input.key=Key::erase; break;
                case XK_Left: input.key=Key::left; break; case XK_Right: input.key=Key::right; break;
                case XK_Up: input.key=Key::up; break; case XK_Down: input.key=Key::down; break;
                case XK_Home: input.key=Key::home; break; case XK_End: input.key=Key::end; break;
                case XK_Return: input.key=Key::enter; break; case XK_Insert: input.key=Key::insert; break;
                case XK_BackSpace: input.key=Key::backspace; break; case XK_space: input.key=Key::space; break;
                case XK_Tab: input.key=Key::tab; break;
            }
        } else if (e.type!=FocusOut && e.type!=UnmapNotify) return;
        input.ctrl=flags&ControlMask; input.shift=flags&ShiftMask;
        auto* surface=child.surface;
        bool handled=surface->onInput && surface->onInput(input);
        if (!handled && input.kind==InputKind::down && input.button==MouseButton::primary && surface->onPress) {
            surface->onPress(input.x,input.y,input.width,input.height); handled=true;
        }
        if (handled) paintChild(child);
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
            canvas.text(r.x+inset,r.y,end-r.x-inset,r.h,tab.title,ink);
            drawCloseMark(tab.close,pressedClose==tab.panel,
                [&](int x,int y,int xx,int yy){ canvas.line(x,y,xx,yy,ink); });
        }
    }
    bool shortcut(XKeyEvent& event) {
        if (!events.command) return false;
        auto sym=XLookupKeysym(&event,0);
        if (sym>=XK_a && sym<=XK_z) sym+=XK_A-XK_a;
        if (!((sym>=XK_A && sym<=XK_Z) || (sym>=XK_0 && sym<=XK_9))) return false;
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
        if (XFilterEvent(&e,None)) return;
        if (contrast_.changed(e)) {
            for (auto& entry : hosts_) { XClearWindow(display_, entry.second.window); paint(entry.second); }
            for (auto& entry : formWindows) entry.second->event(e);
            return;
        }
        if (popup_.dispatch(e)) return;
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
        if (surface) XSelectInput(display_,w,ExposureMask|ButtonPressMask|ButtonReleaseMask|KeyPressMask|
                                   PointerMotionMask|FocusChangeMask|StructureNotifyMask);
        else XSelectInput(display_,w,KeyPressMask);
        children_.emplace(panel,Child{w,host,surface,palette}); return true;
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
        if (!show || r.w<=0 || r.h<=0) XUnmapWindow(display_,child.window);
        else {
            XMoveResizeWindow(display_,child.window,r.x,r.y,r.w,r.h); XMapWindow(display_,child.window);
            if (child.surface) paintChild(child);
        }
    }
    NativeViewport state(PanelId panel) const override {
        const auto w=children_.at(panel).window;
        XWindowAttributes a{};
        XGetWindowAttributes(display_,w,&a);
        return {{NativeBackend::x11,nullptr,display_,w},a.width,a.height,scale_,a.map_state==IsViewable};
    }
    void destroyChild(PanelId id) override {
        auto window=children_.at(id).window;
        popup_.closeFor(window); XDestroyWindow(display_,window); children_.erase(id);
    }
    void dispatchUntil(std::chrono::steady_clock::time_point deadline) override {
        using namespace std::chrono;
        while (steady_clock::now()<deadline) {
            if (XPending(display_)) { XEvent e; XNextEvent(display_,&e); dispatch(e); }
            else {
                const auto ms=ceil<milliseconds>(deadline-steady_clock::now()).count();
                pollfd fd{ConnectionNumber(display_),POLLIN,0};
                if (poll(&fd,1,static_cast<int>(std::clamp<long long>(ms,0,INT_MAX)))<=0) break;
            }
        }
    }
};
}
std::unique_ptr<DesktopHost> openDesktopHost() {
    Display* display=desktop::openX11Connection();
    if (!display) return {};
    return std::make_unique<X11Host>(display);
}
}
