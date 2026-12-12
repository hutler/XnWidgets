#pragma once
#include "control_win32.hpp"
#include "paint_buffer_win32.hpp"
#include "tile_peer.hpp"

namespace xn::ui::win32 {
struct TileHost {
    virtual ~TileHost() = default;
    std::shared_ptr<detail::TilePeer> grid;
};
using TileHostFactory = std::unique_ptr<TileHost> (*)(Control&);
inline std::atomic<TileHostFactory> tileHostFactory{nullptr};

class TileControl final : public TileHost {
public:
    explicit TileControl(Control& control) : control_(control) {}
    bool attach();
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
