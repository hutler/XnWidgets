#pragma once

#include <functional>
#include <string>
#include <vector>
#include <cstdint>
#include <memory>
#include <algorithm>
#include "form_axis.hpp"
namespace xn::dock { struct NativeHandle; }

#ifdef __linux__
union _XEvent;
#endif

namespace xn::ui { struct Icon; struct SkinArtwork; namespace detail { class TileGrid; } }

namespace xn::desktop {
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
};
struct FormNode {
    std::vector<FormNode> children;
    int item = -1, gap = 0;
    bool horizontal = false, grow = false;
    int naturalWidth = 0, naturalHeight = 0;
};
struct Content {
    std::vector<Item> items;
    FormNode root;
    int padding = 0, fontSize = 14;
    std::uint32_t background = 0xffffff, accent = 0;
    std::shared_ptr<const ui::SkinArtwork> artwork;
    double scale = 1;
    template<class MeasureText>
    void measure(FormNode& node, const MeasureText& textWidth) {
        if (node.item >= 0) {
            const auto& item = items[node.item];
            if (item.button) {
                const int caption = textWidth(item.text) + fontSize * 2 + (item.icon ? item.iconSize + fontSize / 2 : 0);
                node.naturalWidth = item.iconOnly ? node.naturalHeight : std::max(node.naturalWidth, caption);
            } else if (!item.editable && !item.tiles) node.naturalWidth = textWidth(item.text);
            return;
        }
        int along = node.gap * std::max(0, static_cast<int>(node.children.size()) - 1), across = 0;
        for (auto& child : node.children) {
            measure(child, textWidth);
            along += node.horizontal ? child.naturalWidth : child.naturalHeight;
            across = std::max(across, node.horizontal ? child.naturalHeight : child.naturalWidth);
        }
        node.naturalWidth = node.horizontal ? along : across;
        node.naturalHeight = node.horizontal ? across : along;
    }
    void arrange(int width, int height) {
        place(root, padding, padding, std::max(0,width-2*padding), std::max(0,height-2*padding));
    }
private:
    void place(const FormNode& node, int x, int y, int width, int height) {
        if (node.item >= 0) {
            auto& item = items[node.item];
            item.left=x; item.top=y; item.width=width; item.height=height;
            return;
        }
        const int extent = node.horizontal ? width : height;
        ui::detail::FormAxis axis{std::max(0, extent - (node.horizontal ? node.naturalWidth : node.naturalHeight)),
            static_cast<int>(std::count_if(node.children.begin(),node.children.end(),[](const FormNode& c){return c.grow;}))};
        int offset=0;
        for (const auto& child : node.children) {
            const int length=axis.take(node.horizontal ? child.naturalWidth : child.naturalHeight,child.grow,extent-offset);
            if (node.horizontal) {
                const int h=std::min(height,child.naturalHeight);
                place(child,x+offset,y+(height-h)/2,length,h);
            } else place(child,x,y+offset,width,length);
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
    virtual void redrawItem(int index) = 0;
    virtual void resized() {}
    virtual void topmost(bool) = 0;
    std::function<void(int index)> activate;
    std::function<void(int index, const std::string& value)> edited;
    std::function<void()> closePanel;
    virtual void rememberFocus() {}
    virtual void resumeFocus() {}
#ifdef __linux__
    virtual void event(_XEvent&) {}
#endif
};
std::unique_ptr<Window> embed(dock::NativeHandle parent);

int open(const std::string& title, int width, int height,
         const std::function<void(Window&)>& opened = {});
}
