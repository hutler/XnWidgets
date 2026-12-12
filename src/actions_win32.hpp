#pragma once

#include "xn/ui.hpp"
#include <windows.h>
#include <set>

namespace xn::ui::win32 {
HWND formWindow(HWND child);
class Actions {
public:
    ~Actions();
    bool initialize(HWND window, const std::vector<Menu>& menus);
    bool attach(HWND child, const Widget& w);
    bool popup(HWND child, POINT at);
    void enable(Id id, bool enabled);
    void detach();
    Id command(UINT token) const;
private:
    struct Binding { Id id; Shortcut key; HWND scope; };
    HWND window_ = nullptr, tips_ = nullptr;
    HHOOK hook_ = nullptr;
    std::vector<Binding> bindings_;
    std::map<HWND, const std::vector<Command>*> contexts_;
    std::set<Id> disabled_;
    UINT bind(Id id, Shortcut key, HWND scope);
    // USER32 borrows MIIM_BITMAP handles for the lifetime of the menu.
    struct MenuImages {
        std::vector<HBITMAP> owned;
        ~MenuImages() { for (auto image : owned) DeleteObject(image); }
    } barImages_;
    HMENU makeMenu(const std::vector<Command>& commands, HWND scope, MenuImages& images);
    static LRESULT CALLBACK keys(int, WPARAM, LPARAM);
};
}
