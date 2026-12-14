#include "xn/ui.hpp"
#include "xn/surface.hpp"
#include "file_drag.hpp"
#include "uri_list.hpp"
#include <iostream>
#include <cstring>
#ifdef _WIN32
#include "files_win32.hpp"
#include <shlobj.h>
#endif

#define CHECK(x) do { if (!(x)) {std::cerr<<"check failed at "<<__LINE__<<": "<<#x<<"\n";return 1;} } while(false)

int main() {
    using namespace xn;
    std::vector<std::wstring> paths{L"/tmp/a b.txt",L"/tmp/\u044f.png"};
    CHECK(detail::uriList("#comment\r\nfile:///tmp/a%20b.txt\r\nfile://localhost/tmp/%D1%8F.png\n"
        "file://remote/tmp/name\nfile:///bad%00path\nfile:///bad%zz\nhttps://host/name")==paths);
    std::vector<FilePhase> phases;
    std::vector<std::wstring> names;
    int reads=0;
    bool accept=false;
    ui::Form form;
    dock::Surface canvas;
    form.onFiles=canvas.onFiles=[&](const FileEvent& e) {
        phases.push_back(e.phase);
        if (e.phase==FilePhase::drop) names=e.paths;
        else if (!e.paths.empty()) throw std::logic_error("premature payload");
        return accept && !e.formats.empty() && e.x>0;
    };
    detail::FileDrag d;
    auto read=[&]{++reads;return paths;};
    CHECK(!d.move({&form.onFiles,4,8},{"local"}));
    CHECK(!d.drop(read) && reads==0);
    phases.clear();
    accept=true;
    CHECK(d.move({&form.onFiles,4,8},{"local"}));
    CHECK(d.move({&form.onFiles,6,9},{"local"}));
    CHECK(d.move({&canvas.onFiles,1,1},{"local"}));
    CHECK(d.drop(read) && !d.drop(read) && reads==1 && paths==names);
    CHECK(phases==std::vector<FilePhase>({FilePhase::enter,FilePhase::move,FilePhase::leave,
        FilePhase::enter,FilePhase::drop}));
    CHECK(d.move({&canvas.onFiles,1,1},{"local"}));
    d.leave();d.leave();
    CHECK(!d.drop(read) && reads==1 && phases.back()==FilePhase::leave);
    CHECK(d.move({&canvas.onFiles,1,1},{"local"}));
    CHECK(!d.move({&canvas.onFiles,0,1},{"local"}) && !d.drop(read) && reads==1);
#ifdef _WIN32
    CHECK(SUCCEEDED(OleInitialize(nullptr)));
    IDataObject* data=nullptr;
    CHECK(SUCCEEDED(SHCreateDataObject(nullptr,0,nullptr,nullptr,IID_PPV_ARGS(&data))));
    FORMATETC type{CF_HDROP,nullptr,DVASPECT_CONTENT,-1,TYMED_HGLOBAL};
    STGMEDIUM medium{};medium.tymed=TYMED_HGLOBAL;
    const wchar_t payload[]=L"C:\\Test\\\u044f.jpg\0D:\\test two.bin\0";
    medium.hGlobal=GlobalAlloc(GMEM_MOVEABLE|GMEM_ZEROINIT,sizeof(DROPFILES)+sizeof(payload));
    auto header=static_cast<DROPFILES*>(GlobalLock(medium.hGlobal));
    CHECK(header);
    header->pFiles=sizeof(DROPFILES);header->fWide=TRUE;
    std::memcpy(header+1,payload,sizeof(payload));
    GlobalUnlock(medium.hGlobal);
    CHECK(SUCCEEDED(data->SetData(&type,&medium,TRUE)));
    auto* target=new detail::OleFiles([&](int x,int y){return detail::FileHit{&canvas.onFiles,x,y};});
    DWORD effect=DROPEFFECT_COPY;
    CHECK(target->DragEnter(data,0,{1,2},&effect)==S_OK && effect==DROPEFFECT_COPY);
    CHECK(target->Drop(data,0,{1,2},&effect)==S_OK && effect==DROPEFFECT_COPY);
    CHECK(names.size()==2 && names[0]==payload && names[1]==L"D:\\test two.bin");
    target->Release();data->Release();OleUninitialize();
#endif
}
