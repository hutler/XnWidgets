#include "xn/ui.hpp"

int dialogProbe() {
    using namespace xn::ui;
    Form form;
    form.title=L"Form commands"; form.width=350;
    form.content=column({textField(1,L"unchanged")});
    form.menus={{L"&Edit",{{2,L"&Edit value",{L'E'}},{3,L"Color",{L'K'}},{4,L"Quit",{L'Q'}}}}};
    form.onAction=[](FormView& owner,Id id) {
        if (id==4) { owner.close(); return; }
        if (id==3) {
            auto value=owner.chooseColor(0x123456);
            owner.setTitle(value ? formatColor(*value) : L"Color cancelled");
            return;
        }
        Form child; child.title=L"Edit value";
        child.content=column({textField(5,owner.text(1)),row({button(6,L"Cancel",ButtonRole::cancel),button(7,L"OK",ButtonRole::accept)})});
        child.onAction=[&](FormView& dialog,Id command) {
            if (command==7) owner.setTextSilently(1,dialog.text(5));
            dialog.closeWithResult(command==7 ? 17 : 0);
        };
        auto result=owner.showDialog(std::move(child));
        owner.setTitle(std::to_wstring(result)+L" "+owner.text(1));
    };
    return run(std::move(form));
}
#ifndef __APPLE__
int main() { return dialogProbe(); }
#endif
