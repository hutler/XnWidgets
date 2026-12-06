#include "xn/dock.hpp"
#include "win32_demo.hpp"

namespace {
using namespace xn;
using win32test::require;

void CALLBACK closeForm(HWND, UINT, UINT_PTR, DWORD) {
    HWND host = FindWindowW(L"XnWidgets.Workspace", L"One — API test");
    if (!host) return;
    HWND form = FindWindowExW(host, nullptr, L"#32770", L"One");
    if (!form) return;
    HWND close = FindWindowExW(form, nullptr, L"Button", L"Done");
    if (IsWindowVisible(close)) SendMessageW(close, BM_CLICK, 0, 0);
}

void check() {
    dock::Workspace workspace(L"API test");
    require(workspace.run() != 0 && !workspace.form(7), "empty workspace fails before opening windows");
    ui::Form form;
    form.content = ui::button(1, L"Done");
    int actions = 0;
    bool scoped = true;
    form.onAction = [&](ui::FormView& view, ui::Id) {
        ++actions;
        scoped = scoped && workspace.form(7) == &view && !workspace.addPanel({42, L"Late", ui::Form{}}) &&
            !workspace.setLayoutFile(L"late.xndock") && !workspace.setViewMenu(L"View", {9}, L"Reset");
        auto* other = workspace.form(9);
        if (other) other->setText(1, L"Draft");
        scoped = scoped && other && workspace.dockPanel(9, 7, dock::Placement::right) &&
            workspace.floatPanel(9) && !workspace.floatPanel(9) && workspace.dockPanel(9, 7, dock::Placement::tabs) &&
            workspace.form(9) == other && other->text(1) == L"Draft" &&
            workspace.isPanelVisible(7) && workspace.isPanelVisible(9) &&
            workspace.setPanelVisible(9, false) && !workspace.isPanelVisible(9) && !workspace.floatPanel(9) &&
            !workspace.dockPanel(7, 9, dock::Placement::right) && workspace.setPanelVisible(9, false) &&
            workspace.setPanelVisible(9, true) && workspace.isPanelVisible(9) && workspace.form(9) == other;
        view.close();
    };
    require(!workspace.addPanel({0, L"No ID", form}) && !workspace.addPanel({8, L"", form}) &&
            !workspace.addPanel({8, L"No painter", dock::Surface{}}), "invalid panel registration");
    require(workspace.addPanel({7, L"One", form}) && !workspace.addPanel({7, L"Duplicate", form}),
            "positive unique IDs");
    ui::Form other;
    other.content = ui::textField(1, L"");
    require(workspace.addPanel({9, L"Two", other}) && !workspace.floatPanel(7) &&
            !workspace.dockPanel(9, 7, dock::Placement::left), "moves require a running workspace");
    require(workspace.run({{7, 7}}) != 0 && workspace.run({{23}}) != 0 &&
            workspace.run({{}, {7, 9}}) != 0 && workspace.run({{7}}) != 0,
            "invalid initial layouts are rejected");
    require(workspace.setLayoutFile(L"layout.xndock") && workspace.setLayoutFile({}), "disable persistence before run");
    require(!workspace.isPanelVisible(7) && !workspace.setPanelVisible(7, true) && !workspace.resetLayout() &&
            !workspace.setViewMenu(L"View", {9,9}, L"Reset") && !workspace.setViewMenu(L"View", {123}, L"Reset") &&
            workspace.setViewMenu(L"View", {9}, L"Reset"), "configure panel commands before run");
    const auto timer = SetTimer(nullptr, 0, 20, closeForm);
    require(timer != 0, "test callback timer");
    const int first = workspace.run();
    const bool released = workspace.form(7) == nullptr;
    const int second = workspace.run({{7}, {9}});
    KillTimer(nullptr, timer);
    require(first == 0 && second == 0 && released && !workspace.form(7) && scoped && actions == 2,
            "form lookup, close and sequential workspace runs");

    dock::Workspace invalid(L"Invalid content");
    ui::Form duplicateControls;
    duplicateControls.content = ui::column({ui::button(1, L"A"), ui::button(1, L"B")});
    require(invalid.addPanel({1, L"Invalid", duplicateControls}) && invalid.run() != 0 && !invalid.form(1),
            "an unmountable form fails cleanly");
}
}

int main() { return win32test::onDesktop([](std::wstring&) { check(); }); }
