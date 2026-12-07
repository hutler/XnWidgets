#include "pack_io.hpp"
#include <algorithm>
#include <map>

namespace xn::skins {
namespace fs = std::filesystem;
namespace detail {
fs::path resource(const fs::path& dir,const fs::path& name,uintmax_t maxBytes) {
    auto path=fs::canonical(dir/name);
    require(path.parent_path()==dir && fs::is_regular_file(path) && fs::file_size(path)<=maxBytes,
            "expected a local file within the pack size limit");
    return path;
}
}

std::vector<Pack> discover(const std::vector<fs::path>& roots, Diagnostic report) {
    std::map<std::wstring,Pack> catalog;
    for (const auto& root : roots) {
        std::vector<fs::path> dirs;
        std::error_code ec;
        for (fs::directory_iterator it(root,fs::directory_options::skip_permission_denied,ec),end; !ec && it!=end; it.increment(ec)) {
            std::error_code typeError;
            if (it->is_directory(typeError)) dirs.push_back(it->path());
        }
        std::sort(dirs.begin(),dirs.end());
        for (const auto& dir : dirs) {
            try {
                detail::require(fs::canonical(dir).parent_path()==fs::canonical(root),"pack is outside the configured root");
                auto pack=load(dir);
                auto id=pack.id;
                catalog.insert_or_assign(id,std::move(pack));
            } catch (const std::exception& e) { if (report) report(dir,e.what()); }
        }
    }
    std::vector<Pack> result;
    for (auto& entry : catalog) result.push_back(std::move(entry.second));
    return result;
}
}
