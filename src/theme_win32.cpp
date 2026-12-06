#include "theme_win32.hpp"
#include <dwmapi.h>

namespace xn::ui::win32 {

static Color systemColor(int role) {
    COLORREF value = GetSysColor(role);
    return (Color(GetRValue(value)) << 16) | (Color(GetGValue(value)) << 8) | GetBValue(value);
}

Appearance resolve(const Theme& theme) {
    HIGHCONTRASTW contrast{sizeof(contrast)};
    if (SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(contrast), &contrast, 0) &&
        (contrast.dwFlags & HCF_HIGHCONTRASTON)) {
        return {{systemColor(COLOR_WINDOW), systemColor(COLOR_WINDOW), systemColor(COLOR_BTNFACE),
                 systemColor(COLOR_HIGHLIGHT), systemColor(COLOR_WINDOWTEXT), systemColor(COLOR_WINDOWTEXT),
                 systemColor(COLOR_WINDOWFRAME), systemColor(COLOR_HIGHLIGHT), systemColor(COLOR_HIGHLIGHTTEXT),
                 systemColor(COLOR_HIGHLIGHTTEXT)}, false, true};
    }
    bool dark = theme.mode == ThemeMode::dark;
    if (theme.mode == ThemeMode::system) {
        DWORD light = 1, bytes = sizeof(light);
        const auto status = RegGetValueW(HKEY_CURRENT_USER,
            L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme",
            RRF_RT_REG_DWORD, nullptr, &light, &bytes);
        dark = status == ERROR_SUCCESS && !light;
    }
    return {dark ? theme.dark : theme.light, dark, false};
}

void applyCaption(HWND window, const Appearance& a) {
    BOOL dark = a.dark;
    DwmSetWindowAttribute(window, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
    COLORREF face = a.highContrast ? DWMWA_COLOR_DEFAULT : native(a.colors.background);
    COLORREF text = a.highContrast ? DWMWA_COLOR_DEFAULT : native(a.colors.text);
    DwmSetWindowAttribute(window, DWMWA_CAPTION_COLOR, &face, sizeof(face));
    DwmSetWindowAttribute(window, DWMWA_TEXT_COLOR, &text, sizeof(text));
}
} // namespace xn::ui::win32
