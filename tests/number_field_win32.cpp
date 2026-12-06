#include "win32_demo.hpp"
#include "xn/ui.hpp"
#include "xn/properties.hpp"
#include <exception>
#include <utility>

namespace {
using namespace xn::ui;
using win32test::require;
constexpr wchar_t title[] = L"XnWidgets numeric field test";
enum Fields { amount = 1, plain, invoke, scaleField };

void CALLBACK start(HWND, UINT, UINT_PTR timer, DWORD) {
    KillTimer(nullptr, timer);
    SendMessageW(GetDlgItem(FindWindowW(L"#32770", title), IDOK), BM_CLICK, 0, 0);
}

void checkField() {
    Form form;
    form.title = title;
    double scale = 1.5;
    int writes = 0, events = 0;
    std::wstring error;
    PropertySet props({numberProperty(scaleField,L"Scale",{[&]{ return scale; },
        [&](double v){ ++writes; scale = v; return true; },
        [](double v){ return v == 2 ? L"Reserved" : L""; }},{0.5,4,0.25})});
    form.content = column({numberField(amount, 4, {-1, 1, 0.1}), numberField(plain, 1),
                           props.grid(),button(invoke, L"Test", ButtonRole::accept)});
    int changes = 0;
    form.onChange = [&](FormView& view, Id id) {
        if (id == amount) ++changes;
        if (id == scaleField) { ++events; error = *props.edit(view,id); }
    };
    bool invoked = false;
    std::exception_ptr failure;
    form.onAction = [&](FormView& view, Id) {
        invoked = true;
        try {
            props.load(view);
            require(view.number(scaleField) == scale && !events && !writes, "loading a binding sends no edit");
            view.setText(scaleField,L"-");
            require(!error.empty() && view.text(scaleField) == L"-" && !writes, "incomplete draft preserved");
            view.setText(scaleField,L"5");
            require(!error.empty() && !writes, "range checked before writing");
            view.setText(scaleField,L"2");
            require(error == L"Reserved" && !writes, "custom validation message");
            view.setText(scaleField,L"2,25");
            require(error.empty() && scale == 2.25 && writes == 1 && events == 4, "valid edit written once");
            view.focus(plain);
            require(!GetWindow(GetFocus(), GW_CHILD), "plain number field remains an ordinary edit");
            view.focus(amount);
            HWND edit = GetFocus();
            HWND plus = FindWindowExW(edit, nullptr, L"Button", L"+");
            HWND minus = FindWindowExW(edit, nullptr, L"Button", L"−");
            require(plus && minus && view.number(amount) == 1 && !IsWindowEnabled(plus), "initial clamp");
            view.setText(amount, L"0,2");
            changes = 0;
            SendMessageW(plus, BM_CLICK, 0, 0);
            require(view.text(amount) == L"0,3" && changes == 1 && GetFocus() == edit,
                    "decimal step preserves the separator and notifies once");
            view.setText(amount, L"-0.05");
            SendMessageW(edit, WM_KEYDOWN, VK_UP, 0);
            require(view.text(amount) == L"0.05", "step across zero preserves finer input precision");
            view.setText(amount, L"0.96");
            SendMessageW(plus, BM_CLICK, 0, 0);
            changes = 0;
            SendMessageW(edit, WM_KEYDOWN, VK_UP, 0);
            require(view.number(amount) == 1 && changes == 0, "clamping does not repeat the last change");
            view.setText(amount, L"-");
            require(!IsWindowEnabled(plus) && !IsWindowEnabled(minus) && !view.number(amount), "incomplete draft");
            view.setText(amount, L"-3");
            SendMessageW(plus, BM_CLICK, 0, 0);
            require(view.number(amount) == -1 && !IsWindowEnabled(minus), "recover out-of-range input at the bound");
            view.setEnabled(amount, false);
            require(!IsWindowEnabled(plus) && !IsWindowEnabled(minus), "disabling the field disables both buttons");
            view.setEnabled(amount, true);
            require(IsWindowEnabled(plus) && !IsWindowEnabled(minus), "enabling restores only valid actions");
            view.setScale(150);
            RECT field = win32test::bounds(edit), left = win32test::bounds(minus), right = win32test::bounds(plus);
            require(field.left < left.left && left.right <= right.left && right.right <= field.right &&
                    HIWORD(SendMessageW(edit, EM_GETMARGINS, 0, 0)) >= right.right - left.left,
                    "after scaling the buttons fit inside the area reserved by the edit");
        } catch (...) { failure = std::current_exception(); }
        view.close();
    };
    require(SetTimer(nullptr, 0, 50, start) != 0, "schedule number field checks");
    require(run(std::move(form)) == 0 && invoked, "run number field form");
    if (failure) std::rethrow_exception(failure);
}
}

int main() { return win32test::onDesktop([](std::wstring&) { checkField(); }); }
