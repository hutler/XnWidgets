#pragma once
#include <codecvt>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <locale>
#include <sstream>
#include <unistd.h>

namespace inspector {
inline std::filesystem::path profileDirectory() {
    const char* home=std::getenv("HOME");
#ifdef __APPLE__
    if (home && *home=='/') return std::filesystem::path(home)/"Library/Application Support/XnWidgets/ObjectInspector";
#else
    const char* config=std::getenv("XDG_CONFIG_HOME");
    if (config && *config=='/') return std::filesystem::path(config)/"XnWidgets/ObjectInspector";
    if (home && *home=='/') return std::filesystem::path(home)/".config/XnWidgets/ObjectInspector";
#endif
    return {};
}
inline bool writeProfile(const std::filesystem::path& path,const std::string& bytes) {
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(),ec);
    if (ec) return false;
    auto name=path.string()+".XXXXXX";
    int fd=mkstemp(name.data());
    if (fd<0) return false;
    FILE* out=fdopen(fd,"wb");
    bool ok=false;
    if (out) {
        ok=std::fwrite(bytes.data(),1,bytes.size(),out)==bytes.size();
        if (std::fclose(out)!=0) ok=false;
    } else ::close(fd);
    if (ok && std::rename(name.c_str(),path.c_str())==0) return true;
    std::remove(name.c_str()); return false;
}
inline bool saveObjects(const std::filesystem::path& file,const Objects& objects) {
    std::ostringstream bytes; bytes<<"XnObjects 2\n";
    std::wstring_convert<std::codecvt_utf8<wchar_t>> utf;
    try {
        for (auto& [id,o]:objects) {
            if (o.name.size()>nameLimit || !knownLayer(o.layer)) return false;
            bytes<<id<<' '<<o.visible<<' '<<std::quoted(utf.to_bytes(o.layer))<<' '<<std::quoted(utf.to_bytes(o.name))<<'\n';
        }
    } catch (const std::range_error&) {return false;}
    return bytes && writeProfile(file,bytes.str());
}
inline void loadObjects(const std::filesystem::path& file,Objects& objects) {
    std::error_code ec;
    if (std::filesystem::file_size(file,ec)>4*1024*1024 || ec) return;
    std::ifstream in(file); std::string header;
    if (!std::getline(in,header) || (header!="XnObjects 1" && header!="XnObjects 2")) return;
    Objects next=objects;
    int id,visible; std::string name;
    std::wstring_convert<std::codecvt_utf8<wchar_t>> utf;
    while ((in>>std::ws).peek()!=EOF) {
        std::string layer;
        if (!(in>>id>>visible) || (visible!=0 && visible!=1)) return;
        if (header=="XnObjects 2" && !(in>>std::quoted(layer))) return;
        if (!(in>>std::quoted(name))) return;
        try {
            auto text=utf.from_bytes(name);
            if (text.size()>nameLimit) return;
            if (auto it=next.find(id);it!=next.end()) {
                it->second.name=std::move(text);
                it->second.visible=visible;
                auto value=utf.from_bytes(layer);
                if (knownLayer(value)) it->second.layer=std::move(value);
            }
        } catch (const std::range_error&) {return;}
    }
    objects=std::move(next);
}
inline bool readView(const std::filesystem::path& file,xn::ui::Id& id,xn::ui::TreeViewport& v) {
    std::ifstream in(file); std::string header; int count;
    if (!std::getline(in,header) || header!="XnTree 1" || !(in>>id>>v.firstVisibleId>>v.horizontalOffset>>count) ||
        id<0 || v.firstVisibleId<0 || v.horizontalOffset<0 || count<0 || count>2048) return false;
    v.expandedIds.resize(count);
    for (auto& key:v.expandedIds) if (!(in>>key) || key<=0) return false;
    return (in>>std::ws).eof();
}
inline xn::ui::Id loadSelection(const std::filesystem::path& file,xn::ui::Id fallback) {
    int id; xn::ui::TreeViewport v;
    return readView(file,id,v) ? id : fallback;
}
inline std::optional<xn::ui::TreeViewport> loadViewport(const std::filesystem::path& file) {
    int id; xn::ui::TreeViewport v;
    return readView(file,id,v) ? std::optional<xn::ui::TreeViewport>(std::move(v)) : std::nullopt;
}
inline bool saveTreeView(const std::filesystem::path& file,xn::ui::Id id,const xn::ui::TreeViewport& v) {
    if (v.expandedIds.size()>2048) return false;
    std::ostringstream bytes;
    bytes<<"XnTree 1\n"<<id<<' '<<v.firstVisibleId<<' '<<v.horizontalOffset<<' '<<v.expandedIds.size()<<'\n';
    for (auto key:v.expandedIds) bytes<<key<<' ';
    return bytes && writeProfile(file,bytes.str());
}
}
