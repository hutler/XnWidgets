#include "window_x11.hpp"

namespace xn::desktop {
X11Window::X11Window(Display* d, ::Window w, int width, int height, bool embedded) : display(d), handle(w), width_(width), height_(height), embedded_(embedded), contrast_(d) {
    int s = DefaultScreen(d);
    draw_ = XftDrawCreate(d, w, DefaultVisual(d, s), DefaultColormap(d, s));
    gc_ = XCreateGC(d, w, 0, nullptr);
    XSelectInput(d,w,StructureNotifyMask|ExposureMask|KeyPressMask|ButtonPressMask|ButtonReleaseMask|
                    PointerMotionMask|LeaveWindowMask|FocusChangeMask|PropertyChangeMask);
}

X11Window::~X11Window() {
    if (comboPopup_) comboPopup_->close();
    rowInput_.reset();
    tileInput_.reset();
    if (font_) XftFontClose(display, font_);
    if (draw_) XftDrawDestroy(draw_);
    if (resizeX_) XFreeCursor(display,resizeX_);
    if (resizeY_) XFreeCursor(display,resizeY_);
    XFreeGC(display, gc_);
    text_.reset();
    if (handle && !embedded_) XDestroyWindow(display, handle);
}

void X11Window::setTitle(const std::string& title) {
    XStoreName(display, handle, title.c_str());
    XChangeProperty(display, handle, XInternAtom(display, "_NET_WM_NAME", False),
        XInternAtom(display, "UTF8_STRING", False), 8, PropModeReplace,
        reinterpret_cast<const unsigned char*>(title.data()), static_cast<int>(title.size()));
}

void X11Window::topmost(bool enabled) {
    if (embedded_) return;
    Atom state = XInternAtom(display, "_NET_WM_STATE", False);
    XEvent e{};
    e.xclient.type = ClientMessage;
    e.xclient.window = handle;
    e.xclient.message_type = state;
    e.xclient.format = 32;
    e.xclient.data.l[0] = enabled ? 1 : 0;
    e.xclient.data.l[1] = XInternAtom(display, "_NET_WM_STATE_ABOVE", False);
    e.xclient.data.l[3] = 1;
    XSendEvent(display, DefaultRootWindow(display), False,
               SubstructureRedirectMask | SubstructureNotifyMask, &e);
}

void X11Window::present(const Content& content) {
    if (!embedded_ && onFiles && !files_) files_=std::make_unique<Xdnd>(display,handle,[this](int x,int y) {
        return xn::detail::FileHit{&onFiles,x,y};
    });
    if (!font_ || content.fontSize != content_.fontSize) {
        if (comboPopup_) comboPopup_->close();
        if (font_) XftFontClose(display, font_);
        std::string name = "sans:pixelsize=" + std::to_string(content.fontSize);
        font_ = XftFontOpenName(display, DefaultScreen(display), name.c_str());
        // A menu action can itself change the scale. Keep its dispatcher alive.
        if (comboPopup_) comboPopup_->setFont(font_);
    }
    cursors_.resize(content.items.size());
    for (size_t i=0;i<content.items.size();++i) if (content.items[i].editable) {
        if (!text_) text_=std::make_unique<TextServices>(display,handle);
        if (i>=content_.items.size() || content_.items[i].text!=content.items[i].text)
            cursors_[i]={};
    }
    auto oldPorts=std::move(content_.ports);
    content_ = content;
    for (size_t i=0;i<std::min(content_.ports.size(),oldPorts.size());++i) content_.ports[i].offset=oldPorts[i].offset;
    content_.measure(content_.root,[this](const std::string& text) { return textWidth(text); });
    if (!embedded_ && content_.fitInitialHeight) {
        int target=std::max(1,content_.preferredHeight(width_)+menuHeight());
        if (target!=height_) XResizeWindow(display,handle,width_,target);
    }
    if (!embedded_ && !content_.ports.empty()) {
        XSizeHints hints{};
        hints.flags=PMinSize;
        hints.min_width=content_.root.naturalWidth+2*content_.padding;
        hints.min_height=content_.root.naturalHeight-content_.root.compressHeight+2*content_.padding;
        XSetWMNormalHints(display,handle,&hints);
    }
    arrange();
    for (const auto& item : content_.items) {
        if (item.tiles && !tileInput_) tileInput_=tileCanvas.load(std::memory_order_relaxed)(*this);
        if (item.collection && !rowInput_) rowInput_=rowCanvas.load(std::memory_order_relaxed)(*this);
    }
    if (rowInput_) rowInput_->bind();
    if (tileInput_) tileInput_->bind();
    hover_ = hit(pointerX_, pointerY_);
    if (comboPopup_ && comboOwner_>=0 && (!canFocus(comboOwner_) || !content_.items[comboOwner_].combo ||
        content_.items[comboOwner_].combo->index!=openedIndex_)) comboPopup_->close();
    if (!canFocus(focus_)) focus_ = -1;
    if (!canFocus(pressed_)) pressed_ = -1;
    XSetWindowBackground(display, handle, color(content.background).pixel);
    paint();
}

void X11Window::redrawItem(int i) {
    if (i<0 || size_t(i)>=content_.items.size()) return;
    const auto& item=content_.items[i];
    auto r=item.rect().inside(clipFor(item));
    if (item.visible && r.w>0 && r.h>0) XClearArea(display,handle,r.x,r.y,r.w,r.h,True);
}

bool X11Window::menuAnchor(int index,int& x,int& y) const {
    if (index<0 || size_t(index)>=content_.items.size()) return false;
    const auto& item=content_.items[index];
    auto r=item.rect();
    if (item.port>=0) r=r.inside(content_.ports[item.port].clip);
    ::Window ignored{};
    return item.visible && r.w>0 && r.h>0 &&
        XTranslateCoordinates(display,handle,DefaultRootWindow(display),r.x,r.y+r.h,&x,&y,&ignored);
}

void X11Window::focus(int i) {
    if (!canFocus(i)) return;
    const int previous=focus_;
    if (previous!=i && text_) text_->cancelPaste();
    focus_ = i;
    if (previous!=i && editFinished) editFinished(previous);
    reveal(i);
    XWindowAttributes attr{};
    pendingFocus_ = !XGetWindowAttributes(display,handle,&attr) || attr.map_state!=IsViewable;
    if (!pendingFocus_)
        XSetInputFocus(display,handle,RevertToParent,CurrentTime);
    if (text_) text_->focus(content_.items[i].editable);
    paint();
}

void X11Window::focusTextEnd(int index) {
    cursors_.at(index).move(content_.items.at(index).text.size(),false);
    focus(index);
}

void X11Window::restorePanelFocus() {
    if (canFocus(focus_)) { focus(focus_); return; }
    for (int i=0;i<int(content_.items.size());++i) {
        const auto& item=content_.items[i];
        if (canFocus(i) && !item.stepButton && (!item.tab || item.selected)) { focus(i); return; }
    }
}

void X11Window::rememberFocus() {
    // The workspace verified that the child or its host chrome had focus.
    pendingFocus_ = canFocus(focus_);
}

void X11Window::resumeFocus() {
    if (!pendingFocus_) return;
    XWindowAttributes attr{};
    if (!XGetWindowAttributes(display,handle,&attr) || attr.map_state!=IsViewable) return;
    pendingFocus_=false; focus(focus_);
}

void X11Window::event(XEvent& e) {
    if (files_ && files_->event(e)) return;
    if (rowInput_ && rowInput_->editorEvent(e)) return;
    if (tileInput_ && tileInput_->editorEvent(e)) return;
    if (contrast_.changed(e)) { if (appearanceChanged) appearanceChanged(); paint(); return; }
    if (e.xany.window != handle) return;
    if (text_ && (e.type==SelectionNotify || e.type==SelectionRequest || e.type==PropertyNotify)) {
        std::string pasted;
        const int i=text_->selection(e,pasted);
        if (i>=0 && i==focus_ && canFocus(i)) {
            if (content_.items[i].editable) replace(std::move(pasted));
            else if (hasFocus_ && content_.items[i].collection) rowInput_->paste(i,pasted);
        }
        return;
    }
    switch (e.type) {
    case MapNotify: resumeFocus(); break;
    case Expose: if (!e.xexpose.count) { resumeFocus(); paint(); } break;
    case FocusIn: case FocusOut:
        hasFocus_ = e.type==FocusIn;
        if (!hasFocus_ && editFinished && e.xfocus.mode==NotifyNormal) editFinished(focus_);
        if (!hasFocus_ && canFocus(pressed_) && content_.items[pressed_].tiles) {
            tileInput_->cancel(pressed_);
        }
        if (!hasFocus_ && e.xfocus.mode==NotifyNormal && canFocus(pressed_) && content_.items[pressed_].collection)
            rowInput_->cancel(pressed_);
        if (!hasFocus_ && e.xfocus.mode==NotifyNormal) cancelDivider();
        if (!hasFocus_ && canFocus(pressed_) && content_.items[pressed_].slider) pressed_=-1;
        if (text_) text_->focus(hasFocus_ && canFocus(focus_) && content_.items[focus_].editable);
        paint(); break;
    case UnmapNotify: cancelDivider(); if (comboPopup_) comboPopup_->close(); break;
    case ConfigureNotify:
        if (comboPopup_) comboPopup_->close();
        width_=e.xconfigure.width; height_=e.xconfigure.height;
        arrange();
        if (rowInput_) rowInput_->reposition();
        if (tileInput_) tileInput_->reposition();
        hover_=hit(pointerX_,pointerY_); paint(); break;
    case MotionNotify: {
        pointerX_ = e.xmotion.x; pointerY_ = e.xmotion.y;
        if (dragPort_>=0) {
            const auto& p=content_.ports[dragPort_];
            auto thumb=scrollThumb(p);
            int track=std::max(1,p.bounds.h-thumb.h);
            scrollTo(dragPort_,int(double(pointerY_-dragInset_-p.bounds.y)*p.limit()/track));
            break;
        }
        if (canFocus(pressed_) && canvas(pressed_)) {
            canvas(pressed_)->move(content_.items[pressed_],e.xmotion); break;
        }
        if (canFocus(pressed_) && content_.items[pressed_].slider) {
            slideAt(pressed_,pointerX_); break;
        }
        if (canFocus(pressed_) && content_.items[pressed_].divider) {
            moveDivider(pressed_,pointerX_,pointerY_); break;
        }
        int hovered = hit(pointerX_, pointerY_);
        if (dragging_ && canFocus(focus_)) {
            cursors_[focus_].move(position(pointerX_,pointerY_),true);
            paint(); break;
        }
        bool tipChanged=false;
        if (hovered>=0) {
            auto& target=content_.items.at(hovered);
            if (target.collection) {
                auto tip=target.collection->cellTip(pointerX_-target.left,pointerY_-target.top);
                auto text=std::wstring_convert<std::codecvt_utf8<wchar_t>>{}.to_bytes(tip);
                tipChanged=target.tooltip!=text;
                target.tooltip=std::move(text);
            }
        }
        if (hovered != hover_ || tipChanged) { hover_ = hovered; updateCursor(hovered); paint(); }
        break;
    }
    case LeaveNotify: updateCursor(-1); pointerX_ = pointerY_ = hover_ = -1; paint(); break;
    case ButtonPress:
        if (e.xbutton.button==Button3) {
            int i=hit(e.xbutton.x,e.xbutton.y);
            for (int j=int(content_.items.size()); j-->0;) {
                const auto& item=content_.items[j];
                if (item.visible && item.enabled && !item.contextMenu.empty() &&
                    item.rect().inside(clipFor(item)).contains(e.xbutton.x,e.xbutton.y)) {i=j; break;}
            }
            if (i>=0 && !content_.items[i].contextMenu.empty()) {
                if (canFocus(i)) focus(i);
                openCommands(content_.items[i].contextMenu,e.xbutton.x_root,e.xbutton.y_root);
                break;
            }
            if (canFocus(i) && canvas(i)) {
                focus(i);
                const auto& item=content_.items[i];
                canvas(i)->context(item,{e.xbutton.x-item.left,e.xbutton.y-item.top,e.xbutton.x_root,e.xbutton.y_root});
            }
            break;
        }
        if (e.xbutton.button==Button4 || e.xbutton.button==Button5) {
            const int i=hit(e.xbutton.x,e.xbutton.y);
            if (auto* view=canvas(i)) {
                view->scroll(content_.items[i],e.xbutton.button==Button4 ? -1 : 1,e.xbutton.state&ShiftMask);
            } else {
                int port=portAt(e.xbutton.x,e.xbutton.y);
                int delta=(e.xbutton.button==Button4 ? -1 : 1)*content_.fontSize*3;
                while (port>=0) {
                    auto& p=content_.ports[port];
                    if (scrollTo(port,p.offset+delta)) break;
                    port=p.parent;
                }
            }
            break;
        }
        if (e.xbutton.button == Button1) {
            if (e.xbutton.y<menuHeight()) { openHeading(headingAt(e.xbutton.x)); break; }
            int port=portAt(e.xbutton.x,e.xbutton.y);
            if (port>=0 && content_.ports[port].limit()) {
                auto& p=content_.ports[port];
                auto thumb=scrollThumb(p);
                if (e.xbutton.x>=thumb.x) {
                    if (thumb.contains(e.xbutton.x,e.xbutton.y)) {
                        dragPort_=port; dragInset_=e.xbutton.y-thumb.y;
                    } else scrollTo(port,p.offset+(e.xbutton.y<thumb.y ? -p.bounds.h : p.bounds.h));
                    break;
                }
            }
            pressed_ = hit(e.xbutton.x, e.xbutton.y);
            focus(pressed_);
            if (canFocus(pressed_) && content_.items[pressed_].divider) {
                const auto& item=content_.items[pressed_];
                dividerStart_=item.divider->ratio;
                dividerInset_=item.divider->horizontal ? e.xbutton.x-item.left : e.xbutton.y-item.top;
                break;
            }
            if (canFocus(pressed_) && content_.items[pressed_].slider) {
                slideAt(pressed_,e.xbutton.x); break;
            }
            auto* view=canvas(pressed_);
            if (rowInput_ && rowInput_.get()!=view) rowInput_->resetClick();
            if (tileInput_ && tileInput_.get()!=view) tileInput_->resetClick();
            if (canFocus(pressed_) && view) { view->press(pressed_,e.xbutton); break; }
            dragging_ = pressed_>=0 && content_.items[pressed_].editable;
            if (dragging_) {
                cursors_[pressed_].move(position(e.xbutton.x,e.xbutton.y),e.xbutton.state&ShiftMask);
                paint();
            }
        }
        break;
    case ButtonRelease:
        if (e.xbutton.button == Button1) {
            if (dragPort_>=0) {dragPort_=-1; break;}
            int clicked = pressed_;
            if (tileInput_) tileInput_->ungrab();
            dragging_=false;
            pressed_ = -1;
            if (canFocus(clicked) && content_.items[clicked].divider) {
                moveDivider(clicked,e.xbutton.x,e.xbutton.y); break;
            }
            if (canFocus(clicked) && content_.items[clicked].slider) {
                slideAt(clicked,e.xbutton.x); break;
            }
            if (canFocus(clicked) && canvas(clicked)) {
                canvas(clicked)->release(content_.items[clicked],e.xbutton); break;
            }
            paint();
            if (canFocus(clicked) && content_.items[clicked].combo && hit(e.xbutton.x,e.xbutton.y)==clicked) {
                openCombo(clicked); break;
            }
            if (clicked >= 0 && hit(e.xbutton.x, e.xbutton.y) == clicked && content_.items[clicked].button && activate) activate(clicked);
        }
        break;
    case KeyPress: {
        KeySym key = XLookupKeysym(&e.xkey, 0);
        if (formMenuKey(key,e.xkey.state)) break;
        if (key==XK_Escape && cancelDivider()) break;
        if ((key==XK_Menu || (key==XK_F10 && (e.xkey.state&ShiftMask))) && canFocus(focus_)) {
            const auto& item=content_.items[focus_];
            if (!item.contextMenu.empty()) {
                int x,y;
                if (menuAnchor(focus_,x,y)) openCommands(item.contextMenu,x,y);
                break;
            }
            if (auto* view=canvas(focus_); view && view->menu(focus_,item)) break;
        }
        if (canFocus(focus_)) {
            const auto& item=content_.items[focus_];
            if (item.combo && (key==XK_space || key==XK_Return || key==XK_KP_Enter || key==XK_F4 ||
                (key==XK_Down && (e.xkey.state&Mod1Mask)))) { openCombo(focus_); break; }
            if (item.combo && !item.combo->options.empty() && (key==XK_Up || key==XK_Down || key==XK_Home || key==XK_End)) {
                const int last=int(item.combo->options.size())-1;
                const int next=key==XK_Home ? 0 : key==XK_End ? last :
                    std::clamp(item.combo->index+(key==XK_Down ? 1 : -1),0,last);
                if (choose) choose(focus_,next);
                break;
            }
            if (item.divider) {
                const auto& d=*item.divider;
                const int dir=key==(d.horizontal ? XK_Left : XK_Up) ? -1 : key==(d.horizontal ? XK_Right : XK_Down) ? 1 : 0;
                if (dir && divide) { divide(focus_,d.moved(dir*std::max(1,d.range.handle))); break; }
            }
            if (item.slider && sliderKey(focus_,*item.slider,key)) break;
            if ((key==XK_Up || key==XK_Down) && stepEditor &&
                (item.steppable || (item.navigateText && !(e.xkey.state&(ShiftMask|ControlMask|Mod1Mask|Mod4Mask))))) {
                stepEditor(focus_,key==XK_Up ? -1 : 1); break;
            }
        }
        if (key==XK_Escape && canFocus(pressed_) && content_.items[pressed_].tiles) {
            tileInput_->cancel(pressed_);
            pressed_=-1;
        } else if (key == XK_Tab || key == XK_ISO_Left_Tab) {
            int count = static_cast<int>(content_.items.size());
            bool back = e.xkey.state & ShiftMask;
            int i = focus_ < 0 && back ? 0 : focus_;
            for (int n = 0; n < count; ++n) {
                i = (i + count + (back ? -1 : 1)) % count;
                if (canFocus(i) && !content_.items[i].stepButton && (!content_.items[i].tab || content_.items[i].selected)) { focus(i); break; }
            }
        } else if (canFocus(focus_) && content_.items[focus_].tab && (key==XK_Left || key==XK_Right) && stepTab) {
            stepTab(focus_,key==XK_Left ? -1 : 1);
        } else if (canFocus(focus_) && content_.items[focus_].port>=0 && (key==XK_Page_Up || key==XK_Page_Down)) {
            int port=content_.items[focus_].port;
            auto& p=content_.ports[port];
            scrollTo(port,p.offset+(key==XK_Page_Up ? -p.bounds.h : p.bounds.h));
        } else if (canFocus(focus_) && canvas(focus_) &&
                   canvas(focus_)->key(content_.items[focus_],key,e.xkey.state&ShiftMask)) {
            break;
        } else if (canFocus(focus_) && content_.items[focus_].editable && editKey(e.xkey,key)) {
            break;
        } else if ((key == XK_space || key == XK_Return || key == XK_KP_Enter) && canFocus(focus_) && content_.items[focus_].button && activate) {
            activate(focus_);
        } else if (dialogKey && (key==XK_Escape || key==XK_Return || key==XK_KP_Enter) &&
                   dialogKey(key==XK_Escape ? ui::ButtonRole::cancel : ui::ButtonRole::accept)) {
            break;
        } else if (key < 128 && activate) {
            for (size_t i = 0; i < content_.items.size(); ++i) {
                const auto& item = content_.items[i];
                if (item.shortcut && canFocus(int(i)) && std::toupper(item.shortcut) == std::toupper(int(key)) &&
                    item.ctrl == bool(e.xkey.state & ControlMask) && item.shift == bool(e.xkey.state & ShiftMask) &&
                    item.alt == bool(e.xkey.state & Mod1Mask)) { activate(int(i)); break; }
            }
        }
        break;
    }
    }
}

std::string X11Window::menuCaption(const std::wstring& label) {
    std::wstring result;
    for (size_t i=0;i<label.size();++i) {
        if (label[i]==L'&' && i+1<label.size()) {
            if (label[i+1]!=L'&') continue;
            ++i;
        }
        result+=label[i];
    }
    return dock::detail::utf8(result);
}

int X11Window::headingLeft(int index) const {
    int x=0;
    for (int i=0;i<index;++i) x+=textWidth(menuCaption(menus_[i].title))+content_.fontSize*2;
    return x;
}

int X11Window::headingAt(int x) const {
    for (int i=0;i<int(menus_.size());++i) if (x>=0 && x<headingLeft(i+1)) return i;
    return -1;
}

void X11Window::openHeading(int i) {
    if (i<0 || i>=int(menus_.size())) return;
    int x=0,y=0; ::Window child{};
    XTranslateCoordinates(display,handle,DefaultRootWindow(display),headingLeft(i),menuHeight(),&x,&y,&child);
    openCommands(menus_[i].commands,x,y,[this,i](int direction) {
        openHeading((i+direction+int(menus_.size()))%int(menus_.size()));
    });
}

void X11Window::openCommands(const std::vector<ui::Command>& commands,int x,int y,std::function<void(int)> next) {
    dock::detail::DesktopMenu rows;
    for (const auto& cmd:commands) {
        dock::detail::DesktopMenuItem row;
        row.separator=!cmd.id;
        row.action.icon=cmd.icon;
        row.action.title=std::wstring_convert<std::codecvt_utf8<wchar_t>>{}.from_bytes(menuCaption(cmd.caption));
        if (cmd.id) row.action.invoke=[this,id=cmd.id]{if(command) command(id);};
        rows.push_back(std::move(row));
    }
    if (!comboPopup_) comboPopup_=std::make_unique<dock::detail::X11Popup>(display,gc_,font_);
    comboOwner_=-1;
    dock::detail::X11Placement placement(display);
    auto palette=content_.darkAppearance.value_or(systemDark()) ? ui::darkPalette : ui::lightPalette;
    palette.accent=content_.accent;
    comboPopup_->open(handle,{x,y},placement.workAt({x,y-1}),std::max(1,content_.fontSize*2),palette,std::move(rows),std::move(next),0);
}

bool X11Window::formMenuKey(KeySym key,unsigned state) {
    if (menus_.empty()) return false;
    if (key==XK_F10 && !(state&(ShiftMask|ControlMask|Mod1Mask))) { openHeading(0); return true; }
    if (key>=128) return false;
    for (int i=0;i<int(menus_.size());++i) {
        const auto& menu=menus_[i];
        auto pos=menu.title.find(L'&');
        if ((state&Mod1Mask) && pos!=std::wstring::npos && pos+1<menu.title.size() &&
            std::towupper(menu.title[pos+1])==std::toupper(int(key))) { openHeading(i); return true; }
        for (const auto& cmd:menu.commands) {
            const auto& s=cmd.shortcut;
            if (s.key && std::towupper(s.key)==std::toupper(int(key)) && s.ctrl==bool(state&ControlMask) &&
                s.alt==bool(state&Mod1Mask) && s.shift==bool(state&ShiftMask)) {
                if (command) command(cmd.id);
                return true;
            }
        }
    }
    return false;
}

void X11Window::openCombo(int i) {
    const auto& item=content_.items[i];
    if (!item.combo || item.combo->options.empty()) return;
    int x,y;
    if (!menuAnchor(i,x,y)) return;
    dock::detail::DesktopMenu rows;
    std::wstring_convert<std::codecvt_utf8<wchar_t>> convert;
    for (const auto& caption : item.combo->options) {
        const int index=int(rows.size());
        rows.push_back({{convert.from_bytes(caption),[this,i,index]{ if (choose) choose(i,index); }},
                        index==item.combo->index});
    }
    auto palette=ui::lightPalette;
    palette.raised=item.surface; palette.text=item.foreground;
    palette.selection=item.selection; palette.onSelection=item.onSelection;
    comboOwner_=i; openedIndex_=item.combo->index;
    if (comboPopup_) comboPopup_->close();
    comboPopup_=std::make_unique<dock::detail::X11Popup>(display,gc_,font_);
    dock::detail::X11Placement placement(display);
    comboPopup_->open(handle,{x,y},placement.workAt({x,y-1}),std::max(1,item.height),palette,
                      std::move(rows),{},openedIndex_,item.width);
}

FormRect X11Window::clipFor(const Item& item) const {
    return item.port<0 ? FormRect{0,0,width_,height_} : content_.ports[item.port].clip;
}

void X11Window::arrange() {
    const int bar=menuHeight();
    content_.arrange(width_,std::max(0,height_-bar));
    for (auto& p:content_.ports) if (p.parent<0) p.bounds.y+=bar;
    for (auto& item:content_.items) if (item.port<0) item.top+=bar;
    for (auto& p:content_.ports) if (p.visible) {
        FormRect clip{0,0,width_,height_};
        if (p.parent>=0) {
            auto& parent=content_.ports[p.parent];
            p.bounds.x+=parent.bounds.x; p.bounds.y+=parent.bounds.y-parent.offset;
            clip=parent.clip;
        }
        p.clip=p.bounds.inside(clip);
    }
    for (auto& i:content_.items) if (i.visible && i.port>=0) {
        auto& p=content_.ports[i.port]; i.left+=p.bounds.x; i.top+=p.bounds.y-p.offset;
    }
}

int X11Window::portAt(int x,int y) const {
    for (int i=int(content_.ports.size())-1;i>=0;--i)
        if (content_.ports[i].visible && content_.ports[i].clip.contains(x,y)) return i;
    return -1;
}

FormRect X11Window::scrollThumb(const ScrollPort& p) const {
    const auto r=p.bounds;
    const int w=std::min(r.w,std::max(6,content_.fontSize));
    const int h=std::min(r.h,std::max(12,int(double(r.h)*r.h/std::max(1,p.documentHeight))));
    return {r.x+r.w-w,r.y+int(double(r.h-h)*p.offset/std::max(1,p.limit())),w,h};
}

bool X11Window::scrollTo(int index,int offset) {
    auto& p=content_.ports[index];
    offset=std::clamp(offset,0,p.limit());
    if (offset==p.offset) return false;
    p.offset=offset; arrange();
    if (rowInput_) rowInput_->reposition();
    if (tileInput_) tileInput_->reposition();
    paint();
    return true;
}

void X11Window::reveal(int i) {
    for (int n=content_.items[i].port;n>=0;n=content_.ports[n].parent) {
        const auto r=content_.items[i].rect(); auto& p=content_.ports[n];
        int delta=std::min(0,r.y-p.bounds.y);
        if (!delta) delta=std::max(0,r.y+std::min(r.h,p.bounds.h)-p.bounds.y-p.bounds.h);
        if (delta) scrollTo(n,p.offset+delta);
    }
}

X11Canvas* X11Window::canvas(int i) const {
    if (i<0 || size_t(i)>=content_.items.size()) return nullptr;
    const auto& item=content_.items[i];
    return item.tiles ? tileInput_.get() : item.collection ? rowInput_.get() : nullptr;
}

void X11Window::updateCursor(int i) {
    if (canFocus(i) && content_.items[i].divider) {
        bool horizontal=content_.items[i].divider->horizontal;
        auto& cursor=horizontal ? resizeX_ : resizeY_;
        if (!cursor) cursor=XCreateFontCursor(display,horizontal ? XC_sb_h_double_arrow : XC_sb_v_double_arrow);
        XDefineCursor(display,handle,cursor);
    } else XUndefineCursor(display,handle);
}

void X11Window::moveDivider(int i,int x,int y) {
    const auto& item=content_.items[i];
    const int offset=item.divider->horizontal ? x-item.left : y-item.top;
    if (divide && offset!=dividerInset_) divide(i,item.divider->moved(offset-dividerInset_));
}

bool X11Window::cancelDivider() {
    if (!canFocus(pressed_) || !content_.items[pressed_].divider) return false;
    int i=pressed_;
    pressed_=-1;
    if (divide) divide(i,dividerStart_);
    return true;
}

bool X11Window::canFocus(int i) const {
    return i >= 0 && static_cast<size_t>(i) < content_.items.size() &&
           (content_.items[i].button || content_.items[i].combo || content_.items[i].editable || content_.items[i].collection || content_.items[i].divider || content_.items[i].slider || content_.items[i].tiles) &&
           content_.items[i].visible && content_.items[i].enabled;
}

int X11Window::hit(int x, int y) const {
    if (x < content_.padding || x >= width_ - content_.padding) return -1;
    for (size_t i = 0; i < content_.items.size(); ++i) {
        const auto& item = content_.items[i];
        if (clipFor(item).contains(x,y) && x >= item.left && x < item.left + item.width &&
            y >= item.top && y < item.top + item.height && canFocus(static_cast<int>(i)))
            return static_cast<int>(i);
    }
    return -1;
}

const XftColor& X11Window::color(std::uint32_t rgb) {
    auto [it, fresh] = colors_.try_emplace(rgb);
    if (fresh) {
        XColor c{};
        c.red = ((rgb >> 16) & 255) * 257;
        c.green = ((rgb >> 8) & 255) * 257;
        c.blue = (rgb & 255) * 257;
        XAllocColor(display, DefaultColormap(display, DefaultScreen(display)), &c);
        it->second = {c.pixel, {c.red, c.green, c.blue, 65535}};
    }
    return it->second;
}

int X11Window::textWidth(std::string_view text) const {
    XGlyphInfo ext{};
    if (font_) XftTextExtentsUtf8(display, font_, reinterpret_cast<const FcChar8*>(text.data()),
                                  static_cast<int>(text.size()), &ext);
    return ext.xOff;
}

size_t X11Window::nearest(const std::string& s,size_t start,int pixel) const {
    const auto end=lineEnd(s,start);
    // Binary search byte offsets, snapping candidate breaks onto UTF-8 boundaries.
    size_t low=start, high=end;
    while (low<high) {
        auto mid=low+(high-low)/2;
        while (mid>low && (static_cast<unsigned char>(s[mid])&0xc0)==0x80) --mid;
        auto next=nextCharacter(s,mid);
        int left=textWidth(std::string_view(s).substr(start,mid-start));
        int right=textWidth(std::string_view(s).substr(start,next-start));
        if (pixel < left+(right-left+1)/2) high=mid; else low=next;
    }
    return low;
}

size_t X11Window::position(int x,int y) const {
    const auto& item=content_.items[focus_];
    const auto& cur=cursors_[focus_];
    size_t start=cur.firstLine;
    for (int line=std::max(0,y-item.top-pad())/lineHeight(); line>0 && item.multiline; --line) {
        auto end=lineEnd(item.text,start);
        if (end==item.text.size()) break;
        start=end+1;
    }
    return nearest(item.text,start,x-item.left-pad()+cur.scrollX);
}

void X11Window::replace(std::string input) {
    auto& item=content_.items[focus_];
    auto& cur=cursors_[focus_];
    bool changed=cur.replace(item.text,std::move(input),item.multiline,item.maxLength);
    cur.firstLine=lineStart(item.text,std::min(cur.firstLine,item.text.size()));
    paint();
    if (changed && edited) {
        const auto value=item.text;
        edited(focus_,value);
    }
}

bool X11Window::editKey(XKeyEvent& e,KeySym key) {
    auto& cur=cursors_[focus_];
    const auto& item=content_.items[focus_];
    const auto& s=item.text;
    const bool ctrl=e.state&ControlMask, shift=e.state&ShiftMask;
    if (ctrl && (key==XK_c || key==XK_x)) {
        if (cur.end()!=cur.begin()) {
            text_->copy(s.substr(cur.begin(),cur.end()-cur.begin()),e.time);
            if (key==XK_x) replace({});
        }
    } else if (ctrl && key==XK_v) {
        if (auto local=text_->paste(focus_,e.time)) replace(std::move(*local));
        return true;
    } else if (ctrl && key==XK_a) { cur.anchor=0; cur.caret=s.size(); }
    else if (key==XK_Home) cur.move(ctrl ? 0 : lineStart(s,cur.caret),shift);
    else if (key==XK_End) cur.move(ctrl ? s.size() : lineEnd(s,cur.caret),shift);
    else if (key==XK_Left) cur.move(!shift && cur.begin()!=cur.end() ? cur.begin() : previousCharacter(s,cur.caret),shift);
    else if (key==XK_Right) cur.move(!shift && cur.begin()!=cur.end() ? cur.end() : nextCharacter(s,cur.caret),shift);
    else if (key==XK_Up || key==XK_Down) {
        auto start=lineStart(s,cur.caret), end=lineEnd(s,cur.caret);
        int x=textWidth(std::string_view(s).substr(start,cur.caret-start));
        if (key==XK_Up && start) cur.move(nearest(s,lineStart(s,start-1),x),shift);
        if (key==XK_Down && end<s.size()) cur.move(nearest(s,end+1,x),shift);
    } else if (key==XK_BackSpace || key==XK_Delete) {
        if (cur.begin()==cur.end()) cur.anchor=key==XK_BackSpace ? previousCharacter(s,cur.caret) : nextCharacter(s,cur.caret);
        replace({}); return true;
    } else if (key==XK_Return || key==XK_KP_Enter) {
        if (!item.multiline) return false;
        replace("\n"); return true;
    } else if (key==XK_Escape) {
        if (item.clearOnEscape && !s.empty() && !(e.state&(ControlMask|ShiftMask|Mod1Mask|Mod4Mask))) {
            cur.anchor=0; cur.caret=s.size();
            replace({});
            return true;
        }
        return false;
    } else {
        if (ctrl || (e.state&Mod1Mask)) return false;
        auto bytes=text_->lookup(e,key);
        if (!bytes.empty() && static_cast<unsigned char>(bytes.front())>=32) replace(std::move(bytes));
        return true;
    }
    paint(); return true;
}

void X11Window::paintText(size_t index,int width,ui::Color ink,ui::Color selection) {
    if (!draw_ || !font_) return;
    const auto& item=content_.items[index];
    auto& cur=cursors_[index];
    const auto& s=item.text;
    auto start=lineStart(s,cur.caret);
    const int inner=std::max(1,width-2*pad()), height=std::max(1,item.height-2*pad());
    const int rows=std::max(1,height/lineHeight());
    const int cx=textWidth(std::string_view(s).substr(start,cur.caret-start));
    cur.scrollX=std::clamp(cur.scrollX,std::max(0,cx-inner+1),cx);
    cur.firstLine=std::min(start,cur.firstLine);
    size_t earliest=start;
    for (int i=1;i<rows && earliest;++i) earliest=lineStart(s,earliest-1);
    cur.firstLine=std::max(cur.firstLine,earliest);
    const int x=item.left+pad(), top=item.top+(item.multiline ? pad() : (item.height-lineHeight())/2);
    const int clipTop=item.multiline ? top : item.top;
    const int clipHeight=item.multiline ? height : item.height;
    setClip(FormRect{x,clipTop,inner,clipHeight}.inside(clipFor(item)));
    for (size_t pos=cur.firstLine, line=0; line<static_cast<size_t>(rows); ++line) {
        const auto end=lineEnd(s,pos);
        const int y=top+int(line)*lineHeight(), left=x-cur.scrollX;
        auto pixel=[&](size_t at){return left+textWidth(std::string_view(s).substr(pos,at-pos));};
        const size_t a=std::clamp(cur.begin(),pos,end), b=std::clamp(cur.end(),pos,end);
        if (a<b || (cur.begin()<=end && cur.end()>end)) {
            const int l=pixel(a), r=pixel(b)+(cur.end()>end ? pad() : 0);
            XSetForeground(display,gc_,color(selection).pixel); XFillRectangle(display,handle,gc_,l,y,std::max(1,r-l),lineHeight());
        }
        XftDrawStringUtf8(draw_,&color(ink),font_,left,y+font_->ascent,
                          reinterpret_cast<const FcChar8*>(s.data()+pos),int(end-pos));
        if (int(index)==focus_ && hasFocus_ && cur.caret>=pos && cur.caret<=end) {
            XSetForeground(display,gc_,color(ink).pixel);
            XDrawLine(display,handle,gc_,pixel(cur.caret),y,pixel(cur.caret),y+lineHeight()-1);
        }
        if (end==s.size()) break;
        pos=end+1;
    }
    XSetClipMask(display,gc_,None);
}

void X11Window::paintIcon(const Item& item, int left, int side, std::uint32_t background,
                   const ui::SkinAtlas* atlas, int row, int width) {
    const auto* raster = item.icon->rasterFor(side);
    if (!raster) return;
    paintRaster(item,*raster,left,item.top+(item.height-side)/2,side,side,background,atlas,row,width);
}

void X11Window::paintRaster(const Item& item,const ui::IconRaster& raster,int left,int top,int w,int h,
                     ui::Color background,const ui::SkinAtlas* atlas,int row,int width) {
    SliceAxis columns{}, rows{};
    if (atlas) {
        columns = sliceAxis(width, *atlas, content_.scale);
        rows = sliceAxis(item.height, *atlas, content_.scale);
    }
    drawRaster(display,handle,gc_,raster,left,top,w,h,[&](int x,int y) {
        if (!atlas) return background;
        return atlas->pixels[(row * atlas->tile + rows.source(y + top-item.top)) *
                              atlas->tile + columns.source(x + left - item.left)];
    },[&](ui::Color rgb){ return color(rgb).pixel; });
}

int X11Window::thumbRadius(const Item& item) const {
    return std::min({(item.width-1)/2,(item.height-1)/2,std::max(2,content_.fontSize/2)});
}

void X11Window::slideAt(int index,int x) {
    const auto& item=content_.items[index];
    const int radius=thumbRadius(item), travel=item.width-1-2*radius;
    if (slide && travel>0) slide(index,item.slider->at(double(x-item.left-radius)/travel));
}

bool X11Window::sliderKey(int index,SliderState slider,KeySym key) {
    int value;
    switch (key) {
    case XK_Left: case XK_Up: value=slider.moved(-1); break;
    case XK_Right: case XK_Down: value=slider.moved(1); break;
    case XK_Page_Up: value=slider.moved(-1,true); break;
    case XK_Page_Down: value=slider.moved(1,true); break;
    case XK_Home: value=slider.minimum; break;
    case XK_End: value=slider.maximum; break;
    default: return false;
    }
    if (slide) slide(index,value);
    return true;
}

void X11Window::paintSlider(const Item& item,bool focused) {
    const int radius=thumbRadius(item), x=item.left+radius, y=item.top+item.height/2;
    const int travel=item.width-1-2*radius;
    const int filled=int(std::lround(item.slider->fraction()*travel));
    XSetForeground(display,gc_,color(item.border).pixel);
    XFillRectangle(display,handle,gc_,x,y-1,travel+1,3);
    XSetForeground(display,gc_,color(item.enabled ? item.selection : item.border).pixel);
    XFillRectangle(display,handle,gc_,x,y-1,filled+1,3);
    XFillArc(display,handle,gc_,x+filled-radius,y-radius,2*radius+1,2*radius+1,0,360*64);
    if (focused && hasFocus_) {
        XSetForeground(display,gc_,color(item.foreground).pixel);
        XDrawRectangle(display,handle,gc_,item.left,item.top,item.width-1,item.height-1);
    }
}

void X11Window::setClip(FormRect bounds) {
    XRectangle clip{short(bounds.x),short(bounds.y),static_cast<unsigned short>(bounds.w),static_cast<unsigned short>(bounds.h)};
    XSetClipRectangles(display,gc_,0,0,&clip,1,Unsorted);
    if (draw_) XftDrawSetClipRectangles(draw_,0,0,&clip,1);
}

void X11Window::paint() {
    XClearWindow(display, handle);
    if (font_ && draw_ && !menus_.empty()) {
        auto ink=content_.darkAppearance.value_or(systemDark()) ? ui::darkPalette.text : ui::lightPalette.text;
        for (int i=0;i<int(menus_.size());++i) {
            auto title=menuCaption(menus_[i].title);
            XftDrawStringUtf8(draw_,&color(ink),font_,headingLeft(i)+content_.fontSize,
                (menuHeight()+font_->ascent-font_->descent)/2,reinterpret_cast<const FcChar8*>(title.data()),int(title.size()));
        }
    }
    const auto* art = content_.artwork && !contrast_.enabled() ? content_.artwork.get() : nullptr;
    for (size_t i = 0; i < content_.items.size(); ++i) {
        const auto& item = content_.items[i];
        if (!item.visible) continue;
        const int x=item.left, w=item.width;
        if (w<1 || item.height<1) {
            if (item.tiles) item.tiles->resize(w,item.height,content_.scale);
            continue;
        }
        auto visible=item.rect().inside(clipFor(item));
        if (!visible.w || !visible.h) continue;
        setClip(visible);
        if (auto* view=canvas(int(i))) { view->paint(item,w,hasFocus_ && int(i)==focus_); continue; }
        const bool focused = static_cast<int>(i) == focus_, pressed = static_cast<int>(i) == pressed_;
        const auto background = pressed && item.button ? content_.accent : item.background;
        const int row = !item.enabled ? 3 : (item.selected || (item.editable ? focused && hasFocus_ : pressed)) ? 2 : static_cast<int>(i) == hover_ ? 1 : 0;
        if (item.progress>=0) {
            int h=std::max(1,item.height/3), y=item.top+(item.height-h)/2;
            XSetForeground(display,gc_,color(item.border).pixel);
            XFillRectangle(display,handle,gc_,x,y,w,h);
            XSetForeground(display,gc_,color(item.selection).pixel);
            XFillRectangle(display,handle,gc_,x,y,int(int64_t(w)*item.progress/100),h);
            continue;
        }
        if (item.checkbox || item.radio) {
            const int size=std::min({w,item.height,content_.fontSize});
            const int y=item.top+(item.height-size)/2;
            XSetForeground(display,gc_,color(focused && hasFocus_ ? content_.accent : item.foreground).pixel);
            if (item.radio) {
                XDrawArc(display,handle,gc_,x,y,size-1,size-1,0,360*64);
                if (item.selected && size>4) XFillArc(display,handle,gc_,x+2,y+2,size-4,size-4,0,360*64);
            } else {
                XDrawRectangle(display,handle,gc_,x,y,size-1,size-1);
                if (item.mixed && size>3) {
                    XFillRectangle(display,handle,gc_,x+size/4,y+size/2-1,size/2,2);
                } else if (item.selected) {
                    XDrawLine(display,handle,gc_,x+2,y+size/2,x+size/2,y+size-3);
                    XDrawLine(display,handle,gc_,x+size/2,y+size-3,x+size-2,y+2);
                }
            }
            if (draw_ && font_) XftDrawStringUtf8(draw_,&color(item.foreground),font_,x+size+pad(),
                item.top+(item.height+font_->ascent-font_->descent)/2,
                reinterpret_cast<const FcChar8*>(item.text.data()),int(item.text.size()));
            continue;
        }
        if (item.divider) {
            const bool horizontal=item.divider->horizontal;
            XSetForeground(display,gc_,color(focused && hasFocus_ ? content_.accent : item.border).pixel);
            XFillRectangle(display,handle,gc_,x+(horizontal ? w/2 : 0),item.top+(horizontal ? 0 : item.height/2),
                           horizontal ? 1 : w,horizontal ? item.height : 1);
            continue;
        }
        if (item.slider) { paintSlider(item,focused); continue; }
        if (item.group) {
            XSetForeground(display,gc_,color(item.border).pixel);
            XDrawRectangle(display,handle,gc_,x,item.top,w-1,item.height-1);
            if (draw_ && font_) XftDrawStringUtf8(draw_,&color(item.foreground),font_,x+pad()*2,item.top+font_->ascent+pad(),
                reinterpret_cast<const FcChar8*>(item.text.data()),int(item.text.size()));
            continue;
        }
        const auto* atlas = art && (item.button || item.editable || item.combo) ? (item.editable || item.combo ? &art->fields : item.tab ? &art->tabs : &art->buttons) : nullptr;
        const bool skinned = atlas && drawAtlas(display, handle, gc_, x, item.top, w, item.height,*atlas,row,content_.scale);
        if (!skinned) {
            XSetForeground(display, gc_, color(background).pixel);
            XFillRectangle(display, handle, gc_, x, item.top, w, item.height);
        }
        if ((item.button || item.editable || item.combo || item.swatch) && (!skinned || focused)) {
            XSetForeground(display, gc_, color(focused ? content_.accent : item.border).pixel);
            XDrawRectangle(display, handle, gc_, x, item.top, w-1, item.height-1);
        }
        if (item.combo) {
            const auto ink=skinned ? atlas->text[row] : item.foreground;
            const int arrow=std::max(2,content_.fontSize/4);
            const int cx=x+w-3*arrow,cy=item.top+item.height/2;
            XPoint points[]={{short(cx-arrow),short(cy-arrow/2)},{short(cx+arrow),short(cy-arrow/2)},
                             {short(cx),short(cy+arrow)}};
            XSetForeground(display,gc_,color(ink).pixel);
            XFillPolygon(display,handle,gc_,points,3,Convex,CoordModeOrigin);
            setClip(visible.inside({x,item.top,std::max(0,w-5*arrow),item.height}));
            if (font_ && draw_) XftDrawStringUtf8(draw_,&color(ink),font_,x+pad()*2,
                cy+(font_->ascent-font_->descent)/2,reinterpret_cast<const FcChar8*>(item.text.data()),int(item.text.size()));
            continue;
        }
        if (item.editable) { paintText(i,w,skinned ? atlas->text[row] : item.foreground,content_.accent); continue; }
        int textInset = 0;
        if (item.icon) {
            const int size = std::min({item.iconSize, w, item.height});
            const int inset = item.iconOnly ? (w - size) / 2 : std::min((w-size)/2, content_.fontSize/2);
            paintIcon(item, x+inset, size, background, skinned ? atlas : nullptr, row, w);
            textInset = inset + size + content_.fontSize/2;
        }
        if (item.iconOnly || !font_ || !draw_) continue;
        auto* str = reinterpret_cast<const FcChar8*>(item.text.data());
        int len = static_cast<int>(item.text.size());
        XGlyphInfo ext{};
        XftTextExtentsUtf8(display, font_, str, len, &ext);
        setClip(visible);
        int left = item.button ? textInset + std::max(2, (w - textInset - ext.xOff) / 2) : 0;
        XftDrawStringUtf8(draw_, &color(skinned ? atlas->text[row] : item.foreground), font_, x + left,
            item.top + (item.height + font_->ascent - font_->descent) / 2, str, len);
    }
    for (const auto& p:content_.ports) if (p.visible && p.limit() && p.clip.w && p.clip.h) {
        setClip(p.clip);
        auto thumb=scrollThumb(p);
        XSetForeground(display,gc_,color(content_.accent).pixel);
        if (thumb.w>2 && thumb.h>0) XFillRectangle(display,handle,gc_,thumb.x+1,thumb.y,thumb.w-2,thumb.h);
    }
    XSetClipMask(display,gc_,None);
    if (draw_) XftDrawSetClip(draw_,nullptr);
    if (draw_ && font_ && canFocus(hover_) && pressed_ < 0) {
        const auto& item = content_.items[hover_];
        if (item.tooltip.empty()) return;
        const int w = std::min(width_, textWidth(item.tooltip) + 10);
        const int x = std::max(0, std::min(item.collection ? pointerX_ : item.left, width_ - w));
        const int y = item.collection ? std::max(0,std::min(pointerY_+12,height_-font_->height-6)) : item.top + item.height;
        XSetForeground(display, gc_, color(item.foreground).pixel);
        XFillRectangle(display, handle, gc_, x, y, w, font_->height + 6);
        XftDrawSetClip(draw_, nullptr);
        XftDrawStringUtf8(draw_, &color(item.background), font_, x+5, y+3+font_->ascent,
                          reinterpret_cast<const FcChar8*>(item.tooltip.data()), int(item.tooltip.size()));
    }
}

std::unique_ptr<Window> embed(dock::NativeHandle parent) {
    return std::make_unique<X11Window>(static_cast<Display*>(parent.display),parent.xid,1,1,true);
}
int open(const std::string& title, int width, int height, const std::function<void(Window&)>& opened,
         Window* owner,std::optional<ui::MenuPoint> anchor) {
    std::unique_ptr<Display, decltype(&XCloseDisplay)> connection(openX11Connection(), XCloseDisplay);
    Display* d = connection.get();
    if (!d) return 1;
    const int screen = DefaultScreen(d);
    auto handle = XCreateSimpleWindow(d, RootWindow(d, screen), 0, 0, std::max(1, width),
        std::max(1, height), 0, BlackPixel(d, screen), WhitePixel(d, screen));
    X11Window window(d, handle, width,height);
    window.setTitle(title);
    Atom protocols = XInternAtom(d, "WM_PROTOCOLS", False);
    Atom deleteWindow = XInternAtom(d, "WM_DELETE_WINDOW", False);
    XSetWMProtocols(d, handle, &deleteWindow, 1);
    auto* parent=dynamic_cast<X11Window*>(owner);
    ::Window ownerTop=0;
    if (parent) {
        // Flush the command popup's keyboard and pointer ungrabs before entering another connection's loop.
        XSync(parent->display,False);
        ::Window top=parent->handle, root=DefaultRootWindow(d);
        // A form can be mounted in a nested workspace child. Use the managed client as owner.
        while (top!=root) {
            XWMHints* hints=XGetWMHints(d,top);
            if (hints) { XFree(hints); break; }
            ::Window r,p,*children=nullptr; unsigned count=0;
            if (!XQueryTree(d,top,&r,&p,&children,&count)) break;
            if (children) XFree(children);
            if (p==root || !p) break;
            top=p;
        }
        ownerTop=top;
        XSetTransientForHint(d,handle,top);
        Atom modal=XInternAtom(d,"_NET_WM_STATE_MODAL",False);
        XChangeProperty(d,handle,XInternAtom(d,"_NET_WM_STATE",False),XA_ATOM,32,PropModeReplace,
                        reinterpret_cast<unsigned char*>(&modal),1);
    }
    // Mount controls and request their measured client size before the first map.
    // ConfigureNotify then precedes any input targeting the visible window.
    if (opened) opened(window);
    if (parent && anchor && !window.closed) {
        const auto area=dock::detail::X11Placement(d).workAt({anchor->x,anchor->y});
        XSizeHints hints{};
        hints.flags=USPosition;
        hints.x=std::clamp(anchor->x,area.x,std::max(area.x,area.x+area.w-width));
        hints.y=std::clamp(anchor->y,area.y,std::max(area.y,area.y+area.h-height));
        XSetWMNormalHints(d,handle,&hints);
        const auto motif=XInternAtom(d,"_MOTIF_WM_HINTS",False);
        unsigned long compact[]={2,0,0,0,0};
        XChangeProperty(d,handle,motif,motif,32,PropModeReplace,reinterpret_cast<unsigned char*>(compact),5);
        XMoveWindow(d,handle,hints.x,hints.y);
    }
    if (!window.closed) XMapWindow(d,handle);
    while (!window.closed) {
        XEvent event;
        if (parent) TextServices::nextDialogEvent(d,event);
        else XNextEvent(d, &event);
        if (XFilterEvent(&event,None)) continue;
        if (event.type == ClientMessage && event.xclient.message_type == protocols &&
            static_cast<Atom>(event.xclient.data.l[0]) == deleteWindow) window.close();
        if (event.type == DestroyNotify && event.xdestroywindow.window == handle) { window.handle = 0; window.close(); }
        if (!window.closed && !window.popupEvent(event)) window.event(event);
    }
    if (parent) {
        // The modal loop used its own connection. Discard input queued for the disabled
        // parent, but leave paint, resize, selection and other protocol messages intact.
        struct ModalOwner { ::Window top; Atom protocols,close; } target{ownerTop,protocols,deleteWindow};
        auto ownerInput=[](Display*,XEvent* e,XPointer arg)->Bool {
            auto* p=reinterpret_cast<ModalOwner*>(arg);
            return e->type==ButtonPress || e->type==ButtonRelease || e->type==KeyPress || e->type==KeyRelease ||
                   (e->type==ClientMessage && e->xclient.window==p->top && e->xclient.message_type==p->protocols &&
                    Atom(e->xclient.data.l[0])==p->close);
        };
        XSync(parent->display,False);
        XEvent ignored;
        while (XCheckIfEvent(parent->display,&ignored,ownerInput,reinterpret_cast<XPointer>(&target))) {}
    }
    return 0;
}
}
