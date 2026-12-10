#pragma once

#include <functional>
#include <cmath>
#include <optional>
#include <string>
#include <vector>
#include <cstdint>
#include <memory>
#include <algorithm>
#include "form_axis.hpp"
#include "split_layout.hpp"
namespace xn::dock { struct NativeHandle; }

#ifdef __linux__
union _XEvent;
#endif

namespace xn::ui { struct Icon; struct SkinArtwork; namespace detail { class TileGrid; } }

namespace xn::desktop {
struct FormRect {
    int x=0,y=0,w=0,h=0;
    bool contains(int px,int py) const { return px>=x && px<x+w && py>=y && py<y+h; }
    FormRect inside(FormRect r) const {
        int left=std::max(x,r.x),top=std::max(y,r.y);
        return {left,top,std::max(0,std::min(x+w,r.x+r.w)-left),std::max(0,std::min(y+h,r.y+r.h)-top)};
    }
};
struct SliderState {
    int minimum,maximum,value;
    double fraction() const {
        return maximum==minimum ? 0.0 : (double(value)-minimum)/(double(maximum)-minimum);
    }
    int at(double fraction) const {
        return int(std::llround(minimum+std::clamp(fraction,0.0,1.0)*(double(maximum)-minimum)));
    }
    int moved(int direction,bool page=false) const {
        const auto step=page ? std::max<int64_t>(1,(int64_t(maximum)-minimum)/10) : 1;
        return int(std::clamp<int64_t>(int64_t(value)+direction*step,minimum,maximum));
    }
};
struct ComboState {
    std::vector<std::string> options;
    int index;
};
struct DividerState {
    bool horizontal;
    double ratio;
    ui::SplitRange range{};
    double moved(int delta) const { return range.moved(range.first(ratio)+delta,ratio); }
};
struct Item {
    std::string text;
    bool button, enabled;
    int top, height;
    std::uint32_t background, foreground, border;
    std::shared_ptr<const ui::Icon> icon;
    std::string tooltip;
    int iconSize = 0;
    bool iconOnly = false;
    char shortcut = 0;
    bool ctrl = false, alt = false, shift = false;
    int left = 0, width = 0;
    bool editable = false, multiline = false;
    int maxLength = 0;
    std::shared_ptr<ui::detail::TileGrid> tiles;
    std::uint32_t surface=0,selection=0,onSelection=0,muted=0;
    int port=-1;
    bool visible=true,group=false,tab=false,toggle=false,selected=false;
    std::optional<SliderState> slider;
    bool steppable=false, stepButton=false;
    std::optional<ComboState> combo;
    bool swatch=false;
    std::optional<DividerState> divider;
    FormRect rect() const { return {left,top,width,height}; }
};
struct FormNode {
    std::vector<FormNode> children;
    int item = -1, gap = 0;
    bool horizontal = false, grow = false;
    int naturalWidth = 0, naturalHeight = 0,compressHeight=0;
    int minFirst=0,minSecond=0;
    enum Kind { linear, group, pages, scroll, split } kind=linear;
    int port=-1,selected=-1,inset=0,header=0;
};
struct ScrollPort {
    int parent=-1,documentHeight=0,offset=0;
    bool visible=false;
    FormRect bounds,clip;
    int limit() const { return std::max(0,documentHeight-bounds.h); }
};
struct Content {
    std::vector<Item> items;
    FormNode root;
    std::vector<ScrollPort> ports;
    int padding = 0, fontSize = 14;
    std::uint32_t background = 0xffffff, accent = 0;
    std::shared_ptr<const ui::SkinArtwork> artwork;
    double scale = 1;
    std::optional<bool> darkAppearance;
    template<class MeasureText>
    void measure(FormNode& node, const MeasureText& textWidth) {
        if (node.item >= 0 && node.kind==FormNode::linear) {
            const auto& item = items[node.item];
            if (item.combo) {
                for (const auto& option : item.combo->options)
                    node.naturalWidth = std::max(node.naturalWidth, textWidth(option) + 2 * node.naturalHeight);
            } else if (item.button) {
                const int caption = textWidth(item.text) + fontSize * 2 + (item.icon ? item.iconSize + fontSize / 2 : 0);
                node.naturalWidth = (item.iconOnly || item.stepButton) ? node.naturalHeight : std::max(node.naturalWidth, caption);
            } else if (!item.editable && !item.tiles && !item.slider && !item.swatch) node.naturalWidth = textWidth(item.text);
            return;
        }
        int along = node.gap * std::max(0, static_cast<int>(node.children.size()) - 1), across = 0;
        for (auto& child : node.children) {
            measure(child, textWidth);
            along += node.horizontal ? child.naturalWidth : child.naturalHeight;
            across = std::max(across, node.horizontal ? child.naturalHeight : child.naturalWidth);
        }
        if (node.kind==FormNode::split) {
            const auto& a=node.children.front(); const auto& b=node.children.back();
            node.naturalWidth=node.horizontal ? std::max(a.naturalWidth,node.minFirst)+node.gap+std::max(b.naturalWidth,node.minSecond) : across;
            node.naturalHeight=node.horizontal ? across : std::max(a.naturalHeight,node.minFirst)+node.gap+std::max(b.naturalHeight,node.minSecond);
            return;
        }
        if (node.kind==FormNode::group) {
            const auto& body=node.children.front();
            node.naturalWidth=std::max(body.naturalWidth,textWidth(items[node.item].text))+2*node.inset;
            node.naturalHeight=node.header+body.naturalHeight+node.inset;
            node.compressHeight=body.compressHeight;
            return;
        }
        if (node.kind==FormNode::pages) {
            int height=0;
            for (size_t i=1;i<node.children.size();++i) height=std::max(height,node.children[i].naturalHeight);
            node.naturalWidth=across;
            node.naturalHeight=node.children.front().naturalHeight+height;
            int minimum=0;
            for (size_t i=1;i<node.children.size();++i)
                minimum=std::max(minimum,node.children[i].naturalHeight-node.children[i].compressHeight);
            node.compressHeight=height-minimum;
            return;
        }
        if (node.kind==FormNode::scroll) {
            node.naturalWidth=node.children.front().naturalWidth+node.inset;
            node.naturalHeight=std::min(node.header,node.children.front().naturalHeight);
            node.compressHeight=std::max(0,node.naturalHeight-2*fontSize);
            return;
        }
        node.naturalWidth = node.horizontal ? along : across;
        node.naturalHeight = node.horizontal ? across : along;
        if (node.horizontal) {
            int minimum=0;
            for (const auto& c:node.children) minimum=std::max(minimum,c.naturalHeight-c.compressHeight);
            node.compressHeight=node.naturalHeight-minimum;
        } else {
            node.compressHeight=0;
            for (const auto& c:node.children) node.compressHeight+=c.compressHeight;
        }
    }
    void arrange(int width, int height) {
        for (auto& i:items) i.visible=false;
        for (auto& p:ports) p.visible=false;
        place(root,padding,padding,std::max(0,width-2*padding),std::max(0,height-2*padding),-1);
    }
private:
    void place(const FormNode& node, int x, int y, int width, int height,int port) {
        if (node.kind==FormNode::split) {
            auto& handle=items[node.item]; auto& d=*handle.divider;
            const auto& a=node.children.front(); const auto& b=node.children.back();
            d.range=ui::splitRange(node.horizontal?width:height,node.gap,
                std::max(node.minFirst,node.horizontal?a.naturalWidth:a.naturalHeight),
                std::max(node.minSecond,node.horizontal?b.naturalWidth:b.naturalHeight));
            const int first=d.range.first(d.ratio),next=first+d.range.handle;
            handle.left=x+(node.horizontal?first:0); handle.top=y+(node.horizontal?0:first);
            handle.width=node.horizontal?d.range.handle:width; handle.height=node.horizontal?height:d.range.handle;
            handle.visible=true; handle.port=port;
            place(a,x,y,node.horizontal?first:width,node.horizontal?height:first,port);
            place(b,x+(node.horizontal?next:0),y+(node.horizontal?0:next),node.horizontal?width-next:width,node.horizontal?height:height-next,port);
            return;
        }
        if (node.item >= 0) {
            auto& item = items[node.item];
            item.left=x; item.top=y; item.width=width; item.height=height;
            item.visible=true; item.port=port;
            if (node.kind==FormNode::group)
                place(node.children.front(),x+node.inset,y+node.header,std::max(0,width-2*node.inset),
                      std::max(0,height-node.header-node.inset),port);
            return;
        }
        if (node.kind==FormNode::pages) {
            const int bar=std::min(height,node.children.front().naturalHeight);
            place(node.children.front(),x,y,width,bar,port);
            if (node.selected>=0 && size_t(node.selected+1)<node.children.size())
                place(node.children[node.selected+1],x,y+bar,width,height-bar,port);
            return;
        }
        if (node.kind==FormNode::scroll) {
            auto& p=ports[node.port];
            p.visible=true; p.parent=port; p.bounds={x,y,width,height};
            auto& child=node.children.front();
            p.documentHeight=std::max(height,child.naturalHeight);
            p.offset=std::clamp(p.offset,0,p.limit());
            place(child,0,0,std::max(0,width-(p.limit()?node.inset:0)),p.documentHeight,node.port);
            return;
        }
        const int extent = node.horizontal ? width : height;
        ui::detail::FormAxis axis{std::max(0, extent - (node.horizontal ? node.naturalWidth : node.naturalHeight)),
            static_cast<int>(std::count_if(node.children.begin(),node.children.end(),[](const FormNode& c){return c.grow;}))};
        int offset=0,shortage=node.horizontal ? 0 : std::max(0,node.naturalHeight-height);
        for (const auto& child : node.children) {
            int shrink=std::min(shortage,child.compressHeight);
            shortage-=shrink;
            const int length=axis.take(node.horizontal ? child.naturalWidth : child.naturalHeight-shrink,child.grow,extent-offset);
            if (node.horizontal) {
                const int h=std::min(height,child.naturalHeight);
                place(child,x+offset,y+(height-h)/2,length,h,port);
            } else place(child,x,y+offset,width,length,port);
            offset+=length+node.gap;
        }
    }
};
// Internal platform boundary. The window and callback run on the UI thread.
class Window {
public:
    virtual ~Window() = default;
    virtual void setTitle(const std::string& utf8) = 0;
    virtual void close() = 0;
    virtual void present(const Content&) = 0;
    virtual void focus(int index) = 0;
    virtual void focusTextEnd(int index) { focus(index); }
    virtual bool menuAnchor(int, int&, int&) const { return false; }
    virtual int focusedItem() const = 0;
    virtual void redrawItem(int index) = 0;
    virtual bool systemDark() { return false; }
    std::function<void()> appearanceChanged;
    virtual void resized() {}
    virtual void topmost(bool) = 0;
    std::function<void(int index)> activate;
    std::function<void(int index,int direction)> stepTab, stepNumber;
    std::function<void(int index,int value)> slide, choose;
    std::function<void(int index,double ratio)> divide;
    std::function<void(int index, const std::string& value)> edited;
    std::function<void(int index)> editFinished;
    std::function<void()> closePanel;
    virtual void rememberFocus() {}
    virtual void resumeFocus() {}
#ifdef __linux__
    virtual bool popupEvent(_XEvent&) { return false; }
    virtual void event(_XEvent&) {}
#endif
};
std::unique_ptr<Window> embed(dock::NativeHandle parent);

int open(const std::string& title, int width, int height,
         const std::function<void(Window&)>& opened = {});
}
