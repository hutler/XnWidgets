#include "xn/dock.hpp"
#include "object_properties.hpp"
#include "preferences.hpp"
#include <algorithm>
#include <array>
#include <cmath>

namespace {
using namespace xn;
enum Panel { scene = 1, hierarchy, inspector };
constexpr ui::Id inspectorMessage = 1;

struct Editor {
    std::array<demo::ObjectProperties, 3> objects{{
        {L"Платформа", 1, true, 0x428bca}, {L"Точка старта", 1, true, 0x47a88a},
        {L"Источник света", 1, true, 0xffc857}
    }};
    size_t selected = 0;
    bool loading = false;
    dock::Workspace workspace{L"XnWidgets", [] {
        const auto prefs = demo::loadSettings();
        return demo::makeTheme(prefs.choice, prefs.accent);
    }};

    dock::Surface sceneView() {
        return {[this](dock::Canvas& canvas, int width, int height, const ui::Palette& p) {
            canvas.fill(0, 0, width, height, p.background);
            for (int x = 16; x < width; x += 24) canvas.fill(x, 0, 1, height, p.raised);
            for (int y = 16; y < height; y += 24) canvas.fill(0, y, width, 1, p.raised);
            struct Shape { int x, y, w, h; };
            const Shape shapes[] = {{-80, 0, 160, 16}, {-54, -22, 16, 22}, {45, -51, 12, 12}};
            for (size_t i = 0; i < objects.size(); ++i) {
                const auto& obj = objects[i];
                if (!obj.visible) continue;
                const auto s = shapes[i];
                const int w = std::max(1L, std::lround(s.w * obj.scale));
                const int h = std::max(1L, std::lround(s.h * obj.scale));
                const int x = width / 2 + s.x + (s.w - w) / 2, y = height / 2 + s.y + (s.h - h) / 2;
                if (i == selected) canvas.fill(x - 2, y - 2, w + 4, h + 4, p.accent);
                canvas.fill(x, y, w, h, obj.color);
            }
        }, {}};
    }

    dock::Surface hierarchyView() {
        return {[this](dock::Canvas& canvas, int width, int, const ui::Palette& p) {
            for (size_t i = 0; i < objects.size(); ++i) {
                const int y = 8 + static_cast<int>(i) * 32;
                if (i == selected) canvas.fill(8, y, width - 16, 32, p.selection);
                canvas.text(20, y, width - 28, 32, objects[i].name.empty() ? L"Без имени" : objects[i].name,
                            i == selected ? p.onSelection : p.text);
            }
        }, [this](int x, int y, int width, int) {
            if (x < 8 || x >= width - 8 || y < 8) return;
            const auto row = static_cast<size_t>((y - 8) / 32);
            if (row >= objects.size() || selected == row) return;
            selected = row;
            if (auto* view = workspace.form(inspector)) {
                loading = true;
                demo::properties::load(*view, objects[selected]);
                view->setText(inspectorMessage, L"");
                loading = false;
            }
            workspace.repaint();
        }};
    }

    ui::Form inspectorFields() {
        ui::Form form;
        form.title = L"Свойства объекта";
        form.padding = 8;
        form.content = ui::scrollArea(ui::column({demo::properties::editors(objects[selected], 78),
                                                  ui::label(L"", inspectorMessage)}));
        form.onChange = [this](ui::FormView& view, ui::Id id) {
            if (loading) return;
            auto edit = demo::properties::edit(objects[selected], view, id);
            if (id == demo::properties::scale)
                view.setText(inspectorMessage, edit == demo::properties::Edit::invalidScale ? demo::properties::scaleHint : L"");
            if (edit == demo::properties::Edit::applied) workspace.repaint();
        };
        return form;
    }
};
}

int runExample() {
    Editor editor;
    auto& ws = editor.workspace;
    if (!ws.addPanel({scene, L"Сцена", editor.sceneView()}) ||
        !ws.addPanel({hierarchy, L"Иерархия", editor.hierarchyView()}) ||
        !ws.addPanel({inspector, L"Инспектор", editor.inspectorFields()})) return 1;
    return ws.run({{scene, hierarchy}, {inspector}});
}
