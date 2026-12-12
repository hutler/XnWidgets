#include "xn/extensions/multi_edit.hpp"
#include <iostream>
#include <limits>
#include <map>
#include <stdexcept>

namespace {
using namespace xn;
using namespace xn::multi_edit;
void require(bool ok,const char* why) { if (!ok) throw std::runtime_error(why); }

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
    try { test(); }
    catch (const std::exception& e) {std::cerr<<e.what()<<'\n'; return 1;}
}
