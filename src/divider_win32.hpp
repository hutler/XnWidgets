#pragma once

#include "split_layout.hpp"
#include "paint_buffer_win32.hpp"
#include "theme_win32.hpp"
#include "xn/split.hpp"
#include <functional>
#include <memory>

namespace xn::ui::win32 {

class Divider {
public:
    using Resize = std::function<void(double)>;
    Divider() = default;
    Divider(const Divider&) = delete;
    Divider& operator=(const Divider&) = delete;
    ~Divider();
    bool create(HWND parent, int controlId, const wchar_t* name, Resize resize);
    HWND window() const { return window_; }
    // Bounds are in parent client pixels. Layout units may be pixels or scaled logical units.
    void arrange(RECT bounds, Axis axis, SplitRange range, double ratio, double pixelsPerUnit);
    void setAppearance(const Appearance& appearance, const Theme& theme, std::shared_ptr<const ControlStyle> style = {});

private:
    HWND window_ = nullptr;
    PaintBuffer buffer_;
    Axis axis_ = Axis::horizontal;
    SplitRange range_{};
    int origin_ = 0, grabOffset_ = 0;
    double ratio_ = 0.5, original_ = 0.5, pixelsPerUnit_ = 1;
    bool dragging_ = false, hover_ = false;
    Appearance appearance_{lightPalette, false, false};
    ControlStyle typeStyle_;
    std::shared_ptr<const ControlStyle> style_;
    Resize resize_;

    int pointer(LPARAM lp) const;
    void move(int position);
    void finish(bool restore);
    void paint(HDC dc) const;
    static LRESULT CALLBACK procedure(HWND, UINT, WPARAM, LPARAM);
};
} // namespace xn::ui::win32
