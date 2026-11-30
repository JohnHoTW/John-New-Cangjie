// Copyright (c) 2026 醬倉頡 作者 (Jiang Cangjie authors)
// Free software, released under the MIT License (see LICENSE).
// 免費軟體:任何人、組織、公司皆可免費使用、修改與散布。
// 系統匣(右下角)的輸入模式圖示: 顯示「中 / 英」,左鍵切換,右鍵選單可開啟設定
#pragma once
#include "Globals.h"
#include <ctfutb.h>
#include <wrl/client.h>
#include <functional>

class LangBarItem : public ITfLangBarItemButton, public ITfSource {
public:
    // getMode: 0 = 英文, 1 = 中文・倉頡, 2 = 中文・簡易(由 Windows 目前啟用的輸入法設定檔決定)
    // onToggle: 左鍵(中/英切換);onSelectMode: 選單選了「中文」(1)或「英文」(0);onSettings: 選單的「設定」
    LangBarItem(std::function<int()> getMode, std::function<void()> onToggle, std::function<void(int)> onSelectMode,
                std::function<void()> onSettings, std::function<void()> onCheckUpdate);
    ~LangBarItem();

    // IUnknown
    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override;
    STDMETHODIMP_(ULONG) AddRef() override;
    STDMETHODIMP_(ULONG) Release() override;

    // ITfLangBarItem
    STDMETHODIMP GetInfo(TF_LANGBARITEMINFO* pInfo) override;
    STDMETHODIMP GetStatus(DWORD* pdwStatus) override;
    STDMETHODIMP Show(BOOL fShow) override;
    STDMETHODIMP GetTooltipString(BSTR* pbstrToolTip) override;

    // ITfLangBarItemButton
    STDMETHODIMP OnClick(TfLBIClick click, POINT pt, const RECT* prcArea) override;
    STDMETHODIMP InitMenu(ITfMenu* pMenu) override;
    STDMETHODIMP OnMenuSelect(UINT wID) override;
    STDMETHODIMP GetIcon(HICON* phIcon) override;
    STDMETHODIMP GetText(BSTR* pbstrText) override;

    // ITfSource
    STDMETHODIMP AdviseSink(REFIID riid, IUnknown* punk, DWORD* pdwCookie) override;
    STDMETHODIMP UnadviseSink(DWORD dwCookie) override;

    // 模式改變後呼叫,通知系統重畫圖示/提示文字
    void Refresh();
    // 輸入法停用時呼叫: 之後系統若還持有這個物件,回呼也不會再碰到已釋放的輸入法
    void Detach();

private:
    enum MenuId : UINT { kMenuChinese = 1, kMenuEnglish = 2, kMenuSettings = 3, kMenuUpdate = 4 };

    LONG refs_;
    std::function<int()> getMode_;
    std::function<void()> onToggle_;
    std::function<void(int)> onSelectMode_;
    std::function<void()> onSettings_;
    std::function<void()> onCheckUpdate_;
    Microsoft::WRL::ComPtr<ITfLangBarItemSink> sink_;
};
