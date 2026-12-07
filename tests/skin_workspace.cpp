#include "xn/dock.hpp"
#include "xn/extensions/skins.hpp"
#include <windows.h>
#include <commctrl.h>
#include <algorithm>
#include <iostream>

namespace {
HWND child(HWND root,const wchar_t* type) {
    struct Search { const wchar_t* type; HWND result; } s{type,nullptr};
    EnumChildWindows(root,[](HWND w,LPARAM data)->BOOL {
        auto& search=*reinterpret_cast<Search*>(data);
        wchar_t cls[64]{};
        GetClassNameW(w,cls,64);
        if (_wcsicmp(cls,search.type)) return TRUE;
        search.result=w;
        return FALSE;
    },reinterpret_cast<LPARAM>(&s));
    return s.result;
}
bool containsInk(HWND window,DWORD rgb) {
    RECT r{};
    GetClientRect(window,&r);
    HDC dc=CreateCompatibleDC(nullptr);
    BITMAPINFO info{};
    info.bmiHeader={sizeof(BITMAPINFOHEADER),r.right,-r.bottom,1,32,BI_RGB};
    void* bits=nullptr;
    auto bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
    if (!bitmap) { DeleteDC(dc); return false; }
    auto old=SelectObject(dc,bitmap);
    SendMessageW(window,WM_PRINTCLIENT,reinterpret_cast<WPARAM>(dc),PRF_CLIENT);
    GdiFlush();
    auto begin=static_cast<DWORD*>(bits);
    bool found=std::count_if(begin,begin+r.right*r.bottom,[&](DWORD c){return (c&0xffffff)==rgb;})>3;
    SelectObject(dc,old);
    DeleteObject(bitmap);
    DeleteDC(dc);
    return found;
}
}
int wmain(int argc,wchar_t** argv) {
    if (argc!=2) return 2;
    auto pack=xn::skins::load(argv[1]);
    xn::ui::Theme theme;
    theme.artwork=pack.artwork;
    xn::dock::Workspace ws(L"Skin integration",[&]{return theme;});
    xn::ui::Form form;
    form.content=xn::ui::column({xn::ui::textField(1,L"Before"),
        xn::ui::tabs(2,{{L"First",xn::ui::label(L"A")},{L"Second",xn::ui::label(L"B")}})});
    if (!ws.addPanel({1,L"Inspector",form})) return 1;
    bool passed=false;
    xn::dock::WorkspaceEvents events;
    events.onOpened=[&] {
        HWND root=nullptr;
        // Locate this process's host even when another tool has the same window class.
        EnumThreadWindows(GetCurrentThreadId(),[](HWND w,LPARAM data)->BOOL {
            wchar_t cls[64]{};
            GetClassNameW(w,cls,64);
            if (wcscmp(cls,L"XnWidgets.Workspace")) return TRUE;
            *reinterpret_cast<HWND*>(data)=w;
            return FALSE;
        },reinterpret_cast<LPARAM>(&root));
        HWND edit=child(root,L"Edit"), tabs=child(root,WC_TABCONTROLW);
        if (root && edit && tabs) {
            HIGHCONTRASTW hc{sizeof(hc)};
            SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(hc),&hc,0);
            bool hcOn=(hc.dwFlags&HCF_HIGHCONTRASTON)!=0;
            // Unique Cobalt selected-tab stripe and header rails.
            bool dockTab=containsInk(root,0x87ebe7);
            bool header=containsInk(root,0x2a4554);
            bool formTab=containsInk(tabs,0x87ebe7);
            HDC dc=GetDC(edit);
            SendMessageW(GetParent(edit),WM_CTLCOLOREDIT,reinterpret_cast<WPARAM>(dc),reinterpret_cast<LPARAM>(edit));
            COLORREF field=GetBkColor(dc);
            ReleaseDC(edit,dc);
            SendMessageW(edit,EM_SETSEL,0,-1);
            SendMessageW(edit,EM_REPLACESEL,TRUE,reinterpret_cast<LPARAM>(L"Edited"));
            bool typed=ws.form(1)->text(1)==L"Edited";
            theme.artwork.reset();
            SendMessageW(root,WM_THEMECHANGED,0,0);
            bool cleared=!containsInk(root,0x87ebe7) && !containsInk(tabs,0x87ebe7);
            passed=typed && cleared && (hcOn ? !dockTab && !header && !formTab :
                dockTab && header && formTab && (field==RGB(229,240,243) || field==RGB(244,250,250) || field==RGB(237,246,246)));
            if (!passed) std::cerr<<"dock/tab/header/field/edit/clear "<<dockTab<<formTab<<header<<' '<<field<<' '<<typed<<cleared<<std::endl;
        }
        ws.requestClose();
    };
    return ws.run({{1}},events) || !passed ? 1 : 0;
}
