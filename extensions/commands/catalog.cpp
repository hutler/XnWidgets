#include "xn/extensions/commands.hpp"
#include <algorithm>
#include <stdexcept>

namespace xn::commands {
struct Catalog::Subscription {
    std::function<void()> update;
};

struct Catalog::Data {
    std::vector<std::shared_ptr<const Action>> actions;
    Translate translate;
    std::vector<std::weak_ptr<Subscription>> observers;
    unsigned depth = 0;

    void prune() {
        observers.erase(std::remove_if(observers.begin(), observers.end(),
                                       [](const auto& weak) { return weak.expired(); }), observers.end());
    }

    // Unwind cleanly even if an application callback throws.
    struct Dispatch {
        Data& data;
        explicit Dispatch(Data& d) : data(d) { ++data.depth; }
        ~Dispatch() { --data.depth; }
    };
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
    data_ = std::make_shared<Data>();
    data_->translate = std::move(translate);
    data_->actions.reserve(actions.size());
    for (auto& action : actions)
        data_->actions.push_back(std::make_shared<Action>(std::move(action)));
}

std::shared_ptr<const Action> Catalog::find(ui::Id id) const {
    for (const auto& action : data_->actions)
        if (action->item.id == id) return action;
    return {};
}

bool Catalog::replace(ui::Id id, std::function<void()> invoke, std::function<ui::MenuState()> state) {
    for (auto& slot : data_->actions) {
        if (slot->item.id != id) continue;
        if (!invoke && !slot->invoke) return false;
        slot = std::make_shared<Action>(Action{slot->item, std::move(invoke), std::move(state), slot->context});
        refresh();
        return true;
    }
    return false;
}

bool Catalog::bind(ui::Id id, std::function<void()> invoke, std::function<ui::MenuState()> state) {
    return invoke && replace(id, std::move(invoke), std::move(state));
}

bool Catalog::unbind(ui::Id id) { return replace(id, {}, {}); }

bool Catalog::isBound(ui::Id id) const {
    auto action = find(id);
    return action && action->invoke;
}

std::shared_ptr<Catalog::Subscription> Catalog::observe(std::function<void()> update) const {
    if (!update) return {};
    auto observer = std::make_shared<Subscription>(Subscription{std::move(update)});
    if (!data_->depth) data_->prune();
    data_->observers.push_back(observer);
    return observer;
}

void Catalog::refresh() const {
    if (data_->depth || data_->observers.empty()) return;
    auto data = data_;
    Data::Dispatch guard(*data);
    // New subscriptions wait until the next refresh. Releasing another token
    // during an update must prevent that observer from running.
    auto& entries = data->observers;
    const auto count = entries.size();
    for (size_t i = 0; i < count; ++i)
        if (auto observer = entries[i].lock()) observer->update();
    data->prune();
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
        if (context.empty() || action->context == context) items.push_back(describe(*action));
    return items;
}

std::wstring Catalog::context(ui::Id id) const {
    auto action = find(id);
    return action ? action->context : std::wstring{};
}

ui::MenuState Catalog::availability(const Action& action) {
    if (!action.invoke) return {false, false};
    return action.state ? action.state() : ui::MenuState{};
}

ui::MenuState Catalog::state(ui::Id id) const {
    auto action = find(id);
    return action ? availability(*action) : ui::MenuState{false, false};
}

bool Catalog::invoke(ui::Id id) const {
    auto action = find(id);
    if (!action || !availability(*action).enabled) return false;
    auto owner = *this;
    {
        Data::Dispatch guard(*owner.data_);
        // The callback may replace or unbind itself during execution.
        action->invoke();
    }
    action.reset();
    owner.refresh();
    return true;
}

ui::MenuEntry Catalog::menuItem(ui::Id id) const {
    auto action = find(id);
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
        if (action->item.shortcut.key)
            keys.push_back({action->item.shortcut, [*this, id = action->item.id] { invoke(id); }});
    }
    return keys;
}
} // namespace xn::commands
