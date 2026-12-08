#pragma once
#include <X11/Xlib.h>
#include <cstdlib>
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <string>
#include <string_view>

namespace xn::desktop {
inline bool highContrastTheme(std::string_view name) {
    name = name.substr(0, name.find(':'));
    return name == "HighContrast" || name == "HighContrastInverse";
}

// XSETTINGS records are aligned to four bytes and use the settings manager's byte order.
inline std::string settingsThemeName(const unsigned char* bytes, size_t size) {
    if (size < 12 || bytes[0] > 1) return {};
    auto number = [&](size_t at, size_t length) {
        std::uint32_t value = 0;
        for (size_t i = 0; i < length; ++i)
            value = (value << 8) | bytes[at + (bytes[0] == LSBFirst ? length - 1 - i : i)];
        return value;
    };
    auto padded = [](size_t length) { return (length + 3) & ~size_t(3); };
    size_t pos = 12;
    const auto count = number(8, 4);
    for (std::uint32_t i = 0; i < count && size - pos >= 4; ++i) {
        const auto type = bytes[pos];
        const size_t nameSize = number(pos + 2, 2);
        pos += 4;
        if (padded(nameSize) + 4 > size - pos) return {};
        std::string_view name(reinterpret_cast<const char*>(bytes + pos), nameSize);
        pos += padded(nameSize) + 4;
        if (type == 1) {
            if (size - pos < 4) return {};
            const size_t length = number(pos, 4);
            pos += 4;
            if (length > size - pos || padded(length) > size - pos) return {};
            if (name == "Net/ThemeName")
                return {reinterpret_cast<const char*>(bytes + pos), length};
            pos += padded(length);
        } else {
            const size_t length = type == 0 ? 4 : 8;
            if (type > 2 || length > size - pos) return {};
            pos += length;
        }
    }
    return {};
}

class X11Contrast {
    Display* display_;
    Atom selection_, property_, manager_;
    ::Window owner_ = None;
    std::string systemTheme_, environmentTheme_;
    bool watching_ = false;
    void reload() {
        XGrabServer(display_);
        owner_ = XGetSelectionOwner(display_, selection_);
        systemTheme_.clear();
        if (owner_) {
            XWindowAttributes attr{};
            XGetWindowAttributes(display_, owner_, &attr);
            XSelectInput(display_, owner_, attr.your_event_mask | PropertyChangeMask | StructureNotifyMask);
            unsigned char* data = nullptr;
            Atom type; int format; unsigned long count, remaining;
            if (XGetWindowProperty(display_, owner_, property_, 0, 65536, False, property_, &type, &format,
                                   &count, &remaining, &data) == Success && type == property_ && format == 8 && !remaining)
                systemTheme_ = settingsThemeName(data, count);
            if (data) XFree(data);
        }
        XUngrabServer(display_);
        XFlush(display_);
    }
public:
    explicit X11Contrast(Display* display) : display_(display) {}
    bool enabled() {
        if (!watching_) {
            watching_ = true;
            if (const char* value = std::getenv("GTK_THEME")) environmentTheme_ = value;
            const auto selection = "_XSETTINGS_S" + std::to_string(DefaultScreen(display_));
            selection_ = XInternAtom(display_, selection.c_str(), False);
            property_ = XInternAtom(display_, "_XSETTINGS_SETTINGS", False);
            manager_ = XInternAtom(display_, "MANAGER", False);
            auto root = DefaultRootWindow(display_);
            XWindowAttributes attr{};
            XGetWindowAttributes(display_, root, &attr);
            XSelectInput(display_, root, attr.your_event_mask | StructureNotifyMask);
            reload();
        }
        return highContrastTheme(systemTheme_) || highContrastTheme(environmentTheme_);
    }
    bool dark() {
        enabled();
        std::string name=environmentTheme_.empty() ? systemTheme_ : environmentTheme_;
        std::transform(name.begin(),name.end(),name.begin(),[](unsigned char c){ return char(std::tolower(c)); });
        return name.find("dark")!=std::string::npos || name=="highcontrastinverse";
    }
    bool changed(const XEvent& event) {
        if (!watching_) return false;
        const bool update = (event.type == PropertyNotify && event.xproperty.window == owner_ && event.xproperty.atom == property_) ||
            (event.type == DestroyNotify && event.xdestroywindow.window == owner_) ||
            (event.type == ClientMessage && event.xclient.message_type == manager_ && event.xclient.format == 32 &&
             static_cast<Atom>(event.xclient.data.l[1]) == selection_);
        if (update) reload();
        return update;
    }
};
}
