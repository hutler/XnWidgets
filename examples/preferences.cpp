#include "preferences.hpp"
#include "xn/ui.hpp"

#include <windows.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cwchar>

namespace demo {
using namespace xn::ui;

constexpr wchar_t settingsKey[] = L"Software\\XnWidgets\\SettingsDemo";
constexpr const wchar_t* choices[] = {L"system", L"light", L"dark", L"custom"};

bool validTitle(const std::wstring& title) {
    return title.size() <= 80 && title.find_first_not_of(L" \t") != title.npos &&
           title.find_first_of(L"\r\n") == title.npos;
}

bool validScale(double scale) { return scale >= minScale && scale <= maxScale; }

Settings loadSettings() {
    wchar_t buffer[256]{};
    DWORD bytes = sizeof(buffer);
    if (RegGetValueW(HKEY_CURRENT_USER, settingsKey, L"Window", RRF_RT_REG_MULTI_SZ, nullptr,
                     buffer, &bytes) != ERROR_SUCCESS) return {};
    std::array<std::wstring, 3> values;
    const wchar_t* pos = buffer;
    const wchar_t* end = buffer + bytes / sizeof(wchar_t);
    for (auto& value : values) {
        const auto next = std::find(pos, end, L'\0');
        if (next == end) return {};
        value.assign(pos, next);
        pos = next + 1;
    }
    const auto scale = parseNumber(values[1]);
    if (!validTitle(values[0]) || !scale || !validScale(*scale) ||
        (values[2] != L"0" && values[2] != L"1")) return {};
    Settings result{values[0], *scale, values[2] == L"1"};
    // Older versions stored only the first three strings.
    const auto choiceEnd = std::find(pos, end, L'\0');
    if (pos == end || choiceEnd == end || choiceEnd == pos) return result;
    const std::wstring choice(pos, choiceEnd);
    for (int i = 0; i < 4; ++i) if (choice == choices[i]) result.choice = static_cast<ThemeChoice>(i);
    pos = choiceEnd + 1;
    const auto colorEnd = std::find(pos, end, L'\0');
    if (colorEnd != end && colorEnd - pos == 7 && *pos == L'#') {
        std::wstring digits(pos + 1, colorEnd);
        if (digits.find_first_not_of(L"0123456789abcdefABCDEF") == digits.npos)
            result.accent = static_cast<Color>(std::wcstoul(digits.c_str(), nullptr, 16));
    }
    return result;
}

bool saveSettings(const Settings& settings) {
    std::wstring data = settings.title + L'\0' + formatNumber(settings.scale) + L'\0';
    data += settings.topmost ? L'1' : L'0';
    data += L'\0';
    data += choices[static_cast<int>(settings.choice)];
    data += L'\0';
    data += formatColor(settings.accent);
    data += L'\0'; // c_str() supplies the final terminator of REG_MULTI_SZ.
    return RegSetKeyValueW(HKEY_CURRENT_USER, settingsKey, L"Window", REG_MULTI_SZ, data.c_str(),
                           static_cast<DWORD>((data.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
}

Theme makeTheme(ThemeChoice choice, Color accent) {
    Theme theme;
    if (choice == ThemeChoice::system) return theme;
    theme.mode = choice == ThemeChoice::light ? ThemeMode::light : ThemeMode::dark;
    if (choice != ThemeChoice::custom) return theme;
    auto linear = [](Color channel) {
        const double s = (channel & 255) / 255.0;
        return s <= 0.04045 ? s / 12.92 : std::pow((s + 0.055) / 1.055, 2.4);
    };
    const double luminance = .2126 * linear(accent >> 16) + .7152 * linear(accent >> 8) + .0722 * linear(accent);
    theme.dark = {0x231e2b, 0x302a39, 0x403548, 0x594567, 0xf6eff9, 0xcbbcd3, 0x99899f,
                  accent, luminance > 0.179 ? 0x000000u : 0xffffffu, 0xf6eff9};
    auto& button = theme.controls[Type::button];
    button.normal.background = 0x493a52;
    button.hover.background = 0x5d496a;
    button.cornerRadius = 6;
    theme.controls[Type::textField].normal.background = 0x332b3e;
    theme.controls[Type::numberField] = theme.controls[Type::textField];
    return theme;
}

unsigned int themeChangeMessage() {
    static const UINT msg = RegisterWindowMessageW(L"XnWidgets.Demo.ThemeChanged");
    return msg;
}

void notifyDockWindows() {
    HWND after = nullptr;
    while ((after = FindWindowExW(nullptr, after, L"XnWidgets.Workspace", nullptr)))
        PostMessageW(after, themeChangeMessage(), 0, 0);
}
} // namespace demo
