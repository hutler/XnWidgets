#pragma once
#include "command_menu.hpp"
#include "theme_win32.hpp"
#include <map>

namespace xn::dock::detail {
// Native menu tracking supplies capture, cascades and keyboard navigation.
// Item data belongs to the immutable bar or to a popup snapshot until tracking returns.
struct WinCommandMenu {
    std::map<const ui::MenuEntry*,bool> entries; // true for a menu-bar heading
    // The host owns the brush while the native menu references it.
    HBRUSH background=nullptr;
    HFONT font=nullptr;
    UINT fontDpi=0;
    ~WinCommandMenu() {
        if (font) DeleteObject(font);
        if (background) DeleteObject(background);
    }
    HFONT menuFont(HWND owner) {
        const UINT dpi=GetDpiForWindow(owner);
        if (fontDpi!=dpi || !font) {
            NONCLIENTMETRICSW metrics{sizeof(metrics)};
            if (SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS,sizeof(metrics),&metrics,0,dpi)) {
                if (font) DeleteObject(font);
                font=CreateFontIndirectW(&metrics.lfMenuFont);
                fontDpi=dpi;
            }
        }
        return font ? font : static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
    }
    void applyBackground(HMENU menu,ui::Color color) {
        auto brush=CreateSolidBrush(ui::win32::native(color));
        if (!brush) return;
        MENUINFO info{sizeof(info)}; info.fMask=MIM_BACKGROUND|MIM_APPLYTOSUBMENUS; info.hbrBack=brush;
        if (!SetMenuInfo(menu,&info)) { DeleteObject(brush); return; }
        if (background) DeleteObject(background);
        background=brush;
    }
    bool append(HMENU menu,const ui::MenuItems& items,const ui::MenuActions& actions,bool headings=false) {
        for (const auto& entry : items) {
            MENUITEMINFOW info{sizeof(info)};
            info.fMask=MIIM_FTYPE;
            if (entry.caption.empty()) info.fType=MFT_SEPARATOR;
            else {
                info.fMask|=MIIM_STRING|MIIM_DATA|MIIM_STATE|MIIM_ID;
                info.fType=MFT_OWNERDRAW;
                info.dwTypeData=const_cast<wchar_t*>(entry.caption.c_str());
                info.dwItemData=reinterpret_cast<ULONG_PTR>(&entry);
                info.wID=static_cast<UINT>(entry.id);
                entries.emplace(&entry,headings);
                if (!entry.children.empty()) {
                    info.fMask|=MIIM_SUBMENU;
                    info.hSubMenu=CreatePopupMenu();
                    MENUINFO mode{sizeof(mode)};
                    mode.fMask=MIM_STYLE; mode.dwStyle=MNS_NOTIFYBYPOS;
                    if (!info.hSubMenu || !SetMenuInfo(info.hSubMenu,&mode) ||
                        !append(info.hSubMenu,entry.children,actions)) {
                        if (info.hSubMenu) DestroyMenu(info.hSubMenu);
                        return false;
                    }
                } else {
                    auto state=menuState(actions,entry.id);
                    info.fState=(state.enabled ? MFS_ENABLED : MFS_DISABLED)|(state.checked ? MFS_CHECKED : 0);
                }
            }
            if (!InsertMenuItemW(menu,GetMenuItemCount(menu),TRUE,&info)) {
                if (info.hSubMenu) DestroyMenu(info.hSubMenu);
                return false;
            }
        }
        return true;
    }
    const ui::MenuEntry* item(HMENU menu,int position) const {
        MENUITEMINFOW info{sizeof(info)}; info.fMask=MIIM_DATA;
        if (!GetMenuItemInfoW(menu,position,TRUE,&info)) return nullptr;
        auto* entry=reinterpret_cast<const ui::MenuEntry*>(info.dwItemData);
        return entries.count(entry) ? entry : nullptr;
    }
    void refresh(HMENU menu,const ui::MenuActions& actions) const {
        for (int i=0;i<GetMenuItemCount(menu);++i) if (auto* e=item(menu,i); e && e->id) {
            auto state=menuState(actions,e->id);
            MENUITEMINFOW info{sizeof(info)}; info.fMask=MIIM_STATE;
            info.fState=(state.enabled ? MFS_ENABLED : MFS_DISABLED)|(state.checked ? MFS_CHECKED : 0);
            SetMenuItemInfoW(menu,i,TRUE,&info);
        }
    }
    bool measure(HWND window,MEASUREITEMSTRUCT& m) {
        auto* e=reinterpret_cast<const ui::MenuEntry*>(m.itemData);
        auto it=entries.find(e);
        if (m.CtlType!=ODT_MENU || it==entries.end()) return false;
        HDC dc=GetDC(window); if (!dc) return false;
        auto previous=SelectObject(dc,menuFont(window));
        SIZE size{}; GetTextExtentPoint32W(dc,e->caption.data(),int(e->caption.size()),&size);
        SelectObject(dc,previous); ReleaseDC(window,dc);
        auto unit=MulDiv(20,GetDpiForWindow(window),96);
        m.itemWidth=size.cx+(it->second ? unit/2 : 2*unit);
        m.itemHeight=std::max<int>(size.cy+unit/3,unit); return true;
    }
    bool draw(HWND owner,const DRAWITEMSTRUCT& d,const ui::Palette& palette) {
        auto* e=reinterpret_cast<const ui::MenuEntry*>(d.itemData);
        auto it=entries.find(e);
        if (d.CtlType!=ODT_MENU || it==entries.end()) return false;
        const bool selected=(d.itemState&(ODS_SELECTED|ODS_HOTLIGHT))!=0;
        const int saved=SaveDC(d.hDC);
        SelectObject(d.hDC,menuFont(owner));
        SetDCBrushColor(d.hDC,ui::win32::native(selected ? palette.selection : palette.raised));
        FillRect(d.hDC,&d.rcItem,static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        SetBkMode(d.hDC,TRANSPARENT);
        SetTextColor(d.hDC,ui::win32::native((d.itemState&ODS_DISABLED) ? palette.muted :
                                            selected ? palette.onSelection : palette.text));
        RECT rect=d.rcItem;
        const int indent=rect.bottom-rect.top;
        if (!it->second && (d.itemState&ODS_CHECKED)) DrawTextW(d.hDC,L"✓",1,&rect,DT_LEFT|DT_VCENTER|DT_SINGLELINE);
        if (!it->second) rect.left+=indent;
        DrawTextW(d.hDC,e->caption.c_str(),-1,&rect,DT_VCENTER|DT_SINGLELINE|(it->second ? DT_CENTER : DT_LEFT));
        RestoreDC(d.hDC,saved);
        return true;
    }
};
}
