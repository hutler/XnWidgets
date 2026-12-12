#include "xn/ui.hpp"

int dialogProbe() {
    using namespace xn::ui;
    Form form;
    form.title=L"Form commands"; form.width=350;
    form.content=column({textField(1,L"unchanged"),button(15,L"Default",ButtonRole::accept),
                         listBox(16,{L"First",L"Second"},0)});
    form.menus={{L"&Edit",{{2,L"&Edit value",{L'E'}},{3,L"Color",{L'K'}},{4,L"Quit",{L'Q'}}}}};
    form.menus.front().commands.push_back({17,L"Focus list",{L'J'}});
#ifdef __linux__
    form.menus.front().commands.push_back({8,L"Scale",{L'L'}});
    form.menus.front().commands.push_back({9,L"Unicode",{L'U'}});
#endif
    form.onAction=[actions=0](FormView& owner,Id id) mutable {
        if (id==17) {owner.focus(16);return;}
        if (id==15) {owner.setTitle(L"Unexpected default");return;}
        if (id==16) {
            owner.setTitle(L"Activated "+std::to_wstring(++actions)+L" row "+std::to_wstring(owner.selectedIndex(16)));
            return;
        }
        if (id==8) {
            static bool large=false;
            large=!large;
            owner.setScale(large ? 150 : 100);
            owner.setTitle(large ? L"Scale 150" : L"Scale 100");
            return;
        }
        if (id==9) {
            owner.setTextSilently(1,L"Привет Ω");
            owner.focus(1);
            owner.setTitle(L"Copy source");
            return;
        }
        if (id==4) { owner.close(); return; }
        if (id==3) {
            auto value=owner.chooseColor(0x123456);
            owner.setTitle(value ? formatColor(*value) : L"Color cancelled");
            return;
        }
        Form child; child.title=L"Edit value";
        child.content=column({textField(5,owner.text(1)),
#ifdef __linux__
            tabs(10,{{L"Hidden",button(11,L"Wrong tab",ButtonRole::accept)},{L"Visible",label(L"Edit")}},1),
            section(12,L"Collapsed",button(13,L"Wrong section",ButtonRole::cancel),false),
            []{ auto group=column({button(14,L"Disabled",ButtonRole::cancel)}); group.enabled=false; return group; }(),
#endif
            row({button(6,L"Cancel",ButtonRole::cancel),button(7,L"OK",ButtonRole::accept)})});
        child.onAction=[&](FormView& dialog,Id command) {
            if (command==7) owner.setTextSilently(1,dialog.text(5));
            dialog.closeWithResult(command==7 ? 17 : command==6 ? 0 : -5);
        };
        auto result=owner.showDialog(std::move(child));
        owner.setTitle(std::to_wstring(result)+L" "+owner.text(1));
    };
    return run(std::move(form));
}
#ifndef __APPLE__
int main() { return dialogProbe(); }
#endif
