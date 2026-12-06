#include "win32_demo.hpp"
#include "xn/ui.hpp"
#include <exception>
#include <utility>

namespace {
using namespace xn::ui;
using win32test::require;
enum Ids { outer = 1, inner, firstField, secondField, empty, invoke, details };
constexpr wchar_t title[] = L"XnWidgets tab container test";

void CALLBACK invokeChecks(HWND, UINT, UINT_PTR timer, DWORD) {
    HWND button = GetDlgItem(FindWindowW(L"#32770", title), IDOK);
    if (!IsWindowVisible(button)) return;
    KillTimer(nullptr, timer);
    SendMessageW(button, BM_CLICK, 0, 0);
}

void checkTabs() {
    auto nested = groupBox(L"Details", tabs(inner, {
        {L"A", groupBox(L"Field", textField(firstField, L"draft"))}, {L"B", textField(secondField, L"")}
    }, 1), details);
    Form form;
    form.title = title;
    form.content = column({scrollArea(tabs(outer, {{L"First", label(L"First page")}, {L"Second", nested}}, 99)),
                           tabs(empty, {}), button(invoke, L"Check", ButtonRole::accept)});
    std::vector<Id> changes;
    form.onChange = [&](FormView&, Id id) { changes.push_back(id); };
    bool invoked = false;
    std::exception_ptr failure;
    form.onAction = [&](FormView& view, Id) {
        invoked = true;
        try {
            require(view.selectedIndex(empty) == -1 && view.selectedIndex(outer) == 0 &&
                    view.selectedIndex(inner) == 1, "initial, empty and out-of-range selections");
            view.setSelectedIndex(outer, 9);
            require(view.selectedIndex(outer) == 0, "invalid index preserves active page");
            view.focus(firstField);
            HWND field = GetFocus();
            require(view.selectedIndex(outer) == 1 && view.selectedIndex(inner) == 0 &&
                    field && IsWindowVisible(field) && GetWindowTextLengthW(field) == 5,
                    "focusing a hidden field opens both enclosing pages");
            view.setText(details, L"Настройки");
            require(view.text(details) == L"Настройки" && IsWindowVisible(field), "rename group around nested tabs");
            HWND dialog = GetAncestor(field, GA_ROOT);
            HWND action = GetDlgItem(dialog, IDOK);
            require(GetNextDlgTabItem(dialog, action, TRUE) == field, "reverse Tab enters the named group");
            view.setEnabled(details, false);
            require(GetNextDlgTabItem(dialog, action, TRUE) != field, "disabled group is skipped in reverse Tab traversal");
            view.setEnabled(details, true);
            view.setText(firstField, L"Черновик");
            changes.clear();
            view.setSelectedIndex(inner, 1);
            require(!IsWindowVisible(field) && IsWindowVisible(GetFocus()) && changes.empty(),
                    "programmatic switch keeps focus visible and does not notify");
            view.focus(inner);
            SendMessageW(GetFocus(), WM_KEYDOWN, VK_LEFT, 0);
            require(changes == std::vector<Id>{inner} && view.selectedIndex(inner) == 0 &&
                    view.text(firstField) == L"Черновик", "user switch notifies once and restores the draft");
            view.setSelectedIndex(outer, 0);
            view.focus(outer);
            SendMessageW(GetFocus(), WM_KEYDOWN, VK_RIGHT, 0);
            require(changes == std::vector<Id>{inner, outer} && IsWindowVisible(field),
                    "tab notifications reach the form through a scroll container");
        } catch (...) { failure = std::current_exception(); }
        view.close();
    };
    require(SetTimer(nullptr, 0, 50, invokeChecks) != 0, "schedule tab checks");
    require(run(std::move(form)) == 0 && invoked, "run tab form");
    if (failure) std::rethrow_exception(failure);
}
}

int main() { return win32test::onDesktop([](std::wstring&) { checkTabs(); }); }
