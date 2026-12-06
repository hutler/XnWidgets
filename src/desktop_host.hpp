#pragma once

#include <functional>
#include <string>

namespace xn::desktop {
// Internal platform boundary. The window and callback run on the UI thread.
class Window {
public:
    virtual ~Window() = default;
    virtual void setTitle(const std::string& utf8) = 0;
    virtual void close() = 0;
};

int open(const std::string& title, int width, int height,
         const std::function<void(Window&)>& opened = {});
}
