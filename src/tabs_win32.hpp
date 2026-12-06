#pragma once

#include "xn/ui.hpp"
#include <windows.h>

namespace xn::ui::win32 {
HWND createPage(HWND parent, const std::wstring& title);
// The header and page hosts are siblings, so dialog navigation can enter the visible page.
struct TabPages {
    HWND header = nullptr;
    std::vector<HWND> pages;
    int headerHeight = 0;

    bool create(HWND parent, int nativeId, const Widget& widget);
    int selected() const;
    void select(int index);
    void showSelection();
    int pageOf(HWND child) const;
};
} // namespace xn::ui::win32
