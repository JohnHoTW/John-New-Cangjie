// Copyright (c) 2026 醬倉頡 作者 (Jiang Cangjie authors)
// Free software, released under the MIT License (see LICENSE).
// 免費軟體:任何人、組織、公司皆可免費使用、修改與散布。
#include "TextService.h"
#include "DisplayAttribute.h"
#include "HistoryStore.h"

#include <algorithm>
#include <shellapi.h>
#include <mutex>
#include <vector>

using Microsoft::WRL::ComPtr;

static constexpr size_t kAutoCommitSlots = 48;   // 一直不打標點時,太長就自動送出,避免越來越慢

// ---------------------------------------------------------------------------
// 全域詞庫(每個程序載入一次)
// ---------------------------------------------------------------------------
static cj::Dictionary& GetDictionary() {
    static cj::Dictionary dict;
    static std::once_flag once;
    std::call_once(once, [] {
        auto dir = ModuleDir();
        if (!dict.Load(dir / L"cangjie5.txt", dir / L"phrases.txt")) OutputDebugStringW(L"[CangjieIME] 載入字庫失敗\n");
        if (!dict.LoadCangjie3(dir / L"cangjie3.txt")) OutputDebugStringW(L"[CangjieIME] 載入三代碼表失敗,三代將改用五代碼表\n");
    });
    return dict;
}

static std::wstring ToWide(const std::u32string& s) {
    auto u16 = cj::U32ToUtf16(s);
    return std::wstring(reinterpret_cast<const wchar_t*>(u16.data()), u16.size());
}

// ---------------------------------------------------------------------------
// 編輯工作階段: 把 lambda 包成 ITfEditSession
// ---------------------------------------------------------------------------
namespace {
class LambdaEditSession : public ITfEditSession {
public:
    explicit LambdaEditSession(std::function<HRESULT(TfEditCookie)> fn) : refs_(1), fn_(std::move(fn)) {}
    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_INVALIDARG;
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_ITfEditSession)) {
            *ppv = static_cast<ITfEditSession*>(this);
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
    STDMETHODIMP DoEditSession(TfEditCookie ec) override { return fn_(ec); }

private:
    LONG refs_;
    std::function<HRESULT(TfEditCookie)> fn_;
};
}  // namespace

HRESULT TextService::RunEdit(ITfContext* ctx, std::function<HRESULT(TfEditCookie)> fn) {
    if (!ctx) return E_INVALIDARG;
    ComPtr<LambdaEditSession> session;
    session.Attach(new (std::nothrow) LambdaEditSession(std::move(fn)));
    if (!session) return E_OUTOFMEMORY;
    HRESULT hrSession = E_FAIL;
    HRESULT hr = ctx->RequestEditSession(m_clientId, session.Get(), TF_ES_SYNC | TF_ES_READWRITE, &hrSession);
    return FAILED(hr) ? hr : hrSession;
}

// ---------------------------------------------------------------------------
// 建構 / IUnknown
// ---------------------------------------------------------------------------
TextService::TextService()
    : m_refs(1),
      m_clientId(TF_CLIENTID_NULL),
      m_threadMgrSinkCookie(TF_INVALID_COOKIE),
      m_profileSinkCookie(TF_INVALID_COOKIE),
      m_keySinkAdvised(false),
      m_atomInput(0),
      m_atomActive(0),
      m_composer(&GetDictionary()),
      m_anchor{0, 0, 0, 0},
      m_haveAnchor(false),
      m_page(0),
      m_pageFollowSelection(true),
      m_english(false),
      m_quick(false),
      m_shiftPending(false),
      m_dquoteOpen(false),
      m_squoteOpen(false),
      m_eatenKeyDown(0) {
    DllAddRef();
    ReloadSettings();
    m_english = m_settings.defaultEnglish;
}

TextService::~TextService() { DllRelease(); }

STDMETHODIMP TextService::QueryInterface(REFIID riid, void** ppv) {
    if (!ppv) return E_INVALIDARG;
    *ppv = nullptr;
    if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_ITfTextInputProcessor) ||
        IsEqualIID(riid, IID_ITfTextInputProcessorEx))
        *ppv = static_cast<ITfTextInputProcessorEx*>(this);
    else if (IsEqualIID(riid, IID_ITfThreadMgrEventSink))
        *ppv = static_cast<ITfThreadMgrEventSink*>(this);
    else if (IsEqualIID(riid, IID_ITfKeyEventSink))
        *ppv = static_cast<ITfKeyEventSink*>(this);
    else if (IsEqualIID(riid, IID_ITfActiveLanguageProfileNotifySink))
        *ppv = static_cast<ITfActiveLanguageProfileNotifySink*>(this);
    else if (IsEqualIID(riid, IID_ITfCompositionSink))
        *ppv = static_cast<ITfCompositionSink*>(this);
    else if (IsEqualIID(riid, IID_ITfDisplayAttributeProvider))
        *ppv = static_cast<ITfDisplayAttributeProvider*>(this);
    if (!*ppv) return E_NOINTERFACE;
    AddRef();
    return S_OK;
}

STDMETHODIMP_(ULONG) TextService::AddRef() { return InterlockedIncrement(&m_refs); }

STDMETHODIMP_(ULONG) TextService::Release() {
    LONG r = InterlockedDecrement(&m_refs);
    if (r == 0) delete this;
    return r;
}

// ---------------------------------------------------------------------------
// 啟用 / 停用
// ---------------------------------------------------------------------------
STDMETHODIMP TextService::Activate(ITfThreadMgr* ptim, TfClientId tid) { return ActivateEx(ptim, tid, 0); }

