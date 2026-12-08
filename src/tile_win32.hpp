#pragma once
#include "control_win32.hpp"
#include "paint_buffer_win32.hpp"
#include "tile_grid.hpp"

namespace xn::ui::win32 {
class TileControl {
public:
    explicit TileControl(Control& control) : grid(control.widget->tileOptions), control_(control) {}
    bool attach();
    detail::TileGrid grid;
private:
    Control& control_;
    HWND editor_=nullptr;
    bool losingFocus_=false, composing_=false;
    bool openNameEditor(detail::TileRect rect,const std::wstring& initial);
    static LRESULT CALLBACK editProcedure(HWND,UINT,WPARAM,LPARAM,UINT_PTR,DWORD_PTR);
    PaintBuffer buffer_;
    void resize();
    void paint(HDC dc);
    static LRESULT CALLBACK procedure(HWND,UINT,WPARAM,LPARAM,UINT_PTR,DWORD_PTR);
};
}
