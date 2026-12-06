#include "preferences.hpp"
#include "xn/ui.hpp"
#include <windows.h>
#include <cmath>
#include <utility>

namespace {
using namespace xn::ui;
using namespace demo;

enum Field { titleField = 1, scaleField, topmostField, feedback, apply, cancel, themeField, pickAccent, scaleSlider };

struct SettingsForm {
    Settings saved = loadSettings();
    ThemeChoice choice = saved.choice;
    Color accent = saved.accent;

    void showPending(FormView& view) const {
        const bool changed = view.text(titleField) != saved.title || view.number(scaleField) != saved.scale ||
            view.checked(topmostField) != saved.topmost || choice != saved.choice || accent != saved.accent;
        view.setText(feedback, changed ? L"Есть неприменённые изменения" : L"");
    }

    void act(FormView& view, Id action) {
        if (action == cancel) { view.close(); return; }
        if (action != apply) return;
        auto title = view.text(titleField);
        if (!validTitle(title)) {
            view.setText(feedback, L"Введите заголовок окна.");
            view.focus(titleField);
            return;
        }
        const auto scale = view.number(scaleField);
        if (!scale || !validScale(*scale)) {
            view.setText(feedback, L"Введите число от 75 до 150.");
            view.focus(scaleField);
            return;
        }
        Settings next{std::move(title), *scale, view.checked(topmostField), choice, accent};
        if (!saveSettings(next)) {
            view.setText(feedback, L"Не удалось сохранить настройки.");
            return;
        }
        view.setTitle(next.title);
        view.setScale(next.scale);
        view.setTopmost(next.topmost);
        if (next.choice != saved.choice || next.accent != saved.accent) notifyDockWindows();
        saved = std::move(next);
        view.setText(feedback, L"Настройки сохранены");
    }

    Form build() {
        Form form;
        form.title = saved.title;
        form.height = 392;
        form.scale = saved.scale;
        form.topmost = saved.topmost;
        form.theme = makeTheme(choice, accent);
        auto picker = colorPicker(pickAccent, L"Цвет &акцента", accent);
        picker.enabled = choice == ThemeChoice::custom;
        auto confirm = button(apply, L"Применить", ButtonRole::accept);
        auto confirmStyle = std::make_shared<ControlStyle>();
        confirmStyle->cornerRadius = 10;
        confirm.style = confirmStyle;
        auto zoom = slider(scaleSlider, minScale, maxScale, static_cast<int>(std::lround(saved.scale)));
        zoom.grow = true;
        auto general = column({
            groupBox(L"Окно", column({
                column({label(L"&Заголовок окна"), textField(titleField, saved.title, 80)}, 5),
                row({toggleButton(topmostField, L"П&оверх других окон", saved.topmost), space()})
            }, 10)),
            groupBox(L"Интерфейс", column({
                label(L"&Масштаб интерфейса, % (75–150)"),
                row({std::move(zoom), numberField(scaleField, saved.scale, {minScale, maxScale, 1})})
            }, 5))
        }, 12);
        auto appearance = column({label(L"&Тема оформления"),
            comboBox(themeField, {L"Системная", L"Светлая", L"Тёмная", L"Своя"}, static_cast<int>(choice)),
            row({std::move(picker), space()})}, 7);
        form.content = column({
            tabs(0, {{L"Общие", scrollArea(std::move(general))},
                     {L"Оформление", scrollArea(std::move(appearance))}}),
            label(L"", feedback),
            row({space(), button(cancel, L"Отмена", ButtonRole::cancel), std::move(confirm)})
        }, 12);
        form.onChange = [this](FormView& view, Id field) {
            if (field == pickAccent) {
                if (auto value = view.colorValue(field)) accent = *value;
                view.setTheme(makeTheme(choice, accent));
            }
            if (field == scaleSlider) {
                if (auto value = view.sliderValue(scaleSlider))
                    view.setText(scaleField, formatNumber(*value));
                return; // The numeric field's change also updates the pending indicator.
            }
            if (field == scaleField) {
                if (auto value = view.number(scaleField); value && validScale(*value))
                    view.setSliderValue(scaleSlider, static_cast<int>(std::lround(*value)));
            }
            if (field == themeField) {
                const int index = view.selectedIndex(themeField);
                if (index < 0) return;
                choice = static_cast<ThemeChoice>(index);
                view.setTheme(makeTheme(choice, accent));
                view.setEnabled(pickAccent, choice == ThemeChoice::custom);
            }
            showPending(view);
        };
        form.onAction = [this](FormView& view, Id action) { act(view, action); };
        return form;
    }
};
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    SettingsForm settings;
    return xn::ui::run(settings.build());
}
