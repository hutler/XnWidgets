#include "xn/extensions/commands.hpp"
#include <algorithm>
#include <stdexcept>

namespace xn::commands {
struct Catalog::Data {
    std::vector<Action> actions;
    Translate translate;
};

Catalog::Catalog(std::vector<Action> actions, Translate translate) {
    for (auto it = actions.begin(); it != actions.end(); ++it) {
        auto& item = it->item;
        const auto id = std::to_string(item.id);
        if (item.id <= 0 || item.caption.empty() || !it->invoke)
            throw std::invalid_argument("Invalid command " + id);
        auto& key = item.shortcut;
        if (key.key >= L'a' && key.key <= L'z') key.key -= L'a' - L'A';
        // Never intercept ordinary typing, including Shift+letter, in a text field.
        if (key.key && ((!key.ctrl && !key.alt) ||
            !((key.key >= L'A' && key.key <= L'Z') || (key.key >= L'0' && key.key <= L'9'))))
            throw std::invalid_argument("Invalid shortcut for command " + id);
        for (auto other = actions.begin(); other != it; ++other) {
            if (other->item.id == item.id)
                throw std::invalid_argument("Duplicate command ID " + id);
            const auto& old = other->item.shortcut;
            if (key.key && key.key == old.key && key.ctrl == old.ctrl &&
                key.alt == old.alt && key.shift == old.shift)
                throw std::invalid_argument("Shortcut conflict between commands " +
                    std::to_string(other->item.id) + " and " + id);
        }
    }
    data_ = std::make_shared<Data>(Data{std::move(actions), std::move(translate)});
}

const Action* Catalog::find(ui::Id id) const {
    const auto& actions = data_->actions;
    auto it = std::find_if(actions.begin(), actions.end(),
                           [id](const Action& action) { return action.item.id == id; });
    return it == actions.end() ? nullptr : &*it;
}

ui::Command Catalog::describe(const Action& action) const {
    auto item = action.item;
    if (data_->translate) {
        auto caption = data_->translate(item.id);
        if (!caption.empty()) item.caption = std::move(caption);
    }
    return item;
}

std::vector<ui::Command> Catalog::list(std::wstring_view context) const {
    std::vector<ui::Command> items;
    for (const auto& action : data_->actions)
        if (context.empty() || action.context == context) items.push_back(describe(action));
    return items;
}

std::wstring Catalog::context(ui::Id id) const {
    const auto* action = find(id);
    return action ? action->context : std::wstring{};
}

ui::MenuState Catalog::state(ui::Id id) const {
    const auto* action = find(id);
    if (!action) return {false, false};
    return action->state ? action->state() : ui::MenuState{};
}

bool Catalog::invoke(ui::Id id) const {
    const auto* action = find(id);
    if (!action || (action->state && !action->state().enabled)) return false;
    action->invoke();
    return true;
}

ui::MenuEntry Catalog::menuItem(ui::Id id) const {
    const auto* action = find(id);
    if (!action) throw std::invalid_argument("Unknown menu command " + std::to_string(id));
    auto item = describe(*action);
    return ui::MenuEntry::command(id, std::move(item.caption), std::move(item.icon));
}

ui::MenuActions Catalog::menuActions() const {
    return {[*this](ui::Id id) { invoke(id); }, [*this](ui::Id id) { return state(id); }};
}

std::vector<dock::WorkspaceCommand> Catalog::shortcuts() const {
    std::vector<dock::WorkspaceCommand> keys;
    for (const auto& action : data_->actions) {
        if (action.item.shortcut.key)
            keys.push_back({action.item.shortcut, [*this, id = action.item.id] { invoke(id); }});
    }
    return keys;
}
} // namespace xn::commands
