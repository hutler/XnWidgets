#include "win32_demo.hpp"
#include <commctrl.h>

namespace {
using namespace win32test;
std::wstring text(HWND window) {
    wchar_t buffer[256]{};
    SendMessageW(window,WM_GETTEXT,256,reinterpret_cast<LPARAM>(buffer));
    return buffer;
}
template<class F> void waitFor(F predicate,const char* why) {
    for (int i=0;i<120;++i) { if (predicate()) return; Sleep(15); }
    throw std::runtime_error(why);
}
HWND button(HWND parent,const wchar_t* caption) {
    struct Query { const wchar_t* prefix; HWND result; } q{caption,nullptr};
    EnumChildWindows(parent,[](HWND w,LPARAM data)->BOOL {
        auto& q=*reinterpret_cast<Query*>(data);
        wchar_t cls[64]{};
        GetClassNameW(w,cls,64);
        if (!IsWindowVisible(w) || lstrcmpiW(cls,L"Button") || text(w).find(q.prefix)!=0) return TRUE;
        q.result=w; return FALSE;
    },reinterpret_cast<LPARAM>(&q));
    return q.result;
}
}
int wmain(int argc,wchar_t** argv) {
    if (argc!=2) return 2;
    return onDesktop([&](std::wstring& desktop){
        DemoProcess demo; demo.start(argv[1],desktop);
        HWND host=demo.window(L"XnWidgets.Workspace");
        waitFor([&]{return button(host,L"Amber") && button(host,L"Glass 1");},"picker buttons");
        HWND material=button(host,L"Glass 1"), asset=button(host,L"Amber");
        RECT area{};
        GetClientRect(host,&area);
        const auto dpi=GetDpiForWindow(host);
        int x=area.right*3/4,y=area.bottom-MulDiv(74,dpi,96);
        auto captured=[&] {
            GUITHREADINFO info{sizeof(info)};
            return GetGUIThreadInfo(GetWindowThreadProcessId(host,nullptr),&info) && info.hwndCapture==host;
        };
        SendMessageW(host,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(x,y));
        require(captured(),"scrubber captures the pointer");
        SendMessageW(host,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(x-80,y-200));
        SendMessageW(host,WM_KEYDOWN,VK_ESCAPE,1);
        require(!captured(),"Escape cancels captured gesture");
        SendMessageW(host,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(x,y));
        SendMessageW(host,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(x-60,y));
        SendMessageW(host,WM_LBUTTONUP,0,MAKELPARAM(x-60,y));
        require(!captured(),"release finishes the gesture");
        SendMessageW(button(host,L"Undo"),BM_CLICK,0,0);
        auto open=[&](HWND field,const wchar_t* title) {
            require(PostMessageW(field,BM_CLICK,0,0),"open picker");
            return demo.window(L"#32770",title);
        };
        auto type=[](HWND popup,const wchar_t* value) {
            auto edit=FindWindowExW(popup,nullptr,L"Edit",nullptr);
            require(edit && SendMessageW(edit,WM_SETTEXT,0,reinterpret_cast<LPARAM>(value)),"search field");
            return edit;
        };
        auto key=[&](HWND target,int code,HWND popup) {
            require(PostMessageW(target,WM_KEYDOWN,code,1),"post key");
            waitFor([&]{return !IsWindow(popup) && IsWindowEnabled(host);},"picker closed by keyboard");
        };
        auto list=open(material,L"Choose material");
        auto query=type(list,L"gLASS 13");
        auto table=FindWindowExW(list,nullptr,WC_LISTVIEWW,nullptr);
        require(table && ListView_GetItemCount(table)==11,"English filter");
        SendMessageW(query,WM_KEYDOWN,VK_DOWN,1);
        key(query,VK_RETURN,list);
        waitFor([&]{return text(material).find(L"Glass 130 ")==0;},"Down and Enter commit the matching ID");
        list=open(material,L"Choose material");
        query=type(list,L"\u0421\u0422\u0415\u041a\u041b\u041e 2");
        require(ListView_GetItemCount(FindWindowExW(list,nullptr,WC_LISTVIEWW,nullptr))==12,"Russian filter");
        key(query,VK_ESCAPE,list);
        require(text(material).find(L"Glass 130 ")==0,"Escape cancels nonempty search");
        auto tiles=open(asset,L"Choose asset");
        query=type(tiles,L"oCEan");
        key(query,VK_RETURN,tiles);
        waitFor([&]{return text(asset).find(L"Ocean")==0;},"Enter accepts matching tile");
        tiles=open(asset,L"Choose asset");
        HWND grid=nullptr;
        while ((grid=FindWindowExW(tiles,grid,L"Static",nullptr)))
            if (GetWindowLongPtrW(grid,GWL_STYLE)&WS_TABSTOP) break;
        require(grid!=nullptr,"tile grid");
        int pixel=MulDiv(30,GetDpiForWindow(grid),96);
        SendMessageW(grid,WM_LBUTTONDBLCLK,MK_LBUTTON,MAKELPARAM(pixel,pixel));
        waitFor([&]{return text(asset).find(L"Amber")==0;},"double click accepts the first tile");
        tiles=open(asset,L"Choose asset");
        auto clear=button(tiles,L"Clear");
        require(clear!=nullptr,"clear action");
        SendMessageW(clear,BM_CLICK,0,0);
        waitFor([&]{return text(asset).find(L"None")==0;},"clear asset value");
        SendMessageW(host,WM_CLOSE,0,0);
        require(WaitForSingleObject(demo.process,4000)==WAIT_OBJECT_0,"normal close");
    });
}
