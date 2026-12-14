#include "xn/extensions/drawing.hpp"
#include <algorithm>
#include <cmath>

namespace xn::drawing {
namespace {
Point operator+(Point a,Point b){return {a.x+b.x,a.y+b.y};}
Point operator-(Point a,Point b){return {a.x-b.x,a.y-b.y};}
Point operator*(Point a,double f){return {a.x*f,a.y*f};}
double length(Point a){return std::hypot(a.x,a.y);}
bool valid(Point a){return std::abs(a.x)<=1e7 && std::abs(a.y)<=1e7;}
std::vector<Point> ring(Point p,double x,double y,double scale) {
    std::vector<Point> points;
    if (!valid(p) || !(x>0 && y>0 && x<=1e7 && y<=1e7)) return points;
    int count=4*int(std::clamp(std::ceil(std::sqrt(std::max(x,y)*scale*2)),3.,512.));
    for (int i=0;i<count;++i) {
        double a=i*6.283185307179586/count;
        points.push_back({p.x+x*std::cos(a),p.y+y*std::sin(a)});
    }
    return points;
}
}
void Painter::polygon(const std::vector<Point>& p,ui::Color c) {
    if (p.size()<3 || width_<=0 || height_<=0 || !std::all_of(p.begin(),p.end(),valid)) return;
    double lo=height_,hi=0;
    for (auto v:p) {lo=std::min(lo,v.y);hi=std::max(hi,v.y);}
    std::vector<double> hits;
    for (int y=std::max(0,int(std::floor(lo)));y<std::min(double(height_),hi);++y) {
        hits.clear();
        auto a=p.back();
        for (auto b:p) {
            if ((a.y>y+.5)!=(b.y>y+.5)) hits.push_back(a.x+(y+.5-a.y)*(b.x-a.x)/(b.y-a.y));
            a=b;
        }
        std::sort(hits.begin(),hits.end());
        for (size_t i=1;i<hits.size();i+=2) {
            int l=std::max(0,int(std::ceil(hits[i-1]-.5))),r=std::min(width_,int(std::ceil(hits[i]-.5)));
            if (r>l) canvas_.fill(l,y,r-l,1,c);
        }
    }
}
void Painter::ellipse(Point p,double x,double y,ui::Color color){polygon(ring(p,x,y,canvas_.pixelScale()),color);}
void Painter::ellipse(Point p,double x,double y,const Stroke& s){polyline(ring(p,x,y,canvas_.pixelScale()),s,true);}
void Painter::polyline(const std::vector<Point>& path,const Stroke& s,bool closed) {
    if (path.size()<2 || !(s.width>0 && s.width<=1e6) || !std::all_of(path.begin(),path.end(),valid)) return;
    for (double d:s.dashes) if (!(d>=.01 && std::isfinite(d))) return;
    const double r=s.width/2;
    auto cap=[&](Point p,Point tangent,Point normal){
        if (s.cap==Cap::round) ellipse(p,r,r,s.color);
        if (s.cap==Cap::square) polygon({p+normal,p-normal,p-normal+tangent,p+normal+tangent},s.color);
    };
    auto join=[&](Point p,Point a,Point b){
        if (s.join==Join::round) {ellipse(p,r,r,s.color);return;}
        if (a.x*b.y>a.y*b.x) {a=a*(-1);b=b*(-1);}
        Point m=a+b;
        double n=length(m);
        if (s.join==Join::miter && n>=.5*r)
            polygon({p,p+a,p+m*(2*r*r/(n*n)),p+b},s.color);
        else polygon({p,p+a,p+b},s.color);
    };
    size_t dash=0;
    double left=s.dashes.empty()?1e100:s.dashes[0];
    bool on=true,connected=false,started=false;
    Point prev{},last{},end{},first{},startT{};
    for (size_t i=1;i<path.size()+size_t(closed);++i) {
        Point a=path[i-1],b=path[i%path.size()];
        double len=length(b-a);
        if (len<1e-8) continue;
        Point dir=(b-a)*(1/len),t=dir*r,n={-t.y,t.x};
        for (double pos=0;pos<len;) {
            double take=std::min(len-pos,left);
            Point u=a+dir*pos,v=a+dir*(pos+take);
            if (on) {
                if (connected) join(u,prev,n);
                else if (closed && !started) {first=n;startT=t;}
                else cap(u,t*(-1),n);
                polygon({u+n,v+n,v-n,u-n},s.color);
                started=connected=true;prev=n;last=t;end=v;
            }
            pos+=take;left-=take;
            if (left<=1e-8 && !s.dashes.empty()) {
                if (on) {cap(v,t,n);connected=false;}
                on=!on;dash=(dash+1)%s.dashes.size();left=s.dashes[dash];
            }
        }
    }
    if (closed && connected) join(end,prev,first);
    else if (closed && started) cap(path.front(),startT*(-1),first);
    else if (connected) cap(end,last,prev);
}
}
