#pragma once
#include <codecvt>
#include <locale>
#include <string>
#include <vector>

namespace xn::detail {
// RFC 8089 local absolute file URIs. Ignore comments, remote hosts and malformed escapes.
inline std::vector<std::wstring> uriList(const std::string& data) {
    std::vector<std::wstring> result;
    auto digit=[](char c){return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:-1;};
    using Codec=std::conditional_t<sizeof(wchar_t)==2,std::codecvt_utf8_utf16<wchar_t>,std::codecvt_utf8<wchar_t>>;
    for (size_t i=0;i<data.size();) {
        auto end=data.find_first_of("\r\n",i);
        auto line=data.substr(i,end-i);
        i=end==std::string::npos ? data.size() : end+1;
        if (line.rfind("file://localhost/",0)==0) line.erase(0,16);
        else if (line.rfind("file:///",0)==0) line.erase(0,7);
        else if (line.rfind("file:/",0)==0 && line.rfind("file://",0)!=0) line.erase(0,5);
        else continue;
        std::string decoded;
        for (size_t j=0;j<line.size();++j) {
            if (line[j]=='%') {
                if (j+2>=line.size() || digit(line[j+1])<0 || digit(line[j+2])<0) {decoded.clear();break;}
                decoded.push_back(char(digit(line[j+1])*16+digit(line[j+2])));j+=2;
            } else decoded.push_back(line[j]);
        }
        if (decoded.empty() || decoded.front()!='/' || decoded.find('\0')!=std::string::npos) continue;
        try {result.push_back(std::wstring_convert<Codec>{}.from_bytes(decoded));}
        catch (const std::range_error&) {}
    }
    return result;
}
}
