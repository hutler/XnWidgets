#include "xn/extensions/i18n.hpp"
#include <iostream>
#include <stdexcept>
#ifdef XN_TEST_I18N_JSON
#include "xn/extensions/i18n_json.hpp"
#include <fstream>
#endif

void require(bool ok,const char* why) { if (!ok) throw std::runtime_error(why); }
int main() {
    try {
        xn::i18n::Catalog tr("en");
        std::string error, diagnostic;
        tr.onDiagnostic=[&](const std::string& value){ diagnostic=value; };
        require(tr.add("en",{{"open",L"Open {name} for {who}"},{"save",L"Save"}},error),"register baseline");
        require(tr.add("ru",{{"open",L"{who}: {{ {name} }}"}},error),"register translation");
        require(tr.setLanguage("rU-Cyrl-RU") && !tr.setLanguage("ru--RU"),"language tags");
        require(tr.text("open",{{L"name",L"{file}"},{L"who",L"U"}})==L"U: { {file} }","parents and literal braces");
        require(tr.text("save")==L"Save" && !tr.complete("ru",error),"per-key fallback and incomplete pack");
        require(tr.text("absent")==L"absent" && !diagnostic.empty(),"visible missing key");
        diagnostic.clear();
        require(tr.text("open")==L"{who}: {{ {name} }}" && !diagnostic.empty(),"missing argument");
        require(!tr.add("ru",{{"a",L"new"},{"open",L"wrong {name}"}},error) && tr.text("a")==L"a","atomic merge");
        require(!tr.add("en",{{"bad",L"{unclosed"}},error),"invalid pattern");
        require(tr.add("ru",{{"save",L"OK"}},error) && tr.complete("ru",error),"complete pack");
#ifdef XN_TEST_I18N_JSON
        const auto file=std::filesystem::path("xn-i18n-test.json");
        auto load=[&](const std::string& bytes) {
            { std::ofstream out(file,std::ios::binary); out<<bytes; }
            return xn::i18n::loadJson(tr,"ru",file,error);
        };
        require(load(R"({"save":"\u0414\uD83D\uDC08"})") && tr.text("save")==L"\u0414\U0001F408","Unicode JSON");
        const auto previous=tr.text("save");
        require(!load(R"({"save":"once","save":"twice"})") && !load(R"({"save":0})") &&
                !load("{broken") && !load("{\"save\":\"\xff\"}") && tr.text("save")==previous,"reject bad packs");
        std::filesystem::remove(file);
#endif
    } catch (const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
    return 0;
}
