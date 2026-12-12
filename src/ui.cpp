#include "xn/ui.hpp"
#include "number_step.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cwchar>
#include <limits>
#include <utility>
#ifdef __APPLE__
#include <locale>
#include <sstream>
#endif

namespace xn::ui {

const IconRaster* Icon::rasterFor(int targetPixels) const {
    if (targetPixels <= 0) return nullptr;
    const IconRaster* best = nullptr;
    int bestSize = 0;
    auto consider = [&](const IconRaster& raster) {
        if (raster.width <= 0 || raster.height <= 0 ||
            std::uint64_t(raster.width) * raster.height != raster.pixels.size()) return;
        const int size = std::max(raster.width, raster.height);
        if (!best || (bestSize < targetPixels ? size > bestSize : size >= targetPixels && size < bestSize)) {
            best = &raster;
            bestSize = size;
        }
    };
    consider(*this);
    for (const auto& variant : variants) consider(variant);
    return best;
}

Widget row(std::vector<Widget> children, int gap) {
    Widget result{Type::row};
    result.children = std::move(children);
    result.gap = gap;
    return result;
}

Widget column(std::vector<Widget> children, int gap) {
    auto result = row(std::move(children), gap);
    result.type = Type::column;
    return result;
}

Widget label(std::wstring text, Id id) { return {Type::label, id, std::move(text)}; }

Widget grid(int columns, std::vector<Widget> children, int gap) {
    auto result = row(std::move(children), std::max(0, gap));
    result.type = Type::grid;
    result.columns = std::max(1, columns);
    return result;
}

Widget flow(std::vector<Widget> children, int gap) {
    auto result = row(std::move(children), std::max(0, gap));
    result.type = Type::flow;
    return result;
}

Widget propertyGrid(std::vector<PropertyRow> rows, int labelWidth, int gap) {
    std::vector<Widget> lines;
    lines.reserve(rows.size());
    BoxLayout name;
    name.minWidth = name.maxWidth = std::max(1, labelWidth);
    name.vertical = Align::center;
    gap = std::max(0, gap);
    for (auto& field : rows) {
        field.editor.grow = true;
        auto caption = frame(label(std::move(field.name)), name);
        lines.push_back(row({std::move(caption), std::move(field.editor)}, gap));
    }
    return column(std::move(lines), gap);
}

Widget frame(Widget content, BoxLayout layout) {
    Widget result{Type::frame};
    result.grow = content.grow;
    result.box = layout;
    result.children.push_back(std::move(content));
    return result;
}

Widget section(Id id, std::wstring title, Widget content, bool expanded) {
    Widget result{Type::section, id, std::move(title)};
    result.checked = expanded;
    result.children.push_back(std::move(content));
    return result;
}

Widget multilineField(Id id, std::wstring value, int maxLength) {
    auto result = textField(id, std::move(value), maxLength);
    result.type = Type::multiline;
    result.grow = true;
    return result;
}

Widget iconButton(Id id, std::wstring caption, std::shared_ptr<const Icon> icon) {
    auto result = button(id, std::move(caption));
    result.icon = std::move(icon);
    return result;
}

Widget toolbar(std::vector<Command> commands, int gap) {
    return toolbar(std::move(commands), ToolbarDisplay::iconsAndText, gap);
}

Widget toolbar(std::vector<Command> commands, ToolbarDisplay display, int gap) {
    Widget result{Type::toolbar};
    result.gap = std::max(0, gap);
    for (auto& command : commands) {
        auto item = iconButton(command.id, std::move(command.caption), std::move(command.icon));
        item.iconOnly = display == ToolbarDisplay::iconsOnly;
        item.tooltip = item.iconOnly && command.tooltip.empty() ? item.text : std::move(command.tooltip);
        item.shortcut = command.shortcut;
        result.children.push_back(std::move(item));
    }
    return result;
}

Widget listBox(Id id, std::vector<std::wstring> values, int selected) {
    auto result = comboBox(id, std::move(values), selected);
    result.type = Type::list;
    result.grow = true;
    return result;
}

Widget treeView(Id id, std::vector<TreeNode> nodes, int selected) {
    Widget result{Type::tree, id};
    result.nodes = std::make_shared<const std::vector<TreeNode>>(std::move(nodes));
    result.selectedIndex = selected;
    result.grow = true;
    return result;
}

TableModel TableModel::keyed(std::vector<TableColumn> columns, TableRows rows) {
    auto ids = std::make_shared<const std::vector<Id>>(std::move(rows.ids));
    const int count = ids->size() <= static_cast<size_t>(std::numeric_limits<int>::max()) ?
        static_cast<int>(ids->size()) : -1;
    TableModel model{std::move(columns), count, {}, ids};
    if (rows.cell) model.cell = [ids, cell = std::move(rows.cell)](int index, int column) {
        return cell(ids->at(index), column);
    };
    return model;
}

Widget tableView(Id id, TableModel model, int selected) {
    Widget result{Type::table, id};
    result.table = std::make_shared<const TableModel>(std::move(model));
    result.selectedIndex = selected;
    result.grow = true;
    return result;
}

Widget tileView(Id id, TileItems items, int tileWidth) {
    return tileView(id,std::move(items),tileWidth,{});
}
Widget tileView(Id id, TileItems items, int tileWidth, TileOptions options) {
    Widget result{Type::tiles,id};
    result.tileItems=std::make_shared<const TileItems>(std::move(items));
    result.tileWidth=tileWidth;
    if (options.multiple || options.onDrag || options.onContext || options.onRenameRequest)
        result.tileOptions=std::make_shared<const TileOptions>(std::move(options));
    result.minViewportHeight=240;
    result.grow=true;
    return result;
}

Widget progressBar(Id id, int percent) {
    Widget result{Type::progress, id};
    result.sliderPosition = std::clamp(percent, 0, 100);
    return result;
}

Widget groupBox(std::wstring title, Widget content, Id id) {
    Widget result{Type::groupBox, id, std::move(title)};
    result.grow = content.grow;
    result.children.push_back(std::move(content));
    return result;
}

Widget splitter(Id id, Axis axis, Widget firstPane, Widget secondPane, SplitOptions options) {
    Widget result{Type::splitter, id};
    result.splitAxis = axis;
    result.split = options;
    result.grow = true;
    result.children.push_back(std::move(firstPane));
    result.children.push_back(std::move(secondPane));
    return result;
}

Widget textField(Id id, std::wstring value, int maxLength) {
    Widget result{Type::textField, id, std::move(value)};
    result.maxLength = maxLength;
    return result;
}

Widget scrollArea(Widget content, int minViewportHeight, Id id) {
    Widget result{Type::scrollArea, id};
    result.grow = true;
    result.minViewportHeight = minViewportHeight;
    result.children.push_back(std::move(content));
    return result;
}

Widget numberField(Id id, double value) {
    auto result = textField(id, formatNumber(value), 768);
    result.type = Type::numberField;
    return result;
}

Widget numberField(Id id, double value, NumberRange range) {
    auto result = numberField(id, range.minimum <= range.maximum
        ? std::clamp(value, range.minimum, range.maximum) : value);
    result.numberRange = range;
    return result;
}

Widget slider(Id id, int minimum, int maximum, int value) {
    Widget result{Type::slider, id};
    result.sliderMin = minimum;
    result.sliderMax = std::max(minimum, maximum);
    result.sliderPosition = std::clamp(value, minimum, result.sliderMax);
    return result;
}

Widget colorPicker(Id id, std::wstring caption, Color initial) {
    Widget result{Type::colorPicker, id, std::move(caption)};
    result.color = initial & 0xffffff;
    return result;
}

std::wstring formatColor(Color color) {
    wchar_t text[8];
    std::swprintf(text, 8, L"#%06X", static_cast<unsigned int>(color & 0xffffff));
    return text;
}

Widget tabs(Id id, std::vector<TabPage> pages, int selectedIndex) {
    Widget result{Type::tabs, id};
    result.grow = true;
    for (auto& page : pages) {
        result.options.push_back(std::move(page.title));
        result.children.push_back(std::move(page.content));
    }
    if (!pages.empty()) result.selectedIndex = selectedIndex >= 0 && static_cast<size_t>(selectedIndex) < pages.size()
        ? selectedIndex : 0;
    return result;
}

Widget checkBox(Id id, std::wstring caption, bool checked) {
    Widget result{Type::checkBox, id, std::move(caption)};
    result.checked = checked;
    return result;
}

Widget toggleButton(Id id, std::wstring caption, bool checked) {
    auto result = checkBox(id, std::move(caption), checked);
    result.type = Type::toggleButton;
    return result;
}

Widget comboBox(Id id, std::vector<std::wstring> options, int selectedIndex) {
    Widget result{Type::comboBox, id};
    result.options = std::move(options);
    if (selectedIndex >= 0 && static_cast<size_t>(selectedIndex) < result.options.size())
        result.selectedIndex = selectedIndex;
    return result;
}

Widget button(Id id, std::wstring caption, ButtonRole role) {
    Widget result{Type::button, id, std::move(caption)};
    result.role = role;
    return result;
}

Widget radioButton(Id id, std::wstring caption, bool checked, bool startsGroup) {
    auto result = checkBox(id, std::move(caption), checked);
    result.type = Type::radioButton;
    result.startsGroup = startsGroup;
    return result;
}

Widget space() {
    Widget result{Type::space};
    result.grow = true;
    return result;
}

std::optional<double> parseNumber(std::wstring_view input) {
    const auto start = input.find_first_not_of(L" \t");
    if (start == input.npos) return {};
    input = input.substr(start, input.find_last_not_of(L" \t") - start + 1);
    if (input.front() == L'+') {
        input.remove_prefix(1);
        if (input.empty() || input.front() == L'-') return {};
    }
    std::string ascii;
    for (wchar_t ch : input) {
        if (ch == L',') ch = L'.';
        if ((ch < L'0' || ch > L'9') && ch != L'-' && ch != L'.') return {};
        ascii.push_back(static_cast<char>(ch));
    }
    double value = 0;
#ifdef __APPLE__
    // The libc++ shipped with Apple's SDK lacks floating-point from_chars.
    std::istringstream stream(ascii);
    stream.imbue(std::locale::classic());
    if (!(stream >> std::noskipws >> value) || !stream.eof() || !std::isfinite(value)) return {};
    if (value == 0 && ascii.find_first_of("123456789") != ascii.npos) return {};
#else
    const auto end = ascii.data() + ascii.size();
    const auto parsed = std::from_chars(ascii.data(), end, value, std::chars_format::fixed);
    if (parsed.ec != std::errc{} || parsed.ptr != end || !std::isfinite(value)) return {};
#endif
    return value;
}

std::wstring formatNumber(double value) {
    // Fixed notation keeps even very small and very large values editable as decimals.
    char buffer[768];
    auto out = std::to_chars(buffer, buffer + sizeof(buffer), value, std::chars_format::fixed);
    if (out.ec != std::errc{} || !std::isfinite(value)) return {};
    return std::wstring(buffer, out.ptr);
}

std::optional<std::wstring> steppedNumberText(std::wstring_view text, const NumberRange& range, bool increase) {
    const auto value = parseNumber(text);
    if (!value || (increase ? *value >= range.maximum : *value <= range.minimum)) return {};
    double next = *value + (increase ? range.step : -range.step);
    // An out-of-range edit can return to the nearest endpoint with one click.
    if (*value < range.minimum || *value > range.maximum) next = *value;
    next = std::clamp(next, range.minimum, range.maximum);
    if (next == *value) return {};
    std::wstring result = formatNumber(next);
    if (next != range.minimum && next != range.maximum) {
        // A step such as 0.1 must not introduce extra decimal places into a draft such as 0.2.
        auto places = [](const std::wstring& number) {
            const auto dot = number.find(L'.');
            return dot == number.npos ? 0 : static_cast<int>(number.size() - dot - 1);
        };
        const int precision = std::max(places(formatNumber(*value)), places(formatNumber(range.step)));
        if (places(result) > precision) {
            char buffer[768];
            const auto out = std::to_chars(buffer, buffer + sizeof(buffer), next, std::chars_format::fixed, precision);
            if (out.ec != std::errc{}) return {};
            result.assign(buffer, out.ptr);
            if (precision) {
                result.erase(result.find_last_not_of(L'0') + 1);
                if (result.back() == L'.') result.pop_back();
            }
            if (result == L"-0") result = L"0";
        }
    }
    if (text.find(L',') != text.npos) std::replace(result.begin(), result.end(), L'.', L',');
    return result;
}

} // namespace xn::ui
