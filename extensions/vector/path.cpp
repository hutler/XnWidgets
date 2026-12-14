#include "xn/extensions/vector.hpp"
#include <utility>

namespace xn::vg {
Transform Transform::operator*(Transform m) const {
    const auto t=apply({m.tx,m.ty});
    return {a*m.a+c*m.b,b*m.a+d*m.b,a*m.c+c*m.d,b*m.c+d*m.d,t.x,t.y};
}
Transform Transform::rotate(double angle) {
    const auto x=std::cos(angle), y=std::sin(angle);
    return {x,y,-y,x,0,0};
}
std::optional<Transform> Transform::inverse() const {
    const double det=a*d-b*c;
    if (!std::isfinite(det) || det==0) return {};
    Transform t{d/det,-b/det,-c/det,a/det,(c*ty-d*tx)/det,(b*tx-a*ty)/det};
    for (double v:{t.a,t.b,t.c,t.d,t.tx,t.ty}) if (!std::isfinite(v)) return {};
    return t;
}

Path& Path::moveTo(Point p) {
    contours.push_back({{{p}},false});
    return *this;
}
static bool active(const Path& p) {
    return !p.contours.empty() && !p.contours.back().closed && !p.contours.back().nodes.empty();
}
Path& Path::lineTo(Point p) {
    if (!active(*this)) return moveTo(p);
    contours.back().nodes.push_back({p});
    return *this;
}
Path& Path::cubicTo(Point c1,Point c2,Point p) {
    if (!active(*this)) return moveTo(p);
    auto& nodes=contours.back().nodes;
    const auto start=nodes.back().position;
    nodes.back().out={c1.x-start.x,c1.y-start.y};
    nodes.push_back({p,{c2.x-p.x,c2.y-p.y}});
    return *this;
}
Path& Path::quadraticTo(Point c,Point p) {
    if (!active(*this)) return moveTo(p);
    auto s=contours.back().nodes.back().position;
    return cubicTo({(s.x+2*c.x)/3,(s.y+2*c.y)/3},{(p.x+2*c.x)/3,(p.y+2*c.y)/3},p);
}
Path& Path::close() {
    if (!active(*this)) return *this;
    auto& c=contours.back();
    auto& nodes=c.nodes;
    auto& first=nodes.front();
    const auto& last=nodes.back();
    if (nodes.size()>1 && std::abs(last.position.x-first.position.x)<1e-10 &&
        std::abs(last.position.y-first.position.y)<1e-10) {
        first.in=last.in;
        nodes.pop_back();
    }
    c.closed=true;
    return *this;
}
static constexpr double halfPi=1.5707963267948966;
Path& Path::arc(Point center,double rx,double ry,double start,double sweep) {
    if (!(rx>0 && ry>0) || !std::isfinite(start) || !std::isfinite(sweep) || !sweep) return *this;
    sweep=std::clamp(sweep,-4*halfPi,4*halfPi);
    const int steps=(std::max)(1,int(std::ceil(std::abs(sweep)/halfPi)));
    const double step=sweep/steps, k=4*std::tan(step/4)/3;
    auto at=[&](double angle,double tangent=0.) {
        return Point{center.x+rx*(std::cos(angle)-tangent*std::sin(angle)),
                     center.y+ry*(std::sin(angle)+tangent*std::cos(angle))};
    };
    auto p=at(start);
    if (!active(*this)) moveTo(p);
    else {
        const auto q=contours.back().nodes.back().position;
        if (std::hypot(q.x-p.x,q.y-p.y)>1e-10) lineTo(p);
    }
    for (int i=0;i<steps;++i) {
        const double a=start+step*i, b=start+step*(i+1);
        cubicTo(at(a,k),at(b,-k),at(b));
    }
    return *this;
}
Path& Path::ellipse(Point center,double rx,double ry) {
    if (!(rx>0 && ry>0)) return *this;
    return moveTo({center.x+rx,center.y}).arc(center,rx,ry,0,4*halfPi).close();
}
Path& Path::roundedRect(Rect r,double radius) {
    if (!(r.width>0 && r.height>0)) return *this;
    const double x=r.x+r.width, y=r.y+r.height;
    const double k=(std::min)({radius,r.width/2,r.height/2});
    if (!(k>0)) return moveTo({r.x,r.y}).lineTo({x,r.y}).lineTo({x,y}).lineTo({r.x,y}).close();
    return moveTo({x-k,r.y}).arc({x-k,r.y+k},k,k,-halfPi,halfPi)
        .arc({x-k,y-k},k,k,0,halfPi).arc({r.x+k,y-k},k,k,halfPi,halfPi)
        .arc({r.x+k,r.y+k},k,k,2*halfPi,halfPi).close();
}

Paint Paint::solid(ui::Color rgb,std::uint8_t alpha) {
    Paint p;
    p.kind=Kind::solid;
    p.color={rgb,alpha};
    return p;
}
Paint Paint::linear(Point a,Point b,std::vector<Stop> stops) {
    return {Kind::linear,{},a,b,std::move(stops)};
}
Paint Paint::radial(Point center,double radius,std::vector<Stop> stops) {
    return {Kind::radial,{},center,{center.x+radius,center.y},std::move(stops)};
}
}
