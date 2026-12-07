#include "pack_io.hpp"
#include <nlohmann/json.hpp>
#include <png.h>
#include <cmath>
#include <codecvt>
#include <fstream>
#include <locale>

namespace xn::skins {
namespace fs = std::filesystem;
namespace {
using detail::require;
using Json = nlohmann::json;

ui::Color parseColor(const std::string& value) {
    require(value.size() == 7 && value[0] == '#' &&
            value.find_first_not_of("0123456789abcdefABCDEF", 1) == value.npos, "text colors must be #RRGGBB");
    return static_cast<ui::Color>(std::stoul(value.substr(1), nullptr, 16));
}

struct Png {
    png_image image{};
    Png() { image.version = PNG_IMAGE_VERSION; }
    ~Png() { png_image_free(&image); }
};

ui::SkinAtlas readAtlas(const fs::path& directory, const char* filename, const Json& spec) {
    ui::SkinAtlas atlas;
    require(spec.at("border").is_number(), "expected a numeric border");
    const double border = spec.at("border").get<double>();
    require(border >= 1 && border <= 63 && std::floor(border) == border, "invalid nine-slice border");
    atlas.border = static_cast<int>(border);
    const auto& text = spec.at("text");
    require(text.is_array() && text.size() == 4, "expected four state text colors");
    for (size_t i = 0; i < atlas.text.size(); ++i) atlas.text[i] = parseColor(text.at(i).get<std::string>());
    auto file = detail::resource(directory, filename, 1024 * 1024);
    Png png;
    auto& image = png.image;
    require(png_image_begin_read_from_file(&image, file.c_str()) != 0, "could not read PNG header");
    require(image.width >= 8 && image.width <= 128 && image.height == 4 * image.width &&
            2 * atlas.border < static_cast<int>(image.width), "invalid atlas dimensions or border");
    image.format = PNG_FORMAT_RGBA;
    std::vector<unsigned char> rgba(PNG_IMAGE_SIZE(image));
    require(png_image_finish_read(&image, nullptr, rgba.data(), 0, nullptr) != 0, "could not decode PNG pixels");
    atlas.tile = static_cast<int>(image.width);
    atlas.pixels.reserve(rgba.size() / 4);
    for (size_t i = 0; i < rgba.size(); i += 4) {
        require(rgba[i + 3] == 255, "skin tiles must be opaque");
        atlas.pixels.push_back((rgba[i] << 16) | (rgba[i + 1] << 8) | rgba[i + 2]);
    }
    return atlas;
}
}

Pack load(const fs::path& directory) {
    const auto dir = fs::canonical(directory);
    std::ifstream input(detail::resource(dir, "skin.json", 16384), std::ios::binary);
    const auto doc = Json::parse(input);
    require(doc.at("format").is_number(), "expected a numeric format");
    const double version = doc.at("format").get<double>();
    require(version == 1 || version == 2, "unsupported skin format");
    const auto id = doc.at("id").get<std::string>();
    require(!id.empty() && id.size() <= 64 &&
            id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-_") == id.npos, "invalid skin ID");
    auto name = std::wstring_convert<std::codecvt_utf8<wchar_t>>{}.from_bytes(doc.at("name").get<std::string>());
    size_t units = 0;
    for (auto c : name) {
        require(c >= 32, "invalid display name");
        units += c > 0xffff ? 2 : 1;
    }
    require(units > 0 && units <= 80, "invalid display name");
    auto art = std::make_shared<ui::SkinArtwork>();
    art->buttons = readAtlas(dir, "buttons.png", doc);
    if (version == 2) {
        if (doc.contains("tabs")) art->tabs = readAtlas(dir, "tabs.png", doc.at("tabs"));
        if (doc.contains("headers")) art->headers = readAtlas(dir, "headers.png", doc.at("headers"));
        if (doc.contains("fields")) art->fields = readAtlas(dir, "fields.png", doc.at("fields"));
    }
    return {std::wstring(id.begin(), id.end()), std::move(name), std::move(art)};
}
}
