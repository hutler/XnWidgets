#include "xn/ui.hpp"
#include "xn/extensions/table_tools.hpp"
#include "preferences.hpp"
#include "object_properties.hpp"
#include "toolbar_icons.hpp"
#include <algorithm>
#include <limits>
#include <map>
#include <numeric>

namespace {
using namespace xn::ui;
enum Field { advance = 1, reset, editNote, quit, progress, notes, details, pages,
             category, folders, records, status, noteText, accept, cancel, preset25, preset50, preset75,
             objectChoice, addRecord, editRecord, deleteRecord, documentName, documentStatus };
using demo::ObjectProperties;

Widget propertyPage(const ObjectProperties& first) {
    return scrollArea(column({propertyGrid({{L"&Объект", comboBox(objectChoice,
        {L"Объект 1", L"Объект 2"}, 0)}}), demo::properties::editors(first)}, 10));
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

struct Document { std::wstring name; bool draft; };
using DocumentEdits = std::map<Id,Document>;

Document document(const DocumentEdits& edits, Id id) {
    const auto it = edits.find(id);
    if (it != edits.end()) return it->second;
    return {L"Документ " + std::to_wstring(id), (id-1) % 3 == 0};
}

struct Documents {
    std::vector<Id> order = std::vector<Id>(100000);
    std::shared_ptr<DocumentEdits> edits = std::make_shared<DocumentEdits>();
    Id lastId = 100000;
    Documents() { std::iota(order.begin(),order.end(),1); }

    TableRows rows() const {
        return {order, [snapshot = edits](Id id, int column) -> std::wstring {
            if (column == 0) return std::to_wstring(id);
            const auto row = document(*snapshot,id);
            if (column == 1) return row.name;
            return row.draft ? L"Черновик" : L"Готов";
        }};
    }
};

std::optional<Document> editDocument(FormView& parent, const Theme& theme, double scale,
                                     const wchar_t* title, Document initial) {
    Form dialog;
    dialog.title = title;
    dialog.theme = theme;
    dialog.scale = scale;
    dialog.content = column({label(L"&Название"),textField(documentName,initial.name),
        label(L"&Статус"),comboBox(documentStatus,{L"Черновик",L"Готов"},initial.draft ? 0 : 1),
        row({space(),button(cancel,L"Отмена",ButtonRole::cancel),button(accept,L"Сохранить",ButtonRole::accept)})});
    std::optional<Document> result;
    dialog.onAction = [&](FormView& child, Id action) {
        if (action == accept) result = Document{child.text(documentName),child.selectedIndex(documentStatus) == 0};
        child.close();
    };
    parent.showDialog(std::move(dialog));
    return result;
}

void recordSelection(FormView& view) {
    const Id id = view.selectedTableRowId(records);
    view.setEnabled(editRecord,id != 0);
    view.setEnabled(deleteRecord,id != 0);
    view.setText(status,id ? L"Документ № " + std::to_wstring(id) : L"");
}

void changeDocument(FormView& view, Documents& documents, Id action, const Theme& theme, double scale) {
    const Id selected = view.selectedTableRowId(records);
    if (!selected && action != addRecord) return;
    if (action == editRecord) {
        const auto old = document(*documents.edits,selected);
        auto value = editDocument(view,theme,scale,L"Изменить документ",old);
        if (!value) return;
        (*documents.edits)[selected] = std::move(*value);
        if (view.refreshTableRow(records,selected)) recordSelection(view);
        else (*documents.edits)[selected] = old;
        return;
    }
    const int row = view.selectedIndex(records);
    Documents updated = documents;
    updated.edits = std::make_shared<DocumentEdits>(*documents.edits);
    if (action == deleteRecord) {
        updated.order.erase(updated.order.begin()+row);
        updated.edits->erase(selected);
    } else {
        if (updated.lastId == std::numeric_limits<Id>::max()) return;
        const Id id = ++updated.lastId;
        auto value = editDocument(view,theme,scale,L"Добавить документ",document(*updated.edits,id));
        if (!value) return;
        (*updated.edits)[id] = std::move(*value);
        updated.order.insert(row < 0 ? updated.order.end() : updated.order.begin()+row+1,id);
    }
    if (!view.setTableRows(records,updated.rows())) return;
    documents = std::move(updated);
    if (!selected && action == addRecord) view.setSelectedTableRowId(records,documents.lastId);
    recordSelection(view);
}

Form gallery() {
    auto settings = demo::loadSettings();
    Form form;
    form.title = L"Каталог виджетов — XnWidgets";
    form.width = 620;
    form.height = 470;
    form.scale = settings.scale;
    form.theme = demo::makeTheme(settings.choice, settings.accent);
    const Command step{advance, L"Прибавить 10 %", {L'D'}, L"Прибавить 10 % (Ctrl+D)", demo::toolIcon(demo::ToolIcon::add)};
    const Command edit{editNote, L"Заметка…", {L'E'}, L"Редактировать заметку (Ctrl+E)", demo::toolIcon(demo::ToolIcon::edit)};
    const Command clear{reset, L"Сбросить", {L'R'}, L"Сбросить до 0 % (Ctrl+R)", demo::toolIcon(demo::ToolIcon::reset)};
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
    Documents documents;
    auto model = TableModel::keyed({{L"Номер",88},{L"Документ",246},{L"Статус",154}},documents.rows());
    auto cells=std::make_shared<TableCells>();
    cells->describe=[](Id,int col) {
        TableCell c;
        if (col==1) {c.kind=CellKind::text;c.tooltip=L"Двойной щелчок — переименовать";}
        if (col==2) {c.kind=CellKind::choice;c.options={L"Черновик",L"Готов"};c.foreground=0x5088ac;}
        return c;
    };
    auto active=std::make_shared<Documents>(std::move(documents));
    auto validate=[](int col,const std::wstring& value)->std::wstring {
        if (col==1 && value.find_first_not_of(L" \r\n\t")==std::wstring::npos) return L"Введите имя документа";
        return {};
    };
    auto apply=[](DocumentEdits& edits,Id key,int col,const std::wstring& value) {
        auto row=::document(edits,key);
        if (col==1) row.name=value;
        else row.draft=value==L"Черновик";
        edits[key]=std::move(row);
    };
    cells->commit=[active,validate,apply](Id key,int col,const std::wstring& draft)->std::wstring {
        if (auto error=validate(col,draft); !error.empty()) return error;
        apply(*active->edits,key,col,draft);
        return {};
    };
    model.cells=cells;
    xn::table_tools::Options transfer;
    transfer.validate=[validate](const auto& cell){return validate(cell.column,cell.value);};
    transfer.commit=[active,apply](const auto& edits)->std::optional<xn::table_tools::Error> {
        auto next=*active->edits;
        for (const auto& e:edits) apply(next,e.id,e.column,e.value);
        active->edits->swap(next);
        return {};
    };
    transfer.onPaste=[](FormView& view,Id,const xn::table_tools::Result& result) {
        if (result.error) {
            const auto& e=*result.error;
            auto message=L"Нет изменений · строка "+std::to_wstring(e.row+1)+L", столбец "+std::to_wstring(e.column+1);
            if (e.message==L"Select a value") message+=L" · «Черновик» или «Готов»";
            else if (e.message==L"Read-only cell") message+=L" · только чтение";
            else if (e.message==L"Введите имя документа") message+=L" · "+e.message;
            else message+=L" · проверьте диапазон TSV";
            view.setText(status,message);
        } else {
            const auto r=result.range;
            view.setText(status,L"Вставлено "+std::to_wstring(r.bottom-r.top+1)+L" × "+std::to_wstring(r.right-r.left+1));
        }
    };
    xn::table_tools::enable(model,std::move(transfer));
    auto table = tableView(records, std::move(model), 0);
    table.text = L"Документы";
#ifdef __APPLE__
    auto hint=label(L"Shift + стрелки    ⌘C / ⌘V");
#else
    auto hint=label(L"Shift + стрелки    Ctrl+C / Ctrl+V");
#endif
    auto collections = column({grid(2, {column({label(L"&Категории"), std::move(list)}, 4),
                                        column({label(L"&Папки"), std::move(tree)}, 4)}),
                               row({label(L"&Документы"),space(),std::move(hint)}), std::move(table),
                               flow({button(addRecord,L"Добавить…"),button(editRecord,L"Изменить…"),
                                     button(deleteRecord,L"Удалить")})}, 7);
    BoxLayout inset;
    inset.padding = 6;
    inset.maxWidth = 500;
    inset.horizontal = Align::stretch;
    std::vector<ObjectProperties> objects{{L"Платформа", 1.0, true, 0x428bca},
                                          {L"Источник света", 2.0, false, 0xffc857}};
    form.content = column({toolbar({step, clear, edit}, ToolbarDisplay::iconsOnly), tabs(pages, {
        {L"Элементы управления", scrollArea(frame(std::move(controls), inset))},
        {L"Коллекции", std::move(collections)}, {L"Свойства", propertyPage(objects.front())}}),
        label(L"Выполнено 25 %", status)}, 10);

    form.onAction = [theme = form.theme, scale = form.scale, active](FormView& view, Id id) mutable {
        if (id == addRecord || id == editRecord || id == deleteRecord) {
            changeDocument(view,*active,id,theme,scale);
            return;
        }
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
        if (id == objectChoice || (id >= demo::properties::name && id <= demo::properties::color)) {
            const int index = view.selectedIndex(objectChoice);
            if (index < 0 || static_cast<size_t>(index) >= objects.size()) return;
            auto& obj = objects[index];
            if (id == objectChoice) {
                updating = true;
                demo::properties::load(view, obj);
                updating = false;
            } else if (demo::properties::edit(obj, view, id) == demo::properties::Edit::invalidScale) {
                view.setText(status, demo::properties::scaleHint);
                return;
            }
            view.setText(status, obj.name + L" · " + formatNumber(obj.scale) + L"× · " + formatColor(obj.color));
            return;
        }
        if (id == records) { recordSelection(view); return; }
        if (id != category && id != folders) return;
        const int index = view.selectedIndex(id);
        const wchar_t* name = id == category ? L"Категория" : L"Папка";
        view.setText(status, index < 0 ? L"" : std::wstring(name) + L" № " + std::to_wstring(index + 1));
    };
    return form;
}
}

xn::ui::Form galleryForm() {
    auto form=gallery();
#ifdef XN_SHOWCASE
    for (auto& widget:form.content.children)
        if (widget.id==pages) widget.selectedIndex=1;
#endif
    return form;
}
#ifndef XN_SHOWCASE
int runExample() { return xn::ui::run(galleryForm()); }
#endif
