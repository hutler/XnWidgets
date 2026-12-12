#include "tile_win32.hpp"
#include "icon_win32.hpp"
#include <windowsx.h>

namespace xn::ui::win32 {
using namespace detail;
bool TileControl::attach() {
    auto mount=tileFactory.load(std::memory_order_relaxed);
    if (!mount) return false;
    grid=mount(*control_.widget);
    control_.widget->tileItems.reset();
    grid->invalidate=[this]{ InvalidateRect(control_.window,nullptr,FALSE); };
    grid->openEditor=[this](TileRect r,const std::wstring& s){return openNameEditor(r,s);};
    grid->positionEditor=[this](TileRect r) {
        SetWindowPos(editor_,nullptr,r.x,r.y,r.w,r.h,SWP_NOACTIVATE|SWP_NOZORDER);
    };
    grid->closeEditor=[this] {
        if (!losingFocus_ && GetFocus()==editor_) SetFocus(control_.window);
        ShowWindow(editor_,SW_HIDE);
    };
    return SetWindowSubclass(control_.window,procedure,1,reinterpret_cast<DWORD_PTR>(this))!=FALSE;
}
bool TileControl::openNameEditor(TileRect r,const std::wstring& initial) {
    auto parent=control_.window;
    if (!IsWindowVisible(parent) || !IsWindowEnabled(parent)) return false;
    if (!editor_) {
        editor_=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|WS_BORDER|ES_AUTOHSCROLL,
            0,0,1,1,parent,nullptr,GetModuleHandleW(nullptr),nullptr);
        if (!editor_) return false;
        if (!SetWindowSubclass(editor_,editProcedure,1,reinterpret_cast<DWORD_PTR>(this))) {
            DestroyWindow(editor_);
            editor_=nullptr;
            return false;
        }
        SetWindowLongPtrW(parent,GWL_STYLE,GetWindowLongPtrW(parent,GWL_STYLE)|WS_CLIPCHILDREN);
    }
    composing_=false;
    SetWindowTextW(editor_,initial.c_str());
    SendMessageW(editor_,WM_SETFONT,SendMessageW(parent,WM_GETFONT,0,0),FALSE);
    SetWindowPos(editor_,HWND_TOP,r.x,r.y,r.w,r.h,SWP_SHOWWINDOW|SWP_NOACTIVATE);
    SetFocus(editor_);
    if (GetFocus()!=editor_) { ShowWindow(editor_,SW_HIDE); return false; }
    SendMessageW(editor_,EM_SETSEL,0,-1);
    return true;
}
LRESULT CALLBACK TileControl::editProcedure(HWND w,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR data) {
    auto& tile=*reinterpret_cast<TileControl*>(data);
    switch (msg) {
    case WM_GETDLGCODE:
        if (lp && (wp==VK_RETURN || wp==VK_ESCAPE)) return DLGC_WANTMESSAGE;
        break;
    case WM_IME_STARTCOMPOSITION: tile.composing_=true; break;
    case WM_IME_ENDCOMPOSITION: tile.composing_=false; break;
    case WM_KEYDOWN:
        if (tile.composing_) break;
        if (wp==VK_ESCAPE) { tile.grid->cancelRename(); return 0; }
        if (wp==VK_RETURN) {
            std::wstring value(GetWindowTextLengthW(w)+1,L'\0');
            value.resize(GetWindowTextW(w,value.data(),static_cast<int>(value.size())));
            tile.grid->submitRename(value);
            return 0;
        }
        break;
    case WM_CHAR: if (!tile.composing_ && (wp==VK_RETURN || wp==VK_ESCAPE)) return 0; break;
    case WM_KILLFOCUS:
        tile.losingFocus_=true;
        tile.grid->cancelRename();
        tile.losingFocus_=false;
        break;
    case WM_NCDESTROY: RemoveWindowSubclass(w,editProcedure,id); break;
    }
    return DefSubclassProc(w,msg,wp,lp);
}
void TileControl::resize() {
    RECT r{};
    GetClientRect(control_.window,&r);
    grid->resize(r.right,r.bottom,GetDpiForWindow(control_.window)*(*control_.scale)/9600.);
}
void TileControl::paint(HDC dc) {
    resize();
    auto font=SendMessageW(control_.window,WM_GETFONT,0,0);
    const int saved=SaveDC(dc);
    if (font) SelectObject(dc,reinterpret_cast<HFONT>(font));
    SetBkMode(dc,TRANSPARENT);
    TilePainter painter;
    painter.fill=[&](TileRect r,Color color) {
        RECT rect{r.x,r.y,r.x+r.w,r.y+r.h};
        SetDCBrushColor(dc,native(color));
        FillRect(dc,&rect,static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    };
    painter.text=[&](TileRect r,const std::wstring& value,Color color) {
        RECT rect{r.x,r.y,r.x+r.w,r.y+r.h};
        SetTextColor(dc,native(color));
        DrawTextW(dc,value.c_str(),static_cast<int>(value.size()),&rect,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);
    };
    painter.image=[&](TileRect r,const IconRaster& raster,Color) {
        const int side=std::max(r.w,r.h);
        auto bitmap=iconBitmap(raster,side,r.w,r.h);
        if (!bitmap) return;
        if (auto source=CreateCompatibleDC(dc)) {
            auto old=SelectObject(source,bitmap);
            GdiAlphaBlend(dc,r.x,r.y,r.w,r.h,source,(side-r.w)/2,(side-r.h)/2,r.w,r.h,{AC_SRC_OVER,0,255,AC_SRC_ALPHA});
            SelectObject(source,old);
            DeleteDC(source);
        }
        DeleteObject(bitmap);
    };
    auto palette=control_.appearance->colors;
    auto style=control_.colors();
    palette.background=style.background;
    palette.text=style.text;
    palette.accent=style.accent;
    grid->paint(painter,palette,GetFocus()==control_.window);
    RestoreDC(dc,saved);
}

static std::optional<TileKey> keyFor(WPARAM key) {
    switch(key) {
    case VK_LEFT: return TileKey::left;
    case VK_RIGHT: return TileKey::right;
    case VK_UP: return TileKey::up;
    case VK_DOWN: return TileKey::down;
    case VK_HOME: return TileKey::home;
    case VK_END: return TileKey::end;
    case VK_PRIOR: return TileKey::pageUp;
    case VK_NEXT: return TileKey::pageDown;
    case VK_RETURN: return TileKey::enter;
    default: return {};
    }
}
static TilePointer pointer(HWND window,LPARAM coordinates) {
    const int x=GET_X_LPARAM(coordinates),y=GET_Y_LPARAM(coordinates);
    POINT screen{x,y};
    ClientToScreen(window,&screen);
    return {x,y,screen.x,screen.y};
}
LRESULT CALLBACK TileControl::procedure(HWND w,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR data) {
    auto& tile=*reinterpret_cast<TileControl*>(data);
    switch(msg) {
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps{};
        auto dc=BeginPaint(w,&ps);
        tile.buffer_.present(w,dc,ps.rcPaint,[&](HDC target){ tile.paint(target); });
        EndPaint(w,&ps);
        return 0;
    }
    case WM_PRINTCLIENT: tile.paint(reinterpret_cast<HDC>(wp)); return 0;
    case WM_SIZE: tile.resize(); tile.grid->refresh(); break;
    case WM_SETFONT: if (tile.editor_) SendMessageW(tile.editor_,WM_SETFONT,wp,lp); break;
    case WM_KILLFOCUS: case WM_CANCELMODE:
        tile.grid->cancel();
        if (GetCapture()==w) ReleaseCapture();
        tile.grid->refresh(); break;
    case WM_CAPTURECHANGED: tile.grid->cancel(); break;
    case WM_SETFOCUS: tile.grid->refresh(); break;
    case WM_GETDLGCODE: return DLGC_WANTARROWS | (lp && (keyFor(wp) || (wp==VK_ESCAPE && tile.grid->tracking())) ? DLGC_WANTMESSAGE : 0);
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK:
        SetFocus(w);
        tile.grid->press(pointer(w,lp),wp&MK_CONTROL,wp&MK_SHIFT,msg==WM_LBUTTONDBLCLK);
        if (tile.grid->tracking()) SetCapture(w);
        return 0;
    case WM_MOUSEMOVE: tile.grid->move(pointer(w,lp)); break;
    case WM_LBUTTONUP:
        tile.grid->release(pointer(w,lp));
        if (GetCapture()==w) ReleaseCapture();
        return 0;
    case WM_RBUTTONUP:
        if (!tile.control_.widget->tileOptions || !tile.control_.widget->tileOptions->onContext) break;
        SetFocus(w);
        tile.grid->context(pointer(w,lp));
        return 0;
    case WM_CONTEXTMENU:
        if (lp==-1 && tile.grid->keyboardContext([w](int x,int y) {
            POINT p{x,y}; ClientToScreen(w,&p); return MenuPoint{p.x,p.y};
        })) return 0;
        break;
    case WM_MOUSEWHEEL: tile.grid->scroll(-double(GET_WHEEL_DELTA_WPARAM(wp))/WHEEL_DELTA); return 0;
    case WM_KEYDOWN:
        if (wp==VK_ESCAPE && tile.grid->tracking()) {
            tile.grid->cancel();
            if (GetCapture()==w) ReleaseCapture();
            return 0;
        }
        if (auto key=keyFor(wp)) { tile.grid->key(*key,GetKeyState(VK_SHIFT)<0); return 0; }
        break;
    case WM_NCDESTROY: RemoveWindowSubclass(w,procedure,id); break;
    }
    return DefSubclassProc(w,msg,wp,lp);
}
}

namespace xn::ui::detail {
void enableTiles() {
    win32::tileHostFactory.store([](win32::Control& control) -> std::unique_ptr<win32::TileHost> {
        auto host=std::make_unique<win32::TileControl>(control);
        if (!host->attach()) return {};
        return host;
    }, std::memory_order_relaxed);
}
}
