#include "xn/ui.hpp"
#include "xn/properties.hpp"
#include "xn/extensions/search_field.hpp"
#include <stdexcept>

int main() {
    using namespace xn::ui;
    const xn::SearchField search{40,41};
    auto filter=search.widget(L"Reset",L"Camera");
    if (filter.children.size()!=2 || filter.children[0].id!=40 || !filter.children[0].grow ||
        filter.children[0].text!=L"Camera" || !filter.children[0].clearOnEscape ||
        filter.children[1].id!=41 || filter.children[1].text!=L"Reset" || !filter.children[1].enabled ||
        search.widget().children[1].enabled || textField(2,L"Name").clearOnEscape) return 13;
    auto mixed=checkBox(44,L"Visible",CheckState::mixed);
    if (!mixed.mixed || mixed.checked || checkBox(44,L"Visible",true).mixed) return 14;
    PropertyBinding<double> scale{[]{ return 1.; },[](double){ return true; }};
    auto scaleProperty = numberProperty(1,L"Scale",scale,{0.5,4,0.25});
    if (PropertySet({scaleProperty}).grid().children.empty()) return 9;
    try { PropertySet duplicate({scaleProperty,scaleProperty}); return 10; }
    catch (const std::invalid_argument&) {}
    try { numberProperty(1,L"Scale",scale,{1,0,1}); return 11; }
    catch (const std::invalid_argument&) {}
    if (formatColor(colorPicker(1, L"Accent", 0x0312ad).color) != L"#0312AD") return 1;
    if (parseNumber(L" +1,25 ") != 1.25 || parseNumber(L"3.1.4")) return 2;
    if (parseNumber(formatNumber(0.000000125)) != 0.000000125) return 3;
    if (slider(2, 10, 4, 12).sliderPosition != 10 || progressBar(3, 110).sliderPosition != 100) return 4;
    int queries = 0;
    auto table = tableView(4, {{{L"Index", 80}}, 100000, [&](int row, int) {
        ++queries;
        return std::to_wstring(row);
    }});
    if (queries || table.table->cell(99999, 0) != L"99999" || queries != 1) return 5;
    auto records = TableModel::keyed({{L"Number",80}},{{42,7},[&](Id id,int) {
        ++queries;
        return std::to_wstring(id);
    }});
    if (queries != 1 || records.rows != 2 || records.cell(1,0) != L"7" || queries != 2) return 7;
    auto icon = std::make_shared<Icon>(Icon{1, 1, {0xff224466}});
    icon->variants = {{4,4,std::vector<Color>(16)}, {2,1,std::vector<Color>(2)}, {9,9,{}}};
    if (icon->rasterFor(1) != icon.get() || icon->rasterFor(2) != &icon->variants[1] ||
        icon->rasterFor(3) != &icon->variants[0] || icon->rasterFor(9) != &icon->variants[0] ||
        icon->rasterFor(0) || Icon{}.rasterFor(1)) return 8;
    auto tree = treeView(5, {{-1, L"Root", icon, icon}, {0, L"Leaf", icon, {}}}, 1);
    Command named{17,L"Add",{L'D'},{},icon};
    auto compact = toolbar({named,{18,L"Close"}, {19,L"Invalid",{}, {}, std::make_shared<Icon>()}},
                           ToolbarDisplay::iconsOnly);
    if (!compact.children[0].showsIconOnly() || compact.children[0].tooltip != L"Add" ||
        compact.children[0].text != named.caption || compact.children[0].shortcut.key != L'D' ||
        compact.children[1].showsIconOnly() || compact.children[2].showsIconOnly() ||
        toolbar({named}, 2).children[0].showsIconOnly()) return 12;
    if (tree.selectedIndex != 1 || tree.nodes->at(1).parent != 0 || tree.nodes->at(0).expandedIcon != icon ||
        tree.nodes->at(1).id != 0) return 6;
    auto keyed = treeView(6, {{-1,L"Group",{},{},42}, {0,L"Child",{},{},17}}, 1);
    return keyed.nodes->at(0).id != 42 || keyed.nodes->at(1).id != 17;
}
