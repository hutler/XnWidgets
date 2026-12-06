#include "xn/ui.hpp"
#include "preferences.hpp"
#include <windows.h>
#include <algorithm>

namespace {
using namespace xn::ui;
enum Field { advance = 1, reset, editNote, quit, progress, notes, details, pages,
             category, folders, records, status, noteText, accept, cancel, preset25, preset50, preset75,
             objectChoice, objectGroup, lookGroup, objectName, objectScale, objectVisible, objectColor };

struct ObjectProperties {
    std::wstring name;
    double scale;
    bool visible;
    Color color;
};

Widget propertyPage(const ObjectProperties& first) {
    auto general = propertyGrid({
        {L"&Имя", textField(objectName, first.name)},
        {L"&Масштаб", numberField(objectScale, first.scale, {0.1, 10.0, 0.1})}
    });
    auto appearance = propertyGrid({
        {L"&Видимость", checkBox(objectVisible, L"Показывать объект", first.visible)},
        {L"&Цвет", colorPicker(objectColor, L"Выбрать", first.color)}
    });
    return scrollArea(column({propertyGrid({{L"&Объект", comboBox(objectChoice,
        {L"Объект 1", L"Объект 2"}, 0)}}), section(objectGroup, L"Основные", std::move(general)),
        section(lookGroup, L"Оформление", std::move(appearance))}, 10));
}

std::shared_ptr<const Icon> plusIcon() {
    auto icon = std::make_shared<Icon>();
    icon->width = icon->height = 16;
    icon->pixels.resize(256);
    for (int y = 2; y < 14; ++y)
        for (int x = 2; x < 14; ++x)
            if ((x >= 7 && x <= 8) || (y >= 7 && y <= 8)) icon->pixels[y * 16 + x] = 0xff368b7c;
    return icon;
}

enum class FileIcon { folder, openFolder, document };
std::shared_ptr<const Icon> fileIcon(FileIcon kind) {
    auto icon = std::make_shared<Icon>();
    icon->width = icon->height = 16;
    icon->pixels.resize(256);
    auto fill = [&](int left, int top, int right, int bottom, Color argb) {
        for (int y = top; y < bottom; ++y)
            std::fill_n(icon->pixels.begin() + y * 16 + left, right - left, argb);
    };
    if (kind == FileIcon::document) {
        fill(3, 1, 11, 15, 0xffc7dfef);
        fill(11, 4, 14, 15, 0xffc7dfef);
        fill(10, 2, 12, 4, 0xff85b2cb);
        fill(5, 7, 12, 8, 0xff426477);
        fill(5, 10, 10, 11, 0xff426477);
    } else {
        fill(1, 3, 7, 6, 0xffc48c38);
        fill(1, 5, 15, 14, 0xffc48c38);
        if (kind == FileIcon::folder) fill(2, 7, 14, 13, 0xffe6b958);
        else for (int y = 8; y < 14; ++y) {
            const int inset = (13 - y) / 2;
            fill(1 + inset, y, 14 + inset, y + 1, 0xfff3cf75);
        }
    }
    return icon;
}

void openNote(FormView& parent, const Theme& theme, double scale) {
    Form dialog;
    dialog.title = L"Редактирование заметки";
    dialog.theme = theme;
    dialog.scale = scale;
    dialog.content = column({label(L"&Текст заметки"), multilineField(noteText, parent.text(notes)),
        row({space(), button(cancel, L"Отмена", ButtonRole::cancel), button(accept, L"Готово", ButtonRole::accept)})});
    dialog.onAction = [&](FormView& child, Id id) {
        if (id == accept) parent.setText(notes, child.text(noteText));
        child.closeWithResult(id == accept ? 1 : 0);
    };
    parent.showDialog(std::move(dialog));
}

Form gallery() {
    auto settings = demo::loadSettings();
    Form form;
    form.title = L"Каталог виджетов — XnWidgets";
    form.width = 620;
    form.height = 470;
    form.scale = settings.scale;
    form.theme = demo::makeTheme(settings.choice, settings.accent);
    const Command step{advance, L"Прибавить 10 %", {L'D'}, L"Увеличить значение на 10 процентных пунктов (Ctrl+D)", plusIcon()};
    const Command edit{editNote, L"Заметка…", {L'E'}, L"Открыть заметку в отдельном диалоге (Ctrl+E)"};
    const Command clear{reset, L"Сбросить", {L'R'}, L"Установить 0 % (Ctrl+R)"};
    form.menus = {{L"&Действия", {step, clear, edit, {quit, L"Закрыть"}}}};

    auto bar = progressBar(progress, 25);
    bar.tooltip = L"Текущее значение";
    bar.contextMenu = {step, clear};
    auto input = multilineField(notes, L"Первая строка\r\nВторая строка");
    input.contextMenu = {edit};
    auto controls = column({label(L"Выполнение"), std::move(bar),
        flow({button(preset25, L"25 %"), button(preset50, L"50 %"), button(preset75, L"75 %")}),
        section(details, L"Заметка", std::move(input))}, 10);

    auto list = listBox(category, {L"Личные", L"Общие", L"Архив"}, 0);
    list.text = L"Категории";
    const auto folder = fileIcon(FileIcon::folder), open = fileIcon(FileIcon::openFolder);
    const auto document = fileIcon(FileIcon::document);
    auto tree = treeView(folders, {{-1,L"Документы",folder,open}, {0,L"Рабочие",folder,open},
                                   {1,L"Черновик.txt",document}, {0,L"Заметки.txt",document},
                                   {-1,L"Архив",folder,open}, {4,L"Отчёт.txt",document}}, 2);
    tree.text = L"Папки";
    TableModel model{{{L"Номер", 88}, {L"Документ", 246}, {L"Статус", 154}}, 100000,
        [](int row, int col) -> std::wstring {
            if (col == 0) return std::to_wstring(row + 1);
            if (col == 1) return L"Документ " + std::to_wstring(row + 1);
            return row % 3 == 0 ? L"Черновик" : L"Готов";
        }};
    auto table = tableView(records, std::move(model), 0);
    table.text = L"Документы";
    auto collections = column({grid(2, {column({label(L"&Категории"), std::move(list)}, 4),
                                        column({label(L"&Папки"), std::move(tree)}, 4)}),
                               label(L"&Документы"), std::move(table)}, 7);
    BoxLayout inset;
    inset.padding = 6;
    inset.maxWidth = 500;
    inset.horizontal = Align::stretch;
    std::vector<ObjectProperties> objects{{L"Платформа", 1.0, true, 0x428bca},
                                          {L"Источник света", 2.0, false, 0xffc857}};
    form.content = column({toolbar({step, clear, edit}), tabs(pages, {
        {L"Элементы управления", scrollArea(frame(std::move(controls), inset))},
        {L"Коллекции", std::move(collections)}, {L"Свойства", propertyPage(objects.front())}}),
        label(L"Выполнено 25 %", status)}, 10);

    form.onAction = [theme = form.theme, scale = form.scale](FormView& view, Id id) {
        if (id == quit) { view.close(); return; }
        if (id == editNote) { openNote(view, theme, scale); return; }
        int value = 0;
        switch (id) {
        case advance: value = std::min(100, view.progressValue(progress) + 10); break;
        case reset: break;
        case preset25: case preset50: case preset75: value = 25 * (id - preset25 + 1); break;
        default: return;
        }
        view.setProgressValue(progress, value);
        view.setText(status, L"Выполнено " + std::to_wstring(value) + L" %");
    };
    form.onChange = [objects = std::move(objects), updating = false](FormView& view, Id id) mutable {
        if (updating) return;
        if (id == objectChoice || id == objectName || id == objectScale || id == objectVisible || id == objectColor) {
            const int index = view.selectedIndex(objectChoice);
            if (index < 0 || static_cast<size_t>(index) >= objects.size()) return;
            auto& obj = objects[index];
            if (id == objectChoice) {
                updating = true;
                view.setText(objectName, obj.name);
                view.setText(objectScale, formatNumber(obj.scale));
                view.setChecked(objectVisible, obj.visible);
                view.setColorValue(objectColor, obj.color);
                updating = false;
            } else if (id == objectName) obj.name = view.text(id);
            else if (id == objectVisible) obj.visible = view.checked(id);
            else if (id == objectColor) obj.color = view.colorValue(id).value_or(obj.color);
            else if (auto v = view.number(id); v && *v >= 0.1 && *v <= 10.0) obj.scale = *v;
            else { view.setText(status, L"Масштаб должен быть от 0,1 до 10"); return; }
            view.setText(status, obj.name + L" · " + formatNumber(obj.scale) + L"× · " + formatColor(obj.color));
            return;
        }
        if (id != category && id != folders && id != records) return;
        const int index = view.selectedIndex(id);
        const wchar_t* name = id == category ? L"Категория" : id == folders ? L"Папка" : L"Документ";
        view.setText(status, index < 0 ? L"" : std::wstring(name) + L" № " + std::to_wstring(index + 1));
    };
    return form;
}
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) { return xn::ui::run(gallery()); }
