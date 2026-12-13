#include "xn/extensions/shortcut_edit.hpp"
namespace xn {
namespace {
bool same(ui::Shortcut a,ui::Shortcut b) {
    return a.key && a.key==b.key && a.ctrl==b.ctrl && a.shift==b.shift && a.alt==b.alt;
}
}
ShortcutEdit::ShortcutEdit(commands::Catalog catalog):catalog_(std::move(catalog)),bindings_(catalog_.list()) {}
std::wstring ShortcutEdit::Field::text(const ShortcutEdit& keys) const {
    if (keys.conflict()) return conflict;
    if (keys.recording()==command) return waiting;
    auto key=keys.caption(command);
    return name+L"    "+(key.empty() ? empty : key);
}
ui::Widget ShortcutEdit::Field::widget(const ShortcutEdit& keys) const {
    return ui::column({ui::label(text(keys),label),ui::row({ui::button(record,capture),
        ui::button(unbind,clear),ui::button(reset,restore)})});
}
bool ShortcutEdit::Field::action(ShortcutEdit& keys,ui::Id id) const {
    if (id==record) keys.begin(command);
    else if (id==unbind) keys.clear(command);
    else if (id==reset) keys.reset(command);
    else return false;
    return true;
}
void ShortcutEdit::Field::refresh(ui::FormView& form,const ShortcutEdit& keys) const {
    form.setText(label,text(keys));
}
ui::Command* ShortcutEdit::find(ui::Id id) {
    for (auto& command:bindings_) if (command.id==id) return &command;
    return nullptr;
}
bool ShortcutEdit::begin(ui::Id id) {
    if (!find(id)) return false;
    recording_=id; conflict_=0;
    return true;
}
bool ShortcutEdit::assign(ui::Id id,ui::Shortcut key) {
    auto* entry=find(id);
    if (!entry) return false;
    for (const auto& other:bindings_) if (other.id!=id && same(other.shortcut,key)) {
        conflict_=other.id;
        return false;
    }
    entry->shortcut=key;
    cancel();
    return true;
}
bool ShortcutEdit::clear(ui::Id id) { return assign(id,{}); }
bool ShortcutEdit::reset(ui::Id id) {
    for (auto& original:catalog_.list()) if (original.id==id) return assign(id,original.shortcut);
    return false;
}
ShortcutEdit::Result ShortcutEdit::handle(ui::Shortcut key) {
    if (key.key==27 && recording_) { cancel(); return Result::cancelled; }
    if (key.key>=L'a' && key.key<=L'z') key.key-=L'a'-L'A';
    if (!(key.ctrl || key.alt) || !((key.key>=L'A' && key.key<=L'Z') ||
        (key.key>=L'0' && key.key<=L'9'))) return Result::ignored;
    if (recording_) return assign(recording_,key) ? Result::recorded : Result::conflict;
    for (auto& entry:bindings_) if (same(entry.shortcut,key)) {
        catalog_.invoke(entry.id);
        return Result::invoked;
    }
    return Result::ignored;
}
std::wstring ShortcutEdit::caption(ui::Id id) const {
    for (const auto& entry:bindings_) if (entry.id==id) {
        auto key=entry.shortcut;
        if (!key.key) return {};
        std::wstring s;
#ifdef __APPLE__
        if (key.ctrl) s+=L"Cmd+";
        if (key.alt) s+=L"Option+";
#else
        if (key.ctrl) s+=L"Ctrl+";
        if (key.alt) s+=L"Alt+";
#endif
        if (key.shift) s+=L"Shift+";
        return s+key.key;
    }
    return {};
}
} // namespace xn
