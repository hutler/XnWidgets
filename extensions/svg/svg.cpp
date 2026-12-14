#include "xn/extensions/svg.hpp"
#include <iomanip>
#include <locale>
#include <sstream>
#include <utility>

namespace xn::svg {
namespace {
using namespace vg;

void color(std::ostream& out,Ink ink,const char* attribute) {
    out<<' '<<attribute<<"=\"";
    if (ink.current) out<<"currentColor";
    else out<<'#'<<std::hex<<std::setfill('0')<<std::setw(6)<<(ink.rgb&0xffffff)<<std::dec;
    out<<'"';
    if (ink.alpha!=255) {
        const auto key=std::string_view(attribute)=="stop-color" ? "stop" : attribute;
        out<<' '<<key<<"-opacity=\""<<ink.alpha/255.<<'"';
    }
}
void brush(std::ostream& out,std::ostream& defs,const Paint& p,const char* key,size_t& index) {
    if (p.kind==Paint::Kind::none) { out<<' '<<key<<"=\"none\""; return; }
    if (p.kind==Paint::Kind::solid) { color(out,p.color,key); return; }
    auto name=p.kind==Paint::Kind::linear ? "linearGradient" : "radialGradient";
    out<<' '<<key<<"=\"url(#p"<<index<<")\"";
    defs<<"    <"<<name<<" id=\"p"<<index++<<"\" gradientUnits=\"userSpaceOnUse\"";
    if (p.kind==Paint::Kind::linear)
        defs<<" x1=\""<<p.start.x<<"\" y1=\""<<p.start.y<<"\" x2=\""<<p.end.x<<"\" y2=\""<<p.end.y<<"\"";
    else defs<<" cx=\""<<p.start.x<<"\" cy=\""<<p.start.y<<"\" r=\""<<std::hypot(p.end.x-p.start.x,p.end.y-p.start.y)<<"\"";
    defs<<">\n";
    for (auto stop:p.stops) {
        defs<<"      <stop offset=\""<<stop.offset<<"\"";
        color(defs,stop.color,"stop-color");
        defs<<"/>\n";
    }
    defs<<"    </"<<name<<">\n";
}
void path(std::ostream& out,const Contour& c) {
    auto point=[&](Point p){out<<p.x<<' '<<p.y<<' ';};
    if (c.nodes.empty()) return;
    out<<'M';
    point(c.nodes.front().position);
    for (size_t i=1;i<c.nodes.size()+size_t(c.closed);++i) {
        auto& a=c.nodes[i-1];
        auto& b=c.nodes[i%c.nodes.size()];
        if (a.out.x || a.out.y || b.in.x || b.in.y) {
            out<<'C';
            point({a.position.x+a.out.x,a.position.y+a.out.y});
            point({b.position.x+b.in.x,b.position.y+b.in.y});
        } else if (i==c.nodes.size()) break;
        else out<<'L';
        point(b.position);
    }
    if (c.closed) out<<'Z';
}
}

std::string write(const Document& document) {
    std::ostringstream defs,body,out;
    for (auto stream:{&defs,&body,&out}) {
        stream->imbue(std::locale::classic());
        *stream<<std::setprecision(17);
    }
    size_t index=0;
    for (auto& s:document.shapes) {
        if (std::none_of(s.path.contours.begin(),s.path.contours.end(),
                         [](auto& c){return !c.nodes.empty();})) continue;
        body<<"  <path d=\"";
        for (auto& c:s.path.contours) path(body,c);
        body<<'"';
        brush(body,defs,s.fill,"fill",index);
        brush(body,defs,s.stroke,"stroke",index);
        if (s.rule==FillRule::evenOdd) body<<" fill-rule=\"evenodd\"";
        auto t=s.transform;
        body<<" stroke-width=\""<<s.width<<"\" stroke-linecap=\""
            <<(s.cap==Cap::round ? "round" : s.cap==Cap::square ? "square" : "butt")
            <<"\" stroke-linejoin=\""<<(s.join==Join::round ? "round" : s.join==Join::bevel ? "bevel" : "miter")
            <<"\" transform=\"matrix("<<t.a<<' '<<t.b<<' '<<t.c<<' '<<t.d<<' '<<t.tx<<' '<<t.ty<<")\"/>\n";
    }
    auto r=document.viewBox;
    out<<"<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\""<<r.x<<' '<<r.y<<' '<<r.width<<' '<<r.height<<"\">\n";
    if (index) out<<"  <defs>\n"<<defs.str()<<"  </defs>\n";
    out<<body.str()<<"</svg>\n";
    auto source=out.str();
    return parse(source) ? source : std::string{};
}

vg::Transform fit(vg::Rect box,double w,double h) {
    if (!(w>0 && h>0 && box.width>0 && box.height>0)) return vg::Transform::scale(0,0);
    const double k=(std::min)(w/box.width,h/box.height);
    return {k,0,0,k,(w-box.width*k)/2-box.x*k,(h-box.height*k)/2-box.y*k};
}
ui::IconRaster render(const Document& doc,int w,int h,ui::Color current) {
    auto view=fit(doc.viewBox,w,h);
    if (!view.inverse()) return {};
    auto origin=view.apply({doc.viewBox.x,doc.viewBox.y});
    return vg::rasterize(doc.shapes,w,h,{view,vg::Rect{origin.x,origin.y,doc.viewBox.width*view.a,doc.viewBox.height*view.d},current});
}
IconCache::IconCache(Document doc,size_t capacity):document_(std::move(doc)),capacity_((std::min)(capacity,size_t(64))) {}
std::shared_ptr<const ui::Icon> IconCache::get(int side,double scale,ui::Color color) {
    if (side<=0 || !(scale>0 && side*scale<=1024)) return {};
    int pixels=(std::max)(1,int(std::lround(side*scale)));
    for (auto it=entries_.begin();it!=entries_.end();++it) if (it->pixels==pixels && it->color==color) {
        std::rotate(it,it+1,entries_.end());
        return entries_.back().icon;
    }
    auto image=render(document_,pixels,pixels,color);
    if (!image.valid()) return {};
    auto icon=std::make_shared<ui::Icon>();
    static_cast<ui::IconRaster&>(*icon)=std::move(image);
    if (capacity_) {
        if (entries_.size()==capacity_) entries_.erase(entries_.begin());
        entries_.push_back({pixels,color,icon});
    }
    return icon;
}
}
