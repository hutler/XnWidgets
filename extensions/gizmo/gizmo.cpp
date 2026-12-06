#include "xn/extensions/gizmo.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace xn::gizmo {
namespace {
constexpr double tau=6.2831853071795864769;
constexpr double handleStart=.16, hitRadius=.075;
Vec3 add(Vec3 a,Vec3 b) {return {a.x+b.x,a.y+b.y,a.z+b.z};}
Vec3 sub(Vec3 a,Vec3 b) {return {a.x-b.x,a.y-b.y,a.z-b.z};}
Vec3 mul(Vec3 a,double k) {return {a.x*k,a.y*k,a.z*k};}
double dot(Vec3 a,Vec3 b) {return a.x*b.x+a.y*b.y+a.z*b.z;}
Vec3 cross(Vec3 a,Vec3 b) {return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
double length(Vec3 a) {return std::hypot(a.x,a.y,a.z);}
bool finite(Vec3 a) {return std::isfinite(a.x) && std::isfinite(a.y) && std::isfinite(a.z);}
bool valid(const Frame& f) {
    if (!finite(f.pivot) || !std::isfinite(f.size) || f.size<=0) return false;
    for (int i=0;i<3;++i) {
        if (!finite(f.axes[i]) || std::abs(dot(f.axes[i],f.axes[i])-1)>1e-5) return false;
        for (int j=0;j<i;++j) if (std::abs(dot(f.axes[i],f.axes[j]))>1e-5) return false;
    }
    return true;
}
bool normalize(Ray& r) {
    const double n=length(r.direction);
    if (!finite(r.origin) || !std::isfinite(n) || n<=std::numeric_limits<double>::min()) return false;
    r.direction=mul(r.direction,1/n);
    return true;
}
struct Contact { double depth, along; Vec3 radial; };
// In ring mode intersect the ray with its plane. In axial modes solve the
// closest points on the ray and the infinite constraint line.
std::optional<Contact> contact(Operation op, Vec3 origin, Vec3 axis, Ray ray) {
    const Vec3 offset=sub(ray.origin,origin);
    const double cosine=dot(ray.direction,axis);
    Contact c{};
    if (op==Operation::rotate) {
        if (std::abs(cosine)<1e-4) return {};
        c.depth=-dot(offset,axis)/cosine;
        const Vec3 radial=add(offset,mul(ray.direction,c.depth));
        c.along=length(radial);
        if (c.along<=std::numeric_limits<double>::min() || !std::isfinite(c.along)) return {};
        c.radial=mul(radial,1/c.along);
    } else {
        const double denominator=1-cosine*cosine;
        if (denominator<1e-5) return {};
        const double along=dot(offset,axis);
        c.depth=(along*cosine-dot(offset,ray.direction))/denominator;
        c.along=along+cosine*c.depth;
    }
    if (c.depth<0 || !std::isfinite(c.depth) || !std::isfinite(c.along)) return {};
    return c;
}
struct Hit { Axis axis=Axis::none; Contact point{}; };
Hit pick(Operation op,const Frame& f,Ray ray) {
    Hit best;
    double bestDistance=std::numeric_limits<double>::infinity();
    for (int i=0;i<3;++i) {
        const auto axis=f.axes[i];
        auto c=contact(op,f.pivot,axis,ray);
        if (!c) continue;
        double distance;
        if (op==Operation::rotate) {
            distance=std::abs(c->along/f.size-1);
        } else {
            const double along=std::clamp(c->along/f.size,handleStart,1.)*f.size;
            const Vec3 target=add(f.pivot,mul(axis,along));
            const Vec3 offset=sub(target,ray.origin);
            const double depth=dot(offset,ray.direction);
            if (depth<0) continue;
            distance=length(sub(offset,mul(ray.direction,depth)))/f.size;
        }
        if (distance<=hitRadius && (distance<bestDistance-1e-9 ||
            (std::abs(distance-bestDistance)<=1e-9 && c->depth<best.point.depth))) {
            best={static_cast<Axis>(i),*c}; bestDistance=distance;
        }
    }
    return best;
}
double snapped(double displacement,double step) {
    if (step==0) return displacement;
    const auto ticks=displacement/step;
    return std::isfinite(ticks) ? std::round(ticks)*step : displacement;
}
}

void buildLines(Operation op,const Frame& f,std::vector<Line>& out) {
    out.clear();
    if (!valid(f)) return;
    constexpr int segments=64;
    out.reserve(op==Operation::rotate ? 3*segments : 39);
    for (int i=0;i<3;++i) {
        const Vec3 axis=f.axes[i], u=f.axes[(i+1)%3], v=f.axes[(i+2)%3];
        auto point=[&](double along,double side,double up) {
            return add(f.pivot,mul(add(mul(axis,along),add(mul(u,side),mul(v,up))),f.size));
        };
        auto line=[&](Vec3 a,Vec3 b){out.push_back({a,b,static_cast<Axis>(i)});};
        if (op==Operation::rotate) {
            const auto first=point(0,1,0);
            Vec3 previous=first;
            for (int j=1;j<=segments;++j) {
                const double a=tau*j/segments;
                const Vec3 next=j==segments ? first : point(0,std::cos(a),std::sin(a));
                line(previous,next); previous=next;
            }
        } else if (op==Operation::translate) {
            const auto tip=point(1,0,0);
            line(point(handleStart,0,0),tip);
            for (double side:{-.07,.07}) {
                line(point(.82,side,0),tip);
                line(point(.82,0,side),tip);
            }
        } else {
            line(point(handleStart,0,0),point(.88,0,0));
            for (double side:{-.06,.06}) for (double up:{-.06,.06}) {
                line(point(.88,side,up),point(1,side,up));
                for (double end:{.88,1.}) {
                    if (side<0) line(point(end,side,up),point(end,-side,up));
                    if (up<0) line(point(end,side,up),point(end,side,-up));
                }
            }
        }
    }
}
Axis hitTest(Operation op,const Frame& frame,Ray ray) {
    return valid(frame) && normalize(ray) ? pick(op,frame,ray).axis : Axis::none;
}
Vec3 Delta::applyToVector(Vec3 v) const {
    if (operation==Operation::translate) return v;
    const Vec3 axial=mul(direction,dot(direction,v));
    if (operation==Operation::scale) return add(v,mul(axial,amount-1));
    const Vec3 planar=sub(v,axial);
    return add(axial,add(mul(planar,std::cos(amount)),mul(cross(direction,planar),std::sin(amount))));
}
Vec3 Delta::applyToPoint(Vec3 initial) const {
    if (operation==Operation::translate) return add(initial,mul(direction,amount));
    return add(pivot,applyToVector(sub(initial,pivot)));
}
bool Manipulator::begin(Operation op,const Frame& f,Ray ray,double step) {
    if (edit_ || !valid(f) || !normalize(ray) || !std::isfinite(step) || step<0) return false;
    const auto hit=pick(op,f,ray);
    if (hit.axis==Axis::none) return false;
    edit_=Delta{op,hit.axis,f.pivot,f.axes[static_cast<int>(hit.axis)],op==Operation::scale ? 1. : 0.};
    start_=hit.point.along; previousRadial_=hit.point.radial;
    size_=f.size; step_=step; angle_=0;
    return true;
}
std::optional<Delta> Manipulator::update(Ray ray) {
    if (!edit_ || !normalize(ray)) return {};
    auto& d=*edit_;
    const auto c=contact(d.operation,d.pivot,d.direction,ray);
    if (!c) return {};
    double amount;
    if (d.operation==Operation::rotate) {
        if (c->along/size_<1e-6) return {};
        angle_+=std::atan2(dot(d.direction,cross(previousRadial_,c->radial)),dot(previousRadial_,c->radial));
        previousRadial_=c->radial;
        amount=snapped(angle_,step_);
    } else {
        const double travel=c->along-start_;
        amount=d.operation==Operation::scale ? std::max(.001,1+snapped(travel/size_,step_)) : snapped(travel,step_);
    }
    if (!std::isfinite(amount)) return {};
    d.amount=amount;
    return d;
}
std::optional<Delta> Manipulator::finish() {
    auto result=edit_;
    cancel();
    if (result) {
        const double identity=result->operation==Operation::scale ? 1 : 0;
        const double tolerance=1e-12*(result->operation==Operation::translate ? size_ : 1.);
        if (std::abs(result->amount-identity)<=tolerance) result.reset();
    }
    return result;
}
void Manipulator::cancel() { edit_.reset(); }
}
