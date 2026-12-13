#pragma once
#include "xn/extensions/commands.hpp"

namespace xn {
class ShortcutEdit {
public:
    struct Field {
        ui::Id command, label, record, unbind, reset;
        std::wstring name, capture=L"Record", clear=L"Clear", restore=L"Reset";
        std::wstring waiting=L"Press a shortcut or Escape", conflict=L"Already in use. Try another shortcut.", empty=L"Unbound";
        ui::Widget widget(const ShortcutEdit&) const;
        bool action(ShortcutEdit&,ui::Id id) const;
        void refresh(ui::FormView&,const ShortcutEdit&) const;
    private:
        std::wstring text(const ShortcutEdit&) const;
    };
    enum class Result { ignored, invoked, recorded, conflict, cancelled };
    explicit ShortcutEdit(commands::Catalog catalog);
    bool begin(ui::Id command);
    void cancel() { recording_=conflict_=0; }
    bool clear(ui::Id command);
    bool reset(ui::Id command);
    Result handle(ui::Shortcut key);
    ui::Id recording() const { return recording_; }
    ui::Id conflict() const { return conflict_; }
    const std::vector<ui::Command>& bindings() const { return bindings_; }
    std::wstring caption(ui::Id command) const;
private:
    ui::Command* find(ui::Id id);
    bool assign(ui::Id id,ui::Shortcut key);
    commands::Catalog catalog_;
    std::vector<ui::Command> bindings_;
    ui::Id recording_=0,conflict_=0;
};
} // namespace xn
