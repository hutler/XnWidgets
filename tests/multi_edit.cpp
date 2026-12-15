#include "xn/extensions/multi_edit.hpp"
#include "xn/extensions/testing.hpp"
#include <iostream>
#include <limits>
#include <map>
#include <stdexcept>

namespace {
using namespace xn;
using namespace xn::multi_edit;
void require(bool ok,const char* why) { if (!ok) throw std::runtime_error(why); }

void checkFields() {
    enum { layer=1, amount, title, display, identity };
    int reads=0, writes=0, events=0;
    std::wstring current=L"Light";
    ui::PropertyBinding<std::wstring> binding{
        [&]{++reads; return current;},
        [&](const std::wstring& value){++writes; current=value; return true;},
        [](const std::wstring& value){return value==L"Locked" ? L"Locked layer" : L"";}
    };
    auto choices=ui::choiceProperty(layer,L"Layer",binding,{L"Main",L"Light",L"Locked"});
    ui::PropertySet fields({choices,ui::textProperty(title,L"Name",binding),
        ui::numberProperty(amount,L"Size",{[]{return 1.;},[](double){return true;}},{0.,10.,1.})});
    auto invalid=[&](auto make) {
        try {make();} catch (const std::invalid_argument&) {return true;}
        return false;
    };
    require(invalid([&]{fields.categories({{identity,L"Name",{title}},{display,L"A",{layer,title,amount}}});}) &&
            invalid([&]{fields.categories({{layer,L"A",{title,layer,amount}}});}) &&
            invalid([&]{fields.categories({{identity,L"A",{layer}}});}) &&
            invalid([&]{fields.categories({{display,L"A",{layer,title,99}}});}) &&
            invalid([&]{ui::choiceProperty(layer,L"A",binding,{});}) &&
            invalid([&]{ui::choiceProperty(layer,L"A",binding,{L"X",L"X"});}),"invalid categories and choices");
    ui::Form form;
    form.content=fields.categories({{identity,L"Identity",{title},false},{display,L"Display",{layer,amount}}});
    form.onChange=[&](ui::FormView&,int){++events;};
    testing::Session session(std::move(form));
    auto& view=session.view();
    fields.load(view);
    require(!view.checked(identity) && view.checked(display) && view.selectedIndex(layer)==1 &&
            !events && !writes && !fields.editText(layer,L"Main",&view),"silent load and no text bypass");
    view.setSelectedIndex(layer,2);
    require(fields.edit(view,layer)==L"Locked layer" && view.selectedIndex(layer)==2 && !writes,"rejected single choice");
    view.setSelectedIndex(layer,0);
    require(fields.edit(view,layer)==L"" && current==L"Main" && writes==1,"single choice");
    current=L"Unknown";
    fields.load(view);
    require(view.selectedIndex(layer)==-1 && !fields.edit(view,layer)->empty() && writes==1,"unlisted option");
    reads=writes=0;
    History history;
    std::map<int,std::wstring> data{{40,L"Main"},{70,L"Light"}};
    bool reject=true;
    Editor group(history,{
        [&](int id,int field)->std::optional<Value>{
            if (field==amount) return 1.;
            return data.at(id);
        },
        [&](int field,const Changes& changes){
            if (reject || field!=layer || changes.size()!=2) return false;
            for (const auto& change:changes) data.at(change.object)=std::get<std::wstring>(change.after);
            ++writes;
            return true;
        },
        [](int id,int field,const Value& value){
            return field==layer && id==70 && std::get<std::wstring>(value)==L"Locked" ? L"Light is locked" : L"";
        }
    });
    require(group.select({40,70}),"select pair");
    auto snapshot=group.inspect(layer);
    require(snapshot.load(view,fields) && view.selectedIndex(layer)==-1 && !reads && !writes && !events,
            "mixed choice skips single-object callbacks");
    require(group.commit(snapshot,fields,view).error==Error::invalid && !history.canUndo(),"blank choice cannot commit");
    view.setSelectedIndex(layer,2);
    auto result=group.commit(snapshot,fields,view);
    require(result.error==Error::invalid && result.object==70 && result.message==L"Light is locked" &&
            view.selectedIndex(layer)==2 && !history.canUndo() && !writes,"rejected option and message retained");
    view.setSelectedIndex(layer,0);
    result=group.commit(snapshot,fields,view);
    require(result.error==Error::rejected && !result.message.empty() && view.selectedIndex(layer)==0 &&
            !history.canUndo() && !writes,"writer refusal leaves draft");
    reject=false;
    require(group.commit(snapshot,fields,view) && data.at(70)==L"Main" && writes==1 && !reads &&
            group.commit(snapshot,fields,view).error==Error::stale,"corrected draft commits once");
    require(group.select({70}) && history.undo() && !history.canUndo() && data.at(40)==L"Main" &&
            data.at(70)==L"Light" && history.redo() && data.at(70)==L"Main","one history entry");
    auto numeric=group.inspect(amount);
    view.setTextSilently(amount,L"11");
    require(group.commit(numeric,fields,view).error==Error::invalid && view.text(amount)==L"11","group numeric range");
    require(group.select({}) && group.inspect(layer).load(view,fields) && view.selectedIndex(layer)==-1 &&
            !events && !reads,"clear missing selection silently");
}

void test() {
    enum { visible=1, name, scale, special };
    struct Object { bool visible; std::wstring name; double scale; };
    std::map<int,Object> objects{{10,{true,L"First",1}},{20,{false,L"Second",1}},{30,{true,L"Third",1}}};
    History history;
    int writes=0, locked=0;
    bool reject=false;
    Editor editor(history,{
        [&](int id,int field) -> std::optional<Value> {
            if (!objects.count(id)) return {};
            auto& o=objects.at(id);
            if (field==visible) return o.visible;
            if (field==name) return o.name;
            if (field==scale) return o.scale;
            if (field==special && id!=30) return true;
            return {};
        },
        [&](int field,const Changes& changes) {
            if (reject) return false;
            ++writes;
            for (auto& c:changes) {
                auto& o=objects.at(c.object);
                if (field==visible) o.visible=std::get<bool>(c.after);
                if (field==name) o.name=std::get<std::wstring>(c.after);
                if (field==scale) o.scale=std::get<double>(c.after);
            }
            return true;
        },
        [&](int id,int,const Value&)->std::wstring { return id==locked ? L"Locked" : L""; }
    });
    require(editor.inspect(visible).state()==State::empty &&
            editor.commit(editor.inspect(visible),true).error==Error::empty,"empty selection");
    require(editor.select({10,20,30}) && !editor.select({10,10}) && !editor.select({30,0}),"valid stable keys");
    const auto flags=editor.inspect(visible);
    require(!flags.common() && flags.state()==State::mixed && editor.inspect(name).state()==State::mixed &&
            editor.inspect(special).state()==State::unavailable,"intersection and mixed values");
    auto sizes=editor.inspect(scale);
    require(sizes.common() && std::get<double>(*sizes.common())==1 && editor.commit(sizes,1.0) &&
            writes==0 && !history.canUndo(),"reading and unchanged writes are silent");
    require(editor.commit(sizes,std::numeric_limits<double>::infinity()).error==Error::invalid &&
            editor.commit(flags,1.0).error==Error::typeMismatch,"reject wrong values");
    const auto draft=editor.inspect(name);
    locked=30;
    auto refusal=editor.commit(draft,std::wstring(L"Shared"));
    require(refusal.error==Error::invalid && refusal.object==30 && refusal.message==L"Locked" &&
            writes==0 && !history.canUndo() && objects.at(10).name==L"First","validate whole group before applying");
    locked=0;
    reject=true;
    require(editor.commit(flags,true).error==Error::rejected && !history.canUndo(),"atomic writer declined");
    reject=false;
    require(editor.commit(flags,true) && writes==1 && objects.at(20).visible,"one batch");
    require(editor.commit(draft,std::wstring(L"Late")).error==Error::stale,"old snapshot");
    require(editor.select({30}) && history.undo() && writes==2 && !objects.at(20).visible &&
            objects.at(10).visible && objects.at(30).visible && !history.canUndo(),"one undo targets original IDs");
    require(history.redo() && writes==3 && objects.at(20).visible,"redo");
    auto old=editor.inspect(name);
    editor.select({10,20,30});
    editor.select({30});
    require(editor.commit(old,std::wstring(L"Late")).error==Error::stale,"selection changed away and back");
    editor.select({10,20,30});
    auto names=editor.inspect(name);
    objects.at(20).name=L"External";
    require(editor.commit(names,std::wstring(L"Late")).error==Error::stale &&
            objects.at(10).name==L"First" && writes==3,"concurrent property change");
    names=editor.inspect(name);
    auto missing=objects.extract(20);
    require(editor.commit(names,std::wstring(L"Late")).error==Error::unavailable && !history.undo() &&
            history.canUndo() && writes==3,"removed object prevents partial edit or undo");
    objects.insert(std::move(missing));
    require(history.undo() && !objects.at(20).visible,"retry undo after restore");
    require(editor.commit(editor.inspect(name),std::wstring(L"Shared")) && !history.canRedo() &&
            editor.inspect(name).state()==State::uniform,"new transaction");
    require(history.undo() && objects.at(10).name==L"First" && objects.at(20).name==L"External" &&
            objects.at(30).name==L"Third","distinct values restored");
    require(editor.commit(editor.inspect(scale),2.5) && objects.at(30).scale==2.5 &&
            history.undo() && objects.at(10).scale==1,"numeric batch");
}
}
int main() {
    try { test(); checkFields(); }
    catch (const std::exception& e) {std::cerr<<e.what()<<'\n'; return 1;}
}
