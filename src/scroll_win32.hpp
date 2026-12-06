#pragma once

#include "theme_win32.hpp"
#include <functional>

namespace xn::ui::win32 {

class ScrollArea {
public:
    using Layout = std::function<void(int width, int height, int offset)>;
    bool create(HWND parent, int nativeId, const wchar_t* name, ScrollArea* outer, Layout layout);
    HWND window() const { return window_; }
    bool watchChild(HWND child, bool handlesPageKeys = false, bool handlesWheel = false);
    void updateTabStop();
    void arrange(int x, int y, int width, int height, int contentHeight, double scale);
    void setBackground(COLORREF color);
    bool wheel(int delta);

private:
    HWND window_ = nullptr;
    ScrollArea* outer_ = nullptr;
    Layout layout_;
    int page_ = 0, maximum_ = 0, offset_ = 0, wheelRemainder_ = 0;
    double scale_ = 1;
    COLORREF background_ = GetSysColor(COLOR_BTNFACE);
    static LRESULT CALLBACK procedure(HWND, UINT, WPARAM, LPARAM);
    static LRESULT CALLBACK childProcedure(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
    void layoutContent();
    void moveTo(int position);
    void reveal(HWND child);
    void scroll(UINT command);
    int line() const;
};

} // namespace xn::ui::win32
