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
                          {L"B",tabs(3,{{L"Outer",label(L"Empty")},{L"Inner",column({textField(4,L"second"),slider(5,-90000,90000,0),
                            numberField(6,0,{-2,2,.25}),comboBox(7,{L"Same",L"Same",L"Third"},1),comboBox(8,{})})}})}});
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
        changes.clear();
        view->setSliderValue(5,100000);
        view->setTextSilently(6,L"-");
        require(changes.empty() && view->sliderValue(5)==90000 && !view->number(6) &&
                !view->sliderValue(4),"hidden numeric drafts and silent slider clamping");
        view->focus(5);
        const auto slider=host.focused;
        host.slide(slider,80001);
        host.slide(slider,80001);
        require(view->sliderValue(5)==80001 && changes==std::vector<Id>{5},"one change per distinct integer");
        view->focus(6);
        const auto field=host.focused;
        require(!host.content.items[field+1].enabled && !host.content.items[field+2].enabled,
                "incomplete numeric drafts disable both step buttons");
        host.stepNumber(field,1);
        view->setTextSilently(6,L"1,75");
        host.stepNumber(field,1);
        require(view->number(6)==2 && !host.content.items[field+2].enabled &&
                changes==std::vector<Id>{5,6},"a bounded decimal step publishes the value exactly once");
        changes.clear();
        view->setSelectedIndex(1,0);
        require(view->selectedIndex(7)==1 && view->selectedIndex(8)==-1,"combo initial selection");
        view->setSelectedIndex(7,9);
        require(view->selectedIndex(7)==-1 && changes.empty(),"invalid combo index clears silently");
        view->setSelectedIndex(7,2);
        view->focus(7);
        const int combo=host.focused;
        require(host.content.items[combo].text=="Third","hidden combo retains its selection");
        host.choose(combo,1);
        host.choose(combo,1);
        view->setEnabled(7,false);
        host.choose(combo,0);
        require(view->selectedIndex(7)==1 && changes==std::vector<Id>{7},"one notification per committed choice");
        return 0;
    } catch (const std::exception& e) {std::cerr<<e.what()<<'\n'; return 1;}
}
