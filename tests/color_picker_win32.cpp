#include "win32_demo.hpp"
#include "xn/ui.hpp"
#include <colordlg.h>
#include <exception>
#include <utility>

namespace {
using namespace xn::ui;
using win32test::require;
constexpr wchar_t title[] = L"XnWidgets color picker test";
enum Fields { first = 1, second, check };
bool confirm, sawInitial;
Color expected;

void CALLBACK choose(HWND, UINT, UINT_PTR timer, DWORD) {
    HWND parent = FindWindowW(L"#32770", title);
    HWND dialog = GetLastActivePopup(parent);
    if (dialog == parent || !GetDlgItem(dialog, COLOR_RED)) return;
    KillTimer(nullptr, timer);
    sawInitial = GetDlgItemInt(dialog, COLOR_RED, nullptr, FALSE) == ((expected >> 16) & 255) &&
                 GetDlgItemInt(dialog, COLOR_GREEN, nullptr, FALSE) == ((expected >> 8) & 255) &&
                 GetDlgItemInt(dialog, COLOR_BLUE, nullptr, FALSE) == (expected & 255);
    SetDlgItemInt(dialog, COLOR_RED, 0x41, FALSE);
    SetDlgItemInt(dialog, COLOR_GREEN, 0x83, FALSE);
    SetDlgItemInt(dialog, COLOR_BLUE, 0xa2, FALSE);
    SendMessageW(GetDlgItem(dialog, confirm ? IDOK : IDCANCEL), BM_CLICK, 0, 0);
}

void openPicker(HWND button, bool accept, Color initial) {
    confirm = accept;
    expected = initial;
    sawInitial = false;
    require(SetTimer(nullptr, 0, 30, choose) != 0, "drive native color dialog");
    SendMessageW(button, WM_KEYDOWN, VK_SPACE, 1);
    SendMessageW(button, WM_KEYUP, VK_SPACE, 1);
    require(sawInitial, "native chooser starts with the selected RGB value");
}

void CALLBACK start(HWND, UINT, UINT_PTR timer, DWORD) {
    KillTimer(nullptr, timer);
    SendMessageW(GetDlgItem(FindWindowW(L"#32770", title), IDOK), BM_CLICK, 0, 0);
}

void checkPicker() {
    Form form;
    form.title = title;
    form.content = column({colorPicker(first, L"Accent", 0xffffff), colorPicker(second, L"Ink", 0),
                           button(check, L"Check", ButtonRole::accept)});
    std::vector<Id> changes;
    form.onChange = [&](FormView&, Id id) { changes.push_back(id); };
    bool ran = false;
    std::exception_ptr error;
    form.onAction = [&](FormView& view, Id) {
        ran = true;
        try {
            require(view.colorValue(second) == 0u && !view.colorValue(check), "black is distinct from a missing picker");
            view.setColorValue(first, 0x123456);
            view.setText(first, L"Background");
            view.focus(first);
            HWND picker = GetFocus();
            wchar_t name[64]{};
            GetWindowTextW(picker, name, 64);
            require(view.text(first) == L"Background" && std::wstring(name).find(L"#123456") != std::wstring::npos &&
                    changes.empty(), "programmatic value and accessible caption");
            openPicker(picker, false, 0x123456);
            require(changes.empty() && view.colorValue(first) == 0x123456u, "Cancel preserves the color");
            openPicker(picker, true, 0x123456);
            require(view.colorValue(first) == 0x4183a2u && changes == std::vector<Id>{first}, "one change on OK");
            openPicker(picker, true, 0x4183a2);
            require(changes.size() == 1 && view.colorValue(second) == 0u, "same RGB is silent, pickers are independent");
        } catch (...) { error = std::current_exception(); }
        view.close();
    };
    require(SetTimer(nullptr, 0, 30, start) != 0, "schedule color checks");
    require(run(std::move(form)) == 0 && ran, "run color form");
    if (error) std::rethrow_exception(error);
}
}

int main() { return win32test::onDesktop([](std::wstring&) { checkPicker(); }); }
