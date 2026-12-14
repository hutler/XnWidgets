#include "xn/extensions/svg.hpp"
#include <cctype>
#include <fstream>
#include <locale>
#include <sstream>
#include <utility>

namespace xn::svg {
namespace {
using namespace vg;
using Text=std::string_view;
constexpr double radians=3.141592653589793/180;
constexpr size_t maxBytes=1024*1024;
void require(bool ok,const char* why="Invalid SVG syntax") { if (!ok) throw why; }
bool digit(char c) { return c>='0' && c<='9'; }
bool letter(char c) { return (c>='a' && c<='z') || (c>='A' && c<='Z'); }

struct Cursor {
    Text text;
    char peek() const { return text.empty() ? '\0' : text.front(); }
    void skip() { while (std::isspace(static_cast<unsigned char>(peek()))) text.remove_prefix(1); }
    bool take(char c) {
        if (peek()!=c) return false;
        text.remove_prefix(1);
        return true;
    }
    bool done() { skip(); return text.empty(); }
    Text name() {
        auto before=text;
        while (letter(peek()) || digit(peek()) || peek()=='-' || peek()==':') text.remove_prefix(1);
        require(before!=text);
        return before.substr(0,before.size()-text.size());
    }
    double number(bool comma=true) {
        skip();
        if (comma && take(',')) skip();
        auto before=text;
        if (!take('-')) take('+');
        bool digits=false;
        while (digit(peek())) { digits=true; text.remove_prefix(1); }
        if (take('.')) while (digit(peek())) { digits=true; text.remove_prefix(1); }
        require(digits,"Expected a number");
        if (take('e') || take('E')) {
            if (!take('-')) take('+');
            require(digit(peek()));
            while (digit(peek())) text.remove_prefix(1);
        }
        size_t length=before.size()-text.size();
        require(length<=64);
        std::istringstream input{std::string(before.substr(0,length))};
        input.imbue(std::locale::classic());
        double value;
        require(bool(input>>value) && std::abs(value)<=1e9,"Number out of range");
        return value;
    }
    Point point(bool comma=true) { return {number(comma),number()}; }
};
double scalar(Text s) {
    Cursor c{s};
    double value=c.number(false);
    require(c.done(),"Expected unitless value");
    return value;
}
using Attrs=std::map<Text,Text>;
Text get(const Attrs& a,Text key,Text fallback={}) {
    auto it=a.find(key);
    return it==a.end() ? fallback : it->second;
}
double field(const Attrs& a,Text key,double fallback=0) {
    return a.count(key) ? scalar(a.at(key)) : fallback;
}
void allowed(const Attrs& a,std::initializer_list<Text> keys,bool style=true) {
    for (auto [key,value]:a) {
        if (key=="id" || std::find(keys.begin(),keys.end(),key)!=keys.end()) continue;
        if (style && (key=="fill" || key=="stroke" || key=="stroke-width" || key=="fill-rule" ||
            key=="stroke-linejoin" || key=="stroke-linecap" || key=="transform" ||
            key=="fill-opacity" || key=="stroke-opacity")) continue;
        throw "Unsupported SVG attribute";
    }
}

Transform transform(Text source) {
    Cursor c{source};
    Transform result;
    while (!c.done()) {
        auto op=c.name();
        c.skip();
        require(c.take('('));
        double v[6]{};
        size_t n=0;
        c.skip();
        while (!c.take(')')) {
            require(n<6);
            v[n]=c.number(n!=0);
            ++n;
            c.skip();
        }
        Transform m;
        if (op=="matrix" && n==6) m={v[0],v[1],v[2],v[3],v[4],v[5]};
        else if (op=="translate" && (n==1 || n==2)) m=Transform::translate(v[0],v[1]);
        else if (op=="scale" && (n==1 || n==2)) m=Transform::scale(v[0],n==2 ? v[1] : v[0]);
        else if (op=="rotate" && (n==1 || n==3))
            m=Transform::translate(v[1],v[2])*Transform::rotate(v[0]*radians)*Transform::translate(-v[1],-v[2]);
        else throw "Unsupported SVG transform";
        result=result*m;
        require(result.inverse().has_value(),"Invalid transform");
        c.skip();
        if (c.take(',')) require(!c.done());
    }
    return result;
}

Point add(Point a,Point b) { return {a.x+b.x,a.y+b.y}; }
Point reflect(Point p,Point prev) { return {2*p.x-prev.x,2*p.y-prev.y}; }

// Convert SVG endpoint arcs to unit-circle angles and map their cubic controls
// back to the rotated ellipse.
void arc(Path& path,Point from,Point to,double rx,double ry,double angle,bool large,bool sweep) {
    if (from.x==to.x && from.y==to.y) return;
    if (!rx || !ry) { path.lineTo(to); return; }
    require(rx>0 && ry>0);
    auto delta=Transform::rotate(-angle).apply({(from.x-to.x)/2,(from.y-to.y)/2});
    const double factor=(std::max)(1.,std::hypot(delta.x/rx,delta.y/ry));
    rx*=factor;
    ry*=factor;
    const double x=delta.x/rx, y=delta.y/ry, r=x*x+y*y;
    require(r>0 && std::isfinite(r));
    const double k=(large==sweep ? -1 : 1)*std::sqrt((std::max)(0.,(1-r)/r));
    Point center{k*y,-k*x};
    auto t=Transform::translate((from.x+to.x)/2,(from.y+to.y)/2)*Transform::rotate(angle)*
           Transform::scale(rx,ry)*Transform::translate(center.x,center.y);
    const double start=std::atan2(y-center.y,x-center.x);
    double span=std::atan2(-y-center.y,-x-center.x)-start;
    if (sweep && span<0) span+=360*radians;
    if (!sweep && span>0) span-=360*radians;
    Path unit;
    unit.arc({0,0},1,1,start,span);
    require(!unit.contours.empty());
    const auto& nodes=unit.contours.front().nodes;
    for (size_t i=1;i<nodes.size();++i) {
        auto& a=nodes[i-1];
        auto& b=nodes[i];
        path.cubicTo(t.apply(add(a.position,a.out)),t.apply(add(b.position,b.in)),i+1==nodes.size() ? to : t.apply(b.position));
    }
}

Path pathData(Text data) {
    Cursor c{data};
    Path path;
    Point p{},first{},control{};
    char cmd=0, prev=0;
    while (!c.done()) {
        const bool repeat=!letter(c.peek());
        if (!repeat) { cmd=c.peek(); c.text.remove_prefix(1); }
        else { require(cmd!=0); c.take(','); }
        const bool relative=cmd>='a';
        char op=relative ? char(cmd-'a'+'A') : cmd;
        if (!prev) require(op=='M',"Expected initial moveto");
        if (prev=='Z' && op!='M') path.moveTo(p);
        auto point=[&](bool comma=true) {auto pt=c.point(comma);return relative ? add(p,pt) : pt;};
        Point end=p;
        switch (op) {
        case 'M': first=end=point(false); path.moveTo(end); cmd=relative ? 'l' : 'L'; break;
        case 'Z': path.close(); end=first; cmd=0; break;
        case 'L': end=point(false); path.lineTo(end); break;
        case 'H': end.x=c.number(false)+(relative ? p.x : 0); path.lineTo(end); break;
        case 'V': end.y=c.number(false)+(relative ? p.y : 0); path.lineTo(end); break;
        case 'C': case 'S': {
            Point a=op=='C' ? point(false) : (prev=='C' || prev=='S' ? reflect(p,control) : p);
            control=point(op=='C');
            end=point();
            path.cubicTo(a,control,end);
            break;
        }
        case 'Q': case 'T':
            control=op=='Q' ? point(false) : (prev=='Q' || prev=='T' ? reflect(p,control) : p);
            end=point(op=='Q');
            path.quadraticTo(control,end);
            break;
        case 'A': {
            auto radii=c.point(false);
            auto angle=c.number()*radians;
            auto flag=[&]{c.skip(); if (c.take(',')) c.skip(); if (c.take('1')) return true; require(c.take('0'));return false;};
            bool large=flag(), sweep=flag();
            end=point();
            arc(path,p,end,radii.x,radii.y,angle,large,sweep);
            break;
        }
        default: throw "Unsupported path command";
        }
        prev=op;
        p=end;
    }
    require(prev!=0);
    return path;
}
Path geometry(Text name,const Attrs& a) {
    Path p;
    if (name=="path") {
        allowed(a,{"d"});
        return pathData(get(a,"d"));
    }
    if (name=="circle" || name=="ellipse") {
        const bool circle=name=="circle";
        if (circle) allowed(a,{"cx","cy","r"});
        else allowed(a,{"cx","cy","rx","ry"});
        auto x=field(a,circle ? "r" : "rx"), y=circle ? x : field(a,"ry");
        require(x>0 && y>0);
        p.ellipse({field(a,"cx"),field(a,"cy")},x,y);
    } else if (name=="rect") {
        allowed(a,{"x","y","width","height","rx","ry"});
        auto r=field(a,"rx",field(a,"ry")), w=field(a,"width"), h=field(a,"height");
        require(w>0 && h>0 && r>=0 && r==field(a,"ry",r),"Invalid rectangle or unequal corner radii");
        p.roundedRect({field(a,"x"),field(a,"y"),w,h},r);
    } else if (name=="line") {
        allowed(a,{"x1","y1","x2","y2"});
        p.moveTo({field(a,"x1"),field(a,"y1")}).lineTo({field(a,"x2"),field(a,"y2")});
    } else if (name=="polygon" || name=="polyline") {
        allowed(a,{"points"});
        Cursor c{get(a,"points")};
        p.moveTo(c.point(false));
        while (!c.done()) p.lineTo(c.point());
        if (name=="polygon") p.close();
    } else throw "Unsupported SVG element";
    return p;
}

std::uint8_t alpha(double value) {
    require(value>=0 && value<=1,"Invalid opacity");
    return std::uint8_t(std::lround(255*value));
}
Ink ink(Text s) {
    if (s=="currentColor") return {0,255,true};
    if (s=="black") return {};
    if (s=="white") return {0xffffff};
    require((s.size()==4 || s.size()==7) && s.front()=='#',"Expected #RGB, #RRGGBB or currentColor");
    ui::Color rgb=0;
    for (char c:s.substr(1)) {
        auto n=digit(c) ? c-'0' : std::tolower(static_cast<unsigned char>(c))-'a'+10;
        require(std::isxdigit(static_cast<unsigned char>(c))!=0);
        rgb=s.size()==4 ? rgb*256+n*17 : rgb*16+n;
    }
    return {rgb};
}
struct Parser {
    Cursor c;
    Document result;
    std::map<Text,Paint> paints;
    size_t count=0, stopBudget=65536;

