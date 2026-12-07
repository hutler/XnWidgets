#include "xn/dock.hpp"
#include "xn/extensions/skins.hpp"
#include <iostream>

namespace {
int preview(const xn::skins::Pack& pack) {
    using namespace xn;
    ui::Theme theme;
    theme.artwork = pack.artwork;
    bool openDock = false, enlarged = false;
    ui::Form form;
    form.title = L"Skin preview";
    form.width = 380;
    form.height = 380;
    form.theme = theme;
    auto disabled = ui::button(3, L"Disabled");
    disabled.enabled = false;
    form.content = ui::column({ui::label(pack.name), ui::button(1, L"Use base theme"),
                               ui::button(2, L"Open dock preview"), disabled,
                               ui::button(5, L"Scale to 150%"), ui::button(4, L"Close")});
    form.onAction = [&](ui::FormView& view, ui::Id id) {
        if (id == 1) {
            theme.artwork = theme.artwork ? nullptr : pack.artwork;
            view.setTheme(theme);
            view.setText(1, theme.artwork ? L"Use base theme" : L"Use " + pack.name);
        } else if (id == 2) {
            openDock = true;
            view.close();
        } else if (id == 5) {
            enlarged = !enlarged;
            view.setScale(enlarged ? 150 : 100);
            view.setText(5, enlarged ? L"Scale to 100%" : L"Scale to 150%");
        } else if (id == 4) {
            view.close();
        }
    };
    const int result = ui::run(std::move(form));
    if (result || !openDock) return result;
    dock::Workspace workspace(L"Dock skin preview", [&] { return theme; });
    for (const auto& entry : {std::pair{1, L"Inspector"}, std::pair{2, L"Scene"}}) {
        dock::Surface surface;
        surface.paint = [title = entry.second](dock::Canvas& canvas, int width, int height, const ui::Palette& palette) {
            canvas.fill(0, 0, width, height, palette.surface);
            canvas.text(12, 12, width - 24, 30, title, palette.text);
        };
        if (!workspace.addPanel({entry.first, entry.second, std::move(surface)})) return 1;
    }
    return workspace.run();
}
}

#ifdef _WIN32
int wmain(int argc, wchar_t** argv) {
#else
int main(int argc, char** argv) {
#endif
    try {
        namespace fs = std::filesystem;
        fs::path directory = "extensions/skins/packs/cobalt";
        const auto bundled = fs::absolute(argv[0]).parent_path() / directory;
        if (argc == 2) directory = argv[1];
        else if (argc != 1) { std::cerr << "Usage: XnSkinPreview [pack-directory]\n"; return 2; }
        else if (fs::exists(bundled)) directory = bundled;
        return preview(xn::skins::load(directory));
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
