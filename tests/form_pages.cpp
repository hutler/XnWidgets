#include "form_desktop.hpp"
#include <iostream>
#include <stdexcept>
using namespace xn;
namespace {
void require(bool ok,const char* message) { if (!ok) throw std::runtime_error(message); }
class Host final : public desktop::Window {
public:
    desktop::Content content;
    int focused=-1;
    void setTitle(const std::string&) override {}
    void close() override {}
    void redrawItem(int) override {}
    void topmost(bool) override {}
    void present(const desktop::Content& next) override {
        content=next;
        content.measure(content.root,[](const std::string& s){return int(s.size())*8;});
        content.arrange(300,120);
    }
    void focus(int i) override {require(content.items.at(i).visible,"focus on hidden page"); focused=i;}
    int focusedItem() const override {return focused;}
};
}
int main() {
    try {
        using namespace ui;
        Host host;
        Form f;
        f.content=tabs(1,{{L"A",scrollArea(groupBox(L"Group",textField(2,L"first")))},
                          {L"B",tabs(3,{{L"Outer",label(L"Empty")},{L"Inner",textField(4,L"second")}})}});
        std::vector<Id> changes;
        f.onChange=[&](FormView&,Id id){changes.push_back(id);};
        require(supportsDesktopForm(f),"root and nested tabs are supported");
        auto view=mountDesktopForm(std::move(f),host);
        view->focus(2);
        view->setTextSilently(2,L"draft");
        view->setSelectedIndex(1,1);
        require(changes.empty() && host.content.items.at(host.focused).selected,"silent switch rescues hidden focus");
        view->setSelectedIndex(1,9);
        require(view->selectedIndex(1)==1 && view->text(2)==L"draft","invalid index and hidden draft");
        view->setSelectedIndex(1,0);
        view->focus(4);
        require(view->selectedIndex(1)==1 && view->selectedIndex(3)==1 && changes.empty() &&
                host.content.items.at(host.focused).text=="second","focus reveals both ancestor tabs");
        host.activate(0);
        require(changes==std::vector<Id>{1} && view->selectedIndex(1)==0 && view->text(2)==L"draft",
                "user selection notifies once and preserves the draft");
        return 0;
    } catch (const std::exception& e) {std::cerr<<e.what()<<'\n'; return 1;}
}
