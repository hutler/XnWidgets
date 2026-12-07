#pragma once

#include "theme_win32.hpp"
#include "xn/ui.hpp"
#include <commctrl.h>
#include <array>

namespace xn::ui { struct SkinAtlas; }
namespace xn::ui::win32 {
inline constexpr int groupPadding = 12; // Logical pixels.
inline constexpr bool isCheckable(Type type) {
    return type == Type::checkBox || type == Type::toggleButton || type == Type::radioButton || type == Type::section;
}
// Kept at a stable address for the lifetime of the native child.
struct Control {
    Widget* widget;
    HWND window;
    const Theme* theme;
    const Appearance* appearance;
    const double* scale;
    std::shared_ptr<const ControlStyle> style;
    bool hover = false;
    int committedIndex = -1;
    bool choosing = false;
    int hotTab = -1;
    int sliderPosition = 0;
    unsigned colorRevision = 0;
    std::array<Control*, 2> stepButtons{}; // Decrease, increase. Owned by the dialog like the edit.

    bool attach();
    ControlPaint colors() const;
    void setSelectedIndex(int index);
    void setSliderValue(int value);
    void updateStepButtons() const;
    void refreshColorCaption() const;
    bool comboNotification(UINT code);
    void drawComboItem(const DRAWITEMSTRUCT& item) const;
private:
    ControlPaint colors(ControlState state) const;
    const SkinAtlas* artwork(Type type) const;
    int artRow(bool field) const;
    double artScale() const;
    void paintCombo(HDC dc) const;
    void paintSlider(HDC dc) const;
    LRESULT drawTableHeader(const NMCUSTOMDRAW& draw) const;
    void paintTabs(HDC dc) const;
    void paintFace(HDC dc) const;
    void paintGroup(HDC dc) const;
    static LRESULT CALLBACK procedure(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
    void paintButton(HDC dc) const;
    void paintEditBorder(HDC dc) const;
    void layoutStepButtons() const;
    void stepNumber(bool increase) const;
};
} // namespace xn::ui::win32
