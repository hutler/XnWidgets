#pragma once

#include "xn/ui.hpp"
#include <windows.h>
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <string>

namespace inspector {
inline constexpr int nameLimit = 256;
struct Object {
    std::wstring name;
    bool visible;
};
using Objects = std::map<xn::ui::Id, Object>;

inline std::filesystem::path profileDirectory() {
    wchar_t* local = nullptr;
    if (_wdupenv_s(&local, nullptr, L"LOCALAPPDATA") != 0 || !local) return {};
    std::filesystem::path directory(local);
    std::free(local);
    if (!directory.is_absolute()) return {};
    return directory / L"XnWidgets" / L"ObjectInspector";
}

// Private-profile structs store a checked byte record under each stable ID.
// The v1 section fixes the size and encoding, including empty UTF-16 names.
struct SavedObject {
    wchar_t name[nameLimit + 1];
    wchar_t visible;
};
inline constexpr wchar_t section[] = L"Objects.v1";

inline void loadObjects(const std::filesystem::path& file, Objects& objects) {
    for (auto& [id, object] : objects) {
        SavedObject record{};
        if (!GetPrivateProfileStructW(section, std::to_wstring(id).c_str(), &record, sizeof(record), file.c_str()) ||
            record.name[nameLimit] != 0 || (record.visible != 0 && record.visible != 1)) continue;
        object = {record.name, record.visible != 0};
    }
}

template<class Write>
bool replaceProfile(const std::filesystem::path& file, Write write) {
    std::error_code error;
    std::filesystem::create_directories(file.parent_path(), error);
    if (error) return false;
    auto temporary = file;
    temporary += L"." + std::to_wstring(GetCurrentProcessId()) + L"." + std::to_wstring(GetTickCount64()) + L".tmp";
    if (write(temporary) && MoveFileExW(temporary.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        return true;
    DeleteFileW(temporary.c_str());
    return false;
}

inline bool saveObjects(const std::filesystem::path& file, const Objects& objects) {
    return replaceProfile(file, [&](const std::filesystem::path& temporary) {
        for (const auto& [id, object] : objects) {
            SavedObject record{};
            if (object.name.size() > nameLimit) return false;
            std::copy(object.name.begin(), object.name.end(), record.name);
            record.visible = object.visible;
            if (!WritePrivateProfileStructW(section, std::to_wstring(id).c_str(), &record, sizeof(record), temporary.c_str()))
                return false;
        }
        return true;
    });
}

inline xn::ui::Id loadSelection(const std::filesystem::path& file, xn::ui::Id fallback) {
    xn::ui::Id id{};
    return GetPrivateProfileStructW(L"Tree.v1", L"SelectedId", &id, sizeof(id), file.c_str()) ? id : fallback;
}

inline bool saveSelection(const std::filesystem::path& file, xn::ui::Id id) {
    return replaceProfile(file, [&](const std::filesystem::path& temporary) {
        return WritePrivateProfileStructW(L"Tree.v1", L"SelectedId", &id, sizeof(id), temporary.c_str());
    });
}
}
