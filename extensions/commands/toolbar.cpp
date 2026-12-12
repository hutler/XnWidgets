#include "xn/extensions/commands.hpp"
#include <algorithm>
#include <stdexcept>

namespace xn::commands {
ui::Command Catalog::button(ui::Id id, ui::MenuState& state) const {
    const auto* action = find(id);
    if (!action) throw std::invalid_argument("Unknown toolbar command " + std::to_string(id));
    auto item = describe(*action);
    state = action->state ? action->state() : ui::MenuState{};
    if (state.checked) item.caption.insert(0, L"\u2713 ");
    item.shortcut = {};
    return item;
}

ui::Widget Catalog::toolbar(const std::vector<ui::Id>& ids) const {
    std::vector<ui::Command> items;
    std::vector<ui::MenuState> states(ids.size());
    for (size_t i = 0; i < ids.size(); ++i) {
        if (std::find(ids.begin(), ids.begin() + i, ids[i]) != ids.begin() + i)
            throw std::invalid_argument("Duplicate toolbar command " + std::to_string(ids[i]));
        items.push_back(button(ids[i], states[i]));
    }
    auto bar = ui::toolbar(std::move(items));
    for (size_t i = 0; i < ids.size(); ++i) bar.children[i].enabled = states[i].enabled;
    return bar;
}

void Catalog::refreshToolbar(ui::FormView& form, const std::vector<ui::Id>& ids) const {
    for (auto id : ids) {
        ui::MenuState state;
        auto item = button(id, state);
        form.setText(id, item.caption);
        form.setEnabled(id, state.enabled);
    }
}
} // namespace xn::commands
