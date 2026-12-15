#pragma once
#include "xn/history.hpp"
#include "xn/properties.hpp"

namespace xn::multi_edit {

using Value = ui::PropertyValue;
struct Change { ui::Id object; Value before, after; };
using Changes = std::vector<Change>;

struct Source {
    // Missing object or field returns nullopt. Read and validate must be side-effect free.
    std::function<std::optional<Value>(ui::Id object,ui::Id field)> read;
    // One transaction per edit, undo or redo. Returning false must leave all objects intact.
    std::function<bool(ui::Id field,const Changes&)> apply;
    std::function<std::wstring(ui::Id object,ui::Id field,const Value&)> validate;
};

enum class State { empty, unavailable, uniform, mixed };
enum class Error { none, empty, unavailable, stale, typeMismatch, invalid, rejected, busy };
struct Result {
    Error error = Error::none;
    ui::Id object = 0;
    std::wstring message;
    explicit operator bool() const { return error == Error::none; }
};

class Snapshot {
public:
    State state() const { return state_; }
    const Value* common() const { return state_==State::uniform ? &values_.front().second : nullptr; }
    // Refresh a matching property editor silently. Mixed text and numbers are blank.
    // Use state() to show a separate hint. Never commit a blank field without a user edit.
    void load(ui::FormView& view) const;
    // Use the field definition to distinguish choices from free text and clear unavailable fields.
    bool load(ui::FormView& view, const ui::PropertySet& fields) const;
private:
    friend class Editor;
    std::shared_ptr<const int> selection_;
    State state_ = State::empty;
    ui::Id field_ = 0;
    std::vector<std::pair<ui::Id,Value>> values_;
};

// Keep the captured document alive for the lifetime of its history.
class Editor {
public:
    Editor(History& history,Source source);
    Editor(const Editor&) = delete;
    Editor& operator=(const Editor&) = delete;
    // Replacing a selection, even with identical IDs, invalidates outstanding drafts.
    bool select(std::vector<ui::Id> ids);
    const std::vector<ui::Id>& selection() const { return ids_; }
    Snapshot inspect(ui::Id field) const;
    Result commit(const Snapshot& expected,Value next);
    // Read one user draft. On failure neither the draft nor the selection is reset.
    Result commit(const Snapshot& expected, const ui::PropertySet& fields, const ui::FormView& view);
private:
    Error check(const Snapshot& expected) const;
    History& history_;
    std::shared_ptr<const Source> source_;
    std::shared_ptr<const int> selection_;
    std::vector<ui::Id> ids_;
    bool busy_ = false;
};
} // namespace xn::multi_edit
