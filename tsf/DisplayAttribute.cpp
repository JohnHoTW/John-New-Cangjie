// Copyright (c) 2026 醬倉頡 作者 (Jiang Cangjie authors)
// Free software, released under the MIT License (see LICENSE).
// 免費軟體:任何人、組織、公司皆可免費使用、修改與散布。
#include "DisplayAttribute.h"
#include <new>

namespace {

TF_DA_COLOR NoColor() { TF_DA_COLOR c; c.type = TF_CT_NONE; c.cr = 0; return c; }
TF_DA_COLOR Rgb(COLORREF cr) { TF_DA_COLOR c; c.type = TF_CT_COLORREF; c.cr = cr; return c; }

struct AttrDef { const GUID* guid; const wchar_t* desc; TF_DISPLAYATTRIBUTE da; };

const AttrDef* GetDefs(int* count) {
    static AttrDef defs[2];
    static bool init = false;
    if (!init) {
        // 一般輸入中: 細實線底線,字色/底色沿用應用程式
        defs[0].guid = &c_guidDisplayAttrInput;
        defs[0].desc = L"醬倉頡 輸入中";
        defs[0].da = {NoColor(), NoColor(), TF_LS_SOLID, FALSE, NoColor(), TF_ATTR_INPUT};
        // 作用中字槽(候選窗正在顯示它的候選字): 粗底線 + 淡藍底色
        defs[1].guid = &c_guidDisplayAttrActive;
        defs[1].desc = L"醬倉頡 作用中字";
        defs[1].da = {NoColor(), Rgb(RGB(200, 220, 255)), TF_LS_SOLID, TRUE, NoColor(), TF_ATTR_TARGET_CONVERTED};
        init = true;
    }
    *count = 2;
    return defs;
}

class DisplayAttributeInfo : public ITfDisplayAttributeInfo {
public:
    explicit DisplayAttributeInfo(const AttrDef* def) : refs_(1), def_(def), da_(def->da) { DllAddRef(); }
    ~DisplayAttributeInfo() { DllRelease(); }

    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_INVALIDARG;
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_ITfDisplayAttributeInfo)) {
            *ppv = static_cast<ITfDisplayAttributeInfo*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&refs_); }
    STDMETHODIMP_(ULONG) Release() override {
        LONG r = InterlockedDecrement(&refs_);
        if (r == 0) delete this;
        return r;
    }
    STDMETHODIMP GetGUID(GUID* pguid) override {
        if (!pguid) return E_INVALIDARG;
        *pguid = *def_->guid;
        return S_OK;
    }
    STDMETHODIMP GetDescription(BSTR* pbstr) override {
        if (!pbstr) return E_INVALIDARG;
        *pbstr = SysAllocString(def_->desc);
        return *pbstr ? S_OK : E_OUTOFMEMORY;
    }
    STDMETHODIMP GetAttributeInfo(TF_DISPLAYATTRIBUTE* pda) override {
        if (!pda) return E_INVALIDARG;
        *pda = da_;
        return S_OK;
    }
    STDMETHODIMP SetAttributeInfo(const TF_DISPLAYATTRIBUTE* pda) override {
        if (!pda) return E_INVALIDARG;
        da_ = *pda;
        return S_OK;
    }
    STDMETHODIMP Reset() override { da_ = def_->da; return S_OK; }

private:
    LONG refs_;
    const AttrDef* def_;
    TF_DISPLAYATTRIBUTE da_;
};

class EnumDisplayAttributeInfo : public IEnumTfDisplayAttributeInfo {
public:
    EnumDisplayAttributeInfo() : refs_(1), index_(0) { DllAddRef(); }
    ~EnumDisplayAttributeInfo() { DllRelease(); }

    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_INVALIDARG;
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_IEnumTfDisplayAttributeInfo)) {
            *ppv = static_cast<IEnumTfDisplayAttributeInfo*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&refs_); }
    STDMETHODIMP_(ULONG) Release() override {
        LONG r = InterlockedDecrement(&refs_);
        if (r == 0) delete this;
        return r;
    }
    STDMETHODIMP Clone(IEnumTfDisplayAttributeInfo** ppEnum) override {
        if (!ppEnum) return E_INVALIDARG;
        auto* e = new (std::nothrow) EnumDisplayAttributeInfo();
        if (!e) return E_OUTOFMEMORY;
        e->index_ = index_;
        *ppEnum = e;
        return S_OK;
    }
    STDMETHODIMP Next(ULONG ulCount, ITfDisplayAttributeInfo** rgInfo, ULONG* pcFetched) override {
        int count;
        const AttrDef* defs = GetDefs(&count);
        ULONG fetched = 0;
        while (fetched < ulCount && index_ < count) {
            rgInfo[fetched] = new (std::nothrow) DisplayAttributeInfo(&defs[index_]);
            if (!rgInfo[fetched]) break;
            ++fetched;
            ++index_;
        }
        if (pcFetched) *pcFetched = fetched;
        return fetched == ulCount ? S_OK : S_FALSE;
    }
    STDMETHODIMP Reset() override { index_ = 0; return S_OK; }
    STDMETHODIMP Skip(ULONG ulCount) override {
        int count;
        GetDefs(&count);
        index_ += static_cast<int>(ulCount);
        if (index_ > count) { index_ = count; return S_FALSE; }
        return S_OK;
    }

private:
    LONG refs_;
    int index_;
};

}  // namespace

HRESULT CreateEnumDisplayAttributeInfo(IEnumTfDisplayAttributeInfo** ppEnum) {
    if (!ppEnum) return E_INVALIDARG;
    *ppEnum = new (std::nothrow) EnumDisplayAttributeInfo();
    return *ppEnum ? S_OK : E_OUTOFMEMORY;
}

HRESULT CreateDisplayAttributeInfo(REFGUID guid, ITfDisplayAttributeInfo** ppInfo) {
    if (!ppInfo) return E_INVALIDARG;
    *ppInfo = nullptr;
    int count;
    const AttrDef* defs = GetDefs(&count);
    for (int i = 0; i < count; ++i) {
        if (IsEqualGUID(guid, *defs[i].guid)) {
            *ppInfo = new (std::nothrow) DisplayAttributeInfo(&defs[i]);
            return *ppInfo ? S_OK : E_OUTOFMEMORY;
        }
    }
    return E_INVALIDARG;
}
