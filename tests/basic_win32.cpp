#include "win32_demo.hpp"

int wmain(int argc, wchar_t** argv) {
    if (argc != 2) return 1;
    return win32test::onDesktop([&](std::wstring& desktop) {
        using namespace win32test;
        DemoProcess demo;
        demo.start(argv[1], desktop);
        HWND form = demo.window(L"#32770", L"XnWidgets counter");
        HWND add = FindWindowExW(form, nullptr, L"Button", L"Add one");
        HWND close = FindWindowExW(form, nullptr, L"Button", L"Close");
        require(add && close, "counter buttons");
        SendMessageW(add, BM_CLICK, 0, 0);
        require(demo.window(L"#32770", L"Count: 1") == form &&
                FindWindowExW(form, nullptr, L"Static", L"Count: 1"), "counter title and label");
        SendMessageW(close, BM_CLICK, 0, 0);
        require(WaitForSingleObject(demo.process, 3000) == WAIT_OBJECT_0, "counter closes");
    });
}