STDMETHODIMP TextService::ActivateEx(ITfThreadMgr* ptim, TfClientId tid, DWORD) {
    if (!ptim) return E_INVALIDARG;
    m_threadMgr = ptim;
    m_clientId = tid;
    ReloadSettings();
    m_english = m_settings.defaultEnglish;

    // 1) 執行緒管理員事件(焦點切換時送出組字)
    ComPtr<ITfSource> source;
    if (SUCCEEDED(m_threadMgr.As(&source))) {
        source->AdviseSink(IID_ITfThreadMgrEventSink, static_cast<ITfThreadMgrEventSink*>(this), &m_threadMgrSinkCookie);
        source->AdviseSink(IID_ITfActiveLanguageProfileNotifySink,
                           static_cast<ITfActiveLanguageProfileNotifySink*>(this), &m_profileSinkCookie);
    }

    // 2) 按鍵事件
    ComPtr<ITfKeystrokeMgr> ksm;
    if (SUCCEEDED(m_threadMgr.As(&ksm))) {
        if (SUCCEEDED(ksm->AdviseKeyEventSink(m_clientId, static_cast<ITfKeyEventSink*>(this), TRUE)))
            m_keySinkAdvised = true;
        // 中/英切換: Ctrl+Space
        TF_PRESERVEDKEY pk = {VK_SPACE, TF_MOD_CONTROL};
        static const WCHAR desc[] = L"中/英切換";
        ksm->PreserveKey(m_clientId, c_guidPreservedKeyToggle, &pk, desc, static_cast<ULONG>(wcslen(desc)));
    }

    // 3) 顯示屬性(底線)
    ComPtr<ITfCategoryMgr> cat;
    if (SUCCEEDED(CoCreateInstance(CLSID_TF_CategoryMgr, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&cat)))) {
        cat->RegisterGUID(c_guidDisplayAttrInput, &m_atomInput);
        cat->RegisterGUID(c_guidDisplayAttrActive, &m_atomActive);
    }

    m_candWin.Create();
    m_hintWin.Create();
    RefreshProfileMode();   // 是「醬倉頡」還是「醬倉頡 簡易」
    AddLangBarItem();
    MaybeAutoCheckUpdate();
    return S_OK;
}

STDMETHODIMP TextService::Deactivate() {
    // 還有組字串就先送出,避免文字遺失
    if (m_composition && m_context) {
        std::wstring text = TakeTextAndRecord();
        ComPtr<ITfContext> ctx = m_context;
        RunEdit(ctx.Get(), [&](TfEditCookie ec) -> HRESULT {
            ComPtr<ITfRange> range;
            if (m_composition && SUCCEEDED(m_composition->GetRange(&range))) {
                range->SetText(ec, 0, text.c_str(), static_cast<LONG>(text.size()));
                ClearAttribute(ec, ctx.Get(), range.Get());
                MoveCaretToEnd(ec, ctx.Get(), range.Get());
                m_composition->EndComposition(ec);
            }
            return S_OK;
        });
    }
    m_composition.Reset();
    m_context.Reset();
    m_composer.Clear();
    m_candWin.Destroy();
    m_hintWin.Destroy();
    RemoveLangBarItem();

    if (m_threadMgr) {
        if (m_threadMgrSinkCookie != TF_INVALID_COOKIE) {
            ComPtr<ITfSource> source;
            if (SUCCEEDED(m_threadMgr.As(&source))) {
                source->UnadviseSink(m_threadMgrSinkCookie);
                if (m_profileSinkCookie != TF_INVALID_COOKIE) source->UnadviseSink(m_profileSinkCookie);
            }
            m_threadMgrSinkCookie = TF_INVALID_COOKIE;
            m_profileSinkCookie = TF_INVALID_COOKIE;
        }
        ComPtr<ITfKeystrokeMgr> ksm;
        if (SUCCEEDED(m_threadMgr.As(&ksm))) {
            if (m_keySinkAdvised) ksm->UnadviseKeyEventSink(m_clientId);
            TF_PRESERVEDKEY pk = {VK_SPACE, TF_MOD_CONTROL};
            ksm->UnpreserveKey(c_guidPreservedKeyToggle, &pk);
        }
        m_keySinkAdvised = false;
    }
    m_threadMgr.Reset();
    m_clientId = TF_CLIENTID_NULL;
    return S_OK;
}

STDMETHODIMP TextService::OnSetFocus(ITfDocumentMgr*, ITfDocumentMgr*) {
    ReloadSettings();   // 設定視窗改過設定後,下次切換焦點就會生效
    RefreshProfileMode();
    // 切到別的視窗/輸入框: 把還在打的字直接送出
    if (m_composition && m_context) {
        ComPtr<ITfContext> ctx = m_context;
        CommitAll(ctx.Get(), L"", false);
    } else {
        m_composer.Clear();
        HideCandidateWindow();
        HideCodeHintWindow();
    }
    return S_OK;
}

STDMETHODIMP TextService::OnSetFocus(BOOL fForeground) {
    if (!fForeground) {
        HideCandidateWindow();
        HideCodeHintWindow();
    }
    return S_OK;
}

STDMETHODIMP TextService::OnActivated(REFCLSID clsid, REFGUID guidProfile, BOOL fActivated) {
    if (fActivated && IsEqualCLSID(clsid, c_clsidCangjieTextService))
        SetQuickMode(IsEqualGUID(guidProfile, c_guidProfileQuick));
    return S_OK;
}

