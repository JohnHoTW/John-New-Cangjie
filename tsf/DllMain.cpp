// Copyright (c) 2026 醬倉頡 作者 (Jiang Cangjie authors)
// Free software, released under the MIT License (see LICENSE).
// 免費軟體:任何人、組織、公司皆可免費使用、修改與散布。
// DLL 進入點、COM 類別工廠、輸入法註冊/解除註冊
#include "Globals.h"
#include "TextService.h"

#include <wrl/client.h>
#include <string>

using Microsoft::WRL::ComPtr;

// ---------------------------------------------------------------------------
// 類別工廠
// ---------------------------------------------------------------------------
class ClassFactory : public IClassFactory {
public:
    ClassFactory() : refs_(1) { DllAddRef(); }
    ~ClassFactory() { DllRelease(); }

    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_INVALIDARG;
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_IClassFactory)) {
            *ppv = static_cast<IClassFactory*>(this);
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
    STDMETHODIMP CreateInstance(IUnknown* pUnkOuter, REFIID riid, void** ppv) override {
        if (!ppv) return E_INVALIDARG;
        *ppv = nullptr;
        if (pUnkOuter) return CLASS_E_NOAGGREGATION;
        TextService* svc = new (std::nothrow) TextService();
        if (!svc) return E_OUTOFMEMORY;
        HRESULT hr = svc->QueryInterface(riid, ppv);
        svc->Release();
        return hr;
    }
    STDMETHODIMP LockServer(BOOL fLock) override {
        if (fLock) DllAddRef(); else DllRelease();
        return S_OK;
    }

private:
    LONG refs_;
};

// ---------------------------------------------------------------------------
// DLL 匯出函式
// ---------------------------------------------------------------------------
BOOL APIENTRY DllMain(HINSTANCE hInst, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_hInst = hInst;
        DisableThreadLibraryCalls(hInst);
    }
    return TRUE;
}

STDAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void** ppv) {
    if (!ppv) return E_INVALIDARG;
    *ppv = nullptr;
    if (!IsEqualCLSID(rclsid, c_clsidCangjieTextService)) return CLASS_E_CLASSNOTAVAILABLE;
    ClassFactory* f = new (std::nothrow) ClassFactory();
    if (!f) return E_OUTOFMEMORY;
    HRESULT hr = f->QueryInterface(riid, ppv);
    f->Release();
    return hr;
}

STDAPI DllCanUnloadNow() { return DllRefCount() == 0 ? S_OK : S_FALSE; }

// ---------------------------------------------------------------------------
// 註冊
// ---------------------------------------------------------------------------
static std::wstring ClsidString() {
    wchar_t buf[64];
    StringFromGUID2(c_clsidCangjieTextService, buf, 64);
    return buf;
}

static LONG SetRegString(HKEY root, const std::wstring& subkey, const wchar_t* name, const std::wstring& value) {
    HKEY key;
    LONG r = RegCreateKeyExW(root, subkey.c_str(), 0, nullptr, 0, KEY_WRITE, nullptr, &key, nullptr);
    if (r != ERROR_SUCCESS) return r;
    r = RegSetValueExW(key, name, 0, REG_SZ, reinterpret_cast<const BYTE*>(value.c_str()),
                       static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t)));
    RegCloseKey(key);
    return r;
}

static const GUID* kCategories[] = {
    &GUID_TFCAT_TIP_KEYBOARD,
    &GUID_TFCAT_DISPLAYATTRIBUTEPROVIDER,
    &GUID_TFCAT_TIPCAP_UIELEMENTENABLED,
    &GUID_TFCAT_TIPCAP_IMMERSIVESUPPORT,
    &GUID_TFCAT_TIPCAP_SYSTRAYSUPPORT,
};

