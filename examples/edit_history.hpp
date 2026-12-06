#pragma once

#include "xn/history.hpp"
#include "xn/surface.hpp"
#include <memory>

namespace demo {
// The small demo stores one immutable model snapshot per completed gesture.
template<class Model>
class ModelHistory {
public:
    ModelHistory(Model& model, xn::History& history)
        : model_(model), history_(history), current_(std::make_shared<Model>(model)) {}
    void record() {
        auto previous = current_;
        auto next = std::make_shared<Model>(model_);
        history_.record([this,previous]{ return restore(previous); },[this,next]{ return restore(next); });
        current_ = std::move(next);
    }
private:
    bool restore(std::shared_ptr<const Model> state) {
        model_ = *state;
        current_ = std::move(state);
        return true;
    }
    Model& model_;
    xn::History& history_;
    std::shared_ptr<const Model> current_;
};
inline xn::dock::Surface withHistory(xn::dock::Surface panel, xn::History& history, std::function<void()> repaint) {
    using namespace xn::dock;
    panel.onInput = [input = std::move(panel.onInput),&history,repaint = std::move(repaint)](const SurfaceInput& event) {
        if (event.kind == InputKind::key && event.ctrl && (event.key == Key::z || event.key == Key::y)) {
            input({InputKind::cancel});
            if (event.key == Key::z ? history.undo() : history.redo()) repaint();
            return true;
        }
        return input(event);
    };
    return panel;
}
}
