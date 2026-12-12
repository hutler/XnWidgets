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
                            numberField(6,0,{-2,2,.25}),comboBox(7,{L"Same",L"Same",L"Third"},1),comboBox(8,{}),colorPicker(9,L"Accent",0),colorPicker(10,L"Ink",0xffffff)})}})}});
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
        host.stepEditor(field,-1); // Up increments numeric fields.
        view->setTextSilently(6,L"1,75");
        host.stepEditor(field,-1);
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
        changes.clear();
        view->setSelectedIndex(1,0);
        view->setColorValue(9,0xff123456);
        require(view->colorValue(9)==0x123456u && view->colorValue(10)==0xffffffu && !view->colorValue(7) &&
                changes.empty(),"silent 24-bit update on a hidden picker");
        view->focus(9);
        const int hex=host.focused;
        require(host.content.items[hex].editable && host.content.items[hex].text=="#123456","focus reveals exact hex field");
        host.edited(hex,"#00xx77");
        require(view->colorValue(9)==0x123456u && changes.empty(),"invalid draft is local");
        host.edited(hex,"#000000");
        host.edited(hex,"#000000");
        require(view->colorValue(9)==0u && changes==std::vector<Id>{9},"black is a valid color and repeats are silent");
        host.slide(hex+2,0x12);
        host.slide(hex+4,0x34);
        host.slide(hex+6,0x56);
        require(host.content.items[hex].text=="#123456" && view->colorValue(9)==0x123456u &&
                view->colorValue(10)==0xffffffu && changes==std::vector<Id>{9,9,9,9},"independent RGB channels notify once");
        host.edited(hex,"#F");
        host.editFinished(hex);
        view->setEnabled(9,false);
        host.slide(hex+2,0xff);
        require(host.content.items[hex].text=="#123456" && !host.content.items[hex+2].enabled &&
                changes.size()==4,"unfinished input is restored and a disabled picker keeps its value");
        Form layout;
        layout.padding=0;
        layout.content=scrollArea(column({
            flow({button(11,L"one"),button(12,L"two"),button(13,L"three")},4),
            section(14,L"Fields",propertyGrid({{L"Caption",textField(15,L"value")}},66,3)),
            grid(2,{checkBox(16,L"Check",false),radioButton(17,L"A",true,true),
                    radioButton(18,L"B",false),radioButton(19,L"C",true,true)},4),
            progressBar(20,25)
        },3),100);
        changes.clear();
        layout.onChange=[&](FormView&,Id id){changes.push_back(id);};
        require(supportsDesktopForm(layout),"containers and controls supported");
        auto layoutView=mountDesktopForm(std::move(layout),host);
        auto& c=host.content;
        c.arrange(305,240);
        require(c.items[2].top==c.items[0].top,"three buttons fit on a line");
        c.arrange(195,120);
        require(c.items[2].top>c.items[0].top && c.items[3].top>=c.items[2].top+c.items[2].height,
                "wrapped flow reserves space for the next section");
        require(c.items[4].width==66 && c.items[5].left==69,"property grid aligns editor after label");
        require(c.items[6].top==c.items[7].top && c.items[8].top>c.items[6].top,"grid preserves two columns");
        layoutView->focus(15);
        layoutView->setChecked(14,false);
        require(!c.items[5].visible && host.focused==3 && changes.empty(),"collapse rescues editor focus silently");
        layoutView->focus(15);
        require(layoutView->checked(14) && c.items[5].visible && layoutView->text(15)==L"value","focus expands containing section");
        host.activate(8);
        require(!layoutView->checked(17) && layoutView->checked(18) && layoutView->checked(19),"radio groups stay independent");
        host.activate(6);
        layoutView->setChecked(16,false);
        layoutView->setProgressValue(20,130);
        require(!layoutView->checked(16) && layoutView->progressValue(20)==100 && changes==std::vector<Id>{18,16},
                "user activation notifies and programmatic updates are silent");
        Form single;
        single.content=textField(30,L"Root field");
        require(supportsDesktopForm(single),"a standalone control can be the form root");
        Form wrapping;
        wrapping.padding=0;
        wrapping.content=flow({button(31,L"One"),button(32,L"Two"),button(33,L"Three")},4);
        auto wrappingView=mountDesktopForm(std::move(wrapping),host);
        require(c.preferredHeight(120)==3*32+2*4 && c.preferredHeight(300)==32,"auto height uses the available width");
        return 0;
    } catch (const std::exception& e) {std::cerr<<e.what()<<'\n'; return 1;}
}
