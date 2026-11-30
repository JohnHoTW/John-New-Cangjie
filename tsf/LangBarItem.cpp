// Copyright (c) 2026 醬倉頡 作者 (Jiang Cangjie authors)
// Free software, released under the MIT License (see LICENSE).
// 免費軟體:任何人、組織、公司皆可免費使用、修改與散布。
#include "LangBarItem.h"
#include <olectl.h>
#include <cmath>
#include <new>

LangBarItem::LangBarItem(std::function<int()> getMode, std::function<void()> onToggle,
                         std::function<void(int)> onSelectMode, std::function<void()> onSettings,
                         std::function<void()> onCheckUpdate)
    : refs_(1),
      getMode_(std::move(getMode)),
      onToggle_(std::move(onToggle)),
      onSelectMode_(std::move(onSelectMode)),
      onSettings_(std::move(onSettings)),
      onCheckUpdate_(std::move(onCheckUpdate)) {
    DllAddRef();
}

LangBarItem::~LangBarItem() { DllRelease(); }

STDMETHODIMP LangBarItem::QueryInterface(REFIID riid, void** ppv) {
    if (!ppv) return E_INVALIDARG;
    *ppv = nullptr;
    if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_ITfLangBarItem) ||
        IsEqualIID(riid, IID_ITfLangBarItemButton))
        *ppv = static_cast<ITfLangBarItemButton*>(this);
    else if (IsEqualIID(riid, IID_ITfSource))
        *ppv = static_cast<ITfSource*>(this);
    if (!*ppv) return E_NOINTERFACE;
    AddRef();
    return S_OK;
}

STDMETHODIMP_(ULONG) LangBarItem::AddRef() { return InterlockedIncrement(&refs_); }

STDMETHODIMP_(ULONG) LangBarItem::Release() {
    LONG r = InterlockedDecrement(&refs_);
    if (r == 0) delete this;
    return r;
}

STDMETHODIMP LangBarItem::GetInfo(TF_LANGBARITEMINFO* pInfo) {
    if (!pInfo) return E_INVALIDARG;
    pInfo->clsidService = c_clsidCangjieTextService;
    pInfo->guidItem = c_guidLbiInputMode;          // Windows 8+ 的「輸入模式」指示器
    pInfo->dwStyle = TF_LBI_STYLE_BTN_BUTTON | TF_LBI_STYLE_SHOWNINTRAY;
    pInfo->ulSort = 0;
    wcsncpy_s(pInfo->szDescription, TF_LBI_DESC_MAXLEN, L"醬倉頡 輸入模式", _TRUNCATE);
    return S_OK;
}

STDMETHODIMP LangBarItem::GetStatus(DWORD* pdwStatus) {
    if (!pdwStatus) return E_INVALIDARG;
    *pdwStatus = 0;
    return S_OK;
}

STDMETHODIMP LangBarItem::Show(BOOL) { return S_OK; }

STDMETHODIMP LangBarItem::GetTooltipString(BSTR* pbstrToolTip) {
    if (!pbstrToolTip) return E_INVALIDARG;
    switch (getMode_()) {
        case 0: *pbstrToolTip = SysAllocString(L"醬倉頡:英文模式(按 Shift 切換,右鍵開啟選單)"); break;
        case 2: *pbstrToolTip = SysAllocString(L"醬倉頡:中文・簡易模式(按 Shift 切換,右鍵開啟選單)"); break;
        default: *pbstrToolTip = SysAllocString(L"醬倉頡:中文・倉頡模式(按 Shift 切換,右鍵開啟選單)"); break;
    }
    return *pbstrToolTip ? S_OK : E_OUTOFMEMORY;
}

STDMETHODIMP LangBarItem::OnClick(TfLBIClick click, POINT, const RECT*) {
    if (click == TF_LBI_CLK_LEFT) onToggle_();     // 左鍵: 切換中/英;右鍵由系統呼叫 InitMenu 顯示選單
    return S_OK;
}

STDMETHODIMP LangBarItem::InitMenu(ITfMenu* pMenu) {
    if (!pMenu) return E_INVALIDARG;
    const int mode = getMode_();
    static const wchar_t kChinese[] = L"中文模式";
    static const wchar_t kEnglish[] = L"英文模式";
    static const wchar_t kSettings[] = L"設定(&S)...";
    static const wchar_t kUpdate[] = L"檢查更新(&U)...";
    ITfMenu* sub = nullptr;
    pMenu->AddMenuItem(kMenuChinese, mode != 0 ? TF_LBMENUF_RADIOCHECKED : 0, nullptr, nullptr, kChinese,
                       static_cast<ULONG>(wcslen(kChinese)), &sub);
    pMenu->AddMenuItem(kMenuEnglish, mode == 0 ? TF_LBMENUF_RADIOCHECKED : 0, nullptr, nullptr, kEnglish,
                       static_cast<ULONG>(wcslen(kEnglish)), &sub);
    pMenu->AddMenuItem(0, TF_LBMENUF_SEPARATOR, nullptr, nullptr, L"", 0, &sub);
    pMenu->AddMenuItem(kMenuSettings, 0, nullptr, nullptr, kSettings, static_cast<ULONG>(wcslen(kSettings)), &sub);
    pMenu->AddMenuItem(kMenuUpdate, 0, nullptr, nullptr, kUpdate, static_cast<ULONG>(wcslen(kUpdate)), &sub);
    return S_OK;
}

