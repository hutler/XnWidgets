#include "preferences.hpp"
#include "xn/ui.hpp"
#include <cmath>
#include <cwchar>
#include <utility>

namespace {
using namespace xn::ui;
using namespace demo;

enum Field { titleField = 1, scaleField, topmostField, feedback, apply, cancel, themeField, pickAccent, scaleSlider, pages };
constexpr const wchar_t* themeNames[]={L"Системная",L"Светлая",L"Тёмная",L"Своя"};
#ifdef _WIN32
constexpr auto titleLabel=L"&Заголовок окна",topmostLabel=L"П&оверх других окон",scaleLabel=L"&Масштаб интерфейса, % (75–150)";
#else
constexpr auto titleLabel=L"Заголовок окна",topmostLabel=L"Поверх других окон",scaleLabel=L"Масштаб интерфейса, % (75–150)";
#endif
#ifndef _WIN32
std::optional<Color> parseAccent(const std::wstring& text) {
    if (text.size()!=7 || text[0]!=L'#' || text.find_first_not_of(L"0123456789abcdefABCDEF",1)!=text.npos) return {};
    return static_cast<Color>(std::wcstoul(text.c_str()+1,nullptr,16));
}
#endif

struct SettingsForm {
    Settings saved = loadSettings();
    ThemeChoice choice = saved.choice;
    Color accent = saved.accent;

    void showPending(FormView& view) const {
        bool changed = view.text(titleField) != saved.title || view.number(scaleField) != saved.scale ||
            view.checked(topmostField) != saved.topmost || choice != saved.choice || accent != saved.accent;
#ifndef _WIN32
        if (choice==ThemeChoice::custom && parseAccent(view.text(pickAccent))!=saved.accent) changed=true;
#endif
        view.setText(feedback, changed ? L"Есть неприменённые изменения" : L"");
    }

    void act(FormView& view, Id action) {
#ifndef _WIN32
        if (action==themeField) {
            choice=static_cast<ThemeChoice>((int(choice)+1)%4);
            view.setText(themeField,themeNames[int(choice)]);
            view.setTheme(makeTheme(choice,accent));
            view.setEnabled(pickAccent,choice==ThemeChoice::custom);
            showPending(view);
            return;
        }
#endif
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
#ifndef _WIN32
        if (choice==ThemeChoice::custom && !parseAccent(view.text(pickAccent))) {
            view.setText(feedback,L"Введите цвет в формате #RRGGBB.");
            view.focus(pickAccent);
            return;
        }
#endif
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
#ifdef _WIN32
        auto picker = colorPicker(pickAccent, L"Цвет &акцента", accent);
#else
        auto picker = textField(pickAccent,formatColor(accent),7);
#endif
        picker.enabled = choice == ThemeChoice::custom;
        auto confirm = button(apply, L"Применить", ButtonRole::accept);
        auto confirmStyle = std::make_shared<ControlStyle>();
        confirmStyle->cornerRadius = 10;
        confirm.style = confirmStyle;
#ifdef _WIN32
        auto zoom = slider(scaleSlider, minScale, maxScale, static_cast<int>(std::lround(saved.scale)));
        zoom.grow = true;
        auto scaleControl=row({std::move(zoom),numberField(scaleField,saved.scale,{minScale,maxScale,1})});
        auto appearance=column({label(L"&Тема оформления"),
            comboBox(themeField,{themeNames[0],themeNames[1],themeNames[2],themeNames[3]},int(choice)),
            row({std::move(picker),space()})},7);
#else
        auto scaleControl=textField(scaleField,formatNumber(saved.scale));
        auto appearance=column({
            groupBox(L"Тема оформления",button(themeField,themeNames[int(choice)])),
            groupBox(L"Цвет акцента",column({label(L"RGB (#RRGGBB)"),std::move(picker)},5))},12);
#endif
        auto general = column({
            groupBox(L"Окно", column({
                column({label(titleLabel), textField(titleField, saved.title, 80)}, 5),
                row({toggleButton(topmostField,topmostLabel,saved.topmost),space()})
            }, 10)),
            groupBox(L"Интерфейс", column({
                label(scaleLabel),
                std::move(scaleControl)
            }, 5))
        }, 12);
        form.content = column({
            tabs(pages, {{L"Общие", scrollArea(std::move(general))},
                     {L"Оформление", scrollArea(std::move(appearance))}}),
            label(L"", feedback),
            row({space(), button(cancel, L"Отмена", ButtonRole::cancel), std::move(confirm)})
        }, 12);
        form.onChange = [this](FormView& view, Id field) {
            if (field == pickAccent) {
#ifdef _WIN32
                if (auto value = view.colorValue(field)) accent = *value;
#else
                if (auto value = parseAccent(view.text(field))) accent = *value;
#endif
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

int runExample() {
    SettingsForm settings;
    return xn::ui::run(settings.build());
}
