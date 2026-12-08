#include "xn/dock.hpp"
#include "notes_catalogs.hpp"
#include "../example_layout.hpp"
#include <fstream>

namespace {
int wordCount(const std::wstring& text) {
    int count = 0;
    bool inWord = false;
    for (wchar_t c : text) {
        const bool space = c == L' ' || c == L'\t' || c == L'\r' || c == L'\n';
        if (!space && !inWord) ++count;
        inWord = !space;
    }
    return count;
}
}

int runExample() {
    using namespace xn;
    constexpr dock::PanelId draft = 10, details = 20;
    constexpr ui::Id text=1, title=1, count=2, caption=3, language=4;
    i18n::Catalog tr("ru");
    std::string error;
    if (!tr.add("ru",notes::ru,error) || !tr.add("en",notes::en,error) || !tr.complete("en",error)) return 1;
    const auto layout=examples::layoutPath("Notes");
    const auto preference=layout.parent_path() / "language.txt";
    std::string saved;
    if (!layout.empty() && std::ifstream(preference)>>saved && saved=="en") tr.setLanguage(saved);
    const auto startupLanguage=tr.language();
    dock::Workspace notes(tr.text("notes.app"));
    if (!notes.setLayoutFile(layout)) return 1;

    auto countLabel=[&](const std::wstring& value) {
        return tr.text("notes.count",{{L"count",std::to_wstring(wordCount(value))}});
    };
    auto switchLanguage=[&] {
        tr.setLanguage(tr.language()=="ru" ? "en" : "ru");
        notes.setCaptions({tr.text("notes.app"),tr.text("notes.view"),tr.text("notes.reset"),
                           {{draft,tr.text("notes.draft")},{details,tr.text("notes.details")}}});
        auto& body=*notes.form(draft);
        auto& info=*notes.form(details);
        body.setText(caption,tr.text("notes.text"));
        body.setText(language,tr.text("notes.language"));
        info.setText(caption,tr.text("notes.title"));
        info.setText(count,countLabel(body.text(text)));
    };

    ui::Form editor;
    const auto initial=tr.text("notes.initialBody");
    auto body=ui::multilineField(text,initial);
    body.grow=true;
    editor.content=ui::column({ui::label(tr.text("notes.text"),caption),std::move(body),
                               ui::button(language,tr.text("notes.language"))});
    editor.onAction=[&](ui::FormView&,ui::Id id) { if (id==language) switchLanguage(); };
    editor.onChange=[&](ui::FormView& view,ui::Id id) {
        if (id!=text) return;
        if (auto* info=notes.form(details)) info->setText(count,countLabel(view.text(text)));
    };
    ui::Form info;
    info.content=ui::column({ui::label(tr.text("notes.title"),caption),ui::textField(title,tr.text("notes.initialTitle")),
                             ui::label(countLabel(initial),count)});
    if (!notes.addPanel({draft,tr.text("notes.draft"),std::move(editor)}) ||
        !notes.addPanel({details,tr.text("notes.details"),std::move(info)}) ||
        !notes.setViewMenu(tr.text("notes.view"),{details},tr.text("notes.reset")) ||
        !notes.setCommands({{{L'L',true,false,true},switchLanguage}})) return 1;

    const int result=notes.run({{draft},{details}});
    if (!result && !layout.empty() && tr.language()!=startupLanguage) {
        std::ofstream output(preference);
        output<<tr.language()<<'\n';
        output.close();
        if (!output) return 1;
    }
    return result;
}
