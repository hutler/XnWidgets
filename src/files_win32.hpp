#pragma once
#include "file_drag.hpp"
#include <windows.h>
#include <ole2.h>
#include <shellapi.h>

namespace xn::detail {
class OleFiles final : public IDropTarget {
    ULONG refs_=1;
    FileHitTest hit_;
    FileDrag drag_;
    bool files_=false,copy_=false;
    FORMATETC type_{CF_HDROP,nullptr,DVASPECT_CONTENT,-1,TYMED_HGLOBAL};
    static std::vector<std::wstring> names(IDataObject* object,FORMATETC& type) {
        STGMEDIUM data{};
        std::vector<std::wstring> out;
        if (FAILED(object->GetData(&type,&data))) return out;
        auto handle=static_cast<HDROP>(data.hGlobal);
        auto count=DragQueryFileW(handle,0xffffffff,nullptr,0);
        for (UINT i=0;i<count;++i) {
            std::wstring name(DragQueryFileW(handle,i,nullptr,0)+1,L'\0');
            name.resize(DragQueryFileW(handle,i,name.data(),UINT(name.size())));
            if (!name.empty()) out.push_back(std::move(name));
        }
        ReleaseStgMedium(&data);
        return out;
    }
public:
    explicit OleFiles(FileHitTest hit):hit_(std::move(hit)){}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid,void** out) override {
        if (!out) return E_POINTER;
        *out=nullptr;
        if (iid!=IID_IUnknown && iid!=IID_IDropTarget) return E_NOINTERFACE;
        *out=static_cast<IDropTarget*>(this);AddRef();return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override {return ++refs_;}
    ULONG STDMETHODCALLTYPE Release() override {
        auto n=--refs_;if (!n) delete this;return n;
    }
    HRESULT STDMETHODCALLTYPE DragEnter(IDataObject* obj,DWORD state,POINTL p,DWORD* effect) override {
        drag_.leave();files_=obj->QueryGetData(&type_)==S_OK;
        copy_=(*effect&DROPEFFECT_COPY)!=0;
        return DragOver(state,p,effect);
    }
    HRESULT STDMETHODCALLTYPE DragOver(DWORD,POINTL p,DWORD* effect) override {
        *effect=files_ && copy_ && drag_.move(hit_(p.x,p.y),{"CF_HDROP"}) ? DROPEFFECT_COPY : DROPEFFECT_NONE;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE DragLeave() override {drag_.leave();return S_OK;}
    HRESULT STDMETHODCALLTYPE Drop(IDataObject* obj,DWORD state,POINTL p,DWORD* effect) override {
        DragOver(state,p,effect);
        *effect=drag_.drop([&]{return names(obj,type_);}) ? DROPEFFECT_COPY : DROPEFFECT_NONE;
        return S_OK;
    }
};
struct DropRegistration {
    HWND window=nullptr;
    void attach(HWND hwnd,FileHitTest hit) {
        if (window || FAILED(OleInitialize(nullptr))) return;
        auto* target=new OleFiles(std::move(hit));
        if (SUCCEEDED(RegisterDragDrop(hwnd,target))) window=hwnd;
        else OleUninitialize();
        target->Release();
    }
    void detach() {
        if (auto h=std::exchange(window,nullptr)) {RevokeDragDrop(h);OleUninitialize();}
    }
    ~DropRegistration(){detach();}
};
}

namespace xn::dock::detail {
// Resolve a screen-space OLE position against the host's current layout.
xn::detail::FileHit workspaceFileHit(HWND window,POINT screen);
}
