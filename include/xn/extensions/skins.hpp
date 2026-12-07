#pragma once
#include "xn/skin_artwork.hpp"
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace xn::skins {
struct Pack {
    std::wstring id, name;
    std::shared_ptr<const ui::SkinArtwork> artwork;
};
// Windows. load throws on invalid input. discover skips bad packs, reports diagnostics
// if requested and returns packs in stable ID order. Later roots override earlier ones.
Pack load(const std::filesystem::path& directory);
using Diagnostic = std::function<void(const std::filesystem::path&, const std::string&)>;
std::vector<Pack> discover(const std::vector<std::filesystem::path>& roots, Diagnostic report = {});
}
