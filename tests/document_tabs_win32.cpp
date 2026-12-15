#include "win32_demo.hpp"

int runExample();

namespace {
HWND host,edit;
int stage;
bool passed;

std::wstring title(HWND window) {
    wchar_t buffer[256]{};
    GetWindowTextW(window,buffer,256);
    return buffer;
}
LPARAM point(int x) {
    const auto dpi=GetDpiForWindow(host);
    return MAKELPARAM(MulDiv(x,dpi,96),MulDiv(16,dpi,96));
}
void drag(int from,int to) {
    SendMessageW(host,WM_LBUTTONDOWN,MK_LBUTTON,point(from));
    SendMessageW(host,WM_MOUSEMOVE,MK_LBUTTON,point(to));
    SendMessageW(host,WM_LBUTTONUP,0,point(to));
}
void closeAt(int x) {
    SendMessageW(host,WM_LBUTTONDOWN,MK_LBUTTON,point(x));
    PostMessageW(host,WM_LBUTTONUP,0,point(x));
}
bool intact() {
    return GetFocus()==edit && title(edit)==L"abcdef" && IsWindowVisible(edit) &&
           title(host).find(L"* Сцена")==0 && SendMessageW(edit,EM_GETSEL,0,0)==MAKELONG(2,4);
}
bool step() {
    auto dialog=FindWindowW(L"#32770",L"Закрыть «Сцена»?");
    switch (stage) {
    case 0: {
        auto form=FindWindowExW(host,nullptr,L"#32770",L"Сцена");
        edit=FindWindowExW(form,nullptr,L"Edit",nullptr);
        if (!edit) return false;
        SetActiveWindow(host);
        SetFocus(edit);
        SendMessageW(edit,EM_SETSEL,0,-1);
        SendMessageW(edit,EM_REPLACESEL,TRUE,reinterpret_cast<LPARAM>(L"abcdef"));
        SendMessageW(edit,EM_SETSEL,2,4);
        if (!intact()) return false;
        drag(262,38); // Sound, Scene, Light. Scene stays active.
        if (!intact()) return false;
        drag(150,262); // Sound, Light, Scene.
        if (!intact()) return false;
        closeAt(319);
        return true;
    }
    case 1:
        return dialog && PostMessageW(GetFocus(),WM_KEYDOWN,VK_ESCAPE,1);
    case 2:
        if (dialog || !intact()) return false;
        SendMessageW(GetFocus(),WM_CHAR,'X',1);
        if (title(edit)!=L"abXef") return false;
        drag(38,38);
        if (title(host).find(L"Звук")!=0) return false;
        edit=FindWindowExW(FindWindowExW(host,nullptr,L"#32770",L"Звук"),nullptr,L"Edit",nullptr);
        SetFocus(edit);
        SendMessageW(edit,EM_SETSEL,1,1);
        closeAt(319); // Request closing dirty Scene while typing in Sound.
        return true;
    case 3:
        if (dialog) {
            auto cancel=FindWindowExW(dialog,nullptr,L"Button",L"Отмена");
            return cancel && PostMessageW(cancel,BM_CLICK,0,0);
        }
        return false;
    case 4:
        if (dialog || GetFocus()!=edit || title(host).find(L"Звук")!=0 ||
            SendMessageW(edit,EM_GETSEL,0,0)!=MAKELONG(1,1)) return false;
        closeAt(319);
        return true;
    case 5:
        return dialog && PostMessageW(FindWindowExW(dialog,nullptr,L"Button",L"Сохранить"),BM_CLICK,0,0);
    case 6: {
        if (dialog || title(host).find(L"Звук")!=0) return false;
        auto menu=GetSubMenu(GetMenu(host),0);
        if (!menu || (GetMenuState(menu,0,MF_BYPOSITION)&MF_CHECKED)) return false;
        SendMessageW(host,WM_COMMAND,GetMenuItemID(menu,0),0);
        auto scene=FindWindowExW(host,nullptr,L"#32770",L"Сцена");
        passed=title(host).find(L"Сцена")==0 && IsWindowVisible(scene) &&
               title(FindWindowExW(scene,nullptr,L"Edit",nullptr))==L"abXef";
        return false;
    }
    }
    return false;
}
void CALLBACK tick(HWND,UINT,UINT_PTR timer,DWORD) {
    if (!host) host=FindWindowW(L"XnWidgets.Workspace",nullptr);
    if (!host) return;
    if (step()) { ++stage; return; }
    KillTimer(nullptr,timer);
    if (!passed) {
        std::fwprintf(stderr,L"Document tabs stage %d, host '%ls', focus '%ls'\n",
                      stage,title(host).c_str(),title(GetFocus()).c_str());
        std::exit(1);
    }
    PostMessageW(host,WM_CLOSE,0,0);
}
}

int main() {
    return win32test::onDesktop([](std::wstring&) {
        auto timer=SetTimer(nullptr,0,85,tick);
        win32test::require(timer!=0,"timer");
        auto result=runExample();
        KillTimer(nullptr,timer);
        win32test::require(!result && passed,"native document tab workflow");
    });
}
