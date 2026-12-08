#pragma once
#include <functional>
#include <map>
#include <set>
#include <string>

namespace xn::i18n {
using Messages = std::map<std::string, std::wstring>;
using Arguments = std::map<std::wstring, std::wstring>;

// Application-owned. Use ASCII dotted keys and {named} placeholders; {{ and }} emit braces.
class Catalog {
public:
    explicit Catalog(std::string fallback);
    // Merge a language pack atomically. New translations must agree on placeholder names.
    bool add(std::string language, Messages messages, std::string& error);
    bool setLanguage(std::string language);
    const std::string& language() const { return language_; }
    std::wstring text(const std::string& key, const Arguments& args = {}) const;
    // For CI: require every message in the fallback catalog to have a direct translation.
    bool complete(const std::string& language, std::string& error) const;
    std::function<void(const std::string&)> onDiagnostic;
private:
    std::string fallback_, language_;
    std::map<std::string, Messages> packs_;
    std::map<std::string, std::set<std::wstring>> parameters_;
};
}
