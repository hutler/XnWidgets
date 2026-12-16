#include "win32_demo.hpp"
#include <commctrl.h>

namespace {
using namespace win32test;

std::wstring textOf(HWND field) {
    wchar_t text[256]{};
    SendMessageW(field,WM_GETTEXT,256,reinterpret_cast<LPARAM>(text));
    return text;
}

void ranges(HWND form,HWND table) {
    const int x=ListView_GetColumnWidth(table,0)+15;
    const int right=x+ListView_GetColumnWidth(table,1);
    auto point=[&](int x,int row) {
        // LVM_GETITEMRECT cannot marshal a pointer into another process.
        const auto list=bounds(table), header=bounds(ListView_GetHeader(table));
        for (int y=header.bottom-list.top;y<list.bottom-list.top;++y) {
            LPARAM p=MAKELPARAM(x,y);
            SendMessageW(table,WM_LBUTTONDOWN,MK_LBUTTON,p);
            SendMessageW(table,WM_LBUTTONUP,0,p);
            if (ListView_GetNextItem(table,-1,LVNI_SELECTED)==row) return p;
        }
        throw std::runtime_error("find table row");
    };
    auto last=point(right,1);
    auto first=point(x,0);
    SendMessageW(table,WM_LBUTTONDOWN,MK_LBUTTON,first);
    SendMessageW(table,WM_MOUSEMOVE,MK_LBUTTON,last);
    SendMessageW(table,WM_LBUTTONUP,0,last);
    auto copy=[&] {
        SendMessageW(table,WM_COPY,0,0);
        require(OpenClipboard(nullptr),"open private clipboard");
        auto memory=GetClipboardData(CF_UNICODETEXT);
        auto value=memory ? static_cast<const wchar_t*>(GlobalLock(memory)) : nullptr;
        require(value,"copied TSV");
        std::wstring tsv=value;
        GlobalUnlock(memory); CloseClipboard();
        return tsv;
    };
    auto paste=[&](const std::wstring& text) {
        auto size=(text.size()+1)*sizeof(wchar_t);
        auto memory=GlobalAlloc(GMEM_MOVEABLE,size);
        auto buffer=GlobalLock(memory);
        require(buffer!=nullptr,"allocate clipboard");
        CopyMemory(buffer,text.c_str(),size);
        GlobalUnlock(memory);
        require(OpenClipboard(form) && EmptyClipboard() && SetClipboardData(CF_UNICODETEXT,memory),"write TSV");
        CloseClipboard();
        SendMessageW(table,WM_PASTE,0,0);
    };
    const auto original=copy();
    require(original==L"Документ 1\tЧерновик\r\nДокумент 2\tГотов","drag copies two columns and two rows");
    paste(L"Alpha\tГотов\r\nBeta\tНеверно");
    require(copy()==original,"invalid last cell must leave all four values unchanged");
    bool reported=false;
    for (HWND label=nullptr;(label=FindWindowExW(form,label,L"Static",nullptr));)
        if (textOf(label).find(L"строка 2, столбец 3")!=std::wstring::npos) reported=true;
    require(reported,"report invalid cell in gallery");
    const std::wstring good=L"Alpha\tГотов\r\nBeta\tЧерновик";
    paste(good+L"\r\n");
    require(copy()==good,"atomic commit");
    SendMessageW(table,WM_LBUTTONDOWN,MK_LBUTTON,last);
    SendMessageW(table,WM_LBUTTONUP,0,last);
    SendMessageW(table,WM_LBUTTONDOWN,MK_LBUTTON|MK_SHIFT,first);
    SendMessageW(table,WM_LBUTTONUP,MK_SHIFT,first);
    require(copy()==good,"reverse Shift click");
    paste(L"Changed\tЧерновик\n \tГотов");
    require(copy()==good,"application validator rejects a blank document name");
}

void check(const wchar_t* exe, std::wstring& desktop,bool clipboard=false) {
    DemoProcess demo;
    demo.start(exe,desktop);
    // Non-interactive stations can report IsWindowVisible=false even for WS_VISIBLE.
    HWND form = clipboard ? nullptr : demo.window(L"#32770");
    for (int i=0;!form && i<100;++i) {
        HWND candidate=nullptr;
        while ((candidate=FindWindowExW(nullptr,candidate,L"#32770",nullptr))) {
            DWORD pid=0;
            GetWindowThreadProcessId(candidate,&pid);
            if (pid==demo.pid) { form=candidate; break; }
        }
        if (!form) Sleep(15);
    }
    require(form,"catalog on private station");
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
    require(page && table && add && edit && remove && (clipboard || IsWindowVisible(remove)), "open editable gallery table");
    if (clipboard) {
        ranges(form,table);
        SendMessageW(form,WM_CLOSE,0,0);
        return;
    }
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
    if (argc==3 && std::wstring(argv[2])==L"--ranges") {
        // A desktop alone still shares the user's clipboard. Isolate the entire window station.
        auto original=GetProcessWindowStation();
        auto station=CreateWindowStationW(nullptr,0,MAXIMUM_ALLOWED,nullptr);
        if (!station) return 77;
        wchar_t name[100]{},previous[100]{};
        DWORD length=0;
        int result=77;
        if (GetUserObjectInformationW(station,UOI_NAME,name,sizeof(name),&length) &&
            GetUserObjectInformationW(original,UOI_NAME,previous,sizeof(previous),&length) &&
            lstrcmpiW(name,previous) && SetProcessWindowStation(station)) {
            result=win32test::onDesktop([&](std::wstring& desktop) {
                std::wstring path=std::wstring(name)+L"\\"+desktop;
                check(argv[1],path,true);
            });
            SetProcessWindowStation(original);
        }
        CloseWindowStation(station);
        return result;
    }
    if (argc != 2) return 1;
    return win32test::onDesktop([&](std::wstring& desktop) { check(argv[1],desktop); });
}