STDAPI DllRegisterServer() {
    wchar_t path[MAX_PATH * 2] = {0};
    GetModuleFileNameW(g_hInst, path, MAX_PATH * 2);

    // 1) COM 伺服器
    std::wstring base = L"CLSID\\" + ClsidString();
    if (SetRegString(HKEY_CLASSES_ROOT, base, nullptr, TEXTSERVICE_DESC) != ERROR_SUCCESS) return E_FAIL;
    if (SetRegString(HKEY_CLASSES_ROOT, base + L"\\InprocServer32", nullptr, path) != ERROR_SUCCESS) return E_FAIL;
    if (SetRegString(HKEY_CLASSES_ROOT, base + L"\\InprocServer32", L"ThreadingModel", L"Apartment") != ERROR_SUCCESS)
        return E_FAIL;

    // 2) TSF 輸入法設定檔
    HRESULT hrInit = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    HRESULT result = S_OK;
    {
        ComPtr<ITfInputProcessorProfiles> profiles;
        HRESULT hr = CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_INPROC_SERVER,
                                      IID_PPV_ARGS(&profiles));
        if (SUCCEEDED(hr)) hr = profiles->Register(c_clsidCangjieTextService);
        ComPtr<ITfInputProcessorProfileMgr> mgr;
        if (SUCCEEDED(hr)) hr = profiles.As(&mgr);
        if (SUCCEEDED(hr)) {
            // 兩個輸入法設定檔: 「醬倉頡」(圖示 0)與「醬倉頡 簡易」(圖示 1)
            struct { const GUID* guid; const wchar_t* desc; ULONG icon; } kProfiles[] = {
                {&c_guidProfile, TEXTSERVICE_DESC, 0},
                {&c_guidProfileQuick, TEXTSERVICE_DESC_QUICK, 1},
            };
            for (auto& p : kProfiles) {
                HRESULT h = mgr->RegisterProfile(c_clsidCangjieTextService, TEXTSERVICE_LANGID, *p.guid, p.desc,
                                                 static_cast<ULONG>(wcslen(p.desc)), path,
                                                 static_cast<ULONG>(wcslen(path)), p.icon, nullptr, 0, TRUE, 0);
                if (FAILED(h)) hr = h;
            }
        }
        if (FAILED(hr)) result = hr;

        // 3) 類別(鍵盤輸入法、顯示屬性提供者、支援 Win8+ 現代化應用程式)
        ComPtr<ITfCategoryMgr> cat;
        if (SUCCEEDED(CoCreateInstance(CLSID_TF_CategoryMgr, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&cat)))) {
            for (const GUID* g : kCategories) cat->RegisterCategory(c_clsidCangjieTextService, *g, c_clsidCangjieTextService);
        } else if (SUCCEEDED(result)) {
            result = E_FAIL;
        }
    }
    if (SUCCEEDED(hrInit)) CoUninitialize();
    return result;
}

STDAPI DllUnregisterServer() {
    HRESULT hrInit = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    {
        ComPtr<ITfCategoryMgr> cat;
        if (SUCCEEDED(CoCreateInstance(CLSID_TF_CategoryMgr, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&cat)))) {
            for (const GUID* g : kCategories) cat->UnregisterCategory(c_clsidCangjieTextService, *g, c_clsidCangjieTextService);
        }
        ComPtr<ITfInputProcessorProfiles> profiles;
        if (SUCCEEDED(CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_INPROC_SERVER,
                                       IID_PPV_ARGS(&profiles)))) {
            ComPtr<ITfInputProcessorProfileMgr> mgr;
            if (SUCCEEDED(profiles.As(&mgr))) {
                mgr->UnregisterProfile(c_clsidCangjieTextService, TEXTSERVICE_LANGID, c_guidProfile, 0);
                mgr->UnregisterProfile(c_clsidCangjieTextService, TEXTSERVICE_LANGID, c_guidProfileQuick, 0);
            }
            profiles->Unregister(c_clsidCangjieTextService);
        }
    }
    if (SUCCEEDED(hrInit)) CoUninitialize();

    std::wstring base = L"CLSID\\" + ClsidString();
    RegDeleteTreeW(HKEY_CLASSES_ROOT, base.c_str());
    return S_OK;
}
