#include "xn/extensions/file_dialogs.hpp"
#include <algorithm>
#include <cwctype>
#include <utility>
#include <stdexcept>
#ifndef _WIN32
#include <codecvt>
#include <locale>
#endif

namespace xn::file_dialogs {
namespace fs=std::filesystem;
namespace {
std::wstring display(const fs::path& path) {
#ifdef _WIN32
    return path.native();
#else
    return std::wstring_convert<std::codecvt_utf8<wchar_t>>{}.from_bytes(path.native());
#endif
}
fs::path native(const std::wstring& text) {
    if (text.find(L'\0')!=std::wstring::npos) throw std::range_error("Invalid path");
#ifdef _WIN32
    return fs::path(text);
#else
    return fs::path(std::wstring_convert<std::codecvt_utf8<wchar_t>>{}.to_bytes(text));
#endif
}
std::wstring lower(std::wstring text) {
    for (auto& ch:text) ch=wchar_t(std::towlower(ch));
    return text;
}
struct Entry { std::wstring name; bool folder; };
using Listing=std::vector<Entry>;
ui::TableRows snapshot(const std::shared_ptr<const Listing>& items,const Labels& l) {
    ui::TableRows rows;
    for (size_t i=0;i<items->size();++i) rows.ids.push_back(int(i+1));
    rows.cell=[items,l](ui::Id id,int col) {
        const auto& item=items->at(size_t(id-1));
        return col==0 ? item.name : item.folder ? l.folder : l.file;
    };
    return rows;
}
}

bool DirectoryHistory::remember(const fs::path& folder) {
    std::error_code ec;
    auto path=fs::canonical(folder,ec);
    if (ec || !fs::is_directory(path,ec)) return false;
    try {
        if (native(display(path))!=path) return false;
    } catch (const std::range_error&) { return false; }
    entries_.erase(std::remove_if(entries_.begin(),entries_.end(),[&](const auto& old) {
#ifdef _WIN32
        return lower(old.native())==lower(path.native());
#else
        return old==path;
#endif
    }),entries_.end());
    entries_.insert(entries_.begin(),std::move(path));
    if (entries_.size()>limit) entries_.resize(limit);
    return true;
}

static ui::Widget arrow(const Options& o) {
    auto icon=std::make_shared<ui::Icon>();
    icon->width=icon->height=16;
    icon->pixels.resize(256);
    // A contrasting outline keeps the chevron legible in either palette.
    for (int i=0;i<5;++i) for (int x:{3+i,11-i}) {
        for (int y=5+i;y<=7+i;++y) icon->pixels[y*16+x]=0xff607284;
        icon->pixels[(5+i)*16+x]=0xffd7e2ee;
        icon->pixels[(6+i)*16+x]=0xff94a6bb;
    }
    auto button=ui::iconButton(Dialog::recent,o.labels.recent,std::move(icon));
    button.iconOnly=true;
    button.tooltip=o.labels.recent;
    button.enabled=!o.history->entries().empty();
    return button;
}

struct Dialog::State {
    Mode mode;
    Options options;
    fs::path current, pending;
    std::shared_ptr<const Listing> items=std::make_shared<Listing>();
    std::optional<Selection> chosen;
    size_t index=0;
    bool matches(const fs::path& p) const {
        auto& types=options.filters[index].extensions;
        if (types.empty()) return true;
        auto ext=lower(display(p.extension()));
        return std::find(types.begin(),types.end(),ext)!=types.end();
    }
    bool read(const fs::path& folder) {
        std::error_code ec;
        auto absolute=fs::canonical(folder,ec);
        if (ec) return false;
        display(absolute);
        auto list=std::make_shared<Listing>();
        for (fs::directory_iterator it(absolute,ec),end;!ec && it!=end;it.increment(ec)) {
            std::error_code error;
            auto status=it->status(error);
            bool dir=fs::is_directory(status);
            if (error || (!dir && (mode==Mode::folder || !fs::is_regular_file(status)))) continue;
            try {
                auto name=it->path().filename();
                if (dir || matches(name)) list->push_back({display(name),dir});
            } catch (const std::range_error&) {} // Skip names the text control cannot represent.
        }
        if (ec) return false;
        std::sort(list->begin(),list->end(),[](const auto& a,const auto& b) {
            return a.folder!=b.folder ? a.folder : a.name<b.name;
        });
        current=absolute;
        items=std::move(list);
        return true;
    }
    std::wstring caption() const {
        auto& l=options.labels;
        return mode==Mode::open ? l.open : mode==Mode::save ? l.save : l.select;
    }
    void reset(ui::FormView& v) {
        pending.clear();
        v.setText(status,L"");
        if (mode==Mode::save) v.setEnabled(replace,false);
    }
    const Entry* selected(ui::FormView& v) const {
        int id=v.selectedTableRowId(entries);
        return id>0 && size_t(id)<=items->size() ? &items->at(size_t(id-1)) : nullptr;
    }
    void navigate(ui::FormView& v,const fs::path& dir) {
        reset(v);
        if (!read(dir)) { v.setText(status,options.labels.unavailable); return; }
        if (!v.setTableRows(entries,snapshot(items,options.labels))) { v.close();return; }
        v.setSelectedTableRowId(entries,0);
        v.setTextSilently(directory,display(current));
        if (mode==Mode::open) v.setTextSilently(filename,L"");
        options.history->remember(current);
        v.setEnabled(recent,!options.history->entries().empty());
    }
    void showRecent(ui::FormView& owner) {
        const auto paths=options.history->entries();
        if (paths.empty()) return;
        enum { list=1, clear, dismiss, picked=10 };
        std::vector<std::wstring> values;
        for (auto& dir:paths) values.push_back(display(dir));
        auto rows=ui::listBox(list,std::move(values));
        rows.grow=true;
        ui::Form popup;
        popup.title=options.labels.recent;
        popup.popupAt=owner.menuAnchor(directory);
        popup.theme=options.theme;
        popup.width=420;
        popup.height=54+int((std::max)(size_t(4),paths.size()))*24;
        popup.padding=5;
        popup.content=ui::column({std::move(rows),
            ui::row({ui::button(clear,options.labels.clear),ui::space(),
                     ui::button(dismiss,options.labels.cancel,ui::ButtonRole::cancel)})},4);
        popup.onAction=popup.onChange=[](ui::FormView& v,int id) {
            if (id==list) {
                int row=v.selectedIndex(list);
                if (row>=0) v.closeWithResult(picked+row);
            } else if (id==clear || id==dismiss) v.closeWithResult(id);
        };
        int action=owner.showDialog(std::move(popup));
        if (action==clear) {
            options.history->clear();
            owner.setEnabled(recent,false);
        } else if (action>=picked && action<picked+int(paths.size())) {
            navigate(owner,paths[size_t(action-picked)]);
        }
        owner.focus(directory);
    }
    void change(ui::FormView& v,int id) {
        reset(v);
        if (id==filter) {
            int value=v.selectedIndex(filter);
            if (value>=0 && size_t(value)<options.filters.size()) {
                index=size_t(value);
                navigate(v,current);
            }
        } else if (id==entries && mode!=Mode::folder) {
            if (auto item=selected(v)) {
                if (!item->folder) v.setTextSilently(filename,item->name);
                else if (mode==Mode::open) v.setTextSilently(filename,L"");
            }
        } else if (id==filename || id==directory) v.setSelectedTableRowId(entries,0);
    }
    void finish(ui::FormView& v,const fs::path& path,bool overwrite=false) {
        options.history->remember(mode==Mode::folder ? path : path.parent_path());
        chosen=Selection{path,overwrite};
        v.closeWithResult(accept);
    }
    void action(ui::FormView& v,int id) {
        auto& l=options.labels;
        if (id==cancel) {chosen.reset(); v.closeWithResult(0);return;}
        if (id==recent) {showRecent(v);return;}
        if (id==up) {navigate(v,current.parent_path());return;}
        auto typed=native(v.text(directory));
        if (typed.empty()) {v.setText(status,l.unavailable); return;}
        if (id==go || typed!=current) {navigate(v,current/typed);return;}
        if (current.empty()) {v.setText(status,l.unavailable);return;}
        auto item=selected(v);
        if (id==entries && !item) return;
        if (item && item->folder && (id==entries || mode!=Mode::folder)) {
            navigate(v,current/native(item->name));
            return;
        }
        std::error_code ec;
        if (mode==Mode::folder) {
            auto dir=item ? current/native(item->name) : current;
            if (fs::is_directory(dir,ec)) finish(v,dir);
            else v.setText(status,l.unavailable);
            return;
        }
        auto name=id==entries ? item->name : v.text(filename);
        if (name.empty()) {v.setText(status,l.invalid);return;}
        auto p=current/native(name);
        if (!p.is_absolute()) {v.setText(status,l.invalid);return;}
        if (fs::is_directory(p,ec)) {v.setTextSilently(filename,L""); navigate(v,p);return;}
        auto& types=options.filters[index].extensions;
        if (mode==Mode::save && !p.has_extension() && !types.empty()) p+=native(types.front());
        if (!matches(p)) {v.setText(status,l.mismatch);return;}
        if (mode==Mode::open) {
            if (fs::is_regular_file(p,ec)) finish(v,p);
            else v.setText(status,l.invalid);
            return;
        }
        if (p.filename().empty() || p.filename()==".." || p.filename()=="." ||
            !fs::is_directory(p.parent_path(),ec)) {v.setText(status,l.invalid);return;}
        auto target=fs::symlink_status(p,ec);
        if (target.type()==fs::file_type::not_found) {finish(v,p);return;}
        if (ec || !fs::is_regular_file(target)) {v.setText(status,l.invalid);return;}
        if (id==replace && pending==p) {finish(v,p,true);return;}
        pending=p;
        v.setTextSilently(filename,display(p.parent_path()==current ? p.filename() : p));
        v.setText(status,l.exists);
        v.setEnabled(replace,true);
    }
};

Dialog::Dialog(Mode mode,Options options):state_(std::make_shared<State>()) {
    auto& s=*state_;
    s.mode=mode;
    s.options=std::move(options);
    if (!s.options.history) s.options.history=std::make_shared<DirectoryHistory>();
    if (mode==Mode::folder || s.options.filters.empty()) s.options.filters={{s.options.labels.all,{}}};
    for (auto& f:s.options.filters) for (auto& ext:f.extensions) {
        if (ext.empty() || ext==L"." || ext.find_first_of(L"/\\:*?")!=std::wstring::npos ||
            ext.find(L'\0')!=std::wstring::npos || ext.find(L'.',1)!=std::wstring::npos)
            throw std::invalid_argument("Expected a file extension");
        ext=lower(ext.front()==L'.' ? ext : L"."+ext);
    }
}
std::optional<Selection> Dialog::result() const { return state_->chosen; }
ui::Form Dialog::form() {
    auto s=state_;
    auto& o=s->options;
    auto& l=o.labels;
    s->chosen.reset();
    s->pending.clear();
    s->index=0;
    s->current.clear();
    s->items=std::make_shared<Listing>();
    bool loaded=false;
    try {
        if (o.directory.empty()) {
            for (auto& path:o.history->entries()) if ((loaded=s->read(path))) break;
            if (!loaded) loaded=s->read(".");
        } else loaded=s->read(o.directory);
        if (loaded) o.history->remember(s->current);
    } catch (const std::range_error&) {}
    ui::Form form;
    form.title=o.title.empty() ? s->caption() : o.title;
    form.theme=o.theme;
    form.width=640;
    form.height=460;
    form.padding=14;
    auto path=ui::textField(directory,loaded ? display(s->current) : L"",32767);
    path.grow=true;
    auto location=ui::row({std::move(path),arrow(o)},1);
    location.grow=true;
    auto list=ui::tableView(entries,ui::TableModel::keyed({{l.name,425},{l.type,145}},snapshot(s->items,l)));
    list.grow=true;
    auto content=std::vector<ui::Widget>{
        ui::row({ui::button(up,l.up),std::move(location),ui::button(go,l.go)}),std::move(list)};
    if (s->mode!=Mode::folder) {
        std::vector<std::wstring> types;
        for (auto& f:o.filters) types.push_back(f.name);
        auto name=ui::textField(filename,o.suggestedName,32767);
        name.grow=true;
        content.push_back(ui::row({ui::label(l.name),std::move(name),ui::comboBox(filter,std::move(types))}));
    }
    content.push_back(ui::label(loaded ? L"" : l.unavailable,status));
    std::vector<ui::Widget> buttons{ui::space()};
    if (s->mode==Mode::save) {
        buttons.push_back(ui::button(replace,l.replace));
        buttons.back().enabled=false;
    }
    buttons.push_back(ui::button(cancel,l.cancel,ui::ButtonRole::cancel));
    buttons.push_back(ui::button(accept,s->caption(),ui::ButtonRole::accept));
    content.push_back(ui::row(std::move(buttons)));
    form.content=ui::column(std::move(content));
    form.onChange=[s](ui::FormView& v,int id) {
        try { s->change(v,id); }
        catch (const std::range_error&) {v.setText(status,s->options.labels.invalid);}
    };
    form.onAction=[s](ui::FormView& v,int id) {
        try { s->action(v,id); }
        catch (const std::range_error&) {v.setText(status,s->options.labels.invalid);}
    };
    return form;
}

static std::optional<Selection> show(ui::FormView& owner,Mode mode,Options options) {
    Dialog dialog(mode,std::move(options));
    if (owner.showDialog(dialog.form())!=Dialog::accept) return {};
    return dialog.result();
}
std::optional<fs::path> openFile(ui::FormView& owner,Options options) {
    auto result=show(owner,Mode::open,std::move(options));
    if (result) return result->path;
    return {};
}
std::optional<Selection> saveFile(ui::FormView& owner,Options options) {
    return show(owner,Mode::save,std::move(options));
}
std::optional<fs::path> chooseFolder(ui::FormView& owner,Options options) {
    auto result=show(owner,Mode::folder,std::move(options));
    if (result) return result->path;
    return {};
}
}
