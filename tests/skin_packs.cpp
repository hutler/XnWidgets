#include "xn/extensions/skins.hpp"

#include <chrono>
#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace fs = std::filesystem;

namespace {
void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

void writeButtonPack(const fs::path& directory, const fs::path& buttons,
                     int format, const char* id, const char* name) {
    fs::create_directories(directory);
    fs::copy_file(buttons, directory / "buttons.png");
    std::ofstream manifest(directory / "skin.json", std::ios::binary);
    manifest << R"({"format":)" << format << R"(,"id":")" << id << R"(","name":")" << name
             << R"(","border":2,"text":["#001122","#334455","#667788","#99aabb"]})";
    manifest.close();
    check(manifest.good(), "could not write fixture manifest");
}

void exercise(const fs::path& cobalt, const fs::path& root) {
    const auto bundled = root / "bundled";
    const auto user = root / "user";
    const auto buttons = cobalt / "buttons.png";
    const auto legacy = bundled / "legacy";
    writeButtonPack(legacy, buttons, 1, "zinc", "Original");
    const auto original = xn::skins::load(legacy);
    const auto& art = *original.artwork;
    check(art.buttons.valid() && art.buttons.text[3] == 0x99aabb, "legacy button atlas");
    check(!art.tabs.valid() && !art.fields.valid() && !art.headers.valid(), "legacy fallback");

    fs::copy(cobalt, bundled / "cobalt", fs::copy_options::recursive);
    writeButtonPack(user / "01", buttons, 2, "zinc", "First");
    writeButtonPack(user / "02", buttons, 2, "zinc", "Second");
    const auto damaged = user / "03";
    fs::copy(cobalt, damaged, fs::copy_options::recursive);
    std::ofstream(damaged / "fields.png", std::ios::binary) << "damaged PNG";

    std::vector<fs::path> rejected;
    const auto catalog = xn::skins::discover({bundled, user}, [&](const auto& path, const auto& reason) {
        check(!reason.empty(), "missing pack diagnostic");
        rejected.push_back(path);
    });
    check(rejected == std::vector<fs::path>{damaged}, "incorrect discovery diagnostics");
    check(catalog.size() == 2 && catalog[0].id == L"cobalt" && catalog[1].id == L"zinc", "catalog order");
    check(catalog[0].artwork->fields.valid(), "broken override replaced bundled artwork");
    check(catalog[1].name == L"Second" && !catalog[1].artwork->tabs.valid(), "format 2 optional parts or precedence");

    // All decoders must return identical, top-down 0x00RRGGBB artwork.
    auto checksum = [](const xn::ui::SkinAtlas& atlas) {
        std::uint32_t hash = 2166136261u;
        for (auto color : atlas.pixels) hash = (hash ^ color) * 16777619u;
        return hash;
    };
    const auto& reference = *catalog[0].artwork;
    check(checksum(reference.buttons) == 0x32181361 && checksum(reference.tabs) == 0x8e8f45cd &&
          checksum(reference.headers) == 0x9e6870c5 && checksum(reference.fields) == 0x22d30f41, "Cobalt decoded pixels");
}
}

#ifdef _WIN32
int wmain(int argc, wchar_t** argv) {
    const auto pid = GetCurrentProcessId();
#else
int main(int argc, char** argv) {
    const auto pid = getpid();
#endif
    if (argc != 2) return 2;
    const auto directory = fs::current_path() / ("skin-packs-" + std::to_string(pid) + "-" +
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    try {
        check(fs::create_directory(directory), "could not create fixture directory");
        exercise(argv[1], directory);
        fs::remove_all(directory);
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << " (fixtures in " << directory << ")\n";
        return 1;
    }
}
