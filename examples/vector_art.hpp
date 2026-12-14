#pragma once
#include "xn/extensions/path_editor.hpp"
#include "xn/extensions/svg.hpp"

namespace demo {
// The studio and the live gallery preview share this editable illustration.
inline xn::svg::Document vectorArt() {
    using namespace xn::vg;
    Scene scene;
    auto layer=[&](Paint fill)->Path& {
        scene.emplace_back();
        scene.back().fill=std::move(fill);
        return scene.back().path;
    };
    layer(Paint::linear({210,26},{210,268},{{0,{0x38307e}},{.51,{0xb76fce}},{1,{0xffb378}}}))
        .roundedRect({20,20,380,300},48);
    layer(Paint::solid(0xffedb5)).ellipse({291,124},52,52);
    auto& stars=layer(Paint::solid(0xffedcb));
    for (Point p:std::vector<Point>{{92,118},{118,70},{217,69},{354,85},{65,74},{185,98}}) {
        stars.moveTo({p.x,p.y-6}).lineTo({p.x+1.5,p.y-1.5}).lineTo({p.x+6,p.y})
             .lineTo({p.x+1.5,p.y+1.5}).lineTo({p.x,p.y+6}).lineTo({p.x-1.5,p.y+1.5})
             .lineTo({p.x-6,p.y}).lineTo({p.x-1.5,p.y-1.5}).close();
    }
    layer(Paint::solid(0x71418f)).moveTo({20,196}).lineTo({92,141}).lineTo({123,160})
        .lineTo({176,106}).lineTo({257,186}).lineTo({302,145}).lineTo({336,169})
        .lineTo({400,125}).lineTo({400,250}).lineTo({20,250}).close();
    layer(Paint::solid(0xffcbba)).moveTo({139,144}).lineTo({176,106}).lineTo({214,144})
        .lineTo({183,133}).lineTo({176,141}).lineTo({163,135}).close();
    layer(Paint::linear({0,168},{0,320},{{0,{0x344989}},{1,{0x182855}}}))
        .moveTo({20,158}).cubicTo({139,167},{151,258},{285,210})
        .quadraticTo({326,198},{400,187}).lineTo({400,272})
        .arc({352,272},48,48,0,1.57079632679).lineTo({68,320})
        .arc({68,272},48,48,1.57079632679,1.57079632679).close();
    layer(Paint::linear({0,192},{0,320},{{0,{0xffc7aa}},{1,{0xba94fc}}}))
        .moveTo({248,218}).cubicTo({145,237},{303,236},{247,258})
        .cubicTo({192,272},{90,266},{100,320}).lineTo({218,320})
        .cubicTo({126,283},{272,284},{294,260}).cubicTo({346,236},{182,235},{263,215}).close();
    return {{0,0,420,340},std::move(scene)};
}

struct VectorPreview {
    xn::paths::Editor editor;
    xn::vg::Rect box{};
    bool fit=true, automatic=true;
    int lastWidth=0,lastHeight=0;
    VectorPreview() {
        auto doc=vectorArt();
        box=doc.viewBox;
        editor.setScene(std::move(doc.shapes),6);
        editor.setGrid(10,false);
    }
    xn::dock::Surface surface() {
        auto result=editor.surface();
        result.onInput=[this,send=result.onInput](auto& input) {
            if (input.kind==xn::dock::InputKind::wheel || (input.kind==xn::dock::InputKind::down &&
                input.button!=xn::dock::MouseButton::primary)) automatic=false;
            return send(input);
        };
        result.paint=[this,draw=result.paint](auto& canvas,int w,int h,auto& colors) {
            if ((fit || (automatic && (lastWidth!=w || lastHeight!=h))) && w>32 && h>32) {
                lastWidth=w;
                lastHeight=h;
                automatic=true;
                auto t=xn::svg::fit(box,w,h);
                editor.setView(t.a,{t.tx,t.ty});
                fit=false;
            }
            draw(canvas,w,h,colors);
        };
        return result;
    }
};
}
