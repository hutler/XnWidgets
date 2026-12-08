#include "win32_demo.hpp"
#include <algorithm>
using namespace win32test;
int wmain(int argc,wchar_t** argv) {
    if (argc!=2) return 2;
    return onDesktop([&](std::wstring& desktop) {
        DemoProcess demo;
        demo.start(argv[1],desktop);
        HWND host=demo.window(L"XnWidgets.Workspace");
        HWND form=FindWindowExW(host,nullptr,L"#32770",nullptr);
        HWND grid=nullptr;
        while ((grid=FindWindowExW(form,grid,L"Static",nullptr)))
            if (GetWindowLongPtrW(grid,GWL_STYLE)&WS_TABSTOP) break;
        HWND bar=FindWindowExW(form,nullptr,L"ToolbarWindow32",nullptr);
        HWND refresh=FindWindowExW(bar,nullptr,L"Button",nullptr);
        require(grid && refresh,"mounted asset tiles and refresh command");
        auto px=[&](int n){return MulDiv(n,GetDpiForWindow(grid),96);};
        auto width=[&](int target) {
            RECT g{},h=bounds(host);
            GetClientRect(grid,&g);
            require(SetWindowPos(host,nullptr,0,0,h.right-h.left+px(target)-g.right,px(850),
                                 SWP_NOZORDER|SWP_NOMOVE|SWP_NOACTIVATE),"resize host");
            for (int i=0;i<100;++i) {
                SendMessageW(host,WM_NULL,0,0);
                GetClientRect(grid,&g);
                if (std::abs(g.right-px(target))<=1) return;
                Sleep(10);
            }
            require(false,"tile viewport follows host size");
        };
        auto clickSecondRow=[&] {
            auto pos=MAKELPARAM(px(24),px(148));
            SendMessageW(grid,WM_LBUTTONDOWN,MK_LBUTTON,pos);
            SendMessageW(grid,WM_LBUTTONUP,0,pos);
        };
        width(570);
        clickSecondRow();
        SendMessageW(grid,WM_KEYDOWN,VK_RETURN,0);
        require(demo.window(L"XnWidgets.Workspace",L"Ассеты — Sandstone — Content Browser")==host,"four columns");
        width(300);
        clickSecondRow();
        SendMessageW(refresh,BM_CLICK,0,0);
        SendMessageW(grid,WM_KEYDOWN,VK_RETURN,0);
        require(demo.window(L"XnWidgets.Workspace",L"Ассеты — Steel — Content Browser")==host,
                "same hit now in two columns; Steel remains selected after reversing");
        SendMessageW(grid,WM_KEYDOWN,VK_HOME,0);
        SendMessageW(grid,WM_LBUTTONDBLCLK,MK_LBUTTON,MAKELPARAM(px(20),px(20)));
        require(demo.window(L"XnWidgets.Workspace",L"Ассеты — Arch — Content Browser")==host,
                "double-click activates actual first asset of refreshed snapshot");
        SendMessageW(grid,WM_LBUTTONUP,0,MAKELPARAM(px(20),px(20)));
        width(570);
        auto click=[&](int x,WPARAM modifiers) {
            auto at=MAKELPARAM(px(x),px(20));
            SendMessageW(grid,WM_LBUTTONDOWN,MK_LBUTTON|modifiers,at);
            SendMessageW(grid,WM_LBUTTONUP,modifiers,at);
        };
        SendMessageW(refresh,BM_CLICK,0,0);
        click(160,0); click(430,MK_SHIFT); click(300,MK_CONTROL);
        SendMessageW(refresh,BM_CLICK,0,0);
        auto source=MAKELPARAM(px(24),px(492)), target=MAKELPARAM(px(24),px(20));
        SendMessageW(grid,WM_LBUTTONDOWN,MK_LBUTTON,source);
        SendMessageW(grid,WM_MOUSEMOVE,MK_LBUTTON,target);
        SendMessageW(grid,WM_LBUTTONUP,0,target);
        require(demo.window(L"XnWidgets.Workspace",L"Ассеты — Crate, Oak → Arch — Content Browser")==host,
                "reordered snapshot supplies both selected assets for one drop");
        SendMessageW(grid,WM_KEYDOWN,VK_HOME,0);
        SendMessageW(grid,WM_KEYDOWN,VK_RETURN,0);
        require(demo.window(L"XnWidgets.Workspace",L"Ассеты — Crate — Content Browser")==host,"drop changed catalog order");
        SendMessageW(host,WM_CLOSE,0,0);
    });
}
