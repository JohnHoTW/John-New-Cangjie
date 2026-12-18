// Copyright (c) 2026 醬倉頡 作者 (Jiang Cangjie authors)
// Free software, released under the MIT License (see LICENSE).
// 免費軟體:任何人、組織、公司皆可免費使用、修改與散布。
// 輸入法本體: 實作 TSF 的各個介面
#pragma once
#include "Globals.h"
#include "CandidateWindow.h"
#include "CodeHintWindow.h"
#include "LangBarItem.h"
#include "Settings.h"
#include "../engine/cj_engine.h"

#include <wrl/client.h>
#include <functional>
#include <string>

class TextService : public ITfTextInputProcessorEx,
                    public ITfThreadMgrEventSink,
                    public ITfKeyEventSink,
                    public ITfCompositionSink,
                    public ITfActiveLanguageProfileNotifySink,
                    public ITfDisplayAttributeProvider {
public:
    TextService();
    ~TextService();

    // IUnknown
    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override;
    STDMETHODIMP_(ULONG) AddRef() override;
    STDMETHODIMP_(ULONG) Release() override;

    // ITfTextInputProcessor(Ex)
    STDMETHODIMP Activate(ITfThreadMgr* ptim, TfClientId tid) override;
    STDMETHODIMP ActivateEx(ITfThreadMgr* ptim, TfClientId tid, DWORD flags) override;
    STDMETHODIMP Deactivate() override;

    // ITfThreadMgrEventSink
    STDMETHODIMP OnInitDocumentMgr(ITfDocumentMgr*) override { return S_OK; }
    STDMETHODIMP OnUninitDocumentMgr(ITfDocumentMgr*) override { return S_OK; }
    STDMETHODIMP OnSetFocus(ITfDocumentMgr* pdimFocus, ITfDocumentMgr* pdimPrevFocus) override;
    STDMETHODIMP OnPushContext(ITfContext*) override { return S_OK; }
    STDMETHODIMP OnPopContext(ITfContext*) override { return S_OK; }

    // ITfKeyEventSink
    STDMETHODIMP OnSetFocus(BOOL fForeground) override;
    STDMETHODIMP OnTestKeyDown(ITfContext* pic, WPARAM wParam, LPARAM lParam, BOOL* pfEaten) override;
    STDMETHODIMP OnKeyDown(ITfContext* pic, WPARAM wParam, LPARAM lParam, BOOL* pfEaten) override;
    STDMETHODIMP OnTestKeyUp(ITfContext* pic, WPARAM wParam, LPARAM lParam, BOOL* pfEaten) override;
    STDMETHODIMP OnKeyUp(ITfContext* pic, WPARAM wParam, LPARAM lParam, BOOL* pfEaten) override;
    STDMETHODIMP OnPreservedKey(ITfContext* pic, REFGUID rguid, BOOL* pfEaten) override;

    // ITfActiveLanguageProfileNotifySink: Windows 切換到「醬倉頡」或「醬倉頡 簡易」時通知
    STDMETHODIMP OnActivated(REFCLSID clsid, REFGUID guidProfile, BOOL fActivated) override;

    // ITfCompositionSink
    STDMETHODIMP OnCompositionTerminated(TfEditCookie ecWrite, ITfComposition* pComposition) override;

    // ITfDisplayAttributeProvider
    STDMETHODIMP EnumDisplayAttributeInfo(IEnumTfDisplayAttributeInfo** ppEnum) override;
    STDMETHODIMP GetDisplayAttributeInfo(REFGUID guid, ITfDisplayAttributeInfo** ppInfo) override;

private:
    // ---- 按鍵判斷 ----
    enum class Cmd { None, Letter, Space, Enter, Escape, Backspace, Digit, Left, Right, PageUp, PageDown, Punct, CommitPass, DismissHint };
    struct Decision {
        Cmd cmd = Cmd::None;
        wchar_t ch = 0;        // Letter: 'a'..'y';Punct: 原始 ASCII 符號;Digit: 1..9
    };
    Decision Decide(WPARAM vk) const;
    bool Composing() const { return !m_composer.Empty(); }

    // ---- 動作 ----
    void Execute(ITfContext* ctx, const Decision& d);
    void RefreshComposition(ITfContext* ctx);                                          // 更新底線文字 + 候選窗
    void CommitAll(ITfContext* ctx, const std::wstring& suffix, bool showHint = true); // 送出整串(+ 後綴),結束組字
    void CancelComposition(ITfContext* ctx);                                           // 放棄整串
    void InsertTextNow(ITfContext* ctx, const std::wstring& text);                     // 沒有組字時直接插入文字
    void UpdateCandidateWindow();
    void HideCandidateWindow();
    void ShowCodeHint(const cj::Composer::SlotHint& slot);
    void HideCodeHintWindow();
    void ResetCandidatePage();
    void ToggleEnglish(ITfContext* ctx);
    void TrackShiftDown(WPARAM vk, LPARAM lp);
    void ReloadSettings();
    int CurrentMode() const;
    void SelectMode(int mode);
    void RefreshProfileMode();           // 查詢 Windows 目前啟用的是哪個設定檔(倉頡 / 簡易)
    void SetQuickMode(bool quick);
    std::wstring TakeTextAndRecord();
    void OpenSettings();
    void RunSettingsExe(const wchar_t* args, bool show);
    void MaybeAutoCheckUpdate();
    void AddLangBarItem();
    void RemoveLangBarItem();

    // ---- 編輯工作階段 ----
    HRESULT RunEdit(ITfContext* ctx, std::function<HRESULT(TfEditCookie)> fn);
    void ApplyAttribute(TfEditCookie ec, ITfContext* ctx, ITfRange* range, TfGuidAtom atom);
    void ClearAttribute(TfEditCookie ec, ITfContext* ctx, ITfRange* range);
    void MoveCaretToEnd(TfEditCookie ec, ITfContext* ctx, ITfRange* range);

    static const wchar_t* MapPunct(wchar_t c, bool* quoteState);

    LONG m_refs;
    Microsoft::WRL::ComPtr<ITfThreadMgr> m_threadMgr;
    TfClientId m_clientId;
    DWORD m_threadMgrSinkCookie;
    DWORD m_profileSinkCookie;
    bool m_keySinkAdvised;
    TfGuidAtom m_atomInput;
    TfGuidAtom m_atomActive;

    Microsoft::WRL::ComPtr<ITfComposition> m_composition;
    Microsoft::WRL::ComPtr<ITfContext> m_context;   // 目前組字所在的 context

    cj::Composer m_composer;
    CandidateWindow m_candWin;
    CodeHintWindow m_hintWin;
    RECT m_anchor;                // 組字串在螢幕上的位置(候選窗定位用)
    bool m_haveAnchor;

    int m_page;                   // 候選窗目前頁(每頁 9 個)
    bool m_pageFollowSelection;   // true: 頁面自動跟著被選中的字

    bool m_english;               // 英文直通模式
    bool m_quick;                 // 目前啟用的是「醬倉頡 簡易」設定檔(只打首尾碼)
    bool m_shiftPending;          // 剛按下 Shift 且中間沒按別的鍵 -> 放開時切換中/英
    Settings m_settings;
    Microsoft::WRL::ComPtr<LangBarItem> m_langBarItem;
    bool m_dquoteOpen, m_squoteOpen;
    WPARAM m_eatenKeyDown;        // 最近一次被吃掉的 KeyDown,KeyUp 也一併吃掉
};
