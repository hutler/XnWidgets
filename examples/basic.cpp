#include "xn/ui.hpp"
#ifdef _WIN32
#include <windows.h>
int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
#else
int main() {
#endif
    using namespace xn::ui;
    constexpr Id status = 10, add = 11, done = 12;
    Form form;
    form.title = L"XnWidgets counter";
    form.width = 320;
    form.content = column({label(L"Count: 0", status), button(add, L"Add one"), button(done, L"Close")});
    int count = 0;
    form.onAction = [&](FormView& view, Id id) {
        if (id == add) {
            auto text = L"Count: " + std::to_wstring(++count);
            view.setText(status, text);
            view.setTitle(text);
        } else if (id == done) {
            view.close();
        }
    };
    return run(std::move(form));
}
