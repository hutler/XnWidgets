#pragma once
#include <string>
#include <string_view>

namespace xn::controls {
inline std::wstring fold(std::wstring_view input) {
    std::wstring result(input);
    for (auto& ch:result) {
        if ((ch>=L'A' && ch<=L'Z') || (ch>=0x410 && ch<=0x42f)) ch+=32;
        else if (ch==0x401) ch=0x451;
    }
    return result;
}
}
