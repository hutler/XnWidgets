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
        auto expectTitle=[&](const wchar_t* expected,const char* step) {
            wchar_t actual[512]{};
            GetWindowTextW(host,actual,512);
            if (std::wstring(actual)==expected) return;
            RECT client{};
            GetClientRect(grid,&client);
            char utf8[2048]{};
            WideCharToMultiByte(CP_UTF8,0,actual,-1,utf8,sizeof(utf8),nullptr,nullptr);
            std::fprintf(stderr,"%s: got '%s', tile viewport %ld x %ld\n",step,utf8,client.right,client.bottom);
            require(false,step);
        };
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
        expectTitle(L"Ассеты — Sandstone — Content Browser","four columns");
        width(300);
        clickSecondRow();
        SendMessageW(refresh,BM_CLICK,0,0);
        SendMessageW(grid,WM_KEYDOWN,VK_RETURN,0);
        expectTitle(L"Ассеты — Steel — Content Browser","Steel remains selected after reversing");
        SendMessageW(grid,WM_KEYDOWN,VK_HOME,0);
        SendMessageW(grid,WM_LBUTTONDBLCLK,MK_LBUTTON,MAKELPARAM(px(20),px(20)));
        expectTitle(L"Ассеты — Arch — Content Browser","double-click activates refreshed first asset");
        SendMessageW(grid,WM_LBUTTONUP,0,MAKELPARAM(px(20),px(20)));
        width(850); // Six columns keep the selected group reachable on small virtual desktops.
        auto click=[&](int x,WPARAM modifiers) {
            auto at=MAKELPARAM(px(x),px(20));
            SendMessageW(grid,WM_LBUTTONDOWN,MK_LBUTTON|modifiers,at);
            SendMessageW(grid,WM_LBUTTONUP,modifiers,at);
        };
        SendMessageW(refresh,BM_CLICK,0,0);
        SendMessageW(grid,WM_KEYDOWN,VK_HOME,0);
        click(160,0); click(430,MK_SHIFT); click(300,MK_CONTROL);
        SendMessageW(refresh,BM_CLICK,0,0);
        SendMessageW(grid,WM_MOUSEWHEEL,MAKEWPARAM(0,20*WHEEL_DELTA),0);
        auto source=MAKELPARAM(px(560),px(256)), target=MAKELPARAM(px(24),px(20));
        SendMessageW(grid,WM_LBUTTONDOWN,MK_LBUTTON,source);
        SendMessageW(grid,WM_MOUSEMOVE,MK_LBUTTON,target);
        SendMessageW(grid,WM_LBUTTONUP,0,target);
        expectTitle(L"Ассеты — Crate, Oak → Arch — Content Browser","reordered snapshot supplies both selected assets for one drop");
        SendMessageW(grid,WM_KEYDOWN,VK_HOME,0);
        SendMessageW(grid,WM_KEYDOWN,VK_RETURN,0);
        expectTitle(L"Ассеты — Crate — Content Browser","drop changed catalog order");
        auto point=[&](int x,int y){ return MAKELPARAM(px(x),px(y)); };
        SendMessageW(grid,WM_LBUTTONDOWN,MK_LBUTTON,point(136,20));
        SendMessageW(grid,WM_MOUSEMOVE,MK_LBUTTON,point(300,45));
        SendMessageW(grid,WM_LBUTTONUP,0,point(300,45));
        SendMessageW(grid,WM_LBUTTONDOWN,MK_LBUTTON,point(160,20));
        SendMessageW(grid,WM_MOUSEMOVE,MK_LBUTTON,point(24,20));
        SendMessageW(grid,WM_LBUTTONUP,0,point(24,20));
        expectTitle(L"Ассеты — Oak, Arch → Crate — Content Browser","dragging the box-selected group");
        // Crate is the third tile. A single label click selects it and the second opens its name.
        auto label=point(300,84);
        SendMessageW(grid,WM_LBUTTONDOWN,MK_LBUTTON,label);
        SendMessageW(grid,WM_LBUTTONUP,0,label);
        require(!IsWindowVisible(FindWindowExW(grid,nullptr,L"Edit",nullptr)),"single click only selects");
        require(GetClassLongPtrW(grid,GCL_STYLE)&CS_DBLCLKS,"native tile class receives double-clicks");
        SendMessageW(grid,WM_LBUTTONDBLCLK,MK_LBUTTON,label);
        SendMessageW(grid,WM_LBUTTONUP,0,label);
        expectTitle(L"Ассеты — Oak, Arch → Crate — Content Browser","label double-click does not activate");
        HWND rename=FindWindowExW(bar,nullptr,L"Button",L"Имя");
        require(rename!=nullptr,"rename command");
        HWND edit=FindWindowExW(grid,nullptr,L"Edit",nullptr);
        require(edit && IsWindowVisible(edit),"native inline editor opened");
        auto draft=[&] {
            wchar_t value[128]{};
            SendMessageW(edit,WM_GETTEXT,128,reinterpret_cast<LPARAM>(value));
            return std::wstring(value);
        };
        require(draft()==L"Crate","editor seeded by asset ID");
        for (auto c : std::wstring(L"Oak")) SendMessageW(edit,WM_CHAR,c,0);
        SendMessageW(edit,WM_KEYDOWN,VK_RETURN,0);
        require(IsWindowVisible(edit) && draft()==L"Oak" && LOWORD(SendMessageW(edit,EM_GETSEL,0,0))==3,
                "rejected name keeps text and caret");
        auto before=bounds(edit);
        width(300);
        require(bounds(edit).top>before.top && draft()==L"Oak","native editor follows reflow");
        SendMessageW(edit,WM_CHAR,L'2',0);
        SendMessageW(edit,WM_KEYDOWN,VK_RETURN,0);
        require(!IsWindowVisible(edit),"accepted rename ends editing");
        SendMessageW(grid,WM_KEYDOWN,VK_RETURN,0);
        expectTitle(L"Ассеты — Oak2 — Content Browser","accepted rename updates catalog");
        SendMessageW(rename,BM_CLICK,0,0); SendMessageW(edit,WM_CHAR,L'X',0);
        SendMessageW(edit,WM_KEYDOWN,VK_ESCAPE,0);
        SendMessageW(rename,BM_CLICK,0,0);
        require(draft()==L"Oak2","Escape discards draft");
        SendMessageW(edit,WM_CHAR,L'Y',0);
        click(160,0);
        require(!IsWindowVisible(edit),"focus loss closes editor");
        SendMessageW(host,WM_CLOSE,0,0);
    });
}
