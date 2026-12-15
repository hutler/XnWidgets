#include "xn/extensions/document_tabs.hpp"

namespace xn::document_tabs {

bool Tabs::add(dock::Workspace& workspace,dock::Panel panel) {
    const auto id=panel.id;
    if (!add(id,panel.title)) return false;
    if (!workspace.addPanel(std::move(panel))) {
        documents_.erase(id);
        return false;
    }
    documents_.at(id).rename=[&workspace,id](std::wstring title) {
        return workspace.setPanelTitle(id,std::move(title));
    };
    return workspace.setPanelClosable(id,true) &&
           workspace.setTabActions(id,{true,[this,id]{ return confirmClose(id); }});
}

} // namespace xn::document_tabs
