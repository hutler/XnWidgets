#include "win32_demo.hpp"

namespace {
using namespace win32test;
template<class Find>
HWND waitFor(Find find,const char* why) {
    for (int i=0;i<200;++i) {
        if (auto window=find(); window && IsWindowVisible(window)) return window;
        Sleep(20);
    }
    throw std::runtime_error(why);
}
void checkCounter() {
    auto counter=waitFor([]{return FindWindowW(L"#32770",L"XnWidgets counter");},"standalone counter");
    auto button=FindWindowExW(counter,nullptr,L"Button",L"Add one");
    SendMessageW(button,BM_CLICK,0,0);
    const bool incremented=FindWindowExW(counter,nullptr,L"Static",L"Count: 1")!=nullptr;
    SendMessageW(counter,WM_CLOSE,0,0);
    require(incremented,"counter reacts to clicks");
}
}
int wmain(int argc,wchar_t** argv) {
    if (argc!=2) return 2;
    return onDesktop([&](std::wstring& desktop) {
        DemoProcess demo;demo.start(argv[1],desktop);
        auto host=demo.window(L"XnWidgets.Workspace");
        auto catalog=waitFor([&]{return FindWindowExW(host,nullptr,L"#32770",L"Каталог");},"catalog");
        auto search=FindWindowExW(catalog,nullptr,L"Edit",nullptr);
        auto open=FindWindowExW(catalog,nullptr,L"Button",L"Открыть демо");
        require(search && open,"search and launch controls");
        SendMessageW(search,WM_SETTEXT,0,reinterpret_cast<LPARAM>(L"no-match-9000"));
        require(!IsWindowEnabled(open),"empty search disables launch");
        SendMessageW(search,WM_SETTEXT,0,reinterpret_cast<LPARAM>(L"сЧёТчИк"));
        auto preview=waitFor([&]{return FindWindowExW(host,nullptr,L"#32770",L"Счётчик");},"live preview");
        SendMessageW(FindWindowExW(preview,nullptr,L"Button",L"+1"),BM_CLICK,0,0);
        require(FindWindowExW(preview,nullptr,L"Static",L"Счётчик  ·  1")!=nullptr,"embedded counter");
        SendMessageW(open,BM_CLICK,0,0);
        checkCounter();
        SendMessageW(search,WM_SETTEXT,0,reinterpret_cast<LPARAM>(L"XnBasic"));
        auto grid=FindWindowExW(catalog,nullptr,L"Static",L"");
        require(grid && bounds(grid).bottom-bounds(grid).top>60,"tile view");
        const int px=MulDiv(24,GetDpiForWindow(grid),96);
        SendMessageW(grid,WM_LBUTTONDBLCLK,MK_LBUTTON,MAKELPARAM(px,px));
        checkCounter();
        require(IsWindowVisible(preview),"gallery remains open");
        SendMessageW(host,WM_CLOSE,0,0);
        require(WaitForSingleObject(demo.process,4000)==WAIT_OBJECT_0,"gallery closes");
    });
}
