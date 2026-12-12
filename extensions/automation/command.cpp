#include "xn/extensions/automation.hpp"

namespace xn::automation {
Binding command(const commands::Catalog& catalog, ui::Id id, std::function<bool()> visible) {
    return {{0,id}, Kind::command, catalog.menuItem(id).caption,
        [catalog,id,visible] {
            State state;
            state.visible = !visible || visible();
            if (state.visible) {
                auto menu = catalog.state(id);
                state.enabled = menu.enabled;
                state.checked = menu.checked;
            }
            return state;
        },
        [catalog,id](const Action&) { return catalog.invoke(id) ? Result{} : Result{Error::disabled}; }};
}
} // namespace xn::automation
