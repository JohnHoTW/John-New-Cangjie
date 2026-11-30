// Copyright (c) 2026 醬倉頡 作者 (Jiang Cangjie authors)
// Free software, released under the MIT License (see LICENSE).
// 免費軟體:任何人、組織、公司皆可免費使用、修改與散布。
// 僅供 Linux 上用 MinGW 做「語法檢查」: 補上舊版 mingw 標頭缺少、但 Windows SDK 內有的宣告。
// 實際用 MSVC + Windows SDK 編譯時不需要、也不會用到這個檔案。
#pragma once
#include <windows.h>
#include <msctf.h>
#ifndef TF_CLIENTID_NULL
#define TF_CLIENTID_NULL ((TfClientId)0)
#endif

// ---- ctfutb.h 內舊版 mingw 缺少的語言列按鈕介面(Windows SDK 內有) ----
#include <ctfutb.h>
#ifndef TF_LBI_CLK_LEFT
typedef enum { TF_LBI_CLK_RIGHT = 1, TF_LBI_CLK_LEFT = 2 } TfLBIClick;
#endif
#ifndef TF_LBMENUF_CHECKED
#define TF_LBMENUF_CHECKED 0x1
#define TF_LBMENUF_SUBMENU 0x2
#define TF_LBMENUF_SEPARATOR 0x4
#define TF_LBMENUF_RADIOCHECKED 0x8
#define TF_LBMENUF_GRAYED 0x10
#endif
#ifndef TF_LBI_STYLE_BTN_BUTTON
#define TF_LBI_STYLE_BTN_BUTTON 0x1
#endif
#ifndef TF_LBI_STYLE_SHOWNINTRAY
#define TF_LBI_STYLE_SHOWNINTRAY 0x10000
#endif
#ifndef TF_LBI_ICON
#define TF_LBI_ICON 0x1
#define TF_LBI_TEXT 0x2
#define TF_LBI_TOOLTIP 0x4
#endif
extern "C" const IID IID_ITfMenu;
MIDL_INTERFACE("6f8a98e4-aaa0-4f15-8c5b-07e0df0a3dd8")
ITfMenu : public IUnknown {
public:
    virtual HRESULT STDMETHODCALLTYPE AddMenuItem(UINT, DWORD, HBITMAP, HBITMAP, const WCHAR*, ULONG, ITfMenu**) = 0;
};
extern "C" const IID IID_ITfLangBarItemButton;
MIDL_INTERFACE("28c7f1d0-de25-11d2-afdd-00105a2799b5")
ITfLangBarItemButton : public ITfLangBarItem {
public:
    virtual HRESULT STDMETHODCALLTYPE OnClick(TfLBIClick, POINT, const RECT*) = 0;
    virtual HRESULT STDMETHODCALLTYPE InitMenu(ITfMenu*) = 0;
    virtual HRESULT STDMETHODCALLTYPE OnMenuSelect(UINT) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetIcon(HICON*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetText(BSTR*) = 0;
};
#ifndef __ITfTextInputProcessorEx_FWD
#define __ITfTextInputProcessorEx_FWD
extern "C" const IID IID_ITfTextInputProcessorEx;
MIDL_INTERFACE("6e4e2102-f9cd-433d-b496-303ce03a6507")
ITfTextInputProcessorEx : public ITfTextInputProcessor {
public:
    virtual HRESULT STDMETHODCALLTYPE ActivateEx(ITfThreadMgr*, TfClientId, DWORD) = 0;
};
extern "C" const IID IID_ITfDisplayAttributeProvider;
MIDL_INTERFACE("fee47777-163c-4769-996a-6e9c50ad8f54")
ITfDisplayAttributeProvider : public IUnknown {
public:
    virtual HRESULT STDMETHODCALLTYPE EnumDisplayAttributeInfo(IEnumTfDisplayAttributeInfo**) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetDisplayAttributeInfo(REFGUID, ITfDisplayAttributeInfo**) = 0;
};
extern "C" const GUID GUID_TFCAT_TIPCAP_UIELEMENTENABLED;
extern "C" const GUID GUID_TFCAT_TIPCAP_IMMERSIVESUPPORT;
extern "C" const GUID GUID_TFCAT_TIPCAP_SYSTRAYSUPPORT;
#endif
