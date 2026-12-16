#pragma once
#include "shared.hpp"
#include <filesystem>

namespace showcase {
using namespace xn;
enum Page {
    lab=demo::labForm, image=demo::labPreview,
    library=10, controls, collections, tiles, graph, timeline, curve, colors, rangeBar, gizmo,
    properties, menus, docking, text, localized, split, layout, tools, counter, cobalt, platform, inputLab, vectors, documents, repaintDemo
};
enum Category { all, forms, data, editors, windows };
namespace input {
enum { title=1, mode, amount, numeric, meter, enabled, mixed, small, large, accent, reset, theme, shadows };
}
inline const std::vector<std::wstring> categories{L"Все разделы",L"Формы",L"Данные",L"Редакторы",L"Окна"};
struct Example {
    Page page;
    Category category;
    const wchar_t* name;
    const char* program;
    const wchar_t* aliases;
    const wchar_t* hint;
};

// One ID drives the tile, preview panel, palette entry and original standalone example.
inline constexpr Example examples[]={
    {controls,forms,L"Контролы","XnSettings",L"settings настройки форма кнопка флажок checkbox mixed radio toggle switch slider ползунок число number colorpicker цвет comboBox тема theme progress",
        L"Измените значение ползунком или в поле ввода."},
    {lab,forms,L"Control Lab","XnControlLab",L"инспектор ассет выбор picker vector вектор теги метки tags shortcut горячие клавиши комбинации поиск combo",
        L"Откройте Amber или Glass 1. Попробуйте Tags и Shortcuts."},
    {image,editors,L"Изображение","XnControlLab",L"image viewer alpha zoom прозрачность путь навигация breadcrumbs scrubber opacity status bar toasts уведомления прогресс",
        L"Колесо меняет масштаб. A показывает альфа-канал."},
    {tiles,data,L"Плитки","XnContentBrowser",L"tileView content browser thumbnails миниатюры ассеты выделение переименование",
        L"Выделите несколько плиток с Ctrl, Shift или рамкой."},
    {graph,editors,L"Граф узлов","XnTools",L"нодовый редактор nodes graph subgraph подграф связи",
        L"Дважды нажмите «Обработка», чтобы войти в подграф."},
    {timeline,editors,L"Секвенсер","XnTools",L"timeline sequencer клип время дорожка анимация",
        L"Двигайте клипы и тяните за их края. Ctrl+Z отменяет."},
    {curve,editors,L"Кривая","XnCurveStudio",L"кривые безье curves bezier easing точки",
        L"Перетащите точки и направляющие кривой Безье."},
    {vectors,editors,L"Векторная графика","XnVectorStudio",L"вектор SVG рисунок перо контур path vector studio anchor nodes bezier",
        L"Тяните узлы реки и их касательные. Колесо меняет масштаб."},
    {gizmo,editors,L"3D-гизмо","XnGizmo",L"gizmo transform viewport 3d манипулятор перемещение вращение масштаб",
        L"W, E, R меняют режим. S включает привязку."},
    {collections,data,L"Коллекции","XnGallery",L"галерея listBox treeView tableView virtual TSV range clipboard диапазон вставка копирование список дерево таблица 100000 диалог документы",
        L"На вкладке «Коллекции» можно менять 100 000 строк."},
    {properties,data,L"Свойства","XnObjectInspector",L"object inspector propertyGrid properties дерево иерархия multi edit automation объект категории слои группа undo Ctrl+Z",
        L"В Group... выберите несколько объектов. Смените Layer и нажмите Ctrl+Z."},
    {documents,windows,L"Вкладки документов","XnDocumentTabs",L"documents tabs reorder close dirty вкладки документы порядок закрытие правки",
        L"Откройте демо, измените текст и перетащите вкладку. Нажмите крестик и Esc."},
    {menus,windows,L"Команды","XnStudioMenus",L"commands palette меню menu контекстное палитра ctrl+p document документ ctrl+2",
        L"Ctrl+2 открывает документ для чтения. Ctrl+1 возвращает редактирование. Ctrl+P открывает палитру."},
    {docking,windows,L"Докинг","XnWidgets",L"dock workspace сцена окна вкладки иерархия панель монитор treeView F2 rename переименовать перенос Ctrl Shift",
        L"Отстыкуйте панель и потяните вкладку обратно к цели."},
    {colors,editors,L"Градиент","XnCurveStudio",L"gradient rgba цвет прозрачность",
        L"Меняйте положение и цвет маркеров градиента."},
    {rangeBar,editors,L"Диапазон","XnCurveStudio",L"range slider интервал границы ползунок",
        L"Перетащите границы или весь интервал."},
    {localized,windows,L"Заметки","XnNotes",L"notes localization i18n локализация язык перевод",
        L"Переключите язык, сохранив введённый текст."},
    {text,forms,L"Ввод текста","XnTextInspector",L"text field multiline редактор текст поле заметка",
        L"Измените имя объекта и его описание."},
    {split,forms,L"Разделители","XnSplitter",L"splitter вертикальный горизонтальный панели",
        L"Тяните разделители или перемещайте их стрелками."},
    {layout,forms,L"Компоновка","XnNestedForm",L"row column flow grid frame section layout nested form сетка вкладки группа",
        L"Сузьте панель и проверьте перенос кнопок."},
    {tools,forms,L"Тулбар","XnToolbar",L"toolbar кнопки иконки панель инструментов подсказки",
        L"Наведите мышь на иконку, чтобы увидеть подсказку."},
    {repaintDemo,windows,L"Частичная перерисовка","XnRepaint",L"холст область масштаб repaint canvas dirty rect DPI",
        L"Подвигайте мышью. Откройте демо с двумя холстами и сравните счётчики кадров."},
    {inputLab,windows,L"Input Lab","XnInputLab",L"files drop alpha drawing keyboard canvas surface",
        L"Click the canvas and type, or drop files from your desktop."},
    {counter,forms,L"Счётчик","XnBasic",L"basic counter button label кнопка",
        L"Нажмите +1 несколько раз, затем сбросьте значение."},
#ifdef XN_SHOWCASE_SKINS
    {cobalt,forms,L"Cobalt","XnSkinPreview",L"скины skins theme оформление атлас стиль",
        L"Сравните скин Cobalt и базовую тему на одной форме."},
#endif
#ifndef _WIN32
    {platform,windows,L"Платформа","XnPlatformDemo",L"native platform X11 AppKit нативное окно",
        L"Откройте минимальное окно платформенного бэкенда."},
#endif
};
inline const Example* entry(int id) {
    for (auto& item:examples) if (item.page==id) return &item;
    return nullptr;
}

std::shared_ptr<const ui::Icon> illustration(Page page);
ui::Form formFor(Page page,dock::Workspace& app,const std::filesystem::path& directory);
bool launch(const std::filesystem::path& directory,const Example& item);
std::filesystem::path binary(const std::filesystem::path& directory,const Example& item);
} // namespace showcase
