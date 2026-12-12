#include "xn/extensions/command_palette.hpp"
#include <algorithm>

namespace xn::commands {
namespace {
// Deliberately independent of the process locale and the native keyboard layout.
std::wstring fold(std::wstring_view text) {
    std::wstring result;
    for (auto c : text) {
        if (c >= L'A' && c <= L'Z') c += L'a' - L'A';
        if (c >= L'А' && c <= L'Я') c += L'а' - L'А';
        if (c == L'ё' || c == L'Ё') c = L'е';
        if (c == L' ' || c == L'\t' || c == L'\r' || c == L'\n') {
            if (!result.empty() && result.back() != L' ') result += L' ';
        } else result += c;
    }
    if (!result.empty() && result.back() == L' ') result.pop_back();
    return result;
}

int rank(std::wstring_view query, const PaletteMatch& match, std::wstring_view extra) {
    if (query.empty()) return 0;
    const auto title = fold(match.caption);
    if (title == query) return 0;
    if (title.compare(0, query.size(), query) == 0) return 1;
    const auto aliases = fold(extra), section = fold(match.section);
    int score = 2;
    while (!query.empty()) {
        auto end = query.find(L' ');
        auto word = query.substr(0, end);
        if (title.find(word) != std::wstring::npos) ++score;
        else if (aliases.find(word) != std::wstring::npos) score += 2;
        else if (section.find(word) != std::wstring::npos) score += 3;
        else return -1;
        if (end == query.npos) break;
        query.remove_prefix(end + 1);
    }
    return score;
}
}

std::vector<PaletteMatch> findCommands(const Catalog& catalog, std::wstring_view query,
                                       const PaletteOptions& options) {
    const auto needle = fold(query);
    struct Hit { int rank; PaletteMatch match; };
    std::vector<Hit> hits;
    for (auto& command : catalog.list()) {
        const auto id = command.id;
        if (id == options.launcher) continue;
        const auto state = catalog.state(id);
        if (!state.enabled) continue;
        const auto it = std::find_if(options.entries.begin(), options.entries.end(),
                                     [id](const PaletteEntry& e) { return e.id == id; });
        const bool present = it != options.entries.end();
        PaletteMatch match{id, std::move(command.caption),
            present && !it->section.empty() ? it->section : catalog.context(id), command.shortcut, state.checked};
        int score = rank(needle, match, present ? std::wstring_view(it->aliases) : std::wstring_view{});
        if (score >= 0) hits.push_back({score, std::move(match)});
    }
    std::stable_sort(hits.begin(), hits.end(), [](const Hit& a, const Hit& b) { return a.rank < b.rank; });
    std::vector<PaletteMatch> results;
    results.reserve(hits.size());
    for (auto& hit : hits) results.push_back(std::move(hit.match));
    return results;
}
} // namespace xn::commands
