#pragma once
#include <cstdlib>
#include <filesystem>

namespace xn::examples {
inline std::filesystem::path layoutPath(const char* application) {
    std::filesystem::path directory;
#ifdef _WIN32
    // Keep Unicode profile paths in the native Windows encoding.
    wchar_t* local = nullptr;
    if (_wdupenv_s(&local, nullptr, L"LOCALAPPDATA") == 0 && local) directory = local;
    std::free(local);
#elif defined(__APPLE__)
    if (const char* home = std::getenv("HOME"); home && *home)
        directory = std::filesystem::path(home) / "Library" / "Application Support";
#else
    if (const char* state = std::getenv("XDG_STATE_HOME"); state && std::filesystem::path(state).is_absolute())
        directory = state;
    else if (const char* home = std::getenv("HOME"); home && *home)
        directory = std::filesystem::path(home) / ".local" / "state";
#endif
    if (directory.empty()) return {};
    return directory / "XnWidgets" / application / "layout.xndock";
}
}
