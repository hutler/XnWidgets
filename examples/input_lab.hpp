#pragma once
#include "xn/dock.hpp"
#include "xn/extensions/drawing.hpp"
#include "toolbar_icons.hpp"

namespace demo {
inline xn::dock::Surface inputSurface(xn::dock::Workspace& app) {
    using namespace xn;
    struct State {
        std::wstring typed,status=L"Click here and type";
        bool over=false;
        unsigned repeats=0;
    };
    auto state=std::make_shared<State>();
    dock::Surface s;
    s.paint=[state,icon=toolIcon(ToolIcon::material)](dock::Canvas& c,int w,int h,const ui::Palette& p) {
        c.fill(0,0,w,h,p.background);
        int right=w-16,bottom=h-16;
        if (w<80 || h<80) return;
        drawing::Painter pen(c,w,h);
        double x=w/2.,y=std::max(52.,h*.34);
        pen.polyline({{16,16},{double(right),16},{double(right),double(bottom)},{16,double(bottom)}},
            {state->over ? p.accent : p.muted,2,{7,5},drawing::Join::round},true);
        pen.ellipse({x,y},32,32,state->over ? p.selection : p.surface);
        pen.polygon({{x-8,y+28},{x+8,y+28},{x,y+38}},p.accent);
        c.overlay(int(x)-16,int(y)-16,32,32,*icon);
        c.text(32,int(y)+50,w-64,24,state->status,p.text);
        c.text(32,int(y)+80,w-64,24,state->typed,p.accent);
        c.text(32,bottom-40,w-64,24,L"Drop files here to display paths",p.muted);
    };
    s.onKeyboard=[state](const dock::KeyboardEvent& e) {
        using K=dock::KeyboardKind;
        if (e.kind==K::text) {
            if (state->typed.size()>120) state->typed.clear();
            state->typed+=e.text;
        } else if (e.kind==K::focusIn) state->status=L"Ready for input";
        else if (e.kind==K::focusOut) state->status=L"Focus lost";
        else {
            if (e.kind==K::press) state->repeats=0;
            if (e.kind==K::repeat) ++state->repeats;
            state->status=L"Key "+std::to_wstring(e.physical)+
                (e.kind==K::release ? L" released" : e.kind==K::cancel ? L" cancelled" :
                 L" / repeats "+std::to_wstring(state->repeats));
        }
        return true;
    };
    s.onFiles=[state,&app](const FileEvent& e) {
        state->over=e.phase==FilePhase::enter || e.phase==FilePhase::move;
        if (e.phase==FilePhase::drop && !e.paths.empty()) {
            state->status=std::to_wstring(e.paths.size())+L" file(s)";
            state->typed=e.paths.front();
        }
        app.repaint();
        return true;
    };
    return s;
}
}
