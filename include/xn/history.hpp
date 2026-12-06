#pragma once

#include <cstddef>
#include <functional>
#include <vector>
#include <utility>

namespace xn {
// A document owns its history. Call record only after successfully applying an edit.
// The callbacks target stable object IDs and return false without changing the model on failure.
class History {
public:
    using Action = std::function<bool()>;
    explicit History(std::size_t limit = 100) : limit_(limit) {}
    bool canUndo() const { return cursor_ != 0; }
    bool canRedo() const { return cursor_ < edits_.size(); }
    void endGroup() { group_ = 0; }
    // Consecutive edits with the same nonzero group keep the first undo and last redo.
    void record(Action undo, Action redo, int group = 0) {
        if (replaying_ || !limit_ || !undo || !redo) return;
        edits_.resize(cursor_);
        if (group && group == group_ && cursor_) edits_.back().redo = std::move(redo);
        else {
            edits_.push_back({std::move(undo),std::move(redo)});
            if (edits_.size() > limit_) edits_.erase(edits_.begin());
            cursor_ = edits_.size();
        }
        group_ = group;
    }
    bool undo() { return canUndo() && replay(true); }
    bool redo() { return canRedo() && replay(false); }
private:
    struct Edit { Action undo, redo; };
    bool replay(bool backwards) {
        if (replaying_) return false;
        replaying_ = true;
        struct Reset { bool& flag; ~Reset() { flag = false; } } reset{replaying_};
        endGroup();
        if (backwards) {
            if (!edits_[cursor_-1].undo()) return false;
            --cursor_;
        } else {
            if (!edits_[cursor_].redo()) return false;
            ++cursor_;
        }
        return true;
    }
    std::vector<Edit> edits_;
    std::size_t limit_, cursor_ = 0;
    int group_ = 0;
    bool replaying_ = false;
};
}
