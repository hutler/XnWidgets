#include "xn/dock.hpp"
#include <cstdlib>

namespace {
std::wstring wordCount(const std::wstring& text) {
    int count = 0;
    bool inWord = false;
    for (wchar_t c : text) {
        const bool space = c == L' ' || c == L'\t' || c == L'\r' || c == L'\n';
        if (!space && !inWord) ++count;
        inWord = !space;
    }
    return L"Слов в заметке: " + std::to_wstring(count);
}
}

int runExample() {
    using namespace xn;
    constexpr dock::PanelId draft = 10, details = 20;
    constexpr ui::Id text = 1, title = 1, count = 2; // Each panel has its own widget IDs.
    dock::Workspace notes(L"Заметки");
    wchar_t* localData = nullptr;
    if (_wdupenv_s(&localData, nullptr, L"LOCALAPPDATA") == 0 && localData) {
        auto file = std::filesystem::path(localData) / L"XnWidgets" / L"Notes" / L"layout.xndock";
        std::free(localData);
        if (!notes.setLayoutFile(std::move(file))) return 1;
    }
    const std::wstring initial = L"Начни писать здесь.";
    ui::Form editor;
    auto body = ui::multilineField(text, initial);
    body.grow = true;
    editor.content = ui::column({ui::label(L"Текст заметки"), std::move(body)});
    editor.onChange = [&](ui::FormView& view, ui::Id id) {
        if (id == text) {
            if (auto* info = notes.form(details)) info->setText(count, wordCount(view.text(text)));
        }
    };
    ui::Form info;
    info.content = ui::column({ui::label(L"Заголовок"), ui::textField(title, L"Новая заметка"),
                               ui::label(wordCount(initial), count)});
    if (!notes.addPanel({draft, L"Черновик", std::move(editor)}) ||
        !notes.addPanel({details, L"Сведения", std::move(info)})) return 1;
    if (!notes.setViewMenu(L"Вид", {details}, L"Сбросить раскладку")) return 1;
    return notes.run({{draft}, {details}});
}
