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
std::vector<DWORD> snapshot(HWND window) {
    RECT r{};
    GetClientRect(window,&r);
    HDC dc=CreateCompatibleDC(nullptr);
    BITMAPINFO info{};
    info.bmiHeader={sizeof(BITMAPINFOHEADER),r.right,-r.bottom,1,32,BI_RGB};
    void* bits=nullptr;
    auto bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
    if (!bitmap) { DeleteDC(dc); return {}; }
    auto old=SelectObject(dc,bitmap);
    SendMessageW(window,WM_PRINTCLIENT,reinterpret_cast<WPARAM>(dc),PRF_CLIENT);
    GdiFlush();
    auto begin=static_cast<DWORD*>(bits);
    std::vector<DWORD> pixels(begin, begin + r.right * r.bottom);
    for (auto& pixel : pixels) pixel &= 0xffffff;
    SelectObject(dc,old);
    DeleteObject(bitmap);
    DeleteDC(dc);
    return pixels;
}
bool containsInk(HWND window, DWORD rgb) {
    const auto pixels = snapshot(window);
    return std::count(pixels.begin(), pixels.end(), rgb) > 3;
}
bool checkButtonArtwork(HWND window, xn::ui::Icon& icon) {
    SendMessageW(window, WM_MOUSELEAVE, 0, 0);
    const auto bare = snapshot(window);
    if (bare.empty()) return false;
    // The top highlight is asymmetric. It must remain above the caption after stretching.
    const auto middle = bare.begin() + bare.size() / 2;
    if (std::find(bare.begin(), middle, 0x86c2d0) == middle) return false;
    icon.width = icon.height = 1;
    icon.pixels = {0};
    if (snapshot(window) != bare) return false;
    icon.pixels = {0xffff00ff};
    return containsInk(window, 0xff00ff);
}
}
int wmain(int argc,wchar_t** argv) {
    if (argc!=2) return 2;
    auto pack=xn::skins::load(argv[1]);
    xn::ui::Theme theme;
    theme.artwork=pack.artwork;
    xn::dock::Workspace ws(L"Skin integration",[&]{return theme;});
    xn::ui::Form form;
    auto icon = std::make_shared<xn::ui::Icon>();
    form.content=xn::ui::column({xn::ui::textField(1,L"Before"), xn::ui::iconButton(3,L"",icon),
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
        HWND edit=child(root,L"Edit"), tabs=child(root,WC_TABCONTROLW), button=child(root,L"Button");
        if (root && edit && tabs && button) {
            HIGHCONTRASTW hc{sizeof(hc)};
            SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(hc),&hc,0);
            bool hcOn=(hc.dwFlags&HCF_HIGHCONTRASTON)!=0;
            // Unique Cobalt selected-tab stripe and header rails.
            bool dockTab=containsInk(root,0x87ebe7);
            bool header=containsInk(root,0x2a4554);
            bool formTab=containsInk(tabs,0x87ebe7);
            bool buttonOk=hcOn || checkButtonArtwork(button,*icon);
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
            passed=typed && cleared && buttonOk && (hcOn ? !dockTab && !header && !formTab :
                dockTab && header && formTab && (field==RGB(229,240,243) || field==RGB(244,250,250) || field==RGB(237,246,246)));
            if (!passed) std::cerr<<"dock/tab/header/field/edit/clear/button "<<dockTab<<formTab<<header<<' '<<field<<' '<<typed<<cleared<<buttonOk<<std::endl;
        }
        ws.requestClose();
    };
    return ws.run({{1}},events) || !passed ? 1 : 0;
}
