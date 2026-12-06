#include "win32_demo.hpp"
#include "xn/ui.hpp"
#include <commctrl.h>
#include <exception>
#include <utility>

namespace {
using namespace xn::ui;
using win32test::require;
constexpr wchar_t title[] = L"XnWidgets slider test";
enum Fields { volume = 1, fixedValue, invoke };

void CALLBACK start(HWND, UINT, UINT_PTR timer, DWORD) {
    KillTimer(nullptr, timer);
    SendMessageW(GetDlgItem(FindWindowW(L"#32770", title), IDOK), BM_CLICK, 0, 0);
}

void checkSlider() {
    Form form;
    form.title = title;
    form.content = column({tabs(0, {{L"Test", slider(volume, -90000, 90000, -100000)}}),
                           slider(fixedValue, 5, 0, 99), button(invoke, L"Test", ButtonRole::accept)});
    std::vector<int> changes;
    form.onChange = [&](FormView& view, Id id) {
        if (id == volume) changes.push_back(view.sliderValue(id).value());
    };
    bool invoked = false;
    std::exception_ptr failure;
    form.onAction = [&](FormView& view, Id) {
        invoked = true;
        try {
            require(view.sliderValue(volume) == -90000 && view.sliderValue(fixedValue) == 5 &&
                    !view.sliderValue(invoke), "initial and collapsed ranges");
            view.setSliderValue(volume, 100000);
            require(view.sliderValue(volume) == 90000 && changes.empty(), "programmatic clamp is silent");
            view.setSliderValue(volume, 80000);
            view.focus(volume);
            HWND slider = GetFocus();
            SendMessageW(slider, WM_KEYDOWN, VK_RIGHT, 0);
            SendMessageW(slider, WM_KEYUP, VK_RIGHT, 0);
            require(changes == std::vector<int>{80001}, "full-width native position, one callback per change");

            RECT thumb{};
            SendMessageW(slider, TBM_GETTHUMBRECT, 0, reinterpret_cast<LPARAM>(&thumb));
            const int x = (thumb.left + thumb.right) / 2, y = (thumb.top + thumb.bottom) / 2;
            SendMessageW(slider, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(x, y));
            SendMessageW(slider, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(x / 2, y));
            require(changes.size() >= 2 && changes.back() < 80001 && changes.back() == view.sliderValue(volume),
                    "drag publishes the new value before release");
            const auto count = changes.size();
            SendMessageW(slider, WM_LBUTTONUP, 0, MAKELPARAM(x / 2, y));
            require(changes.size() == count, "release at the same position does not notify twice");
        } catch (...) { failure = std::current_exception(); }
        view.close();
    };
    require(SetTimer(nullptr, 0, 50, start) != 0, "schedule slider checks");
    require(run(std::move(form)) == 0 && invoked, "run slider form");
    if (failure) std::rethrow_exception(failure);
}
}

int main() { return win32test::onDesktop([](std::wstring&) { checkSlider(); }); }
