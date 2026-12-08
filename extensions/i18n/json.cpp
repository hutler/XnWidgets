#include "xn/extensions/i18n_json.hpp"
#include <nlohmann/json.hpp>
#include <codecvt>
#include <fstream>
#include <locale>
#include <stdexcept>

namespace xn::i18n {
bool loadJson(Catalog& catalog, std::string language, const std::filesystem::path& file, std::string& error) {
    std::ifstream input(file,std::ios::binary);
    if (!input) { error="Cannot open translation pack"; return false; }
    try {
        using Json=nlohmann::json;
        std::set<std::string> keys;
        auto check=[&](int, Json::parse_event_t event, Json& value) {
            if (event==Json::parse_event_t::key && !keys.insert(value.get<std::string>()).second)
                throw std::runtime_error("Duplicate translation key: "+value.get<std::string>());
            return true;
        };
        auto object=Json::parse(input,check);
        if (!object.is_object()) { error="Expected translation object"; return false; }
        Messages messages;
        for (auto it=object.begin(); it!=object.end(); ++it) {
            if (!it->is_string()) { error="Expected text for "+it.key(); return false; }
            auto utf8=it->get<std::string>();
            if constexpr (sizeof(wchar_t)==2)
                messages[it.key()]=std::wstring_convert<std::codecvt_utf8_utf16<wchar_t>>{}.from_bytes(utf8);
            else
                messages[it.key()]=std::wstring_convert<std::codecvt_utf8<wchar_t>>{}.from_bytes(utf8);
        }
        return catalog.add(std::move(language),std::move(messages),error);
    } catch (const std::exception& e) { error=e.what(); return false; }
}
}
