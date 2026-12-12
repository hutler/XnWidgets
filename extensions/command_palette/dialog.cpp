#include "xn/extensions/command_palette.hpp"
#include <algorithm>
#include <map>

namespace xn::commands {
namespace {
std::wstring chord(ui::Shortcut key) {
    if (!key.key) return {};
    std::wstring text;
#ifdef __APPLE__
    if (key.ctrl) text += L"Cmd+";
    if (key.alt) text += L"Option+";
#else
    if (key.ctrl) text += L"Ctrl+";
    if (key.alt) text += L"Alt+";
#endif
    if (key.shift) text += L"Shift+";
    return text + key.key;
}

ui::TableRows rows(std::vector<PaletteMatch> matches) {
    ui::TableRows result;
    std::map<ui::Id, PaletteMatch> snapshot;
    for (auto& match : matches) {
        result.ids.push_back(match.id);
        snapshot.emplace(match.id, std::move(match));
    }
    result.cell = [items = std::move(snapshot)](ui::Id id, int column) {
        const auto& item = items.at(id);
        if (column == 1) return item.section;
        if (column == 2) return chord(item.shortcut);
        return item.checked ? L"\u2713 " + item.caption : item.caption;
    };
    return result;
}
}

bool showPalette(ui::FormView& owner, const Catalog& catalog, const PaletteOptions& options) {
    enum { query = 1, results, status, run, cancel };
    auto initial = ui::TableModel::keyed({{options.command, 260}, {options.section, 150}, {options.shortcut, 110}},
                                         rows(findCommands(catalog, {}, options)));
    int count = initial.rows;
    ui::Id chosen = 0;
    ui::Form form;
    form.title = options.title;
    form.theme = options.theme;
    form.width = 580;
    form.height = 328;
    form.padding = 14;
    auto accept = ui::button(run, options.run, ui::ButtonRole::accept);
    accept.enabled = count > 0;
    form.content = ui::column({
        ui::textField(query, L"", 192),
        ui::tableView(results, std::move(initial), count ? 0 : -1),
        ui::label(count ? options.hint : options.empty, status),
        ui::row({ui::space(), ui::button(cancel, options.cancel, ui::ButtonRole::cancel), std::move(accept)})
    });
    auto refresh = [&](ui::FormView& view) {
        auto updated = rows(findCommands(catalog, view.text(query), options));
        const int size = static_cast<int>(updated.ids.size());
        if (!view.setTableRows(results, std::move(updated))) { view.close(); return; }
        count = size;
        view.setSelectedIndex(results, count ? 0 : -1);
        view.setText(status, count ? options.hint : options.empty);
        view.setEnabled(run, count > 0);
    };
    form.onChange = [&](ui::FormView& view, ui::Id id) {
        if (id == query) refresh(view);
    };
    form.onTextNavigate = [&](ui::FormView& view, ui::Id, int direction) {
        if (count) view.setSelectedIndex(results, std::clamp(view.selectedIndex(results) + direction, 0, count - 1));
    };
    form.onAction = [&](ui::FormView& view, ui::Id id) {
        if (id == cancel) { view.close(); return; }
        if (id != run && id != results) return;
        const auto selected = view.selectedTableRowId(results);
        if (!selected) return;
        if (!catalog.state(selected).enabled) { refresh(view); return; }
        chosen = selected;
        view.closeWithResult(run);
    };
    // A command can move or destroy the owner. Finish tracking the dialog first.
    return owner.showDialog(std::move(form)) == run && chosen && catalog.invoke(chosen);
}
} // namespace xn::commands
