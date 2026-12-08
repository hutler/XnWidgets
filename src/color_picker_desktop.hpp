#pragma once
#include "desktop_host.hpp"
#include "xn/theme.hpp"
#include <charconv>
#include <string_view>

namespace xn::ui::detail {
// Parts follow native tab order. Only the hex field and three sliders take focus.
struct DesktopColorPicker {
    static constexpr int hexPart=2, firstSlider=4, partCount=9;
    static constexpr int height=32, gap=4;
    static constexpr int naturalHeight=4*height+3*gap;

    static std::optional<Color> parse(std::string_view text) {
        if (text.size()!=7 || text.front()!='#') return {};
        Color value=0;
        const auto end=text.data()+text.size();
        auto parsed=std::from_chars(text.data()+1,end,value,16);
        if (parsed.ec!=std::errc{} || parsed.ptr!=end) return {};
        return value;
    }
    static std::optional<Color> moveChannel(Color color,int part,int value) {
        if (part<firstSlider || part>=partCount || (part-firstSlider)%2) return {};
        const int shift=16-8*((part-firstSlider)/2);
        return (color & ~(0xffu<<shift)) | (Color(std::clamp(value,0,255))<<shift);
    }

    template<class Scale>
    static desktop::FormNode layout(desktop::Content& content,const std::string& caption,
        const std::string& hex,Color value,bool enabled,const Palette& palette,const ControlPaint& paint,Scale px) {
        using desktop::FormNode;
        FormNode body;
        body.gap=px(gap);
        auto add=[&](FormNode& row,std::string text,Color fill,int width,bool grow=false) -> desktop::Item& {
            FormNode leaf;
            leaf.item=int(content.items.size());
            leaf.naturalWidth=px(width); leaf.naturalHeight=px(height); leaf.grow=grow;
            row.children.push_back(leaf);
            content.items.push_back({std::move(text),false,enabled,0,leaf.naturalHeight,fill,
                                     paint.text,paint.border});
            return content.items.back();
        };
        FormNode head;
        head.horizontal=true; head.gap=px(6);
        add(head,"",value,24).swatch=true;
        add(head,caption,palette.background,0);
        auto& editor=add(head,hex,palette.surface,84,true);
        editor.editable=true; editor.maxLength=7;
        body.children.push_back(std::move(head));
        constexpr const char* labels[]={"R","G","B"};
        constexpr Color tracks[]={0xd45050,0x37894a,0x467dc7};
        for (int channel=0;channel<3;++channel) {
            FormNode row;
            row.horizontal=true; row.gap=px(6);
            add(row,labels[channel],palette.background,0);
            auto& slider=add(row,labels[channel],palette.background,96,true);
            slider.slider=desktop::SliderState{0,255,int((value>>(16-8*channel))&255)};
            slider.selection=tracks[channel];
            body.children.push_back(std::move(row));
        }
        return body;
    }
};
}
