#pragma once

#include "xn/extensions/commands.hpp"
#include "xn/properties.hpp"

namespace xn::automation {

// {panel,0} addresses a panel, {panel,control} a form control and {0,id} a command.
struct Key {
    dock::PanelId panel;
    ui::Id id;
    bool operator==(Key other) const { return panel == other.panel && id == other.id; }
};
enum class Kind { panel, tree, text, command };
struct State {
    bool visible = true, enabled = true, checked = false, floating = false;
    ui::Id object = 0; // Tree selection or the current subject of a property.
    std::wstring value;
    std::vector<ui::Id> nodes; // Only the keys the caller may select.
};
struct Entry {
    Key key;
    Kind kind;
    std::wstring caption;
    bool actionable;
    State state;
};

struct Select { ui::Id node; };
struct Edit { std::wstring value; };
struct Float {};
struct Invoke {};
using Action = std::variant<Select, Edit, Float, Invoke>;
enum class Error { ok, unknown, forbidden, disabled, stale, rejected, busy };
struct Result {
    Error error = Error::ok;
    std::wstring message;
    explicit operator bool() const { return error == Error::ok; }
};

// Bindings are an allowlist. Readers must be pure. An empty apply makes a target read-only.
// Applications own the captured model, validation, undo and the lifetime of mounted views.
struct Binding {
    Key key;
    Kind kind;
    std::wstring caption;
    std::function<State()> read;
    std::function<Result(const Action&)> apply = {};
};

class Snapshot {
public:
    const std::vector<Entry>& entries() const { return entries_; }
    const Entry* find(Key key) const;
private:
    friend class Session;
    std::shared_ptr<const int> generation_;
    std::vector<Entry> entries_;
};

// Synchronous calls on the owning UI/model thread. Register panels before their controls.
class Session {
public:
    explicit Session(std::vector<Binding> bindings);
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;
    Snapshot snapshot() const;
    Result perform(const Snapshot& expected, Key key, const Action& action);
    // Call when replacing a document or changing state not observable through the readers.
    void invalidate();
private:
    std::vector<Binding> bindings_;
    std::shared_ptr<const int> generation_;
    bool busy_ = false;
};

Binding command(const commands::Catalog& catalog, ui::Id id, std::function<bool()> visible = {});
Binding panel(dock::Workspace& workspace, dock::PanelId id, std::wstring caption, bool allowFloat = false);
Binding tree(ui::FormView& view, Key key, std::wstring caption,
             std::function<std::vector<ui::Id>()> nodes, std::function<void(ui::FormView&)> sync);
Binding text(ui::FormView& view, Key key, std::wstring caption,
             const ui::PropertySet& properties, std::function<ui::Id()> subject);

} // namespace xn::automation
