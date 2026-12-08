#include "preferences.hpp"
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <codecvt>
#include <locale>
#include <cstdlib>
#include <cstdio>
#include <unistd.h>

namespace demo {
namespace {
std::filesystem::path settingsPath() {
    const char* home=std::getenv("HOME");
#ifdef __APPLE__
    if (home && *home) return std::filesystem::path(home)/"Library/Application Support/XnWidgets/settings";
#else
    const char* config=std::getenv("XDG_CONFIG_HOME");
    if (config && *config=='/') return std::filesystem::path(config)/"XnWidgets/settings";
    if (home && *home) return std::filesystem::path(home)/".config/XnWidgets/settings";
#endif
    return {};
}
}
Settings loadSettings() {
    Settings s;
    const auto path=settingsPath();
    std::error_code ec;
    if (std::filesystem::file_size(path,ec)>4096 || ec) return {};
    std::ifstream input(path);
    std::string title;
    int theme;
    if (!(input>>std::quoted(title)>>s.scale>>s.topmost>>theme>>s.accent) ||
        !validScale(s.scale) || theme<0 || theme>3 || s.accent>0xffffff) return {};
    try {s.title=std::wstring_convert<std::codecvt_utf8<wchar_t>>{}.from_bytes(title);}
    catch (const std::range_error&) {return {};}
    s.choice=static_cast<ThemeChoice>(theme);
    return validTitle(s.title) ? s : Settings{};
}
bool saveSettings(const Settings& s) {
    auto path=settingsPath();
    if (path.empty()) return false;
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(),ec);
    if (ec) return false;
    std::ostringstream data;
    data<<std::quoted(std::wstring_convert<std::codecvt_utf8<wchar_t>>{}.to_bytes(s.title))<<'\n'
        <<std::setprecision(17)<<s.scale<<' '<<s.topmost<<' '<<int(s.choice)<<' '<<s.accent<<'\n';
    const auto bytes=data.str();
    std::string temporary=path.string()+".XXXXXX";
    int fd=mkstemp(temporary.data());
    if (fd<0) return false;
    FILE* file=fdopen(fd,"wb");
    bool ok=false;
    if (file) {
        ok=std::fwrite(bytes.data(),1,bytes.size(),file)==bytes.size();
        if (std::fclose(file)!=0) ok=false;
    } else close(fd);
    if (ok && std::rename(temporary.c_str(),path.c_str())==0) return true;
    std::remove(temporary.c_str());
    return false;
}
}
