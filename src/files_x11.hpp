#pragma once
#include "file_drag.hpp"
#include "uri_list.hpp"
#include <X11/Xlib.h>
#include <X11/Xatom.h>

namespace xn::desktop {
class Xdnd {
    Display* d_;
    ::Window w_,source_=0;
    Atom atom(const char* name){return XInternAtom(d_,name,False);}
    Atom enter_=atom("XdndEnter"),move_=atom("XdndPosition"),leave_=atom("XdndLeave"),
         drop_=atom("XdndDrop"),status_=atom("XdndStatus"),finished_=atom("XdndFinished"),
         selection_=atom("XdndSelection"),copy_=atom("XdndActionCopy"),uri_=atom("text/uri-list"),
         property_=atom("_XN_FILE_LIST");
    detail::FileHitTest hit_;
    detail::FileDrag drag_;
    bool offered_=false,waiting_=false;
    void reply(Atom type,bool ok) {
        XEvent e{};
        e.xclient.type=ClientMessage;e.xclient.message_type=type;e.xclient.format=32;
        e.xclient.window=source_;
        auto& data=e.xclient.data.l;
        data[0]=w_;data[1]=(ok?1:0)|(type==status_?2:0);
        data[type==status_?4:2]=ok ? copy_ : None;
        XSendEvent(d_,source_,False,NoEventMask,&e);
    }
    bool offers(const long* data) {
        if (!(data[1]&1)) return Atom(data[2])==uri_ || Atom(data[3])==uri_ || Atom(data[4])==uri_;
        Atom type;int format;unsigned long n,rest;unsigned char* raw=nullptr;
        if (XGetWindowProperty(d_,source_,atom("XdndTypeList"),0,1024,False,XA_ATOM,&type,&format,&n,&rest,&raw)!=Success)
            return false;
        bool found=false;
        if (type==XA_ATOM && format==32 && raw)
            for (unsigned long i=0;i<n;++i) found|=reinterpret_cast<Atom*>(raw)[i]==uri_;
        if (raw) XFree(raw);
        return found;
    }
public:
    Xdnd(Display* display,::Window w,detail::FileHitTest hit):d_(display),w_(w),hit_(std::move(hit)) {
        unsigned long version=5;
        XChangeProperty(d_,w_,atom("XdndAware"),XA_ATOM,32,PropModeReplace,
            reinterpret_cast<unsigned char*>(&version),1);
    }
    bool event(const XEvent& e) {
        if (e.xany.window!=w_) return false;
        if (e.type==SelectionNotify && waiting_ && e.xselection.selection==selection_) {
            waiting_=false;
            bool ok=drag_.drop([&]{
                std::string data;
                Atom type;int format;unsigned long n,rest;unsigned char* raw=nullptr;
                if (e.xselection.property==property_ && XGetWindowProperty(d_,w_,property_,0,1048576,True,uri_,
                    &type,&format,&n,&rest,&raw)==Success && type==uri_ && format==8 && !rest && raw)
                    data.assign(reinterpret_cast<char*>(raw),n);
                if (raw) XFree(raw);
                XDeleteProperty(d_,w_,property_);
                return detail::uriList(data);
            });
            reply(finished_,ok);source_=0;return true;
        }
        if (e.type!=ClientMessage || e.xclient.format!=32) return false;
        auto& data=e.xclient.data.l;
        Atom msg=e.xclient.message_type;
        if (msg==enter_) {
            drag_.leave();waiting_=false;source_=data[0];
            offered_=source_ && offers(data);return true;
        }
        if (!source_ || source_!=::Window(data[0])) return false;
        if (msg==leave_) {drag_.leave();source_=0;waiting_=false;return true;}
        if (msg==move_) {
            int x,y;::Window child;
            bool ok=offered_ && XTranslateCoordinates(d_,DefaultRootWindow(d_),w_,
                short(data[2]>>16),short(data[2]),&x,&y,&child) && drag_.move(hit_(x,y),{"text/uri-list"});
            reply(status_,ok);return true;
        }
        if (msg!=drop_) return false;
        if (waiting_) return true;
        if (!drag_.accepted()) {drag_.leave();reply(finished_,false);source_=0;}
        else {
            waiting_=true;
            XConvertSelection(d_,selection_,uri_,property_,w_,Time(data[2]));
        }
        return true;
    }
};
}
