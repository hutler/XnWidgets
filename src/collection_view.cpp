#include "xn/ui.hpp"
#include "native_controls.hpp"

namespace xn::ui {
Widget listBox(Id id, std::vector<std::wstring> values, int selected) {
    detail::enableCollections();
    auto result = comboBox(id, std::move(values), selected);
    result.type = Type::list;
    result.grow = true;
    return result;
}

Widget treeView(Id id, std::vector<TreeNode> nodes, int selected) {
    detail::enableCollections();
    Widget result{Type::tree, id};
    result.nodes = std::make_shared<const std::vector<TreeNode>>(std::move(nodes));
    result.selectedIndex = selected;
    result.grow = true;
    return result;
}

Widget treeView(Id id, std::vector<TreeNode> nodes, int selected, TreeOptions options) {
    auto result=treeView(id,std::move(nodes),selected);
    result.treeOptions=std::make_shared<TreeOptions>(std::move(options));
    return result;
}

Widget tableView(Id id, TableModel model, int selected) {
    detail::enableCollections();
    Widget result{Type::table, id};
    result.table = std::make_shared<const TableModel>(std::move(model));
    result.selectedIndex = selected;
    result.grow = true;
    return result;
}
}
