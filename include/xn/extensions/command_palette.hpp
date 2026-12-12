#pragma once

#include "xn/extensions/commands.hpp"

namespace xn::commands {

struct PaletteEntry {
    ui::Id id;
    std::wstring section; // Display name. Defaults to the catalog context.
    std::wstring aliases; // Additional search terms, including translations.
};

struct PaletteOptions {
    std::vector<PaletteEntry> entries;
    ui::Id launcher = 0; // Omit the command that opens the palette, if registered.
    ui::Theme theme;
    std::wstring title = L"Command Palette";
    std::wstring command = L"Command", section = L"Section", shortcut = L"Shortcut";
    std::wstring hint = L"Type to search   \u00b7   \u2191 \u2193 Select   \u00b7   Enter Run   \u00b7   Esc Cancel";
    std::wstring empty = L"No matching commands";
    std::wstring run = L"Run", cancel = L"Cancel";
};

struct PaletteMatch {
    ui::Id id;
    std::wstring caption, section;
    ui::Shortcut shortcut;
    bool checked;
};

// Snapshot enabled commands. Case-insensitive English/Russian search, stable ties.
std::vector<PaletteMatch> findCommands(const Catalog& catalog, std::wstring_view query,
                                       const PaletteOptions& options = {});

// UI thread. The owner stays mounted. Invoke only after the modal form closes.
// Returns false on cancellation, dialog failure or a command that became unavailable.
bool showPalette(ui::FormView& owner, const Catalog& catalog, const PaletteOptions& options = {});

} // namespace xn::commands
