#include "xn/extensions/skins.hpp"
#include <windows.h>
#include <wincodec.h>
#include <roapi.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Data.Json.h>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <map>
#include <stdexcept>
#include <string_view>

namespace xn::skins {
namespace fs=std::filesystem;
using namespace winrt::Windows::Data::Json;
namespace {
void require(bool ok,const char* why) { if (!ok) throw std::invalid_argument(why); }
struct Apartment {
    HRESULT hr=RoInitialize(RO_INIT_MULTITHREADED);
    Apartment() { if (FAILED(hr) && hr!=RPC_E_CHANGED_MODE) throw std::runtime_error("cannot initialize Windows Runtime"); }
    ~Apartment() { if (SUCCEEDED(hr)) RoUninitialize(); }
};
fs::path resource(const fs::path& dir,const wchar_t* name,uintmax_t maxBytes) {
    auto path=fs::canonical(dir/name);
    require(path.parent_path()==dir && fs::is_regular_file(path) && fs::file_size(path)<=maxBytes,
            "expected a local file within the pack size limit");
    return path;
}
ui::Color color(const winrt::hstring& value) {
    std::wstring_view s(value);
    require(s.size()==7 && s.front()==L'#' && s.find_first_not_of(L"0123456789abcdefABCDEF",1)==s.npos,
            "text colors must be #RRGGBB");
    return std::stoul(std::wstring(s.substr(1)),nullptr,16);
}
ui::SkinAtlas atlas(const fs::path& dir,const wchar_t* name,const JsonObject& spec,IWICImagingFactory& factory) {
    const auto file=resource(dir,name,1024*1024);
    ui::SkinAtlas a;
    auto b=spec.GetNamedNumber(L"border");
    require(b>=1 && b<=63 && std::floor(b)==b,"invalid nine-slice border");
    a.border=static_cast<int>(b);
    const auto text=spec.GetNamedArray(L"text");
    require(text.Size()==4,"expected four state text colors");
    for (unsigned i=0;i<4;++i) a.text[i]=color(text.GetStringAt(i));
    winrt::com_ptr<IWICBitmapDecoder> decoder;
    winrt::check_hresult(factory.CreateDecoderFromFilename(file.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnDemand,decoder.put()));
    GUID format{};
    winrt::check_hresult(decoder->GetContainerFormat(&format));
    require(format==GUID_ContainerFormatPng,"expected a PNG");
    winrt::com_ptr<IWICBitmapFrameDecode> frame;
    winrt::check_hresult(decoder->GetFrame(0,frame.put()));
    UINT w=0,h=0;
    winrt::check_hresult(frame->GetSize(&w,&h));
    require(w>=8 && w<=128 && h==4*w && 2*a.border<int(w),"expected four square tiles and a nonempty center");
    winrt::com_ptr<IWICFormatConverter> converter;
    winrt::check_hresult(factory.CreateFormatConverter(converter.put()));
    winrt::check_hresult(converter->Initialize(frame.get(),GUID_WICPixelFormat32bppBGRA,WICBitmapDitherTypeNone,
                                               nullptr,0,WICBitmapPaletteTypeCustom));
    a.tile=int(w);
    a.pixels.resize(w*h);
    winrt::check_hresult(converter->CopyPixels(nullptr,4*w,4*w*h,reinterpret_cast<BYTE*>(a.pixels.data())));
    for (auto& pixel : a.pixels) {
        require((pixel>>24)==255,"skin tiles must be opaque");
        pixel &= 0xffffff;
    }
    return a;
}
}
Pack load(const fs::path& directory) {
    Apartment apartment;
    try {
        const auto dir=fs::canonical(directory);
        const auto path=resource(dir,L"skin.json",16384);
        std::ifstream input(path,std::ios::binary);
        require(input.good(),"cannot read skin.json");
        std::string bytes{std::istreambuf_iterator<char>(input),{}};
        // The host may not own an apartment between load calls. Keep the factory local.
        auto json=winrt::get_activation_factory<IJsonObjectStatics>(L"Windows.Data.Json.JsonObject");
        auto doc=json.Parse(winrt::to_hstring(bytes));
        auto version=doc.GetNamedNumber(L"format");
        require(version==1 || version==2,"unsupported skin format");
        Pack pack;
        pack.id=doc.GetNamedString(L"id");
        pack.name=doc.GetNamedString(L"name");
        require(!pack.id.empty() && pack.id.size()<=64 &&
                pack.id.find_first_not_of(L"abcdefghijklmnopqrstuvwxyz0123456789-_")==std::wstring::npos,"invalid skin ID");
        require(!pack.name.empty() && pack.name.size()<=80 &&
                std::none_of(pack.name.begin(),pack.name.end(),[](wchar_t c){return c<32;}),"invalid display name");
        auto factory=winrt::create_instance<IWICImagingFactory>(CLSID_WICImagingFactory);
        auto art=std::make_shared<ui::SkinArtwork>();
        art->buttons=atlas(dir,L"buttons.png",doc,*factory.get());
        if (version==2) {
            if (doc.HasKey(L"tabs")) art->tabs=atlas(dir,L"tabs.png",doc.GetNamedObject(L"tabs"),*factory.get());
            if (doc.HasKey(L"headers")) art->headers=atlas(dir,L"headers.png",doc.GetNamedObject(L"headers"),*factory.get());
            if (doc.HasKey(L"fields")) art->fields=atlas(dir,L"fields.png",doc.GetNamedObject(L"fields"),*factory.get());
        }
        pack.artwork=std::move(art);
        return pack;
    } catch (const winrt::hresult_error& e) { throw std::runtime_error(winrt::to_string(e.message())); }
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
                require(fs::canonical(dir).parent_path()==fs::canonical(root),"pack is outside the configured root");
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
