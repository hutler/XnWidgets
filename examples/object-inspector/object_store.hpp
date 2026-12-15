#pragma once

#include "xn/ui.hpp"
#ifdef _WIN32
#include <windows.h>
#endif
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace inspector {
inline constexpr int nameLimit = 256;
inline const std::vector<std::wstring> layers{L"Default",L"Lighting",L"Environment",L"Overlay"};
inline bool knownLayer(const std::wstring& value) {
    return std::find(layers.begin(),layers.end(),value)!=layers.end();
}
struct Object {
    std::wstring name;
    bool visible;
    xn::ui::Id parent = 0; // Zero places an object directly under Scene.
    std::wstring layer = L"Default";
};
using Objects = std::map<xn::ui::Id, Object>;

#ifdef _WIN32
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
        object.name = record.name;
        object.visible = record.visible != 0;
        wchar_t layer[64]{};
        GetPrivateProfileStringW(L"Layers.v1",std::to_wstring(id).c_str(),L"",layer,64,file.c_str());
        if (knownLayer(layer)) object.layer=layer;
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
            const auto key=std::to_wstring(id);
            if (!knownLayer(object.layer) ||
                !WritePrivateProfileStructW(section,key.c_str(),&record,sizeof(record),temporary.c_str()) ||
                !WritePrivateProfileStringW(L"Layers.v1",key.c_str(),object.layer.c_str(),temporary.c_str()))
                return false;
        }
        return true;
    });
}

inline xn::ui::Id loadSelection(const std::filesystem::path& file, xn::ui::Id fallback) {
    xn::ui::Id id{};
    return GetPrivateProfileStructW(L"Tree.v1", L"SelectedId", &id, sizeof(id), file.c_str()) ? id : fallback;
}

struct ViewportHeader {
    xn::ui::Id firstVisible;
    int horizontalOffset;
    unsigned branchCount;
};
inline constexpr unsigned maxSavedBranches = 2048;
inline constexpr wchar_t viewportSection[] = L"TreeViewport.v1";

inline std::optional<xn::ui::TreeViewport> loadViewport(const std::filesystem::path& file) {
    ViewportHeader header{};
    if (!GetPrivateProfileStructW(viewportSection,L"Viewport",&header,sizeof(header),file.c_str()) ||
        header.firstVisible < 0 || header.horizontalOffset < 0 || header.branchCount > maxSavedBranches) return {};
    xn::ui::TreeViewport viewport;
    viewport.firstVisibleId = header.firstVisible;
    viewport.horizontalOffset = header.horizontalOffset;
    viewport.expandedIds.resize(header.branchCount);
    if (header.branchCount && !GetPrivateProfileStructW(viewportSection,L"Expanded",viewport.expandedIds.data(),
            header.branchCount * sizeof(xn::ui::Id),file.c_str())) return {};
    return viewport;
}

inline bool saveTreeView(const std::filesystem::path& file, xn::ui::Id id, const xn::ui::TreeViewport& viewport) {
    if (viewport.expandedIds.size() > maxSavedBranches) return false;
    return replaceProfile(file, [&](const std::filesystem::path& temporary) {
        ViewportHeader header{viewport.firstVisibleId, viewport.horizontalOffset, static_cast<unsigned>(viewport.expandedIds.size())};
        // The Windows profile API takes a writable buffer even for writes.
        auto expanded = viewport.expandedIds;
        return WritePrivateProfileStructW(L"Tree.v1", L"SelectedId", &id, sizeof(id), temporary.c_str()) &&
               WritePrivateProfileStructW(viewportSection,L"Viewport",&header,sizeof(header),temporary.c_str()) &&
               (!header.branchCount || WritePrivateProfileStructW(viewportSection,L"Expanded",expanded.data(),
                    header.branchCount * sizeof(xn::ui::Id),temporary.c_str()));
    });
}
#endif
}
#ifndef _WIN32
#include "object_store_unix.hpp"
#endif