    void skip() {
        while (!c.done() && c.text.substr(0,4)=="<!--") {
            auto pos=c.text.find("-->",4);
            require(pos!=Text::npos);
            c.text.remove_prefix(pos+3);
        }
    }
    bool ending(Text name) {
        skip();
        if (c.text.substr(0,2)!="</") return false;
        c.text.remove_prefix(2);
        require(c.name()==name,"Mismatched closing tag");
        c.skip();
        require(c.take('>'));
        return true;
    }
    struct Tag { Text name; Attrs a; bool empty; };
    Tag tag() {
        skip();
        require(c.take('<') && ++count<=4096,"Expected element or exceeded SVG element limit");
        Tag t{c.name(),{},false};
        for (;;) {
            auto size=c.text.size();
            c.skip();
            t.empty=c.take('/');
            if (c.take('>')) return t;
            require(!t.empty && size>c.text.size());
            auto key=c.name();
            c.skip();
            require(c.take('='));
            c.skip();
            auto quote=c.peek();
            require(c.take('"') || c.take('\''));
            auto end=c.text.find(quote);
            require(end!=Text::npos);
            require(t.a.emplace(key,c.text.substr(0,end)).second,"Duplicate attribute");
            c.text.remove_prefix(end+1);
        }
    }
    void defs(const Tag& defsTag) {
        allowed(defsTag.a,{},false);
        if (defsTag.empty) return;
        while (!ending("defs")) {
            auto g=tag();
            const auto& a=g.a;
            auto id=get(a,"id");
            require(!id.empty() && !g.empty && get(a,"gradientUnits")=="userSpaceOnUse","Expected userSpaceOnUse gradient");
            Paint paint;
            if (g.name=="linearGradient") {
                allowed(a,{"gradientUnits","x1","y1","x2","y2"},false);
                require(a.count("x2")>0);
                paint=Paint::linear({field(a,"x1"),field(a,"y1")},{field(a,"x2"),field(a,"y2")},{});
            } else {
                require(g.name=="radialGradient");
                allowed(a,{"gradientUnits","cx","cy","r"},false);
                require(field(a,"r")>0 && a.count("cx") && a.count("cy"));
                paint=Paint::radial({field(a,"cx"),field(a,"cy")},field(a,"r"),{});
            }
            double last=0;
            while (!ending(g.name)) {
                auto s=tag();
                require(s.name=="stop" && (s.empty || ending(s.name)));
                allowed(s.a,{"stop-color","stop-opacity","offset"},false);
                auto offset=get(s.a,"offset","0");
                bool percent=!offset.empty() && offset.back()=='%';
                if (percent) offset.remove_suffix(1);
                double value=scalar(offset)/(percent ? 100 : 1);
                require(last<=value && value<=1);
                last=value;
                auto color=ink(get(s.a,"stop-color","black"));
                color.alpha=alpha(field(s.a,"stop-opacity",1));
                paint.stops.push_back({value,color});
            }
            require(!paint.stops.empty() && paints.emplace(id,std::move(paint)).second);
        }
    }
    void style(Shape& shape,const Attrs& a) {
        auto set=[&](Paint& p,Text key,Text opacity) {
            if (a.count(key)) {
                auto s=get(a,key);
                if (s=="none") p={};
                else if (s.substr(0,5)=="url(#" && s.back()==')') {
                    auto it=paints.find(s.substr(5,s.size()-6));
                    require(it!=paints.end(),"Missing local gradient");
                    p=it->second;
                } else {
                    p=Paint::solid(0);
                    p.color=ink(s);
                }
            }
            if (a.count(opacity)) {
                require(p.kind==Paint::Kind::solid,"Opacity requires solid color");
                p.color.alpha=alpha(scalar(get(a,opacity)));
            }
        };
        set(shape.fill,"fill","fill-opacity");
        set(shape.stroke,"stroke","stroke-opacity");
        shape.width=field(a,"stroke-width",shape.width);
        require(shape.width>=0);
        if (a.count("fill-rule")) {
            auto s=get(a,"fill-rule");
            require(s=="evenodd" || s=="nonzero");
            shape.rule=s=="evenodd" ? FillRule::evenOdd : FillRule::nonZero;
        }
        if (a.count("stroke-linecap")) {
            auto s=get(a,"stroke-linecap");
            require(s=="round" || s=="square" || s=="butt");
            shape.cap=s=="round" ? Cap::round : s=="square" ? Cap::square : Cap::butt;
        }
        if (a.count("stroke-linejoin")) {
            auto s=get(a,"stroke-linejoin");
            require(s=="round" || s=="bevel" || s=="miter");
            shape.join=s=="round" ? Join::round : s=="bevel" ? Join::bevel : Join::miter;
        }
        shape.transform=shape.transform*transform(get(a,"transform"));
        require(shape.transform.inverse().has_value(),"Invalid group transform");
    }
    void children(Text name,const Shape& parent,int depth) {
        require(depth<=32,"Too many nested groups");
        while (!ending(name)) {
            auto t=tag();
            if (t.name=="defs") { defs(t); continue; }
            Shape s=parent;
            style(s,t.a);
            auto stops=s.fill.stops.size()+s.stroke.stops.size();
            require(stops<=stopBudget);
            stopBudget-=stops;
            if (t.name=="g") {
                allowed(t.a,{});
                if (!t.empty) children(t.name,s,depth+1);
            } else {
                s.path=geometry(t.name,t.a);
                require(t.empty || ending(t.name));
                result.shapes.push_back(std::move(s));
            }
        }
    }
    Document run() {
        require(c.text.size()<=maxBytes && c.text.find('&')==Text::npos && c.text.find('\0')==Text::npos,
                "Invalid or oversized SVG. Entities are disabled");
        if (c.text.substr(0,3)=="\xef\xbb\xbf") c.text.remove_prefix(3);
        c.skip();
        if (c.text.substr(0,6)=="<?xml ") {
            auto pos=c.text.find("?>");
            require(pos!=Text::npos);
            c.text.remove_prefix(pos+2);
        }
        auto root=tag();
        require(root.name=="svg","Expected an SVG element");
        allowed(root.a,{"viewBox","width","height","xmlns","version"});
        if (root.a.count("viewBox")) {
            Cursor box{get(root.a,"viewBox")};
            result.viewBox={box.number(false),box.number(),box.number(),box.number()};
            require(box.done());
        } else result.viewBox={0,0,field(root.a,"width"),field(root.a,"height")};
        require(result.viewBox.width>0 && result.viewBox.height>0,"Expected a positive viewBox or dimensions");
        Shape base;
        base.cap=Cap::butt;
        base.join=Join::miter;
        style(base,root.a);
        if (!root.empty) children("svg",base,0);
        skip();
        require(c.done());
        return std::move(result);
    }
};
}

std::optional<Document> parse(std::string_view source,std::string* error) {
    if (error) error->clear();
    Parser parser{{source},{},{}};
    try { return parser.run(); }
    catch (const char* reason) {
        if (error) *error=std::string(reason)+" near byte "+std::to_string(source.size()-parser.c.text.size());
        return {};
    }
}
std::optional<Document> load(const std::filesystem::path& path,std::string* error) {
    std::ifstream file(path,std::ios::binary);
    std::string source(maxBytes+1,'\0');
    if (!file || (!file.read(source.data(),source.size()) && !file.eof())) {
        if (error) *error="Cannot read SVG file";
        return {};
    }
    source.resize(size_t(file.gcount()));
    return parse(source,error);
}
}
