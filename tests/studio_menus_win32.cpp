#include "win32_demo.hpp"
#include "../src/command_menu_win32.hpp"
#include "../examples/toolbar_icons.hpp"
#include <vector>

using namespace win32test;
template<class F> void waitFor(F done,const char* why) {
    for (int i=0;i<100;++i) { if (done()) return; Sleep(15); }
    require(false,why);
}
std::wstring caption(HWND w) { wchar_t s[256]{}; GetWindowTextW(w,s,256); return s; }
void checkIcon(HWND host) {
    using namespace xn;
    dock::detail::WinCommandMenu tracking;
    ui::MenuItems entries{ui::MenuEntry::command(1,L"Add",demo::toolIcon(demo::ToolIcon::add))};
    auto menu=CreatePopupMenu();
    require(menu && tracking.append(menu,entries,{}),"create owner-drawn menu");
    const int unit=MulDiv(20,GetDpiForWindow(host),96);
    auto screen=GetDC(host);
    auto dc=CreateCompatibleDC(screen);
    auto bitmap=CreateCompatibleBitmap(screen,unit*8,unit*2);
    auto old=SelectObject(dc,bitmap);
    DRAWITEMSTRUCT item{};
    item.CtlType=ODT_MENU;
    item.itemData=reinterpret_cast<ULONG_PTR>(&entries[0]);
    item.hDC=dc;
    item.rcItem={0,0,unit*8,unit*2};
    item.itemState=ODS_CHECKED|ODS_SELECTED;
    const int center=unit+MulDiv(16,GetDpiForWindow(host),96)/2;
    require(tracking.draw(host,item,ui::darkPalette) && GetPixel(dc,center,unit)==RGB(54,156,138),
            "checked command paints the icon beside the tick");
    item.itemState=ODS_DISABLED;
    require(tracking.draw(host,item,ui::darkPalette),"draw disabled command");
    auto muted=GetPixel(dc,center,unit);
    require(muted!=RGB(54,156,138) && muted!=ui::win32::native(ui::darkPalette.raised),
            "disabled icon remains visible with reduced opacity");
    SelectObject(dc,old);
    DeleteObject(bitmap);
    DeleteDC(dc);
    ReleaseDC(host,screen);
    DestroyMenu(menu);
}
int wmain(int argc,wchar_t** argv) {
    if (argc!=2) return 2;
    return onDesktop([&](std::wstring& desktop) {
        DemoProcess demo; demo.start(argv[1],desktop);
        HWND host=demo.window(L"XnWidgets.Workspace");
        checkIcon(host);
        auto bar=GetMenu(host);
        std::vector<std::wstring> headings;
        for (int i=0;i<GetMenuItemCount(bar);++i) {
            wchar_t name[80]{};
            MENUITEMINFOW info{sizeof(info)}; info.fMask=MIIM_STRING; info.dwTypeData=name; info.cch=80;
            require(GetMenuItemInfoW(bar,i,TRUE,&info),"native bar caption"); headings.emplace_back(name);
        }
        require(headings==std::vector<std::wstring>{L"File",L"Edit",L"Tools",L"View"},"File/Edit/Tools next to View");
        auto view=GetSubMenu(bar,3);
        auto toggle=GetMenuItemID(view,0);
        require(GetMenuState(view,0,MF_BYPOSITION)&MF_CHECKED,"Details initially visible");
        SendMessageW(host,WM_COMMAND,toggle,0);
        require(!(GetMenuState(view,0,MF_BYPOSITION)&MF_CHECKED),"View hides Details");
        SendMessageW(host,WM_COMMAND,toggle,0);
        // Activate the browser again via View -> Reset Layout.
        SendMessageW(host,WM_COMMAND,GetMenuItemID(view,2),0);
        auto form=FindWindowExW(host,nullptr,L"#32770",L"Content Browser");
        if (!form) form=FindWindowExW(host,nullptr,L"#32770",nullptr);
        HWND grid=nullptr;
        while ((grid=FindWindowExW(form,grid,L"Static",nullptr)))
            if (GetWindowLongPtrW(grid,GWL_STYLE)&WS_TABSTOP) break;
        auto button=FindWindowExW(form,nullptr,L"Button",L"Tools");
        require(grid && button && IsWindowVisible(grid),"mounted browser");
        auto edit=GetSubMenu(bar,1),tools=GetSubMenu(bar,2);
        SendMessageW(host,WM_INITMENUPOPUP,reinterpret_cast<WPARAM>(edit),0);
        require(GetMenuState(edit,0,MF_BYPOSITION)&MF_GRAYED,"Delete disabled without selection");
        // Only the two threads on this test's private desktop share key state.
        // A held right button makes USER32 wait for a mouse release instead of keys.
        const auto uiThread=GetWindowThreadProcessId(host,nullptr);
        require(AttachThreadInput(GetCurrentThreadId(),uiThread,TRUE),"share isolated input queue");
        struct InputQueue {
            DWORD thread;
            ~InputQueue() { AttachThreadInput(GetCurrentThreadId(),thread,FALSE); }
        } input{uiThread};
        BYTE state[256]{};
        require(SetKeyboardState(state),"release keys and mouse buttons on the test desktop");
        auto menuMode=[&] {
            GUITHREADINFO g{sizeof(g)};
            return GetGUIThreadInfo(uiThread,&g) && (g.flags&GUI_INMENUMODE);
        };
        // USER32 can report menu mode before a popup is ready for keyboard input.
        auto popupMenu=[&](int rows) -> HMENU {
            HWND popup=nullptr;
            while ((popup=FindWindowExW(nullptr,popup,L"#32768",nullptr))) {
                DWORD owner=0;
                GetWindowThreadProcessId(popup,&owner);
                if (owner!=demo.pid || !IsWindowVisible(popup)) continue;
                auto menu=reinterpret_cast<HMENU>(SendMessageW(popup,MN_GETHMENU,0,0));
                if (menu && GetMenuItemCount(menu)==rows) return menu;
            }
            return nullptr;
        };
        auto highlighted=[&](int rows,UINT index) {
            auto menu=popupMenu(rows);
            const auto flags=menu ? GetMenuState(menu,index,MF_BYPOSITION) : UINT(-1);
            return flags!=UINT(-1) && (flags&MF_HILITE);
        };
        auto key=[&](UINT k) {
            GUITHREADINFO g{sizeof(g)}; GetGUIThreadInfo(uiThread,&g);
            HWND target=g.hwndFocus ? g.hwndFocus : host;
            const auto code=MapVirtualKeyW(k,MAPVK_VK_TO_VSC)<<16;
            require(PostMessageW(target,WM_KEYDOWN,k,code|1) && PostMessageW(target,WM_KEYUP,k,code|0xc0000001),"post key");
        };
        auto openNewAsset=[&] {
            PostMessageW(grid,WM_RBUTTONUP,0,MAKELPARAM(12,12));
            waitFor([&]{return menuMode() && popupMenu(3);},"tile popup tracking");
            if (!highlighted(3,0)) key(VK_DOWN);
            waitFor([&]{return highlighted(3,0);},"New Asset highlighted");
            key(VK_RIGHT);
            waitFor([&]{return highlighted(2,0);},"Material highlighted in New Asset");
        };
        SendMessageW(form,WM_NEXTDLGCTL,reinterpret_cast<WPARAM>(grid),TRUE);
        PostMessageW(grid,WM_CONTEXTMENU,reinterpret_cast<WPARAM>(grid),-1);
        waitFor([&]{return menuMode() && popupMenu(3);},"mapped keyboard popup");
        key(VK_ESCAPE);
        waitFor([&]{return !menuMode() && !popupMenu(3);},"keyboard context dismissed");
        const auto initial=caption(host);
        openNewAsset(); key(VK_ESCAPE);
        waitFor([&]{return !popupMenu(2);},"Escape closes New Asset");
        if (menuMode()) key(VK_ESCAPE);
        waitFor([&]{return !menuMode() && !popupMenu(3);},"Escape closes popup");
        require(caption(host)==initial,"Escape makes no asset");
        openNewAsset(); key(VK_DOWN);
        waitFor([&]{return highlighted(2,1);},"Texture highlighted in New Asset");
        key(VK_RETURN);
        waitFor([&]{return caption(host).find(L"Texture 301")!=std::wstring::npos;},"nested keyboard command with ID > 65535");
        SendMessageW(host,WM_INITMENUPOPUP,reinterpret_cast<WPARAM>(edit),0);
        require(!(GetMenuState(edit,0,MF_BYPOSITION)&MF_GRAYED),"Delete enabled with selection");
        SendMessageW(host,WM_MENUCOMMAND,0,reinterpret_cast<LPARAM>(tools));
        SendMessageW(host,WM_INITMENUPOPUP,reinterpret_cast<WPARAM>(tools),0);
        require(GetMenuState(tools,0,MF_BYPOSITION)&MF_CHECKED,"dynamic Tools checkmark");
        auto toolbar=FindWindowExW(form,nullptr,L"ToolbarWindow32",nullptr);
        auto large=FindWindowExW(toolbar,nullptr,L"Button",L"\u2713 Large Tiles");
        require(toolbar && large,"toolbar reflects the menu toggle");
        SendMessageW(large,BM_CLICK,0,0);
        SendMessageW(host,WM_INITMENUPOPUP,reinterpret_cast<WPARAM>(tools),0);
        require(!(GetMenuState(tools,0,MF_BYPOSITION)&MF_CHECKED) && caption(large)==L"Large Tiles",
                "menu reflects the toolbar toggle");
        SendMessageW(host,WM_MENUCOMMAND,1,reinterpret_cast<LPARAM>(tools));
        auto floated=GetAncestor(button,GA_ROOT);
        require(floated && floated!=host,"browser floated");
        host=floated;
        PostMessageW(button,BM_CLICK,0,0);
        waitFor([&]{return menuMode() && popupMenu(4);},"button popup on floated browser");
        HWND popup=FindWindowW(L"#32768",nullptr);
        require(popup!=nullptr,"native popup");
        auto anchor=bounds(button),p=bounds(popup);
        require(std::abs(p.left-anchor.left)<8 && std::abs(p.top-anchor.bottom)<8,"button anchor tracks floating window");
        key(VK_ESCAPE);
        waitFor([&]{return !menuMode();},"cancel floating menu");
    });
}
