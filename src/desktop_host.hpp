#pragma once

#include <functional>
#include <string>
#include <vector>
#include <cstdint>

namespace xn::desktop {
struct Item {
    std::string text;
    bool button, enabled;
    int top, height;
    std::uint32_t background, foreground, border;
};
struct Content {
    std::vector<Item> items;
    int padding = 0, fontSize = 14;
    std::uint32_t background = 0xffffff, accent = 0;
};
// Internal platform boundary. The window and callback run on the UI thread.
class Window {
public:
    virtual ~Window() = default;
    virtual void setTitle(const std::string& utf8) = 0;
    virtual void close() = 0;
    virtual void present(const Content&) = 0;
    virtual void focus(int index) = 0;
    virtual void topmost(bool) = 0;
    std::function<void(int index)> activate;
};

int open(const std::string& title, int width, int height,
         const std::function<void(Window&)>& opened = {});
}
