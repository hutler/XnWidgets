#include "win32_demo.hpp"
#include <commctrl.h>

namespace {
using namespace win32test;

std::wstring textOf(HWND field) {
    wchar_t text[256]{};
    SendMessageW(field,WM_GETTEXT,256,reinterpret_cast<LPARAM>(text));
    return text;
}

void check(const wchar_t* exe, std::wstring& desktop) {
    DemoProcess demo;
    demo.start(exe,desktop);
    HWND form = demo.window(L"#32770");
    const auto menu=GetSubMenu(GetMenu(form),0);
    for (UINT i=0;i<4;++i) {
        MENUITEMINFOW info{sizeof(info)};
        info.fMask=MIIM_BITMAP;
        require(GetMenuItemInfoW(menu,i,TRUE,&info) && (info.hbmpItem!=nullptr)==(i<3),
                "form menu keeps three command bitmaps and one plain item");
    }
    HWND tabs = FindWindowExW(form,nullptr,WC_TABCONTROLW,nullptr);
    SendMessageW(tabs,WM_KEYDOWN,VK_RIGHT,0);
    HWND page = FindWindowExW(form,nullptr,L"XnWidgets.TabPage",L"Коллекции");
    HWND table = nullptr;
    while ((table = FindWindowExW(page,table,WC_LISTVIEWW,nullptr)))
        if (ListView_GetItemCount(table) == 100000) break;
    HWND add = FindWindowExW(page,nullptr,L"Button",L"Добавить…");
    HWND edit = FindWindowExW(page,nullptr,L"Button",L"Изменить…");
    HWND remove = FindWindowExW(page,nullptr,L"Button",L"Удалить");
    require(page && table && add && edit && remove && IsWindowVisible(remove), "open editable gallery table");
    SendMessageW(table,WM_KEYDOWN,VK_F2,0);
    auto field=FindWindowExW(table,nullptr,L"Edit",nullptr);
    require(field && !FindWindowExW(table,field,L"Edit",nullptr),"one inline editor for 100000 rows");
    SendMessageW(field,WM_SETTEXT,0,reinterpret_cast<LPARAM>(L" "));
    SendMessageW(field,WM_KEYDOWN,VK_RETURN,0);
    require(IsWindow(field) && textOf(field)==L" " && FindWindowExW(table,nullptr,L"Static",nullptr),"keep invalid draft and reason");
    SendMessageW(field,WM_SETTEXT,0,reinterpret_cast<LPARAM>(L"Inline"));
    SendMessageW(field,WM_KEYDOWN,VK_TAB,0);
    auto choice=FindWindowExW(table,nullptr,L"ComboBox",nullptr);
    require(choice && !IsWindow(field),"tab enters choice editor");
    SendMessageW(choice,WM_KEYDOWN,VK_ESCAPE,0);
    SendMessageW(table,WM_KEYDOWN,VK_F2,0);
    field=FindWindowExW(table,nullptr,L"Edit",nullptr);
    require(textOf(field)==L"Inline","inline edit persisted after Escape in next cell");
    SendMessageW(field,WM_KEYDOWN,VK_ESCAPE,0);
    SendMessageW(table,WM_KEYDOWN,VK_END,0);
    SendMessageW(table,WM_KEYDOWN,VK_PRIOR,0);
    const int selected = ListView_GetNextItem(table,-1,LVNI_SELECTED);
    const int first = ListView_GetTopIndex(table);
    require(first > 0 && selected >= first && selected < 99999, "scroll to a document near the end");

    auto prompt = [&](HWND button, const wchar_t* title) {
        PostMessageW(button,BM_CLICK,0,0);
        return demo.window(L"#32770",title);
    };
    auto name = [](HWND dialog) { return FindWindowExW(dialog,nullptr,L"Edit",nullptr); };
    auto state = [](HWND dialog) { return FindWindowExW(dialog,nullptr,L"ComboBox",nullptr); };
    auto close = [&](HWND dialog, int button) {
        SendMessageW(GetDlgItem(dialog,button),BM_CLICK,0,0);
        for (int i = 0; i < 100 && !IsWindowEnabled(form); ++i) Sleep(10);
        require(IsWindowEnabled(form), "return from document dialog");
    };
    auto waitCount = [&](int expected) {
        for (int i = 0; i < 100 && ListView_GetItemCount(table) != expected; ++i) Sleep(10);
        require(ListView_GetItemCount(table) == expected, "document count after an action");
    };
    auto dialog = prompt(add,L"Добавить документ");
    close(dialog,IDCANCEL);
    waitCount(100000);
    dialog = prompt(add,L"Добавить документ");
    SendMessageW(name(dialog),WM_SETTEXT,0,reinterpret_cast<LPARAM>(L"Новая запись"));
    SendMessageW(state(dialog),WM_KEYDOWN,VK_END,0);
    close(dialog,IDOK);
    waitCount(100001);
    require(ListView_GetNextItem(table,-1,LVNI_SELECTED) == selected && ListView_GetTopIndex(table) == first,
            "insertion keeps the old selection and viewport");
    SendMessageW(table,WM_KEYDOWN,VK_DOWN,0);
    dialog = prompt(edit,L"Изменить документ");
    require(textOf(name(dialog)) == L"Новая запись" && SendMessageW(state(dialog),CB_GETCURSEL,0,0) == 1,
            "new document has the submitted name and status");
    SendMessageW(name(dialog),WM_SETTEXT,0,reinterpret_cast<LPARAM>(L"После правки"));
    SendMessageW(state(dialog),WM_KEYDOWN,VK_HOME,0);
    close(dialog,IDOK);
    dialog = prompt(edit,L"Изменить документ");
    require(textOf(name(dialog)) == L"После правки" && SendMessageW(state(dialog),CB_GETCURSEL,0,0) == 0,
            "both fields survive reopening");
    close(dialog,IDCANCEL);
    SendMessageW(remove,BM_CLICK,0,0);
    waitCount(100000);
    dialog = prompt(edit,L"Изменить документ");
    require(textOf(name(dialog)) == L"Документ "+std::to_wstring(selected+2), "delete selects the following document");
    close(dialog,IDCANCEL);
    SendMessageW(form,WM_CLOSE,0,0);
}
}

int wmain(int argc, wchar_t** argv) {
    if (argc != 2) return 1;
    return win32test::onDesktop([&](std::wstring& desktop) { check(argv[1],desktop); });
}
