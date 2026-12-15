#pragma once

#include "xn/dock.hpp"

namespace xn::commands {

struct Action {
    ui::Command item{}; // Stable ID, fallback caption, optional shortcut, tooltip and icon.
    std::function<void()> invoke;
    std::function<ui::MenuState()> state = {}; // Query the current document/selection, without side effects.
    std::wstring context = {}; // Stable group for discovery. Shortcuts are workspace-wide.
};

// Copies and adapters share one UI-thread catalog. IDs, presentation and shortcuts
// are fixed at construction. Handlers can follow the active document.
class Catalog {
public:
    using Translate = std::function<std::wstring(ui::Id)>; // Empty result uses the fallback caption.
    // Throws invalid_argument for invalid definitions, duplicate IDs or conflicting shortcuts.
    explicit Catalog(std::vector<Action> actions, Translate translate = {});

    // All commands in registration order, or only those in the requested group.
    std::vector<ui::Command> list(std::wstring_view context = {}) const;
    std::wstring context(ui::Id id) const;
    ui::MenuState state(ui::Id id) const;
    bool invoke(ui::Id id) const; // Unknown or currently disabled commands return false.

    // Replace both handlers for an existing ID. An unbound ID keeps its place
    // and shortcut, but is disabled and unchecked until bound again.
    bool bind(ui::Id id, std::function<void()> invoke, std::function<ui::MenuState()> state = {});
    bool unbind(ui::Id id);
    bool isBound(ui::Id id) const;

    // Keep the returned token while the view is mounted. Observers should
    // only read state and update views. Nested actions produce one update.
    struct Subscription;
    [[nodiscard]] std::shared_ptr<Subscription> observe(std::function<void()> update) const;
    void refresh() const; // External changes. Successful invoke/bind/unbind refresh automatically.

    ui::MenuEntry menuItem(ui::Id id) const;
    ui::MenuActions menuActions() const;
    std::vector<dock::WorkspaceCommand> shortcuts() const;

    // Forward toolbar IDs from Form::onAction to invoke(). Only the workspace binds shortcuts.
    ui::Widget toolbar(const std::vector<ui::Id>& ids) const;
    void refreshToolbar(ui::FormView& form, const std::vector<ui::Id>& ids) const;

private:
    struct Data;
    std::shared_ptr<Data> data_;
    std::shared_ptr<const Action> find(ui::Id id) const;
    bool replace(ui::Id id, std::function<void()> invoke, std::function<ui::MenuState()> state);
    static ui::MenuState availability(const Action& action);
    ui::Command describe(const Action& action) const;
    ui::Command button(ui::Id id, ui::MenuState& state) const;
};
} // namespace xn::commands
