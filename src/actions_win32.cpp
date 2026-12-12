#include "actions_win32.hpp"
#include "icon_win32.hpp"
#include <commctrl.h>
#include <algorithm>

namespace xn::ui::win32 {
namespace {
constexpr wchar_t property[] = L"XnWidgets.Actions";
constexpr UINT firstToken = 0x8000;
wchar_t upper(wchar_t key) { return key >= L'a' && key <= L'z' ? key - L'a' + L'A' : key; }
}

Actions::~Actions() {
    detach();
}

HWND formWindow(HWND child) {
    for (HWND w = child; w; w = GetAncestor(w, GA_PARENT))
        if (GetPropW(w, property)) return w;
    return nullptr;
}

void Actions::detach() {
    if (hook_) UnhookWindowsHookEx(hook_);
    if (window_ && IsWindow(window_)) RemovePropW(window_, property);
    hook_ = nullptr;
    window_ = nullptr;
}

UINT Actions::bind(Id id, Shortcut key, HWND scope) {
    if (id <= 0) return 0;
    key.key = upper(key.key);
    for (size_t i = 0; i < bindings_.size(); ++i) {
        const auto& b = bindings_[i];
        if (b.id == id && b.scope == scope && b.key.key == key.key && b.key.ctrl == key.ctrl &&
            b.key.alt == key.alt && b.key.shift == key.shift) return firstToken + static_cast<UINT>(i);
    }
    if (bindings_.size() >= 0xffff - firstToken) return 0;
    if (key.key && !hook_) {
        hook_ = SetWindowsHookExW(WH_GETMESSAGE, keys, nullptr, GetCurrentThreadId());
        if (!hook_) return 0;
    }
    bindings_.push_back({id, key, scope});
    return firstToken + static_cast<UINT>(bindings_.size() - 1);
}

Id Actions::command(UINT token) const {
    if (token < firstToken || token - firstToken >= bindings_.size()) return 0;
    Id id = bindings_[token - firstToken].id;
    return disabled_.count(id) ? 0 : id;
}

void Actions::enable(Id id, bool enabled) {
    if (enabled) disabled_.erase(id);
    else disabled_.insert(id);
    HMENU bar = GetMenu(window_);
    if (!bar) return;
    for (size_t i = 0; i < bindings_.size(); ++i)
        if (bindings_[i].id == id)
            EnableMenuItem(bar, firstToken + static_cast<UINT>(i), MF_BYCOMMAND | (enabled ? MF_ENABLED : MF_GRAYED));
}

HMENU Actions::makeMenu(const std::vector<Command>& commands, HWND scope, MenuImages& images) {
    HMENU menu = CreatePopupMenu();
    if (!menu) return nullptr;
    for (const auto& action : commands) {
        const UINT token = bind(action.id, action.shortcut, scope);
        auto caption = action.caption;
        const auto key = action.shortcut;
        if (key.key) {
            caption += L'\t';
            if (key.ctrl) caption += L"Ctrl+";
            if (key.alt) caption += L"Alt+";
            if (key.shift) caption += L"Shift+";
            caption += upper(key.key);
        }
        const UINT flags = MF_STRING | (disabled_.count(action.id) ? MF_GRAYED : MF_ENABLED);
        if (!token || !AppendMenuW(menu, flags, token, caption.c_str())) {
            DestroyMenu(menu);
            return nullptr;
        }
        if (action.icon) {
            const int side = MulDiv(16, GetDpiForWindow(window_), 96);
            if (const auto* raster = action.icon->rasterFor(side)) {
                MENUITEMINFOW info{sizeof(info)};
                info.fMask = MIIM_BITMAP;
                info.hbmpItem = iconBitmap(*raster,side,side,side);
                if (info.hbmpItem) {
                    if (SetMenuItemInfoW(menu, GetMenuItemCount(menu)-1, TRUE, &info)) images.owned.push_back(info.hbmpItem);
                    else DeleteObject(info.hbmpItem);
                }
            }
        }
    }
    return menu;
}

bool Actions::initialize(HWND window, const std::vector<Menu>& menus) {
    window_ = window;
    if (!SetPropW(window_, property, this)) return false;
    if (menus.empty()) return true;
    HMENU bar = CreateMenu();
    if (!bar) return false;
    for (const auto& group : menus) {
        HMENU popup = makeMenu(group.commands, nullptr, barImages_);
        if (!popup || !AppendMenuW(bar, MF_POPUP, reinterpret_cast<UINT_PTR>(popup), group.title.c_str())) {
            if (popup) DestroyMenu(popup);
            DestroyMenu(bar);
            return false;
        }
    }
    if (SetMenu(window, bar)) return true; // Windows destroys the attached menu with its window.
    DestroyMenu(bar);
    return false;
}

bool Actions::attach(HWND child, const Widget& w) {
    if (w.shortcut.key && !bind(w.id, w.shortcut, nullptr)) return false;
    for (const auto& action : w.contextMenu)
        if (!bind(action.id, action.shortcut, child)) return false;
    if (!w.contextMenu.empty()) contexts_[child] = &w.contextMenu;
    if (w.tooltip.empty()) return true;
    if (!tips_) {
        INITCOMMONCONTROLSEX init{sizeof(init), ICC_WIN95_CLASSES};
        if (!InitCommonControlsEx(&init)) return false;
        tips_ = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, nullptr, WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX,
                               0, 0, 0, 0, window_, nullptr, GetModuleHandleW(nullptr), nullptr);
        if (!tips_) return false;
    }
    TTTOOLINFOW tool{TTTOOLINFOW_V1_SIZE};
    tool.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
    tool.hwnd = GetParent(child);
    tool.uId = reinterpret_cast<UINT_PTR>(child);
    tool.lpszText = const_cast<wchar_t*>(w.tooltip.c_str());
    return SendMessageW(tips_, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&tool)) != 0;
}