STDMETHODIMP TextService::OnCompositionTerminated(TfEditCookie, ITfComposition*) {
    // 應用程式(例如使用者用滑鼠點別處)強制結束了組字
    m_composition.Reset();
    m_context.Reset();
    m_composer.Clear();
    HideCandidateWindow();
    HideCodeHintWindow();
    return S_OK;
}

STDMETHODIMP TextService::EnumDisplayAttributeInfo(IEnumTfDisplayAttributeInfo** ppEnum) {
    return CreateEnumDisplayAttributeInfo(ppEnum);
}

STDMETHODIMP TextService::GetDisplayAttributeInfo(REFGUID guid, ITfDisplayAttributeInfo** ppInfo) {
    return CreateDisplayAttributeInfo(guid, ppInfo);
}

// ---------------------------------------------------------------------------
// 按鍵判斷(不可有副作用,TestKeyDown 也會呼叫)
// ---------------------------------------------------------------------------
static bool KeyDown(int vk) { return (GetKeyState(vk) & 0x8000) != 0; }

// 取得這個按鍵在目前鍵盤配置下會產生的字元(只回傳可見的 ASCII 符號,其餘回傳 0)
static wchar_t AsciiSymbolOf(WPARAM vk) {
    BYTE ks[256] = {0};
    if (KeyDown(VK_SHIFT)) ks[VK_SHIFT] = 0x80;
    if (GetKeyState(VK_CAPITAL) & 1) ks[VK_CAPITAL] = 0x01;
    WCHAR buf[8] = {0};
    UINT scan = MapVirtualKeyW(static_cast<UINT>(vk), MAPVK_VK_TO_VSC);
    // 0x4: 不要改變核心的按鍵狀態(死鍵)
    int n = ToUnicodeEx(static_cast<UINT>(vk), scan, ks, buf, 8, 0x4, GetKeyboardLayout(0));
    if (n != 1) return 0;
    wchar_t c = buf[0];
    if (c >= 0x21 && c <= 0x7E && !((c >= L'0' && c <= L'9') || (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z')))
        return c;
    return 0;
}

TextService::Decision TextService::Decide(WPARAM vk) const {
    Decision d;
    if (m_english || !GetDictionary().Loaded()) return d;
    if (GetKeyState(VK_CAPITAL) & 1) return d;   // CapsLock 開著 = 英文

    const bool composing = Composing();
    const bool ctrl = KeyDown(VK_CONTROL), alt = KeyDown(VK_MENU), shift = KeyDown(VK_SHIFT);

    // 單獨的修飾鍵: 不處理,也不要送出組字
    switch (vk) {
        case VK_SHIFT: case VK_LSHIFT: case VK_RSHIFT:
        case VK_CONTROL: case VK_LCONTROL: case VK_RCONTROL:
        case VK_MENU: case VK_LMENU: case VK_RMENU:
        case VK_CAPITAL: case VK_LWIN: case VK_RWIN: case VK_NUMLOCK: case VK_SCROLL:
            return d;
    }
    if (ctrl || alt) {
        if (composing) d.cmd = Cmd::CommitPass;   // 例如 Ctrl+V: 先送出再讓快捷鍵通過
        return d;
    }

    // 字母
    if (vk >= 'A' && vk <= 'Z') {
        if (shift) { if (composing) d.cmd = Cmd::CommitPass; return d; }
        if (vk == 'Z') { if (composing) d.cmd = Cmd::CommitPass; return d; }   // 倉頡沒有 z
        d.cmd = Cmd::Letter;
        d.ch = static_cast<wchar_t>(L'a' + (vk - 'A'));
        return d;
    }

    // 小鍵盤的運算符號: 直接通過
    if (vk >= VK_MULTIPLY && vk <= VK_DIVIDE) { if (composing) d.cmd = Cmd::CommitPass; return d; }

    // 符號(含 Shift+數字產生的 ! @ # ...)
    if (!(vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) && vk != VK_SPACE) {
        wchar_t sym = AsciiSymbolOf(vk);
        if (sym) {
            if (!composing && !m_settings.fullWidthPunct) return d;   // 半形標點: 沒在組字時直接通過
            d.cmd = Cmd::Punct;
            d.ch = sym;
            return d;
        }
    }

    if (!composing) {
        // 沒在組字但倉頡碼提示窗還在顯示時,按 Esc 關閉提示窗
        if (vk == VK_ESCAPE && m_hintWin.IsVisible()) d.cmd = Cmd::DismissHint;
        return d;
    }

    // ---- 以下僅在組字中 ----
    switch (vk) {
        case VK_SPACE:  d.cmd = Cmd::Space; return d;
        case VK_RETURN: d.cmd = Cmd::Enter; return d;
        case VK_ESCAPE: d.cmd = Cmd::Escape; return d;
        case VK_BACK:   d.cmd = Cmd::Backspace; return d;
        case VK_LEFT:   d.cmd = Cmd::Left; return d;
        case VK_RIGHT:  d.cmd = Cmd::Right; return d;
        case VK_UP: case VK_PRIOR:  d.cmd = Cmd::PageUp; return d;
        case VK_DOWN: case VK_NEXT: d.cmd = Cmd::PageDown; return d;
        case VK_DELETE: d.cmd = Cmd::Escape; return d;
    }
    if (vk >= '1' && vk <= '9') { d.cmd = Cmd::Digit; d.ch = static_cast<wchar_t>(vk - '0'); return d; }
    if (vk >= VK_NUMPAD1 && vk <= VK_NUMPAD9) { d.cmd = Cmd::Digit; d.ch = static_cast<wchar_t>(vk - VK_NUMPAD0); return d; }

    d.cmd = Cmd::CommitPass;   // 其他按鍵(Tab、方向鍵以外的功能鍵、0 ...): 先送出再通過
    return d;
}

static bool IsShiftVk(WPARAM vk) { return vk == VK_SHIFT || vk == VK_LSHIFT || vk == VK_RSHIFT; }

// 單獨按一下 Shift 切換中/英: 按下 Shift 時記下來,中間若按了別的鍵就取消,放開 Shift 時才切換
void TextService::TrackShiftDown(WPARAM vk, LPARAM lp) {
    if (IsShiftVk(vk)) {
        bool repeat = (lp & (1 << 30)) != 0;
        if (!repeat && m_settings.ShiftToggles() && !KeyDown(VK_CONTROL) && !KeyDown(VK_MENU)) m_shiftPending = true;
    } else {
        m_shiftPending = false;
    }
}

STDMETHODIMP TextService::OnTestKeyDown(ITfContext*, WPARAM wParam, LPARAM lParam, BOOL* pfEaten) {
    if (!pfEaten) return E_INVALIDARG;
    TrackShiftDown(wParam, lParam);
    // CommitPass 也回報 TRUE,這樣 OnKeyDown 才會被呼叫,讓我們有機會先送出組字
    *pfEaten = (Decide(wParam).cmd != Cmd::None) ? TRUE : FALSE;
    return S_OK;
}

STDMETHODIMP TextService::OnKeyDown(ITfContext* pic, WPARAM wParam, LPARAM lParam, BOOL* pfEaten) {
    if (!pfEaten) return E_INVALIDARG;
    *pfEaten = FALSE;
    TrackShiftDown(wParam, lParam);
    Decision d = Decide(wParam);
    if (d.cmd == Cmd::None) return S_OK;
    Execute(pic, d);
    if (d.cmd != Cmd::CommitPass) {
        *pfEaten = TRUE;
        m_eatenKeyDown = wParam;
    }
    return S_OK;
}

STDMETHODIMP TextService::OnTestKeyUp(ITfContext*, WPARAM wParam, LPARAM, BOOL* pfEaten) {
    if (!pfEaten) return E_INVALIDARG;
    // Shift 單獨按放: 回報 TRUE 讓 OnKeyUp 被呼叫(OnKeyUp 再回報 FALSE,讓 Shift 放開事件照常交給應用程式)
    if (IsShiftVk(wParam) && m_shiftPending) { *pfEaten = TRUE; return S_OK; }
    *pfEaten = (m_eatenKeyDown != 0 && wParam == m_eatenKeyDown) ? TRUE : FALSE;
    return S_OK;
}

STDMETHODIMP TextService::OnKeyUp(ITfContext* pic, WPARAM wParam, LPARAM, BOOL* pfEaten) {
    if (!pfEaten) return E_INVALIDARG;
    *pfEaten = FALSE;
    if (IsShiftVk(wParam) && m_shiftPending) {
        m_shiftPending = false;
        ToggleEnglish(pic);
        return S_OK;
    }
    if (m_eatenKeyDown != 0 && wParam == m_eatenKeyDown) {
        *pfEaten = TRUE;
        m_eatenKeyDown = 0;
    }
    return S_OK;
}

STDMETHODIMP TextService::OnPreservedKey(ITfContext* pic, REFGUID rguid, BOOL* pfEaten) {
    if (!pfEaten) return E_INVALIDARG;
    *pfEaten = FALSE;
    if (IsEqualGUID(rguid, c_guidPreservedKeyToggle) && m_settings.CtrlSpaceToggles()) {
        ToggleEnglish(pic);
        *pfEaten = TRUE;
    }
    return S_OK;
}

// 取出整串文字;其中「手動選定」的字會記入選字記錄,並追加寫入記錄檔
std::wstring TextService::TakeTextAndRecord() {
    std::wstring text = ToWide(m_composer.TakeText());
    if (m_settings.learnHistory) {
        auto fresh = HistoryStore::Instance().History().TakeNewEntries();
        if (!fresh.empty()) HistoryStore::Instance().Append(fresh);
    }
    return text;
}

void TextService::ToggleEnglish(ITfContext* ctx) {
    if (Composing()) {
        if (ctx) CommitAll(ctx, L"", false);
        else { m_composer.Clear(); HideCandidateWindow(); HideCodeHintWindow(); }
    } else {
        HideCodeHintWindow();
    }
    m_english = !m_english;
    if (m_langBarItem) m_langBarItem->Refresh();
}

// 0 = 英文, 1 = 中文・倉頡, 2 = 中文・簡易
int TextService::CurrentMode() const { return m_english ? 0 : (m_quick ? 2 : 1); }

// 系統匣選單: 切換中文 / 英文(簡易與倉頡由 Windows 鍵盤清單的兩個項目決定,不在這裡切換)
void TextService::SelectMode(int mode) {
    if (Composing()) {
        if (m_context) CommitAll(m_context.Get(), L"", false);
        else { m_composer.Clear(); HideCandidateWindow(); HideCodeHintWindow(); }
    } else {
        HideCodeHintWindow();
    }
    m_english = (mode == 0);
    if (m_langBarItem) m_langBarItem->Refresh();
}

// Windows 切換到「醬倉頡」(false)或「醬倉頡 簡易」(true)
void TextService::SetQuickMode(bool quick) {
    if (quick == m_quick) return;
    if (Composing()) {
        if (m_context) CommitAll(m_context.Get(), L"", false);
        else { m_composer.Clear(); HideCandidateWindow(); HideCodeHintWindow(); }
    } else {
        HideCodeHintWindow();
    }
    m_quick = quick;
    m_composer.SetQuick(quick);
    if (m_langBarItem) m_langBarItem->Refresh();
}

void TextService::RefreshProfileMode() {
    Microsoft::WRL::ComPtr<ITfInputProcessorProfileMgr> mgr;
    if (FAILED(CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&mgr))))
        return;
    TF_INPUTPROCESSORPROFILE prof = {};
    if (SUCCEEDED(mgr->GetActiveProfile(GUID_TFCAT_TIP_KEYBOARD, &prof)) &&
        IsEqualCLSID(prof.clsid, c_clsidCangjieTextService))
        SetQuickMode(IsEqualGUID(prof.guidProfile, c_guidProfileQuick));
}

void TextService::ReloadSettings() {
    m_settings = LoadSettings();
    m_composer.SetSmartRevise(m_settings.smartRevise);
    m_composer.SetVersion(m_settings.cangjieVersion);
    m_composer.SetQuick(m_quick);
    if (m_settings.learnHistory) {
        HistoryStore::Instance().Refresh();   // 別的程式選過的字也會同步過來
        m_composer.SetHistory(&HistoryStore::Instance().History());
    } else {
        m_composer.SetHistory(nullptr);
    }
    m_candWin.SetFont(m_settings.fontName, m_settings.fontSize);
    m_hintWin.SetFont(m_settings.fontName, m_settings.fontSize);
    if (!m_settings.quickCodeHint) HideCodeHintWindow();
}

void TextService::OpenSettings() { RunSettingsExe(nullptr, true); }

// 啟動同資料夾的 CangjieSettings.exe(不帶參數 = 設定視窗;/update = 檢查更新)
void TextService::RunSettingsExe(const wchar_t* args, bool show) {
    std::wstring dir = ModuleDir().wstring();
    std::wstring exe = dir + L"\\CangjieSettings.exe";
    ShellExecuteW(nullptr, L"open", exe.c_str(), args, dir.c_str(), show ? SW_SHOWNORMAL : SW_HIDE);
}

// 每週自動檢查更新: 距離上次超過 7 天,就在背景啟動 CangjieSettings.exe /autoupdate。
// 有新版才會跳出提示;沒有新版、沒網路都不會打擾使用者。
void TextService::MaybeAutoCheckUpdate() {
    if (!m_settings.autoUpdateCheck) return;
    const unsigned long long kWeek = 7ULL * 24 * 3600 * 10000000ULL;   // FILETIME 單位: 100 奈秒
    unsigned long long now = NowFileTime(), last = GetLastUpdateCheck();
    if (last != 0 && now >= last && now - last < kWeek) return;
    if (!SetLastUpdateCheck(now)) return;   // 寫不進登錄檔(例如沙箱程式)就不要啟動,免得每次都啟動
    std::wstring dir = ModuleDir().wstring();
    std::wstring exe = dir + L"\\CangjieSettings.exe";
    if (GetFileAttributesW(exe.c_str()) == INVALID_FILE_ATTRIBUTES) return;
    std::wstring cmd = L"\"" + exe + L"\" /autoupdate";
    STARTUPINFOW si = {};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi = {};
    if (CreateProcessW(nullptr, &cmd[0], nullptr, nullptr, FALSE, DETACHED_PROCESS, nullptr, dir.c_str(), &si, &pi)) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
}

void TextService::AddLangBarItem() {
    if (m_langBarItem || !m_threadMgr) return;
    Microsoft::WRL::ComPtr<ITfLangBarItemMgr> mgr;
    if (FAILED(m_threadMgr.As(&mgr)) || !mgr) {
        // 備援: 直接向 msctf.dll 要語言列項目管理員
        typedef HRESULT(WINAPI * PFN_CreateItemMgr)(ITfLangBarItemMgr**);
        HMODULE h = GetModuleHandleW(L"msctf.dll");
        auto fn = h ? reinterpret_cast<PFN_CreateItemMgr>(GetProcAddress(h, "TF_CreateLangBarItemMgr")) : nullptr;
        if (fn) fn(&mgr);
    }
    if (!mgr) return;
    auto* item = new (std::nothrow) LangBarItem(
        [this] { return CurrentMode(); },
        [this] { ToggleEnglish(m_context.Get()); },
        [this](int mode) { SelectMode(mode); },
        [this] { OpenSettings(); },
        [this] { RunSettingsExe(L"/update", true); });
    if (!item) return;
    m_langBarItem.Attach(item);
    if (FAILED(mgr->AddItem(m_langBarItem.Get()))) m_langBarItem.Reset();
}

void TextService::RemoveLangBarItem() {
    if (!m_langBarItem) return;
    Microsoft::WRL::ComPtr<ITfLangBarItemMgr> mgr;
    if (m_threadMgr && SUCCEEDED(m_threadMgr.As(&mgr)) && mgr) mgr->RemoveItem(m_langBarItem.Get());
    m_langBarItem->Detach();
    m_langBarItem.Reset();
}

// ---------------------------------------------------------------------------
// 標點對應(中文全形)
// ---------------------------------------------------------------------------
const wchar_t* TextService::MapPunct(wchar_t c, bool* quoteState) {
    switch (c) {
        case L',': return L"，";
        case L'.': return L"。";
        case L'?': return L"？";
        case L'!': return L"！";
        case L';': return L"；";
        case L':': return L"：";
        case L'\\': return L"、";
        case L'(': return L"（";
        case L')': return L"）";
        case L'[': return L"「";
        case L']': return L"」";
        case L'{': return L"『";
        case L'}': return L"』";
        case L'<': return L"《";
        case L'>': return L"》";
        case L'~': return L"～";
        case L'"':
            if (quoteState) { *quoteState = !*quoteState; return *quoteState ? L"“" : L"”"; }
            return L"“";
        default: return nullptr;   // 其餘符號(- = + @ # ...)維持半形
    }
}

// ---------------------------------------------------------------------------
// 執行動作
// ---------------------------------------------------------------------------
void TextService::Execute(ITfContext* ctx, const Decision& d) {
    switch (d.cmd) {
        case Cmd::Letter:
            if (m_composer.PushLetter(static_cast<char>(d.ch))) {
                ResetCandidatePage();
                RefreshComposition(ctx);
            } else {
                MessageBeep(MB_OK);   // 超過 5 碼
            }
            break;

        case Cmd::Space:
            if (!m_composer.Pending().empty()) {
                if (m_composer.ConfirmPending()) {
                    ResetCandidatePage();
                    if (m_composer.SlotCount() >= kAutoCommitSlots) { CommitAll(ctx, L""); break; }
                    RefreshComposition(ctx);
                } else {
                    // 這組碼沒有字: 嗶一聲並丟掉這組碼
                    MessageBeep(MB_OK);
                    while (m_composer.PopLetter()) {}
                    if (m_composer.Empty()) CancelComposition(ctx); else RefreshComposition(ctx);
                }
            } else if (m_settings.spaceCycles) {
                m_composer.CycleActive();   // 沒有待輸入碼時,空白鍵 = 換下一個候選字(並鎖定)
                ResetCandidatePage();
                RefreshComposition(ctx);
            } else {
                CommitAll(ctx, L" ");       // 設定關閉換字時,空白鍵 = 送出整串並輸入空白
            }
            break;

        case Cmd::Enter:
            CommitAll(ctx, L"");
            break;

        case Cmd::Escape:
            CancelComposition(ctx);
            break;

        case Cmd::Backspace:
            if (!m_composer.Pending().empty()) m_composer.PopLetter();
            else m_composer.DeleteLastSlot();
            ResetCandidatePage();
            if (m_composer.Empty()) CancelComposition(ctx); else RefreshComposition(ctx);
            break;

        case Cmd::Left:
            if (m_composer.Pending().empty() && m_composer.MoveActive(-1)) { ResetCandidatePage(); RefreshComposition(ctx); }
            break;
        case Cmd::Right:
            if (m_composer.Pending().empty() && m_composer.MoveActive(+1)) { ResetCandidatePage(); RefreshComposition(ctx); }
            break;

        case Cmd::PageUp:
            if (m_page > 0) { --m_page; m_pageFollowSelection = false; UpdateCandidateWindow(); }
            break;
        case Cmd::PageDown:
            m_page++; m_pageFollowSelection = false;
            UpdateCandidateWindow();   // UpdateCandidateWindow 會把頁碼夾回合法範圍
            break;

        case Cmd::Digit: {
            if (d.ch > m_settings.candPerPage) break;   // 例如每頁 5 個時,6~9 無作用
            size_t idx = static_cast<size_t>(m_page) * static_cast<size_t>(m_settings.candPerPage) + static_cast<size_t>(d.ch - 1);
            bool ok = !m_composer.Pending().empty() ? m_composer.PickPending(idx) : m_composer.PickActive(idx);
            if (ok) {
                ResetCandidatePage();
                if (m_composer.SlotCount() >= kAutoCommitSlots) { CommitAll(ctx, L""); break; }
                RefreshComposition(ctx);
            }
            break;
        }

        case Cmd::Punct: {
            // 標點 = 整串正式送出,再接上標點
            const wchar_t* mapped = nullptr;
            if (m_settings.fullWidthPunct) {
                if (d.ch == L'"') mapped = MapPunct(d.ch, &m_dquoteOpen);
                else mapped = MapPunct(d.ch, nullptr);
            }
            std::wstring suffix = mapped ? std::wstring(mapped) : std::wstring(1, d.ch);
            if (Composing()) CommitAll(ctx, suffix);
            else { HideCodeHintWindow(); InsertTextNow(ctx, suffix); }
            break;
        }

        case Cmd::CommitPass:
            CommitAll(ctx, L"");
            break;

        case Cmd::DismissHint:
            HideCodeHintWindow();
            break;

        case Cmd::None:
            break;
    }
}

// ---------------------------------------------------------------------------
// 組字串更新 / 送出
// ---------------------------------------------------------------------------
void TextService::ApplyAttribute(TfEditCookie ec, ITfContext* ctx, ITfRange* range, TfGuidAtom atom) {
    ComPtr<ITfProperty> prop;
    if (FAILED(ctx->GetProperty(GUID_PROP_ATTRIBUTE, &prop))) return;
    VARIANT v;
    VariantInit(&v);
    v.vt = VT_I4;
    v.lVal = static_cast<LONG>(atom);
    prop->SetValue(ec, range, &v);
}

void TextService::ClearAttribute(TfEditCookie ec, ITfContext* ctx, ITfRange* range) {
    ComPtr<ITfProperty> prop;
    if (SUCCEEDED(ctx->GetProperty(GUID_PROP_ATTRIBUTE, &prop))) prop->Clear(ec, range);
}

void TextService::MoveCaretToEnd(TfEditCookie ec, ITfContext* ctx, ITfRange* range) {
    ComPtr<ITfRange> end;
    if (FAILED(range->Clone(&end))) return;
    end->Collapse(ec, TF_ANCHOR_END);
    TF_SELECTION sel;
    sel.range = end.Get();
    sel.style.ase = TF_AE_NONE;
    sel.style.fInterimChar = FALSE;
    ctx->SetSelection(ec, 1, &sel);
}

void TextService::RefreshComposition(ITfContext* ctx) {
    if (!ctx) return;

    // 組字串 = 目前解碼的字 + 正在打的碼(以字根顯示)
    std::u32string decoded = m_composer.Text();
    std::u32string radicals = cj::Composer::Radicals(m_composer.Pending());
    std::wstring text = ToWide(decoded) + ToWide(radicals);

    // 作用中字槽在 UTF-16 字串中的範圍(用來畫粗底線)
    size_t hlStart = 0, hlEnd = 0;
    if (m_composer.Pending().empty() && m_composer.SlotCount() > 0) {
        size_t a = m_composer.ActiveSlot();
        hlStart = ToWide(decoded.substr(0, a)).size();
        hlEnd = hlStart + ToWide(decoded.substr(a, 1)).size();
    }

    ComPtr<ITfContext> pctx = ctx;
    RECT anchor = m_anchor;
    bool gotAnchor = false;

    HRESULT hr = RunEdit(ctx, [&](TfEditCookie ec) -> HRESULT {
        ComPtr<ITfRange> range;
        if (!m_composition) {
            ComPtr<ITfInsertAtSelection> ias;
            if (FAILED(pctx.As(&ias))) return E_FAIL;
            ComPtr<ITfRange> ins;
            if (FAILED(ias->InsertTextAtSelection(ec, TF_IAS_QUERYONLY, nullptr, 0, &ins))) return E_FAIL;
            ComPtr<ITfContextComposition> cc;
            if (FAILED(pctx.As(&cc))) return E_FAIL;
            ComPtr<ITfComposition> comp;
            if (FAILED(cc->StartComposition(ec, ins.Get(), static_cast<ITfCompositionSink*>(this), &comp)) || !comp)
                return E_FAIL;
            m_composition = comp;
            m_context = pctx;
        }
        if (FAILED(m_composition->GetRange(&range))) return E_FAIL;

        range->SetText(ec, 0, text.c_str(), static_cast<LONG>(text.size()));

        // 整串加底線
        ApplyAttribute(ec, pctx.Get(), range.Get(), m_atomInput);
        // 作用中字槽: 粗底線 + 底色
        if (hlEnd > hlStart) {
            ComPtr<ITfRange> sub;
            if (SUCCEEDED(range->Clone(&sub))) {
                LONG moved = 0;
                sub->Collapse(ec, TF_ANCHOR_START);
                sub->ShiftEnd(ec, static_cast<LONG>(hlEnd), &moved, nullptr);
                sub->ShiftStart(ec, static_cast<LONG>(hlStart), &moved, nullptr);
                ApplyAttribute(ec, pctx.Get(), sub.Get(), m_atomActive);
            }
        }
        MoveCaretToEnd(ec, pctx.Get(), range.Get());

        // 取得組字串位置,給候選窗定位
        ComPtr<ITfContextView> view;
        if (SUCCEEDED(pctx->GetActiveView(&view)) && view) {
            RECT rc = {0, 0, 0, 0};
            BOOL clipped = FALSE;
            if (SUCCEEDED(view->GetTextExt(ec, range.Get(), &rc, &clipped))) { anchor = rc; gotAnchor = true; }
        }
        return S_OK;
    });

    if (FAILED(hr)) { HideCandidateWindow(); HideCodeHintWindow(); return; }
    if (gotAnchor) { m_anchor = anchor; m_haveAnchor = true; }
    UpdateCandidateWindow();
    if (!m_composer.Pending().empty()) {
        HideCodeHintWindow();
    } else if (m_composer.SlotCount() > 0) {
        auto slots = m_composer.CurrentSlots();
        size_t idx = std::min(m_composer.ActiveSlot(), slots.size() - 1);
        ShowCodeHint(slots[idx]);
    } else {
        HideCodeHintWindow();
    }
}

void TextService::CommitAll(ITfContext* ctx, const std::wstring& suffix, bool showHint) {
    // 還沒按空白的碼: 能組成字就一起送出,否則丟掉
    if (!m_composer.Pending().empty()) m_composer.ConfirmPending();
    while (m_composer.PopLetter()) {}
    bool hasHintSlot = false;
    cj::Composer::SlotHint hintSlot;
    if (showHint) {
        auto slots = m_composer.CurrentSlots();
        if (!slots.empty()) { hintSlot = slots.back(); hasHintSlot = true; }
    }
    std::wstring text = TakeTextAndRecord() + suffix;
    HideCandidateWindow();
    ResetCandidatePage();

    if (!ctx) { m_composition.Reset(); m_context.Reset(); HideCodeHintWindow(); return; }

    if (!m_composition) {
        if (!text.empty()) InsertTextNow(ctx, text);
        if (hasHintSlot) ShowCodeHint(hintSlot);
        else HideCodeHintWindow();
        return;
    }

    ComPtr<ITfContext> pctx = m_context ? m_context : ComPtr<ITfContext>(ctx);
    RECT anchor = m_anchor;
    bool gotAnchor = false;
    RunEdit(pctx.Get(), [&](TfEditCookie ec) -> HRESULT {
        ComPtr<ITfRange> range;
        if (m_composition && SUCCEEDED(m_composition->GetRange(&range))) {
            range->SetText(ec, 0, text.c_str(), static_cast<LONG>(text.size()));
            ClearAttribute(ec, pctx.Get(), range.Get());
            MoveCaretToEnd(ec, pctx.Get(), range.Get());
            ComPtr<ITfContextView> view;
            if (SUCCEEDED(pctx->GetActiveView(&view)) && view) {
                RECT rc = {0, 0, 0, 0};
                BOOL clipped = FALSE;
                if (SUCCEEDED(view->GetTextExt(ec, range.Get(), &rc, &clipped))) { anchor = rc; gotAnchor = true; }
            }
            m_composition->EndComposition(ec);
        }
        return S_OK;
    });
    m_composition.Reset();
    m_context.Reset();
    if (gotAnchor) { m_anchor = anchor; m_haveAnchor = true; }
    if (hasHintSlot) ShowCodeHint(hintSlot);
    else HideCodeHintWindow();
}

void TextService::CancelComposition(ITfContext* ctx) {
    m_composer.Clear();
    HideCandidateWindow();
    HideCodeHintWindow();
    ResetCandidatePage();
    if (!m_composition) return;
    ComPtr<ITfContext> pctx = m_context ? m_context : ComPtr<ITfContext>(ctx);
    RunEdit(pctx.Get(), [&](TfEditCookie ec) -> HRESULT {
        ComPtr<ITfRange> range;
        if (m_composition && SUCCEEDED(m_composition->GetRange(&range))) {
            range->SetText(ec, 0, L"", 0);
            ClearAttribute(ec, pctx.Get(), range.Get());
            m_composition->EndComposition(ec);
        }
        return S_OK;
    });
    m_composition.Reset();
    m_context.Reset();
}

void TextService::InsertTextNow(ITfContext* ctx, const std::wstring& text) {
    if (!ctx || text.empty()) return;
    ComPtr<ITfContext> pctx = ctx;
    RunEdit(ctx, [&](TfEditCookie ec) -> HRESULT {
        ComPtr<ITfInsertAtSelection> ias;
        if (FAILED(pctx.As(&ias))) return E_FAIL;
        ComPtr<ITfRange> range;
        if (FAILED(ias->InsertTextAtSelection(ec, 0, text.c_str(), static_cast<LONG>(text.size()), &range)) || !range)
            return E_FAIL;
        MoveCaretToEnd(ec, pctx.Get(), range.Get());
        return S_OK;
    });
}

// ---------------------------------------------------------------------------
// 候選窗
// ---------------------------------------------------------------------------
void TextService::ResetCandidatePage() {
    m_page = 0;
    m_pageFollowSelection = true;
}

void TextService::HideCandidateWindow() { m_candWin.Hide(); }

void TextService::HideCodeHintWindow() { m_hintWin.Hide(); }

void TextService::ShowCodeHint(const cj::Composer::SlotHint& slot) {
    if (!m_quick || !m_settings.quickCodeHint || !m_haveAnchor) {
        HideCodeHintWindow();
        return;
    }
    const cj::Dictionary& dict = GetDictionary();
    std::string code = dict.LookupCode(slot.ch, m_settings.cangjieVersion, slot.typedCode);
    if (code.empty()) {
        HideCodeHintWindow();
        return;
    }
    std::u32string rads = cj::Composer::Radicals(code);
    if (rads.empty()) {
        HideCodeHintWindow();
        return;
    }
    std::vector<CodeHintWindow::Entry> entries = {{ToWide(std::u32string(1, slot.ch)), ToWide(rads)}};
    RECT candRect = {};
    const RECT* avoid = m_candWin.GetRect(&candRect) ? &candRect : nullptr;
    m_hintWin.Show(m_anchor, avoid, entries);
}

void TextService::UpdateCandidateWindow() {
    if (!m_haveAnchor || m_composer.Empty()) { HideCandidateWindow(); return; }

    std::vector<char32_t> cands;
    int selected = -1;       // 在整份候選清單中的索引
    if (!m_composer.Pending().empty()) {
        cands = m_composer.PendingCandidates();        // 正在打的碼: 顯示完全相符的字
    } else {
        cands = m_composer.ActiveCandidates();        // 否則顯示作用中字槽的候選字
        selected = static_cast<int>(m_composer.ActiveChosenIndex());
    }
    if (cands.empty()) { HideCandidateWindow(); return; }

    const size_t kPageSize = static_cast<size_t>(m_settings.candPerPage);
    int pageCount = static_cast<int>((cands.size() + kPageSize - 1) / kPageSize);
    if (m_pageFollowSelection && selected >= 0) m_page = selected / static_cast<int>(kPageSize);
    if (m_page >= pageCount) m_page = pageCount - 1;
    if (m_page < 0) m_page = 0;

    size_t begin = static_cast<size_t>(m_page) * kPageSize;
    size_t end = std::min(cands.size(), begin + kPageSize);
    std::vector<std::wstring> items;
    for (size_t i = begin; i < end; ++i) items.push_back(ToWide(std::u32string(1, cands[i])));

    int selInPage = -1;
    if (selected >= static_cast<int>(begin) && selected < static_cast<int>(end)) selInPage = selected - static_cast<int>(begin);

    m_candWin.Show(m_anchor, items, selInPage, m_page, pageCount);
}
