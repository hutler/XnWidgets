#pragma once

#include "xn/theme.hpp"
#include <string>

namespace demo {
inline constexpr int minScale = 75, maxScale = 150;
enum class ThemeChoice { system, light, dark, custom };
struct Settings {
    std::wstring title = L"Настройки — XnWidgets";
    double scale = 100;
    bool topmost = false;
    ThemeChoice choice = ThemeChoice::system;
    xn::ui::Color accent = 0xe7a5ed;
};
Settings loadSettings();
bool saveSettings(const Settings& settings);
bool validTitle(const std::wstring& title);
bool validScale(double scale);
xn::ui::Theme makeTheme(ThemeChoice choice, xn::ui::Color accent);
unsigned int themeChangeMessage();
void notifyDockWindows();
} // namespace demo
