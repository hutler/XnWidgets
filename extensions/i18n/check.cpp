#include "xn/extensions/i18n_json.hpp"
#include <iostream>

int main(int argc,char** argv) {
    if (argc<3) { std::cerr<<"usage: xn_i18n_check base.json translation.json ...\n"; return 2; }
    xn::i18n::Catalog catalog("base");
    for (int i=1;i<argc;++i) {
        std::string error;
        auto tag=i==1 ? std::string("base") : "pack-"+std::to_string(i);
        if (!xn::i18n::loadJson(catalog,tag,std::filesystem::u8path(argv[i]),error) || !catalog.complete(tag,error)) {
            std::cerr<<argv[i]<<": "<<error<<'\n'; return 1;
        }
    }
    return 0;
}
