#pragma once

#include <functional>
#include <string>
#include <vector>
#include <cstdint>
#include <memory>
#include <algorithm>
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
    int iconSize = 0, gap = 0;
    bool tool = false, iconOnly = false;
    char shortcut = 0;
    bool ctrl = false, alt = false, shift = false;
    int left = 0, width = 0; // Zero width stretches a standalone item to the window.
    bool editable = false, multiline = false;
    int maxLength = 0;
    std::shared_ptr<ui::detail::TileGrid> tiles;
    std::uint32_t surface=0,selection=0,onSelection=0,muted=0;
    bool fillHeight=false;
};
struct Content {
    std::vector<Item> items;
    int padding = 0, fontSize = 14;
    std::uint32_t background = 0xffffff, accent = 0;
    std::shared_ptr<const ui::SkinArtwork> artwork;
    double scale = 1;
    template<class MeasureText>
    void layout(MeasureText measure) {
        int x = padding, top = -1;
        for (auto& item : items) {
            if (item.top != top) { x = padding; top = item.top; }
            item.left = x;
            if (item.tool) {
                item.width = item.iconOnly ? item.height : std::max(item.height,
                    measure(item.text) + fontSize * 2 + (item.icon ? item.iconSize + fontSize / 2 : 0));
                x += item.width + item.gap;
            }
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
