#pragma once

#include "xn/dock.hpp"
#include <map>

namespace xn::document_tabs {

using Id = dock::PanelId;
enum class Choice { cancel, save, discard };
struct Actions {
    // Consulted only for a modified document. Missing decisions veto the close.
    std::function<Choice(Id)> ask;
    // Return true only after a successful write or restoration of the saved version.
    std::function<bool(Id)> save;
    std::function<bool(Id)> discard;
};

// Keep this controller and the application data alive through Workspace::run.
// The workspace owns page order, visibility, active IDs and the mounted editors.
class Tabs {
public:
    explicit Tabs(Actions actions);
    Tabs(const Tabs&)=delete;
    Tabs& operator=(const Tabs&)=delete;

    // Before run(), register one panel per document. IDs must be positive and unique.
    bool add(dock::Workspace& workspace,dock::Panel panel);
    // Headless registration, without a workspace.
    bool add(Id id,std::wstring title);

    bool modified(Id id) const;
    std::wstring caption(Id id) const;
    bool setModified(Id id,bool value=true);
    bool save(Id id);
    // The mounted tab calls this automatically before hiding. Do not call it
    // again before setPanelVisible(false). A rejected save also vetoes the close.
    bool confirmClose(Id id);
    // For workspace exit. Discards need no editor reset and are deferred to
    // teardown, so a later cancellation keeps every unsaved draft intact.
    bool confirmExit();

private:
    struct Document {
        std::wstring title;
        bool dirty=false;
        std::function<bool(std::wstring)> rename;
    };
    bool resolve(Id id,bool exiting);
    std::map<Id,Document> documents_;
    Actions actions_;
    bool deciding_=false;
};

} // namespace xn::document_tabs
