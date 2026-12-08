#include "win32_demo.hpp"
#include <exception>

int runExample();
namespace {
using namespace win32test;
std::exception_ptr failure;
bool verified=false;

void tab(HWND form, bool back, HWND expected) {
    BYTE original[256]{}, keys[256]{};
    GetKeyboardState(original);
    CopyMemory(keys,original,sizeof(keys));
    keys[VK_SHIFT]=back ? 0x80 : 0;
    SetKeyboardState(keys);
    MSG key{};
    key.hwnd=GetFocus(); key.message=WM_KEYDOWN; key.wParam=VK_TAB;
    const bool routed=IsDialogMessageW(form,&key)!=FALSE;
    SetKeyboardState(original);
    require(routed && GetFocus()==expected,back ? "Shift+Tab order" : "Tab order");
}
void CALLBACK check(HWND,UINT,UINT_PTR timer,DWORD) {
    auto form=FindWindowW(L"#32770",L"Nested form");
    if (!IsWindowVisible(form)) return;
    KillTimer(nullptr,timer);
    try {
        HWND name=FindWindowExW(form,nullptr,L"Edit",L"Crate");
        HWND folder=FindWindowExW(form,nullptr,L"Edit",L"Assets");
        HWND preview=FindWindowExW(form,nullptr,L"Button",L"Preview");
        HWND close=FindWindowExW(form,nullptr,L"Button",L"Close");
        require(name && folder && preview && close,"four mounted controls");
        const auto initial=bounds(name), oldFolder=bounds(folder), oldClose=bounds(close);
        const auto frame=bounds(form);
        const int delta=MulDiv(240,GetDpiForWindow(form),96);
        SetFocus(name);
        tab(form,false,folder);
        SetWindowPos(form,nullptr,0,0,frame.right-frame.left-delta,frame.bottom-frame.top,SWP_NOMOVE|SWP_NOZORDER);
        const auto a=bounds(name), b=bounds(folder), p=bounds(preview), c=bounds(close);
        require(a.left==initial.left && a.right<initial.right && b.left<oldFolder.left && b.right<oldFolder.right &&
                b.top==a.top && a.right<b.left && b.bottom<p.top && p.left==a.left && c.right==b.right &&
                c.right-c.left==oldClose.right-oldClose.left && c.top==p.top,"nested rows reflow within padding");
        require(GetFocus()==folder,"resize preserved focused editor");
        tab(form,false,preview); tab(form,false,close); tab(form,false,name);
        tab(form,true,close); tab(form,true,preview); tab(form,true,folder); tab(form,true,name);
        verified=true;
    } catch (...) { failure=std::current_exception(); }
    PostMessageW(form,WM_CLOSE,0,0);
}
}
int main() {
    return win32test::onDesktop([](std::wstring&) {
        win32test::require(SetTimer(nullptr,0,50,check)!=0,"start form checks");
        runExample();
        if (failure) std::rethrow_exception(failure);
        win32test::require(verified,"nested form checks completed");
    });
}
