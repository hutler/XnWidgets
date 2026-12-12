#include "text_x11.hpp"
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <clocale>
#include <cerrno>
#include <poll.h>
#include <codecvt>
#include <cstring>
#include <locale>
#include <utility>

namespace xn::desktop {
namespace {
// A modal form has a separate connection. The UI thread still owns the clipboard
// even when the copying field belongs to a sibling panel or an outer dialog.
thread_local TextServices* clipboardOwner=nullptr;
bool continuation(char c) { return (static_cast<unsigned char>(c) & 0xc0) == 0x80; }
size_t utf16Units(const std::string& s) {
    size_t count = 0;
    for (unsigned char c : s) if (!continuation(c)) count += c >= 0xf0 ? 2 : 1;
    return count;
}
}
size_t nextCharacter(const std::string& text, size_t i) {
    if (i < text.size()) ++i;
    while (i < text.size() && continuation(text[i])) ++i;
    return i;
}
size_t previousCharacter(const std::string& text, size_t i) {
    if (i) --i;
    while (i && continuation(text[i])) --i;
    return i;
}
size_t lineStart(const std::string& text, size_t i) {
    return i ? text.rfind('\n', i-1) + 1 : 0;
}
size_t lineEnd(const std::string& text, size_t i) { return std::min(text.find('\n',i),text.size()); }

bool TextCursor::replace(std::string& value, std::string input, bool multiline, int limit) {
    // Validate bytes from clipboard owners and input methods before publishing edits.
    try {
        std::wstring_convert<std::codecvt_utf8<wchar_t>> converter;
        auto decoded = converter.from_bytes(input);
        if (converter.converted() != input.size() || decoded.find(L'\0') != decoded.npos) return false;
        for (auto c : decoded) if (c >= 0xd800 && c <= 0xdfff) return false;
    } catch (const std::range_error&) { return false; }
    std::string normalized;
    for (size_t i=0; i<input.size(); ++i) {
        char c=input[i];
        if (c=='\r' || c=='\n') {
            if (c=='\r' && i+1<input.size() && input[i+1]=='\n') ++i;
            c=multiline ? '\n' : ' ';
        }
        normalized += c;
    }
    if (!normalized.empty() && limit>0 && utf16Units(value)-utf16Units(value.substr(begin(),end()-begin()))+
        utf16Units(normalized)>static_cast<size_t>(limit)) return false;
    const auto offset=begin(), length=end()-offset;
    const bool changed=value.compare(offset,length,normalized)!=0;
    value.replace(offset,length,normalized);
    move(offset+normalized.size(),false);
    return changed;
}

TextServices::TextServices(Display* d, ::Window w) : display_(d), window_(w),
    clipboard_(XInternAtom(d,"CLIPBOARD",False)), utf8_(XInternAtom(d,"UTF8_STRING",False)),
    targets_(XInternAtom(d,"TARGETS",False)), transfer_(XInternAtom(d,"XN_FORM_PASTE",False)),
    incr_(XInternAtom(d,"INCR",False)) {
    if (std::strcmp(std::setlocale(LC_CTYPE,nullptr),"C")==0) std::setlocale(LC_CTYPE,"");
    XSetLocaleModifiers("");
    method_=XOpenIM(d,nullptr,nullptr,nullptr);
    if (!method_) return;
    XIMStyles* styles=nullptr;
    if (XGetIMValues(method_,XNQueryInputStyle,&styles,nullptr) || !styles) return;
    for (auto style : {XIMPreeditNothing|XIMStatusNothing, XIMPreeditNone|XIMStatusNone}) {
        if (std::find(styles->supported_styles,styles->supported_styles+styles->count_styles,style)==
            styles->supported_styles+styles->count_styles) continue;
        context_=XCreateIC(method_,XNInputStyle,style,XNClientWindow,w,XNFocusWindow,w,nullptr);
        if (context_) break;
    }
    XFree(styles);
    long mask=0; XWindowAttributes attr{};
    if (context_ && !XGetICValues(context_,XNFilterEvents,&mask,nullptr) && XGetWindowAttributes(d,w,&attr))
        XSelectInput(d,w,attr.your_event_mask|mask);
}
TextServices::~TextServices() {
    if (clipboardOwner==this) clipboardOwner=nullptr;
    if (context_) XDestroyIC(context_);
    if (method_) XCloseIM(method_);
}
void TextServices::focus(bool active) {
    if (!context_) return;
    if (active) XSetICFocus(context_); else XUnsetICFocus(context_);
}
std::string TextServices::lookup(XKeyEvent& event, KeySym& sym) {
    char bytes[64]; Status status{};
    if (context_) {
        int n=Xutf8LookupString(context_,&event,bytes,sizeof(bytes),&sym,&status);
        if (status==XBufferOverflow) {
            std::string result(n,'\0');
            n=Xutf8LookupString(context_,&event,result.data(),n,&sym,&status);
            if (status!=XLookupBoth && status!=XLookupChars) return {};
            result.resize(n); return result;
        }
        return status==XLookupBoth || status==XLookupChars ? std::string(bytes,n) : std::string{};
    }
    int n=XLookupString(&event,bytes,sizeof(bytes),&sym,nullptr);
    if ((sym & 0xff000000)==0x01000000) return std::wstring_convert<std::codecvt_utf8<wchar_t>>{}.to_bytes(wchar_t(sym&0xffffff));
    std::wstring latin;
    for (int i=0;i<n;++i) latin.push_back(static_cast<unsigned char>(bytes[i]));
    return std::wstring_convert<std::codecvt_utf8<wchar_t>>{}.to_bytes(latin);
}
void TextServices::copy(const std::string& value,Time time) {
    copied_=value; XSetSelectionOwner(display_,clipboard_,window_,time);
    if (XGetSelectionOwner(display_,clipboard_)==window_) clipboardOwner=this;
}
void TextServices::cancelPaste() { recipient_=-1; incremental_=false; incoming_.clear(); }
std::optional<std::string> TextServices::paste(int field,Time time) {
    if (recipient_>=0) return {};
    // Avoid queuing a reply to a dialog that might be closed before it arrives.
    if (clipboardOwner && XGetSelectionOwner(display_,clipboard_)==clipboardOwner->window_)
        return clipboardOwner->copied_;
    recipient_=field; requestTime_=time; latin1_=false;
    XConvertSelection(display_,clipboard_,utf8_,transfer_,window_,time);
    return {};
}
void TextServices::nextDialogEvent(Display* dialog,XEvent& event) {
    auto* owner=clipboardOwner;
    if (owner && owner->display_!=dialog) {
        Display* d=owner->display_;
        pollfd fds[]={{ConnectionNumber(dialog),POLLIN,0},{ConnectionNumber(d),POLLIN,0}};
        // Only serve selection requests. Leave input and other callbacks suspended.
        while (!XPending(dialog)) {
            XEvent request;
            if (XCheckTypedWindowEvent(d,owner->window_,SelectionRequest,&request)) {
                std::string unused;
                owner->selection(request,unused);
            } else if (poll(fds,2,-1)<0 && errno!=EINTR) break;
        }
    }
    XNextEvent(dialog,&event);
}
int TextServices::selection(XEvent& e,std::string& result) {
    if (e.type==SelectionRequest) {
        auto& r=e.xselectionrequest;
        if (r.owner!=window_ || r.selection!=clipboard_) return -1;
        XEvent reply{};
        reply.xselection={SelectionNotify,0,True,display_,r.requestor,r.selection,r.target,None,r.time};
        const Atom dest=r.property ? r.property : r.target;
        if (r.target==targets_) {
            Atom supported[]={targets_,utf8_,XA_STRING};
            XChangeProperty(display_,r.requestor,dest,XA_ATOM,32,PropModeReplace,
                            reinterpret_cast<unsigned char*>(supported),3);
            reply.xselection.property=dest;
        } else if (r.target==utf8_ || r.target==XA_STRING) {
            std::string latin;
            if (r.target==XA_STRING) {
                for (auto c:std::wstring_convert<std::codecvt_utf8<wchar_t>>{}.from_bytes(copied_))
                    latin+=c<=255 ? static_cast<char>(c) : '?';
            }
            const auto& value=r.target==utf8_ ? copied_ : latin;
            // Keep each request below the server's maximum request size.
            const size_t chunk=(XMaxRequestSize(display_)-32)*4;
            for (size_t pos=0;;) {
                const auto n=std::min(chunk,value.size()-pos);
                XChangeProperty(display_,r.requestor,dest,r.target,8,pos ? PropModeAppend : PropModeReplace,
                                reinterpret_cast<const unsigned char*>(value.data()+pos),int(n));
                pos+=n; if (pos==value.size()) break;
            }
            reply.xselection.property=dest;
        }
        XSendEvent(display_,r.requestor,False,0,&reply); XFlush(display_);
        return -1;
    }
    if (recipient_<0) return -1;
    if (e.type==SelectionNotify && e.xselection.requestor==window_ && e.xselection.selection==clipboard_ &&
        e.xselection.time==requestTime_) {
        if (e.xselection.property==None) {
            if (!latin1_) { latin1_=true; XConvertSelection(display_,clipboard_,XA_STRING,transfer_,window_,e.xselection.time); }
            else cancelPaste();
            return -1;
        }
        if (e.xselection.property!=transfer_) return -1;
    } else if (!(incremental_ && e.type==PropertyNotify && e.xproperty.window==window_ &&
                 e.xproperty.atom==transfer_ && e.xproperty.state==PropertyNewValue)) return -1;
    Atom type; int format; unsigned long count,after; unsigned char* data=nullptr;
    if (XGetWindowProperty(display_,window_,transfer_,0,4*1024*1024,True,AnyPropertyType,&type,&format,&count,&after,&data)!=Success) {
        cancelPaste(); return -1;
    }
    if (type==incr_) { incremental_=true; if (data) XFree(data); return -1; }
    bool valid=!after && format==8 && type==(latin1_ ? XA_STRING : utf8_) && incoming_.size()+count<=16*1024*1024;
    if (valid && count) incoming_.append(reinterpret_cast<char*>(data),count);
    if (data) XFree(data);
    if (!valid) { XDeleteProperty(display_,window_,transfer_); cancelPaste(); return -1; }
    if (incremental_ && count) return -1;
    result=std::move(incoming_);
    if (latin1_) {
        std::wstring wide;
        for (unsigned char c:result) wide+=c;
        result=std::wstring_convert<std::codecvt_utf8<wchar_t>>{}.to_bytes(wide);
    }
    auto index=recipient_; cancelPaste(); return index;
}
}
