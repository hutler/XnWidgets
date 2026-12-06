#include "xn/extensions/gizmo.hpp"
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
using namespace xn::gizmo;
constexpr double pi=3.14159265358979323846;
void require(bool ok,const char* why) { if (!ok) throw std::runtime_error(why); }
bool near(double a,double b) { return std::abs(a-b)<1e-8; }
bool near(Vec3 a,Vec3 b) { return near(a.x,b.x) && near(a.y,b.y) && near(a.z,b.z); }
Ray ortho(double x,double y) { return {{x,y,5},{0,0,-2}}; }
Ray cameraTo(Vec3 p) { return {{3,2,6},{p.x-3,p.y-2,p.z-6}}; }

void translation() {
    Frame f; Manipulator m;
    require(hitTest(Operation::translate,f,ortho(.75,0))==Axis::x,"pick X");
    require(hitTest(Operation::translate,f,ortho(0,.75))==Axis::y,"pick Y");
    require(hitTest(Operation::translate,f,cameraTo({0,0,.8}))==Axis::z,"perspective Z");
    require(hitTest(Operation::translate,f,ortho(0,0))==Axis::none,"pivot gap and axial degeneracy");
    require(!m.begin(Operation::translate,f,{{.75,0,5},{0,0,1}}),"behind ray");
    require(m.begin(Operation::translate,f,ortho(.75,0),.5),"capture");
    require(!m.begin(Operation::scale,f,ortho(.75,0)),"keep original capture");
    auto a=m.update(ortho(1.48,.5));
    require(a && near(a->amount,.5) && near(a->applyToPoint({2,3,4}),{2.5,3,4}),"snap constrained movement");
    require(near(a->applyToVector({1,2,3}),{1,2,3}),"translation preserves the basis");
    auto b=m.update(ortho(1.95,-.2));
    require(b && near(b->amount,1),"absolute displacement");
    require(!m.update({{}, {1,0,0}}),"temporarily parallel");
    auto done=m.finish();
    require(done && near(done->amount,1) && !m.finish() && m.activeAxis()==Axis::none,"single commit");
    require(m.begin(Operation::translate,f,ortho(.75,0)) && !m.finish(),"click without edit");
    require(m.begin(Operation::translate,f,ortho(.75,0)),"start cancelled drag");
    m.update(ortho(2,0)); m.cancel(); require(!m.finish() && !m.update(ortho(1,0)),"cancel");
    require(m.begin(Operation::translate,f,cameraTo({.7,0,0})),"perspective press");
    auto projected=m.update(cameraTo({1.7,0,0}));
    require(projected && near(projected->amount,1),"perspective constraint");
}
void rotation() {
    Manipulator m; Frame f; f.pivot={2,3,0};
    require(m.begin(Operation::rotate,f,ortho(3,3),pi/4) && m.activeAxis()==Axis::z,"ring hit");
    require(!m.update(ortho(2,3)),"singular pivot");
    for (int i=1;i<=5;++i) {
        double angle=i*pi/2;
        auto d=m.update(ortho(2+std::cos(angle),3+std::sin(angle)));
        require(d && near(d->amount,angle),"continuous unwrapped angle");
    }
    auto d=m.finish();
    require(d && near(d->applyToPoint({3,3,2}),{2,4,2}) && near(d->applyToPoint(f.pivot),f.pivot),"rotate about pivot");
    require(near(d->applyToVector({2,0,1}),{0,2,1}),"basis vector uses only the linear part");
    require(m.begin(Operation::rotate,f,ortho(3,3)),"reverse ring press");
    d=m.update(ortho(2,2)); require(d && near(d->amount,-pi/2),"signed rotation");
}
void scaleAndBasis() {
    Frame f; f.pivot={2,3,0}; f.size=2;
    f.axes={{{0,1,0},{-1,0,0},{0,0,1}}};
    Manipulator m;
    require(m.begin(Operation::scale,f,ortho(2,4.5),.25) && m.activeAxis()==Axis::x,"pick object X");
    auto d=m.update(ortho(2,5.6));
    require(d && near(d->amount,1.5) && near(d->direction,{0,1,0}),"local scale with snapping");
    require(near(d->applyToPoint({3,5,0}),{3,6,0}) && near(d->applyToPoint(f.pivot),f.pivot),"axial scale");
    d=m.update(ortho(2,-50)); require(d && d->amount>0,"positive scale");
    d=m.update(ortho(2,4.5)); require(d && near(d->amount,1) && !m.finish(),"back to identity");
}
void geometryAndInvalidInputs() {
    Frame f; f.pivot={9,-2,7};f.size=2;
    std::vector<Line> lines;
    for (auto op:{Operation::translate,Operation::rotate,Operation::scale}) {
        buildLines(op,f,lines);
        unsigned axes=0;
        for (auto& line:lines) {
            axes|=1u<<static_cast<unsigned>(line.axis);
            require(!near(line.from,line.to),"nonzero render primitives");
        }
        require(axes==7,"all three render axes");
    }
    Manipulator m;
    const auto nan=std::numeric_limits<double>::quiet_NaN();
    require(!m.begin(Operation::translate,f,{{},{nan,0,0}}) && !m.begin(Operation::translate,f,ortho(9,-1),-1),"invalid ray or step");
    f.axes[0]=f.axes[1];
    buildLines(Operation::rotate,f,lines);
    require(lines.empty() && hitTest(Operation::rotate,f,ortho(9,-1))==Axis::none,"invalid frame rejected consistently");
}
}
int main() {
    try {translation();rotation();scaleAndBasis();geometryAndInvalidInputs();}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
