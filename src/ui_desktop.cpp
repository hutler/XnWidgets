#include "desktop_host.hpp"
#include "xn/ui.hpp"
#include <algorithm>
#include <cmath>
#include <codecvt>
#include <cstdio>
#include <locale>

namespace xn::ui {
namespace {
std::string utf8(const std::wstring& text) {
    // Both Unix backends use 32-bit wchar_t.
    return std::wstring_convert<std::codecvt_utf8<wchar_t>>{}.to_bytes(text);
}

class BasicView final : public FormView {
public:
    BasicView(Form& f, desktop::Window& window) : form(f), host(window) {
        for (auto& row : form.content.children) {
            if (row.type == Type::toolbar) {
                for (auto& button : row.children) controls.push_back(&button);
            } else controls.push_back(&row);
        }
    }
    void start() {
        host.activate = [this](int i) {
            if (i < 0 || static_cast<size_t>(i) >= controls.size()) return;
            auto& w = *controls[i];
            if (w.enabled && w.type == Type::button && form.onAction) form.onAction(*this, w.id);
        };
        host.topmost(form.topmost);
        refresh();
        for (size_t i = 0; i < controls.size(); ++i)
            if (controls[i]->type == Type::button && controls[i]->enabled) { host.focus(static_cast<int>(i)); break; }
    }
    std::wstring text(Id id) const override {
        auto* w = find(id);
        return w ? w->text : L"";
    }
    void setText(Id id, const std::wstring& value) override {
        if (auto* w = find(id)) { w->text = value; refresh(); }
    }
    bool setTextSilently(Id id, const std::wstring& value) override {
        if (!find(id)) return false;
        setText(id,value);
        return true;
    }
    void setEnabled(Id id, bool value) override {
        if (auto* w = find(id)) { w->enabled = value; refresh(); }
    }
    void focus(Id id) override {
        for (size_t i = 0; id && i < controls.size(); ++i)
            if (controls[i]->id == id) { host.focus(static_cast<int>(i)); return; }
    }
    void setTitle(const std::wstring& title) override { host.setTitle(utf8(title)); }
    void setTopmost(bool value) override { host.topmost(value); }
    void setScale(double percent) override {
        if (std::isfinite(percent) && percent > 0) { form.scale = percent; refresh(); }
    }
    void setTheme(const Theme& theme) override { form.theme = theme; refresh(); }
    void setStyle(Id id, std::shared_ptr<const ControlStyle> style) override {
        if (auto* w = find(id)) { w->style = std::move(style); refresh(); }
    }
    bool checked(Id) const override { return false; }
    std::optional<Color> chooseColor(Color) override { return {}; }
    void close() override { host.close(); }
    void closeWithResult(int code) override { result = code; close(); }
    int result = 0;
private:
    Form& form;
    desktop::Window& host;
    std::vector<Widget*> controls;
    Widget* find(Id id) const {
        if (!id) return nullptr;
        for (auto* w : controls) if (w->id == id) return w;
        return nullptr;
    }
    void refresh() {
        const auto& theme = form.theme;
        const auto& p = theme.mode == ThemeMode::dark ? theme.dark : theme.light;
        auto px = [&](int n) { return std::max(0, static_cast<int>(std::lround(n * form.scale / 100))); };
        desktop::Content content;
        content.artwork = theme.artwork;
        content.scale = form.scale / 100;
        content.padding = px(form.padding);
        content.fontSize = std::max(1, px(14));
        content.background = p.background;
        content.accent = p.accent;
        int y = content.padding;
        auto append = [&](const Widget& w, bool tool, int gap) {
            const auto rule = theme.controls.find(w.type);
            ControlState state;
            state.disabled = !w.enabled;
            auto colors = controlPaint(p, w.type, rule == theme.controls.end() ? nullptr : &rule->second,
                                       w.style.get(), state);
            bool button = w.type == Type::button;
            int h = std::max(1, px(button ? 32 : 24));
            content.items.push_back({utf8(w.text), button, w.enabled, y, h, colors.background,
                                     colors.text, colors.border});
            auto& item = content.items.back();
            item.tool = tool;
            item.iconOnly = w.showsIconOnly();
            if (w.icon && w.icon->rasterFor(1)) item.icon = w.icon;
            item.iconSize = std::max(1, px(18));
            item.gap = px(gap);
            item.tooltip = utf8(w.tooltip);
            if (w.shortcut.key > 0 && w.shortcut.key < 128) item.shortcut = static_cast<char>(w.shortcut.key);
            item.ctrl = w.shortcut.ctrl;
            item.alt = w.shortcut.alt;
            item.shift = w.shortcut.shift;
        };
        for (const auto& row : form.content.children) {
            if (row.type == Type::toolbar) {
                for (const auto& child : row.children) append(child, true, row.gap);
            } else append(row, false, 0);
            y += std::max(1, px(row.type == Type::label ? 24 : 32)) + px(form.content.gap);
        }
        host.present(content);
    }
};
}

int run(Form form) {
    if (form.content.type != Type::column || !form.menus.empty() ||
        std::any_of(form.content.children.begin(), form.content.children.end(), [](const Widget& w) {
            if (w.type == Type::toolbar) return std::any_of(w.children.begin(), w.children.end(),
                [](const Widget& child) { return child.type != Type::button; });
            return w.type != Type::label && w.type != Type::button;
        })) {
        std::fputs("XnWidgets: this backend supports a column of labels, buttons and toolbars.\n", stderr);
        return 1;
    }
    if (!std::isfinite(form.scale) || form.scale <= 0) return 1;
    int height = form.height;
    if (height <= 0) {
        height = 2 * std::max(0, form.padding);
        for (const auto& w : form.content.children) height += w.type == Type::label ? 24 : 32;
        if (!form.content.children.empty())
            height += static_cast<int>(form.content.children.size() - 1) * std::max(0, form.content.gap);
    }
    std::unique_ptr<BasicView> view;
    auto scaled = [&](int n) { return std::max(1, static_cast<int>(std::lround(n * form.scale / 100))); };
    auto status = desktop::open(utf8(form.title), scaled(form.width), scaled(height), [&](desktop::Window& host) {
        view = std::make_unique<BasicView>(form, host);
        view->start();
    });
    return status || !view ? 1 : view->result;
}

int FormView::showDialog(Form) { return -1; }
}
