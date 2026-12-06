#pragma once

#include "dock.hpp"
#include "theme_win32.hpp"
#include <optional>

namespace xn {

const wchar_t* dockAction(Zone zone);

class DockOverlay {
public:
    void show(HWND parent, UINT dpi, const DockGuides& guides, std::optional<Zone> selected, Rect preview);
    void hide();
    bool draw(const DRAWITEMSTRUCT& item, const ui::Palette& colors) const;

private:
    HWND frame_ = nullptr;
    std::array<HWND, 5> tiles_{};
    std::optional<Zone> selected_;
};

} // namespace xn
