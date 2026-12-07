#include "xn/extensions/skins.hpp"
#include <iostream>

#ifdef _WIN32
int wmain(int argc,wchar_t** argv) {
#else
int main(int argc,char** argv) {
#endif
    if (argc!=2) { std::cerr << "Usage: xn_skin_check <pack-directory>\n"; return 2; }
    try {
        auto pack=xn::skins::load(argv[1]);
        std::wcout << pack.id << L" (" << pack.name << L") OK\n";
        return 0;
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
