#pragma once
#include "xn/ui.hpp"
#include <utility>

namespace xn {
// Two ordinary form controls. The application owns the query and filtered data.
struct SearchField {
    ui::Id input, clear;

    ui::Widget widget(std::wstring caption=L"Clear",std::wstring initial={}) const {
        auto button=ui::button(clear,std::move(caption));
        button.enabled=!initial.empty();
        auto field=ui::textField(input,std::move(initial));
        field.grow=true;
        field.clearOnEscape=true;
        return ui::row({std::move(field),std::move(button)});
    }

    // Route both callbacks. Filter only when handleChange returns true.
    bool handleChange(ui::FormView& view,ui::Id id) const {
        if (id!=input) return false;
        view.setEnabled(clear,!view.text(input).empty());
        return true;
    }
    bool handleAction(ui::FormView& view,ui::Id id) const {
        if (id!=clear) return false;
        view.focus(input);
        if (!view.text(input).empty()) view.setText(input,L"");
        return true;
    }
    bool setSilently(ui::FormView& view,const std::wstring& text) const {
        if (!view.setTextSilently(input,text)) return false;
        view.setEnabled(clear,!text.empty());
        return true;
    }
};
} // namespace xn