STDMETHODIMP LangBarItem::OnMenuSelect(UINT wID) {
    switch (wID) {
        case kMenuChinese: onSelectMode_(1); break;
        case kMenuEnglish: onSelectMode_(0); break;
        case kMenuSettings: onSettings_(); break;
        case kMenuUpdate: onCheckUpdate_(); break;
    }
    return S_OK;
}

// 用 GDI 即時畫出圖示: 中文 = 藍底白字「中」,英文 = 灰底白字「英」(不需要額外的圖片資源)
STDMETHODIMP LangBarItem::GetIcon(HICON* phIcon) {
    if (!phIcon) return E_INVALIDARG;
    *phIcon = nullptr;
    const int mode = getMode_();
    const bool en = (mode == 0);
    int sz = GetSystemMetrics(SM_CXSMICON);
    if (sz < 16) sz = 16;

    HDC screen = GetDC(nullptr);
    HDC mem = CreateCompatibleDC(screen);
    BITMAPINFO bi = {};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = sz;
    bi.bmiHeader.biHeight = -sz;   // 由上到下
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HBITMAP color = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    HBITMAP mask = CreateBitmap(sz, sz, 1, 1, nullptr);
    ReleaseDC(nullptr, screen);
    if (!color || !mask || !bits) {
        if (color) DeleteObject(color);
        if (mask) DeleteObject(mask);
        DeleteDC(mem);
        return E_FAIL;
    }

    HGDIOBJ oldBmp = SelectObject(mem, color);
    RECT rc = {0, 0, sz, sz};
    // 英文 = 灰底「英」;倉頡 = 藍底「倉」;簡易 = 綠底「簡」
    HBRUSH bg = CreateSolidBrush(en ? RGB(110, 110, 110) : (mode == 2 ? RGB(0, 140, 90) : RGB(0, 120, 215)));
    FillRect(mem, &rc, bg);
    DeleteObject(bg);

    HFONT font = CreateFontW(-(sz * 78 / 100), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                             OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH,
                             L"Microsoft JhengHei UI");
    HGDIOBJ oldFont = SelectObject(mem, font);
    SetBkMode(mem, TRANSPARENT);
    SetTextColor(mem, RGB(255, 255, 255));
    DrawTextW(mem, en ? L"英" : (mode == 2 ? L"簡" : L"倉"), 1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(mem, oldFont);
    DeleteObject(font);
    GdiFlush();

    // GDI 不會寫 alpha: 手動補上,圓角外面透明
    DWORD* px = static_cast<DWORD*>(bits);
    const double r = sz * 0.22, half = sz / 2.0;
    for (int y = 0; y < sz; ++y) {
        for (int x = 0; x < sz; ++x) {
            double dx = std::fabs(x + 0.5 - half) - (half - r);
            double dy = std::fabs(y + 0.5 - half) - (half - r);
            bool inside = true;
            if (dx > 0 && dy > 0) inside = std::sqrt(dx * dx + dy * dy) <= r;
            px[y * sz + x] = inside ? (px[y * sz + x] | 0xFF000000u) : 0u;
        }
    }

    SelectObject(mem, oldBmp);
    DeleteDC(mem);
    ICONINFO ii = {};
    ii.fIcon = TRUE;
    ii.hbmColor = color;
    ii.hbmMask = mask;
    HICON icon = CreateIconIndirect(&ii);
    DeleteObject(color);
    DeleteObject(mask);
    if (!icon) return E_FAIL;
    *phIcon = icon;   // 呼叫端負責 DestroyIcon
    return S_OK;
}

STDMETHODIMP LangBarItem::GetText(BSTR* pbstrText) {
    if (!pbstrText) return E_INVALIDARG;
    int mode = getMode_();
    *pbstrText = SysAllocString(mode == 0 ? L"英" : (mode == 2 ? L"簡" : L"倉"));
    return *pbstrText ? S_OK : E_OUTOFMEMORY;
}

STDMETHODIMP LangBarItem::AdviseSink(REFIID riid, IUnknown* punk, DWORD* pdwCookie) {
    if (!punk || !pdwCookie) return E_INVALIDARG;
    if (!IsEqualIID(riid, IID_ITfLangBarItemSink)) return CONNECT_E_CANNOTCONNECT;
    if (sink_) return CONNECT_E_ADVISELIMIT;
    if (FAILED(punk->QueryInterface(IID_ITfLangBarItemSink, reinterpret_cast<void**>(sink_.GetAddressOf()))))
        return E_NOINTERFACE;
    *pdwCookie = 1;
    return S_OK;
}

STDMETHODIMP LangBarItem::UnadviseSink(DWORD dwCookie) {
    if (dwCookie != 1 || !sink_) return CONNECT_E_NOCONNECTION;
    sink_.Reset();
    return S_OK;
}

void LangBarItem::Refresh() {
    if (sink_) sink_->OnUpdate(TF_LBI_ICON | TF_LBI_TEXT | TF_LBI_TOOLTIP);
}

void LangBarItem::Detach() {
    getMode_ = [] { return 1; };
    onToggle_ = [] {};
    onSelectMode_ = [](int) {};
    onSettings_ = [] {};
    onCheckUpdate_ = [] {};
    sink_.Reset();
}
