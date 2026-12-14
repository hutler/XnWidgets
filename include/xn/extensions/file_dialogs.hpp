#pragma once
#include "xn/ui.hpp"
#include <filesystem>

namespace xn::file_dialogs {
enum class Mode { open, save, folder };
struct Filter {
    std::wstring name;
    std::vector<std::wstring> extensions; // {"svg","svgz"}. Empty accepts all files.
};
struct Labels {
    std::wstring open=L"Open", save=L"Save as", select=L"Select folder", cancel=L"Cancel";
    std::wstring up=L"Up", go=L"Go", name=L"Name", type=L"Type", folder=L"Folder", file=L"File";
    std::wstring all=L"All files", replace=L"Replace", exists=L"File already exists. Replace it?";
    std::wstring unavailable=L"Cannot read folder", invalid=L"Invalid file or folder";
    std::wstring mismatch=L"File extension does not match the filter";
    std::wstring recent=L"Recent folders", clear=L"Clear history";
};
// Share one instance across open, save and folder pickers on the UI thread.
// Entries are canonical folders, most recent first. Storage belongs to the host.
class DirectoryHistory {
public:
    static constexpr size_t limit=8;
    bool remember(const std::filesystem::path&);
    const std::vector<std::filesystem::path>& entries() const { return entries_; }
    void clear() { entries_.clear(); }
private:
    std::vector<std::filesystem::path> entries_;
};
struct Options {
    std::filesystem::path directory;
    std::wstring suggestedName, title;
    std::vector<Filter> filters;
    Labels labels;
    ui::Theme theme;
    std::shared_ptr<DirectoryHistory> history;
};
struct Selection {
    std::filesystem::path path;
    bool replaceExisting=false; // True only after explicit confirmation for this path.
};

// Mount a fresh picker as a form, or use one of the modal helpers below.
// The extension returns a path. It never writes or deletes anything.
class Dialog {
public:
    enum Id { directory=1, up, go, entries, filter, filename, status, replace, cancel, accept, recent };
    explicit Dialog(Mode,Options options={});
    ui::Form form();
    std::optional<Selection> result() const;
private:
    struct State;
    std::shared_ptr<State> state_;
};
std::optional<std::filesystem::path> openFile(ui::FormView&,Options options={});
std::optional<Selection> saveFile(ui::FormView&,Options options={});
std::optional<std::filesystem::path> chooseFolder(ui::FormView&,Options options={});
}