bool Actions::popup(HWND child, POINT at) {
    while (child && child != window_ && !contexts_.count(child)) child = GetParent(child);
    if (!child || child == window_ || !IsWindowEnabled(child)) return false;
    MenuImages images;
    HMENU menu = makeMenu(*contexts_.at(child), child, images);
    if (!menu) return false;
    if (at.x == -1 && at.y == -1) {
        RECT r{};
        GetWindowRect(child, &r);
        at = {r.left, r.bottom};
    }
    const UINT token = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON, at.x, at.y, 0, window_, nullptr);
    DestroyMenu(menu);
    if (token) SendMessageW(window_, WM_COMMAND, token, 0);
    return true;
}

LRESULT CALLBACK Actions::keys(int code, WPARAM remove, LPARAM data) {
    if (code == HC_ACTION && remove == PM_REMOVE) {
        auto& msg = *reinterpret_cast<MSG*>(data);
        if (msg.message == WM_KEYDOWN || msg.message == WM_SYSKEYDOWN) {
            HWND root = formWindow(msg.hwnd);
            auto* self = reinterpret_cast<Actions*>(GetPropW(root, property));
            auto down = [](int vk) { return GetKeyState(vk) < 0; };
            if (self && IsWindowEnabled(root)) {
                for (size_t i = 0; i < self->bindings_.size(); ++i) {
                    const auto& b = self->bindings_[i];
                    if (b.scope && b.scope != msg.hwnd && !IsChild(b.scope, msg.hwnd)) continue;
                    if (!b.key.key || b.key.key != msg.wParam || b.key.ctrl != down(VK_CONTROL) ||
                        b.key.shift != down(VK_SHIFT) || b.key.alt != down(VK_MENU)) continue;
                    msg.hwnd = root;
                    msg.message = WM_COMMAND;
                    msg.wParam = MAKEWPARAM(firstToken + static_cast<UINT>(i), 1);
                    msg.lParam = 0;
                    break;
                }
            }
        }
    }
    return CallNextHookEx(nullptr, code, remove, data);
}
}
