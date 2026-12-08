#include "xn/extensions/i18n.hpp"
#include <algorithm>
#include <stdexcept>

namespace xn::i18n {
namespace {
bool letter(int c) { return (c>='a' && c<='z') || (c>='A' && c<='Z'); }
bool digit(int c) { return c>='0' && c<='9'; }
// Accept hyphen-separated ASCII language tags; lookup is case insensitive.
std::string normalize(std::string tag) {
    bool start=true;
    for (char& c : tag) {
        if (c=='-' && !start) { start=true; continue; }
        if (!letter(c) && !digit(c)) return {};
        if (c>='A' && c<='Z') c=static_cast<char>(c-'A'+'a');
        start=false;
    }
    return start ? std::string{} : tag;
}
bool message(const std::wstring& pattern, std::set<std::wstring>* names,
             const Arguments& args, std::wstring* result) {
    for (size_t i=0; i<pattern.size();) {
        const wchar_t c=pattern[i++];
        if (c!=L'{' && c!=L'}') { if (result) *result+=c; continue; }
        if (i<pattern.size() && pattern[i]==c) { ++i; if (result) *result+=c; continue; }
        if (c!=L'{' || i==pattern.size() || !letter(pattern[i])) return false;
        const auto start=i++;
        while (i<pattern.size() && (letter(pattern[i]) || digit(pattern[i]) || pattern[i]==L'_')) ++i;
        if (i==pattern.size() || pattern[i]!=L'}') return false;
        const auto name=pattern.substr(start,i-start);
        ++i;
        if (names) names->insert(name);
        if (result) {
            const auto arg=args.find(name);
            if (arg==args.end()) return false;
            *result+=arg->second;
        }
    }
    return true;
}
}

Catalog::Catalog(std::string fallback) : fallback_(normalize(std::move(fallback))), language_(fallback_) {
    if (fallback_.empty()) throw std::invalid_argument("Invalid fallback language");
}
bool Catalog::setLanguage(std::string language) {
    auto tag=normalize(std::move(language));
    if (tag.empty()) return false;
    language_=std::move(tag);
    return true;
}
bool Catalog::add(std::string language, Messages messages, std::string& error) {
    error.clear();
    auto tag=normalize(std::move(language));
    if (tag.empty()) { error="Invalid language tag"; return false; }
    decltype(parameters_) verified;
    for (const auto& [key,pattern] : messages) {
        if (key.empty() || !std::all_of(key.begin(),key.end(),[](char c) {
                return letter(c) || digit(c) || c=='.' || c=='_' || c=='-';
            })) { error="Invalid message key: "+key; return false; }
        auto& names=verified[key];
        if (!message(pattern,&names,{},nullptr)) { error="Invalid placeholders: "+key; return false; }
        const auto existing=parameters_.find(key);
        if (existing!=parameters_.end() && existing->second!=names) {
            error="Placeholder mismatch: "+key; return false;
        }
    }
    parameters_.merge(verified);
    auto& pack=packs_[tag];
    for (auto& [key,value] : messages) pack[key]=std::move(value);
    return true;
}
std::wstring Catalog::text(const std::string& key, const Arguments& args) const {
    for (const auto* language : {&language_, &fallback_}) {
        auto tag=*language;
        for (;;) {
            auto pack=packs_.find(tag);
            if (pack!=packs_.end()) {
                auto it=pack->second.find(key);
                if (it!=pack->second.end()) {
                    std::wstring result;
                    if (message(it->second,nullptr,args,&result)) return result;
                    if (onDiagnostic) onDiagnostic("Missing argument: "+key);
                    return it->second;
                }
            }
            const auto split=tag.rfind('-');
            if (split==std::string::npos) break;
            tag.resize(split);
        }
    }
    if (onDiagnostic) onDiagnostic("Missing message: "+key);
    return {key.begin(),key.end()};
}
bool Catalog::complete(const std::string& language, std::string& error) const {
    error.clear();
    const auto base=packs_.find(fallback_), pack=packs_.find(normalize(language));
    if (base==packs_.end() || pack==packs_.end()) { error="Missing language pack: "+language; return false; }
    for (const auto& entry : base->second) if (!pack->second.count(entry.first)) {
        error="Missing translation: "+entry.first; return false;
    }
    return true;
}
}
