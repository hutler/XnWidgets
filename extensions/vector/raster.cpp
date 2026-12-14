#include "xn/extensions/vector.hpp"
#include <utility>

namespace xn::vg {
namespace {
constexpr size_t edgeLimit=500000;
using Line=std::vector<Point>;
Point operator+(Point a,Point b) { return {a.x+b.x,a.y+b.y}; }
Point operator-(Point a,Point b) { return {a.x-b.x,a.y-b.y}; }
Point operator*(Point a,double t) { return {a.x*t,a.y*t}; }
Point normal(Point a) { return {-a.y,a.x}; }
double dot(Point a,Point b) { return a.x*b.x+a.y*b.y; }
double length(Point a) { return std::sqrt(dot(a,a)); }
bool valid(Point p) { return std::abs(p.x)<=1e10 && std::abs(p.y)<=1e10; }
double distance2(Point p,Point a,Point b) {
    auto u=b-a;
    if (dot(u,u)>0) a=a+u*std::clamp(dot(p-a,u)/dot(u,u),0.,1.);
    return dot(p-a,p-a);
}

// Subdivide in object space with a bound on the screen error. Measuring against
// the finite chord also catches collinear control points that double back.
bool flatten(Line& line,Point a,Point b,Point c,Point d,double error2,int depth=0) {
    if (line.size()>=edgeLimit) return false;
    if (distance2(b,a,d)<=error2 && distance2(c,a,d)<=error2) {
        if (length(d-line.back())>1e-12) line.push_back(d);
        return true;
    }
    if (depth>=20) return false;
    auto ab=(a+b)*.5, bc=(b+c)*.5, cd=(c+d)*.5;
    auto l=(ab+bc)*.5, r=(bc+cd)*.5, mid=(l+r)*.5;
    return flatten(line,a,ab,l,mid,error2,depth+1) && flatten(line,mid,r,cd,d,error2,depth+1);
}

struct Edge {
    Point a,b;
    bool crosses(double y) const { return (a.y<=y)!=(b.y<=y); }
    double x(double y) const { return a.x+(b.x-a.x)*((y-a.y)/(b.y-a.y)); }
    int direction() const { return b.y>a.y ? 1 : -1; }
};
using Edges=std::vector<Edge>;
struct Geometry {
    Transform transform;
    double tolerance;
    Edges fill,stroke;
    bool edge(Edges& dest,Point a,Point b) {
        if (fill.size()+stroke.size()>=edgeLimit) return false;
        a=transform.apply(a);
        b=transform.apply(b);
        if (!valid(a) || !valid(b)) return false;
        dest.push_back({a,b});
        return true;
    }
    // Orient every stroke polygon equally so the nonzero fill is their union.
    bool polygon(Line points) {
        double area=0;
        auto prev=points.back();
        for (auto p:points) {
            area+=dot(normal(prev-points[0]),p-points[0]);
            prev=p;
        }
        if (area<0) std::reverse(points.begin(),points.end());
        prev=points.back();
        for (auto p:points) {
            if (!edge(stroke,prev,p)) return false;
            prev=p;
        }
        return true;
    }
    bool disk(Point p,double radius) {
        const double angle=std::acos(std::clamp(1-tolerance/radius,0.,1.));
        if (angle<.0008) return false;
        const int steps=(std::max)(8,4*int(std::ceil(1.5707963267948966/angle)));
        Point prev=p+Point{radius,0};
        for (int i=1;i<=steps;++i) {
            const double a=i*6.283185307179586/steps;
            Point next=p+Point{std::cos(a),std::sin(a)}*radius;
            if (!edge(stroke,prev,next)) return false;
            prev=next;
        }
        return true;
    }
    bool outline(const Line& line,bool closed,const Shape& s) {
        const size_t n=line.size();
        const double radius=s.width*.5;
        auto direction=[&](size_t i) {
            Point d=line[(i+1)%n]-line[i];
            return d*(1/length(d));
        };
        for (size_t i=0;i<(closed ? n : n-1);++i) {
            auto a=line[i], b=line[(i+1)%n], dir=direction(i), v=normal(dir)*radius;
            if (!closed && s.cap==Cap::square) {
                if (!i) a=a-dir*radius;
                if (i==n-2) b=b+dir*radius;
            }
            if (!polygon({a-v,b-v,b+v,a+v})) return false;
            if (!i && !closed) continue;
            if (s.join==Join::round) {
                if (!disk(a,radius)) return false;
                continue;
            }
            auto u=normal(direction((i+n-1)%n))*radius;
            if (dot(u,dir)>0) { u=u*(-1); v=v*(-1); }
            const auto bisector=(u+v)*.5;
            const auto len2=dot(bisector,bisector);
            if (s.join==Join::miter && len2>=radius*radius/16) {
                if (!polygon({a,a+u,a+bisector*(radius*radius/len2),a+v})) return false;
            } else if (!polygon({a,a+u,a+v})) return false;
        }
        return closed || s.cap!=Cap::round || (disk(line.front(),radius) && disk(line.back(),radius));
    }
    bool build(const Shape& s) {
        if (s.stroke.kind!=Paint::Kind::none && !(s.width>=0 && s.width<=1e9)) return false;
        for (auto& c:s.path.contours) {
            const auto n=c.nodes.size();
            if (n<2) continue;
            Line line{c.nodes.front().position};
            for (size_t i=0;i<(c.closed ? n : n-1);++i) {
                auto& a=c.nodes[i];
                auto& b=c.nodes[(i+1)%n];
                if (!valid(a.position) || !valid(b.position) || !valid(a.out) || !valid(b.in)) return false;
                if (!flatten(line,a.position,a.position+a.out,b.position+b.in,b.position,tolerance*tolerance)) return false;
            }
            if (c.closed && line.size()>1 && length(line.front()-line.back())<1e-12) line.pop_back();
            if (line.size()<2) continue;
            if (s.fill.kind!=Paint::Kind::none && line.size()>=3) {
                auto prev=line.back();
                for (auto p:line) {
                    if (!edge(fill,prev,p)) return false;
                    prev=p;
                }
            }
            if (s.stroke.kind!=Paint::Kind::none && s.width>0 && !outline(line,c.closed,s)) return false;
        }
        return true;
    }
};

double tolerance(Transform t,double scale) {
    return .18/(scale*std::hypot(std::hypot(t.a,t.b),std::hypot(t.c,t.d)));
}
bool inside(int winding,FillRule rule) {
    return rule==FillRule::nonZero ? winding!=0 : winding%2!=0;
}
bool contains(const Edges& edges,Point p,FillRule rule) {
    int winding=0;
    for (auto& edge:edges) {
        if (distance2(p,edge.a,edge.b)<=1e-16) return true;
        if (edge.crosses(p.y) && edge.x(p.y)>p.x) winding+=edge.direction();
    }
    return inside(winding,rule);
}

struct Sample {
    double r,g,b,a; // Premultiplied components in [0,255], alpha in [0,1].
    Sample operator*(double k) const { return {r*k,g*k,b*k,a*k}; }
    Sample operator+(Sample p) const { return {r+p.r,g+p.g,b+p.b,a+p.a}; }
};
Sample sample(Ink ink,ui::Color current=0) {
    const auto rgb=ink.current ? current : ink.rgb;
    const auto a=ink.alpha/255.;
    return {((rgb>>16)&255)*a,((rgb>>8)&255)*a,(rgb&255)*a,a};
}
void over(std::uint32_t& dst,Sample src) {
    if (src.a<=0) return;
    if (dst>>24) src=src+sample({dst,std::uint8_t(dst>>24)})*(1-src.a);
    auto byte=[](double c){return std::uint32_t(std::clamp(c+.5,0.,255.));};
    auto alpha=byte(src.a*255);
    if (alpha) dst=(alpha<<24)|(byte(src.r/src.a)<<16)|(byte(src.g/src.a)<<8)|byte(src.b/src.a);
}

struct Brush {
    const Paint& paint;
    Transform inverse;
    ui::Color current;
    bool valid() const {
        if (paint.kind==Paint::Kind::solid) return true;
        if (!vg::valid(paint.start) || !vg::valid(paint.end) || paint.stops.empty()) return false;
        double prev=0;
        for (auto& stop:paint.stops) {
            if (!(stop.offset>=prev && stop.offset<=1)) return false;
            prev=stop.offset;
        }
        return true;
    }
    bool uniformRow() const {
        return paint.kind==Paint::Kind::solid ||
               (paint.kind==Paint::Kind::linear && paint.start.x==paint.end.x && !inverse.b);
    }
    Sample at(double x,double y) const {
        if (paint.kind==Paint::Kind::solid) return sample(paint.color,current);
        auto d=paint.end-paint.start, p=inverse.apply({x,y})-paint.start;
        const auto size=dot(d,d);
        const auto& stops=paint.stops;
        if (!size) return sample(stops.back().color,current);
        const double t=paint.kind==Paint::Kind::linear ? dot(d,p)/size : std::sqrt(dot(p,p)/size);
        auto it=std::upper_bound(stops.begin(),stops.end(),t,[](double v,Stop s){return v<s.offset;});
        if (it==stops.end()) return sample(stops.back().color,current);
        if (it==stops.begin()) return sample(it->color,current);
        auto& prev=*(it-1);
        double k=(t-prev.offset)/(it->offset-prev.offset);
        return sample(prev.color,current)*(1-k)+sample(it->color,current)*k;
    }
};

// Integrate horizontal coverage exactly at four subpixel scanlines. The active
// edge list keeps the inner loop independent of paths far from the current row.
bool draw(ui::IconRaster& image,Edges& edges,FillRule rule,const Brush& brush,Rect clip) {
    if (edges.empty() || clip.width<=0 || clip.height<=0) return true;
    if (!brush.valid()) return false;
    auto top=[](const Edge& e){return (std::min)(e.a.y,e.b.y);};
    std::sort(edges.begin(),edges.end(),[&](const Edge& a,const Edge& b){return top(a)<top(b);});
    std::vector<const Edge*> active;
    std::vector<std::pair<double,int>> hits;
    std::vector<double> coverage(image.width);
    auto next=edges.begin();
    const double right=clip.x+clip.width, bottom=clip.y+clip.height;
    const bool constant=brush.uniformRow();
    for (int y=int(clip.y);y<bottom;++y) {
        int begin=image.width, end=0;
        for (int sampleIndex=0;sampleIndex<4;++sampleIndex) {
            double sy=y+(sampleIndex+.5)/4;
            if (sy<clip.y || sy>=bottom) continue;
            while (next!=edges.end() && top(*next)<=sy) active.push_back(&*next++);
            hits.clear();
            size_t keep=0;
            for (auto e:active) if (e->crosses(sy)) {
                hits.emplace_back(e->x(sy),e->direction());
                active[keep++]=e;
            }
            active.resize(keep);
            std::sort(hits.begin(),hits.end());
            int winding=0;
            double left=0;
            for (auto [x,delta]:hits) {
                if (!inside(winding,rule)) left=(std::max)(clip.x,x);
                winding+=delta;
                if (inside(winding,rule)) continue;
                double last=(std::min)(x,right);
                if (left>=last) continue;
                int a=int(left), b=(std::min)(image.width,int(std::ceil(last)));
                begin=(std::min)(begin,a);
                end=(std::max)(end,b);
                for (int i=a;i<b;++i)
                    coverage[i]+=.25*((std::min)(last,i+1.)-(std::max)(left,double(i)));
            }
        }
        if (begin<end) {
            // A solid or a vertical gradient needs one sample per row. Opaque
            // interior pixels also need no readback or unpremultiplication.
            auto row=image.pixels.data()+size_t(y)*image.width;
            const auto ink=constant ? brush.at(begin+.5,y+.5) : Sample{};
            std::uint32_t opaque=0;
            if (ink.a==1) over(opaque,ink);
            for (int x=begin;x<end;++x) if (coverage[x]>0) {
                if (opaque && coverage[x]==1) row[x]=opaque;
                else over(row[x],(constant ? ink : brush.at(x+.5,y+.5))*coverage[x]);
                coverage[x]=0;
            }
        }
        if (next==edges.end() && active.empty()) break;
    }
    return true;
}

bool validClip(Rect r) {
    return valid({r.x,r.y}) && valid({r.width,r.height}) && r.width>=0 && r.height>=0;
}
} // namespace

ui::IconRaster rasterize(const Scene& scene,int width,int height,const Options& options) {
    if (width<=0 || height<=0 || width>16384 || height>16384 || std::int64_t(width)*height>16777216) return {};
    Rect clip{0,0,double(width),double(height)};
    if (options.clip) {
        auto r=*options.clip;
        if (!validClip(r)) return {};
        clip.x=std::clamp(r.x,0.,double(width));
        clip.y=std::clamp(r.y,0.,double(height));
        clip.width=std::clamp(r.x+r.width,clip.x,double(width))-clip.x;
        clip.height=std::clamp(r.y+r.height,clip.y,double(height))-clip.y;
    }
    ui::IconRaster image{width,height,std::vector<std::uint32_t>(size_t(width)*height)};
    for (const auto& s:scene) {
        auto t=options.view*s.transform;
        auto inverse=t.inverse();
        if (!inverse) return {};
        Geometry g{t,tolerance(t,1),{},{}};
        if (!g.build(s) ||
            !draw(image,g.fill,s.rule,{s.fill,*inverse,options.currentColor},clip) ||
            !draw(image,g.stroke,FillRule::nonZero,{s.stroke,*inverse,options.currentColor},clip)) return {};
    }
    return image;
}
bool paint(dock::Canvas& canvas,const Scene& scene,int width,int height,const Options& options) {
    const double scale=canvas.pixelScale();
    if (width<=0 || height<=0 || !(scale>0 && scale*width<=16384 && scale*height<=16384)) return false;
    auto physical=options;
    const int w=(std::max)(1,int(std::lround(width*scale))), h=(std::max)(1,int(std::lround(height*scale)));
    double sx=double(w)/width, sy=double(h)/height;
    physical.view=Transform::scale(sx,sy)*options.view;
    if (auto& r=physical.clip) r=Rect{r->x*sx,r->y*sy,r->width*sx,r->height*sy};
    auto image=rasterize(scene,w,h,physical);
    return image.valid() && canvas.overlay(0,0,width,height,image);
}
bool hitTest(const Shape& s,Point p,const Options& options,double scale) {
    if (!valid(p) || !(scale>0 && std::isfinite(scale))) return false;
    if (auto r=options.clip) {
        if (!validClip(*r) || p.x<r->x || p.y<r->y || p.x>=r->x+r->width || p.y>=r->y+r->height) return false;
    }
    auto t=options.view*s.transform;
    Geometry g{t,tolerance(t,scale),{},{}};
    return t.inverse() && g.build(s) &&
           (contains(g.fill,p,s.rule) || contains(g.stroke,p,FillRule::nonZero));
}
}
