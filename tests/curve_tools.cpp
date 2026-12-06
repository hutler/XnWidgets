#include "xn/extensions/curves.hpp"
#include "xn/extensions/gradient.hpp"
#include "xn/extensions/range_slider.hpp"
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
using namespace xn;
using namespace xn::dock;
void check(bool valid,const char* why) {if (!valid) throw std::runtime_error(why);}
SurfaceInput pointer(InputKind type,int x,int y) {
    return {type,x,y,436,256,type==InputKind::move ? MouseButton::none : MouseButton::primary};
}
void checkCurve() {
    curves::Cubic c;
    check(c.setHandle(0,{1,1.5}) && c.setHandle(1,{0,-.5}),"crossed handles and overshoot");
    check(!c.setHandle(2,{0,0}) && !c.setHandle(0,{0,std::numeric_limits<double>::quiet_NaN()}),"reject invalid handles");
    for (double t:{0.,.11,.31,.53,.73,1.}) {
        const auto p=c.point(t);check(std::abs(c.valueAt(p.x)-p.y)<1e-8,"time maps to y at x");
    }
    curves::Editor editor; auto surface=editor.surface();
    int edits=0; editor.onEdit=[&](const auto&,const auto&){++edits;};
    // At 436x256 the first default handle maps to (186,178).
    auto press=pointer(InputKind::down,186,178),up=pointer(InputKind::up,186,178);
    check(surface.onInput(press) && surface.onInput(up) && !edits,"click selects without editing");
    surface.onInput(press);surface.onInput(pointer(InputKind::move,240,130));surface.onInput({InputKind::cancel});
    check(!edits && editor.value().handles()[0].x==.42,"cancel restores curve");
    surface.onInput(press);surface.onInput(pointer(InputKind::up,240,130));
    check(edits==1 && editor.value().handles()[0].x>.5,"one edit per gesture");
    surface.onInput(pointer(InputKind::down,40,246));
    check(edits==2 && std::abs(editor.value().valueAt(.27)-.27)<1e-8,"linear preset");
}
void checkGradient() {
    gradient::Ramp ramp;
    check(ramp.setColor(1,{0,0}) && ramp.setColor(2,{0xffffff,1}),"endpoint colors");
    const auto middle=ramp.sample(.5);
    check(middle.rgb==0x808080 && middle.alpha==.5,"RGBA interpolation");
    const auto id=ramp.add(.3,{0xff0000,.5});
    check(id && !ramp.add(.3,{0}) && ramp.move(id,.8) && !ramp.erase(1) && !ramp.move(2,.5),"stable editable interior stops");
    gradient::Editor e; e.setValue(ramp); auto surface=e.surface();
    int edits=0; e.onEdit=[&](const auto&,const auto&){++edits;};
    surface.onInput(pointer(InputKind::doubleClick,218,36)); check(edits==1 && e.value().stops().size()==4,"insert stop");
    surface.onInput(pointer(InputKind::down,218,64)); surface.onInput(pointer(InputKind::move,267,64));
    surface.onInput({InputKind::cancel}); check(edits==1,"discard stop preview");
    surface.onInput(pointer(InputKind::down,218,64)); surface.onInput(pointer(InputKind::up,267,64));
    check(edits==2 && e.value().stops()[1].position>.6,"move selected stop");
    surface.onInput(pointer(InputKind::down,80,170));surface.onInput(pointer(InputKind::up,80,170));
    check(edits==3 && e.value().stops()[1].color.alpha==0,"edit selected alpha");
    SurfaceInput del{InputKind::key};del.key=Key::erase;del.width=436;del.height=256;
    surface.onInput(del);check(edits==4 && e.value().stops().size()==3,"delete selected stop");
}
void checkRange() {
    range::Slider slider; check(slider.setValue({.25,.75}),"set interval");
    int edits=0;slider.onEdit=[&](auto,auto){++edits;};
    auto s=slider.surface();
    s.onInput(pointer(InputKind::down,117,43));s.onInput(pointer(InputKind::move,560,43));
    check(std::abs(slider.displayed().first-.74)<1e-10 && slider.value().first==.25,"clamped edge preview");
    check(!slider.setValue({2,-1}),"invalid setter");
    s.onInput({InputKind::cancel});check(!edits && slider.displayed().first==.25,"cancel interval");
    s.onInput(pointer(InputKind::down,210,43));s.onInput(pointer(InputKind::up,640,43));
    check(edits==1 && slider.value().first==.5 && slider.value().last==1,"pan retains span at boundary");
    s.onInput(pointer(InputKind::down,420,43));s.onInput(pointer(InputKind::up,330,43));
    check(edits==2 && slider.value().last<.8,"resize right edge");
    s.onInput(pointer(InputKind::doubleClick,210,43));
    check(edits==3 && slider.value().first==0 && slider.value().last==1,"reset");
}
}
int main() {
    try {checkCurve();checkGradient();checkRange();}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
