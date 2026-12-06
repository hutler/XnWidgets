#include "toolbar_icons.hpp"

#ifdef _WIN32
int runExample() {
#else
int main() {
#endif
    using namespace xn::ui;
    enum : Id { add = 1, reset, close, labelId };
    Form form;
    form.title = L"Icon toolbar";
    form.width = 300;
    form.content = column({
        toolbar({{add, L"Add", {L'D'}, L"Add one", demo::toolIcon(demo::ToolIcon::add)},
                 {reset, L"Reset", {L'R'}, L"Reset count", demo::toolIcon(demo::ToolIcon::reset)},
                 {close, L"Close"}}, ToolbarDisplay::iconsOnly),
        label(L"Count: 0", labelId)});
    form.onAction = [count = 0](FormView& view, Id command) mutable {
        if (command == close) { view.close(); return; }
        count = command == add ? count+1 : 0;
        auto caption = L"Count: " + std::to_wstring(count);
        view.setText(labelId, caption);
        view.setTitle(caption);
    };
    return run(std::move(form));
}
