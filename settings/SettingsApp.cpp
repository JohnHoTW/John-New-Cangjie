// Copyright (c) 2026 醬倉頡 作者 (Jiang Cangjie authors)
// Free software, released under the MIT License (see LICENSE).
// 免費軟體:任何人、組織、公司皆可免費使用、修改與散布。
// 醬倉頡 設定程式
//   CangjieSettings.exe            開啟設定視窗
//   CangjieSettings.exe /enable    把輸入法加入目前使用者的輸入法清單(安裝時由安裝程式呼叫)
//   CangjieSettings.exe /disable   從目前使用者的輸入法清單移除(解除安裝時呼叫)
//   CangjieSettings.exe /update    檢查 GitHub 上有沒有新版(系統匣選單呼叫;一定會顯示結果)
//   CangjieSettings.exe /autoupdate 背景檢查更新(每週一次由輸入法啟動;有新版才顯示提示)
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commctrl.h>
#include <msctf.h>
#include <wrl/client.h>
#include <algorithm>
#include <memory>
#include <string>

#include "../tsf/Globals.h"
#include "../tsf/Settings.h"
#include "../tsf/Version.h"
#include "UpdateCheck.h"

#ifdef _MSC_VER
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#endif

using Microsoft::WRL::ComPtr;

// ===========================================================================
// /enable  /disable
// ===========================================================================
static std::wstring ProfileString(const GUID& profileGuid, bool withHexPrefix) {
    wchar_t clsid[64], prof[64];
    StringFromGUID2(c_clsidCangjieTextService, clsid, 64);
    StringFromGUID2(profileGuid, prof, 64);
    std::wstring s = withHexPrefix ? L"0x0404:" : L"0404:";
    return s + clsid + prof;
}

// input.dll 的 InstallLayoutOrTip: 讓「Windows 設定 > 語言與區域 > 鍵盤」清單看得到這個輸入法
static bool CallInstallLayoutOrTip(const GUID& profileGuid, bool uninstall) {
    typedef BOOL(WINAPI * PFN)(LPCWSTR, DWORD);
    HMODULE h = LoadLibraryW(L"input.dll");
    if (!h) return false;
    PFN fn = reinterpret_cast<PFN>(GetProcAddress(h, "InstallLayoutOrTip"));
    bool ok = false;
    if (fn) {
        const DWORD flags = uninstall ? 1 /*ILOT_UNINSTALL*/ : 0;
        ok = fn(ProfileString(profileGuid, false).c_str(), flags) != FALSE;
        if (!ok) ok = fn(ProfileString(profileGuid, true).c_str(), flags) != FALSE;
    }
    FreeLibrary(h);
    return ok;
}

static int RunEnableDisable(bool enable) {
    HRESULT hrInit = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    ComPtr<ITfInputProcessorProfiles> profiles;
    if (SUCCEEDED(CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_INPROC_SERVER,
                                   IID_PPV_ARGS(&profiles)))) {
        // 兩個設定檔都處理: 「醬倉頡」與「醬倉頡 簡易」
        profiles->EnableLanguageProfile(c_clsidCangjieTextService, TEXTSERVICE_LANGID, c_guidProfile,
                                        enable ? TRUE : FALSE);
        profiles->EnableLanguageProfile(c_clsidCangjieTextService, TEXTSERVICE_LANGID, c_guidProfileQuick,
                                        enable ? TRUE : FALSE);
    }
    bool ok = CallInstallLayoutOrTip(c_guidProfile, !enable);
    ok = CallInstallLayoutOrTip(c_guidProfileQuick, !enable) && ok;
    profiles.Reset();
    if (SUCCEEDED(hrInit)) CoUninitialize();
    return ok ? 0 : 1;
}

// ===========================================================================
// 設定視窗
// ===========================================================================
enum : int {
    ID_DEFMODE = 101, ID_PUNCT, ID_TOGGLE, ID_PERPAGE, ID_SPACE, ID_SMART, ID_FONT, ID_FONTSIZE, ID_VERSION, ID_LEARN, ID_CLEARHIST, ID_UPDATE, ID_AUTOUPDATE, ID_QUICKHINT,
    ID_OK = 201, ID_CANCEL, ID_APPLY, ID_RESET
};

static const UINT WM_UPDATE_DONE = WM_APP + 1;
static HFONT g_uiFont = nullptr;
static int g_dpi = 96;
static int S(int v) { return MulDiv(v, g_dpi, 96); }

static HWND Make(HWND parent, const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int w, int h, int id,
                 DWORD exStyle = 0) {
    HWND c = CreateWindowExW(exStyle, cls, text, WS_CHILD | WS_VISIBLE | style, S(x), S(y), S(w), S(h), parent,
                             reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
    if (c && g_uiFont) SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(g_uiFont), TRUE);
    return c;
}

static HWND MakeCombo(HWND parent, int x, int y, int w, int id, const wchar_t* const* items, int count, bool editable) {
    HWND c = Make(parent, L"COMBOBOX", L"",
                  WS_TABSTOP | WS_VSCROLL | (editable ? CBS_DROPDOWN : CBS_DROPDOWNLIST), x, y, w, 200, id);
    for (int i = 0; i < count; ++i) SendMessageW(c, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(items[i]));
    return c;
}

static const wchar_t* kVersions[] = {L"三代倉頡", L"五代倉頡"};
static const int kVersionValues[] = {3, 5};
static const wchar_t* kModes[] = {L"中文模式", L"英文模式"};
static const wchar_t* kPuncts[] = {L"全形(，。)", L"半形(,.)"};
static const wchar_t* kToggles[] = {L"單獨按一下 Shift", L"Ctrl + 空白鍵", L"Shift 或 Ctrl + 空白鍵", L"不使用"};
static const int kToggleValues[] = {1, 2, 3, 0};
static const wchar_t* kPerPage[] = {L"5", L"7", L"9"};
static const int kPerPageValues[] = {5, 7, 9};
static const wchar_t* kFonts[] = {L"Microsoft JhengHei UI", L"微軟正黑體", L"新細明體", L"標楷體", L"Segoe UI"};
static const wchar_t* kSizes[] = {L"10", L"12", L"14", L"16", L"18", L"20", L"24"};

static void ToControls(HWND hwnd, const Settings& s) {
    SendDlgItemMessageW(hwnd, ID_VERSION, CB_SETCURSEL, s.cangjieVersion == 5 ? 1 : 0, 0);
    SendDlgItemMessageW(hwnd, ID_DEFMODE, CB_SETCURSEL, s.defaultEnglish ? 1 : 0, 0);
    SendDlgItemMessageW(hwnd, ID_PUNCT, CB_SETCURSEL, s.fullWidthPunct ? 0 : 1, 0);
    int ti = 0;
    for (int i = 0; i < 4; ++i) if (kToggleValues[i] == s.toggleKey) ti = i;
    SendDlgItemMessageW(hwnd, ID_TOGGLE, CB_SETCURSEL, ti, 0);
    int pi = 2;
    for (int i = 0; i < 3; ++i) if (kPerPageValues[i] == s.candPerPage) pi = i;
    SendDlgItemMessageW(hwnd, ID_PERPAGE, CB_SETCURSEL, pi, 0);
    SendDlgItemMessageW(hwnd, ID_SPACE, BM_SETCHECK, s.spaceCycles ? BST_CHECKED : BST_UNCHECKED, 0);
    SendDlgItemMessageW(hwnd, ID_SMART, BM_SETCHECK, s.smartRevise ? BST_CHECKED : BST_UNCHECKED, 0);
    SendDlgItemMessageW(hwnd, ID_LEARN, BM_SETCHECK, s.learnHistory ? BST_CHECKED : BST_UNCHECKED, 0);
    SendDlgItemMessageW(hwnd, ID_QUICKHINT, BM_SETCHECK, s.quickCodeHint ? BST_CHECKED : BST_UNCHECKED, 0);
    SendDlgItemMessageW(hwnd, ID_AUTOUPDATE, BM_SETCHECK, s.autoUpdateCheck ? BST_CHECKED : BST_UNCHECKED, 0);
    SetDlgItemTextW(hwnd, ID_FONT, s.fontName.c_str());
    SetDlgItemTextW(hwnd, ID_FONTSIZE, std::to_wstring(s.fontSize).c_str());
}

static Settings FromControls(HWND hwnd) {
    Settings s;
    int vi = static_cast<int>(SendDlgItemMessageW(hwnd, ID_VERSION, CB_GETCURSEL, 0, 0));
    s.cangjieVersion = (vi >= 0 && vi < 2) ? kVersionValues[vi] : 3;
    s.defaultEnglish = SendDlgItemMessageW(hwnd, ID_DEFMODE, CB_GETCURSEL, 0, 0) == 1;
    s.fullWidthPunct = SendDlgItemMessageW(hwnd, ID_PUNCT, CB_GETCURSEL, 0, 0) != 1;
    int ti = static_cast<int>(SendDlgItemMessageW(hwnd, ID_TOGGLE, CB_GETCURSEL, 0, 0));
    s.toggleKey = (ti >= 0 && ti < 4) ? kToggleValues[ti] : 3;
    int pi = static_cast<int>(SendDlgItemMessageW(hwnd, ID_PERPAGE, CB_GETCURSEL, 0, 0));
    s.candPerPage = (pi >= 0 && pi < 3) ? kPerPageValues[pi] : 9;
    s.spaceCycles = SendDlgItemMessageW(hwnd, ID_SPACE, BM_GETCHECK, 0, 0) == BST_CHECKED;
    s.smartRevise = SendDlgItemMessageW(hwnd, ID_SMART, BM_GETCHECK, 0, 0) == BST_CHECKED;
    s.learnHistory = SendDlgItemMessageW(hwnd, ID_LEARN, BM_GETCHECK, 0, 0) == BST_CHECKED;
    s.quickCodeHint = SendDlgItemMessageW(hwnd, ID_QUICKHINT, BM_GETCHECK, 0, 0) == BST_CHECKED;
    s.autoUpdateCheck = SendDlgItemMessageW(hwnd, ID_AUTOUPDATE, BM_GETCHECK, 0, 0) == BST_CHECKED;
    wchar_t buf[128] = {0};
    GetDlgItemTextW(hwnd, ID_FONT, buf, 127);
    if (buf[0]) s.fontName = buf;
    GetDlgItemTextW(hwnd, ID_FONTSIZE, buf, 127);
    int sz = _wtoi(buf);
    s.fontSize = std::min(48, std::max(8, sz ? sz : 14));
    return s;
}

// 顯示檢查更新的結果。interactive = false(背景自動檢查)時,只有「有新版」才會出現視窗。
static void ShowUpdateResult(HWND owner, const UpdateResult& r, bool interactive) {
    const wchar_t* kTitle = L"醬倉頡 檢查更新";
    switch (r.status) {
        case UpdateStatus::NewVersion: {
            std::wstring msg = L"醬倉頡有新版本!\n\n目前版本:" JC_VERSION_STR L"\n最新版本:" + Utf8ToWide(r.info.version);
            if (!r.info.notes.empty()) {
                std::wstring notes = Utf8ToWide(r.info.notes);
                if (notes.size() > 600) notes = notes.substr(0, 600) + L"…";   // GitHub 的說明可能很長,只顯示前面一段
                msg += L"\n\n更新內容:\n" + notes;
            }
            msg += L"\n\n要下載新版安裝檔嗎?\n(會用瀏覽器開始下載,下載完成後執行安裝檔即可)";
            if (MessageBoxW(owner, msg.c_str(), kTitle, MB_YESNO | MB_ICONINFORMATION | MB_SETFOREGROUND) == IDYES) {
                // 只開啟 http/https 網址(用預設瀏覽器下載安裝檔),由使用者自己執行安裝
                if (_wcsnicmp(r.pageUrl.c_str(), L"https://", 8) == 0 || _wcsnicmp(r.pageUrl.c_str(), L"http://", 7) == 0)
                    ShellExecuteW(nullptr, L"open", r.pageUrl.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            }
            break;
        }
        case UpdateStatus::UpToDate:
            if (interactive)
                MessageBoxW(owner, L"目前已是最新版本(" JC_VERSION_STR L")。", kTitle, MB_OK | MB_ICONINFORMATION | MB_SETFOREGROUND);
            break;
        default:
            if (interactive) MessageBoxW(owner, r.detail.c_str(), kTitle, MB_OK | MB_ICONWARNING | MB_SETFOREGROUND);
            break;
    }
}

static DWORD WINAPI UpdateThread(LPVOID param) {
    HWND hwnd = static_cast<HWND>(param);
    auto* r = new UpdateResult(CheckForUpdate());
    if (!PostMessageW(hwnd, WM_UPDATE_DONE, 0, reinterpret_cast<LPARAM>(r))) delete r;
    return 0;
}

static bool Apply(HWND hwnd) {
    if (SaveSettings(FromControls(hwnd))) return true;
    MessageBoxW(hwnd, L"無法儲存設定。", L"醬倉頡 設定", MB_OK | MB_ICONERROR);
    return false;
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE: {
            Make(hwnd, L"BUTTON", L"一般", BS_GROUPBOX, 10, 8, 400, 174, 0);
            Make(hwnd, L"STATIC", L"倉頡版本:", 0, 26, 32, 130, 20, 0);
            MakeCombo(hwnd, 170, 28, 220, ID_VERSION, kVersions, 2, false);
            Make(hwnd, L"STATIC", L"預設輸入模式:", 0, 26, 62, 130, 20, 0);
            MakeCombo(hwnd, 170, 58, 220, ID_DEFMODE, kModes, 2, false);
            Make(hwnd, L"STATIC", L"標點符號:", 0, 26, 92, 130, 20, 0);
            MakeCombo(hwnd, 170, 88, 220, ID_PUNCT, kPuncts, 2, false);
            Make(hwnd, L"STATIC", L"簡易(只打首尾碼)請在 Windows 切換:按 Win+空白鍵,選「醬倉頡 簡易」", SS_LEFT, 26, 120, 370, 28, 0);
            Make(hwnd, L"BUTTON", L"簡易模式顯示完整倉頡碼(方便記憶字根)", BS_AUTOCHECKBOX | WS_TABSTOP, 26, 152, 370, 22, ID_QUICKHINT);

            Make(hwnd, L"BUTTON", L"按鍵", BS_GROUPBOX, 10, 188, 400, 116, 0);
            Make(hwnd, L"STATIC", L"中/英切換鍵:", 0, 26, 212, 130, 20, 0);
            MakeCombo(hwnd, 170, 208, 220, ID_TOGGLE, kToggles, 4, false);
            Make(hwnd, L"STATIC", L"每頁候選字數:", 0, 26, 242, 130, 20, 0);
            MakeCombo(hwnd, 170, 238, 220, ID_PERPAGE, kPerPage, 3, false);
            Make(hwnd, L"BUTTON", L"沒有待輸入碼時,空白鍵換下一個候選字", BS_AUTOCHECKBOX | WS_TABSTOP, 26, 272, 370, 22, ID_SPACE);

            Make(hwnd, L"BUTTON", L"智慧選字與選字記錄", BS_GROUPBOX, 10, 310, 400, 88, 0);
            Make(hwnd, L"BUTTON", L"後面的字回頭修正前面的字(關閉 = 傳統倉頡)", BS_AUTOCHECKBOX | WS_TABSTOP, 26, 332, 370, 22, ID_SMART);
            Make(hwnd, L"BUTTON", L"記住選字習慣(常選的字排在前面)", BS_AUTOCHECKBOX | WS_TABSTOP, 26, 362, 255, 22, ID_LEARN);
            Make(hwnd, L"BUTTON", L"清除記錄", BS_PUSHBUTTON | WS_TABSTOP, 292, 359, 106, 26, ID_CLEARHIST);

            Make(hwnd, L"BUTTON", L"外觀", BS_GROUPBOX, 10, 404, 400, 54, 0);
            Make(hwnd, L"STATIC", L"字型:", 0, 26, 428, 44, 20, 0);
            MakeCombo(hwnd, 72, 424, 170, ID_FONT, kFonts, 5, true);
            Make(hwnd, L"STATIC", L"大小(pt):", 0, 252, 428, 62, 20, 0);
            MakeCombo(hwnd, 316, 424, 76, ID_FONTSIZE, kSizes, 7, true);

            Make(hwnd, L"BUTTON", L"更新", BS_GROUPBOX, 10, 464, 400, 56, 0);
            Make(hwnd, L"BUTTON", L"每週自動檢查一次更新", BS_AUTOCHECKBOX | WS_TABSTOP, 26, 488, 255, 22, ID_AUTOUPDATE);
            Make(hwnd, L"BUTTON", L"立即檢查更新", BS_PUSHBUTTON | WS_TABSTOP, 282, 484, 116, 26, ID_UPDATE);

            Make(hwnd, L"BUTTON", L"還原預設值", BS_PUSHBUTTON | WS_TABSTOP, 10, 530, 100, 28, ID_RESET);
            Make(hwnd, L"BUTTON", L"確定", BS_DEFPUSHBUTTON | WS_TABSTOP, 168, 530, 76, 28, ID_OK);
            Make(hwnd, L"BUTTON", L"取消", BS_PUSHBUTTON | WS_TABSTOP, 250, 530, 76, 28, ID_CANCEL);
            Make(hwnd, L"BUTTON", L"套用", BS_PUSHBUTTON | WS_TABSTOP, 332, 530, 78, 28, ID_APPLY);
            Make(hwnd, L"STATIC", L"醬倉頡 v" JC_VERSION_STR L"  Copyright (c) 2026 醬倉頡 作者\n免費軟體(MIT 授權),任何人、組織、公司皆可免費使用", SS_CENTER, 10, 566, 400, 38, 0);
            ToControls(hwnd, LoadSettings());
            return 0;
        }
        case WM_COMMAND:
            switch (LOWORD(wp)) {
                case ID_OK: if (Apply(hwnd)) DestroyWindow(hwnd); return 0;
                case ID_APPLY: Apply(hwnd); return 0;
                case ID_CANCEL: DestroyWindow(hwnd); return 0;
                case ID_RESET: ToControls(hwnd, Settings()); return 0;
                case ID_UPDATE: {
                    HWND btn = GetDlgItem(hwnd, ID_UPDATE);
                    EnableWindow(btn, FALSE);
                    SetWindowTextW(btn, L"檢查中...");
                    HANDLE th = CreateThread(nullptr, 0, UpdateThread, hwnd, 0, nullptr);
                    if (th) CloseHandle(th);
                    else { EnableWindow(btn, TRUE); SetWindowTextW(btn, L"立即檢查更新"); }
                    return 0;
                }
                case ID_CLEARHIST:
                    if (MessageBoxW(hwnd, L"要清除所有選字記錄嗎?\n清除後,候選字會回到預設順序。", L"醬倉頡 設定",
                                    MB_YESNO | MB_ICONQUESTION) == IDYES) {
                        if (ClearHistoryFile()) MessageBoxW(hwnd, L"已清除選字記錄。", L"醬倉頡 設定", MB_OK | MB_ICONINFORMATION);
                        else MessageBoxW(hwnd, L"無法清除選字記錄(檔案可能正被使用)。", L"醬倉頡 設定", MB_OK | MB_ICONWARNING);
                    }
                    return 0;
            }
            break;
        case WM_UPDATE_DONE: {
            std::unique_ptr<UpdateResult> r(reinterpret_cast<UpdateResult*>(lp));
            HWND btn = GetDlgItem(hwnd, ID_UPDATE);
            if (btn) { EnableWindow(btn, TRUE); SetWindowTextW(btn, L"立即檢查更新"); }
            ShowUpdateResult(hwnd, *r, true);
            return 0;
        }
        case WM_CLOSE:
            DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR cmdLine, int) {
    std::wstring cmd = cmdLine ? cmdLine : L"";
    if (cmd.find(L"/enable") != std::wstring::npos) return RunEnableDisable(true);
    if (cmd.find(L"/disable") != std::wstring::npos) return RunEnableDisable(false);
    if (cmd.find(L"/autoupdate") != std::wstring::npos) {
        // 背景自動檢查: 同一時間只跑一個;只有「有新版,且這個版本還沒提示過」才會顯示視窗
        HANDLE once = CreateMutexW(nullptr, TRUE, L"Local\\JiangCangjieAutoUpdate");
        if (!once || GetLastError() == ERROR_ALREADY_EXISTS) return 0;
        SetLastUpdateCheck(NowFileTime());
        UpdateResult r = CheckForUpdate();
        if (r.status == UpdateStatus::NewVersion && GetLastNotifiedVersion() != Utf8ToWide(r.info.version)) {
            SetLastNotifiedVersion(Utf8ToWide(r.info.version));
            ShowUpdateResult(nullptr, r, false);
        }
        return 0;
    }
    if (cmd.find(L"/update") != std::wstring::npos) {
        UpdateResult r = CheckForUpdate();
        ShowUpdateResult(nullptr, r, true);
        return 0;
    }

    SetProcessDPIAware();
    HDC dc = GetDC(nullptr);
    g_dpi = GetDeviceCaps(dc, LOGPIXELSX);
    ReleaseDC(nullptr, dc);

    INITCOMMONCONTROLSEX icc = {sizeof(icc), ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&icc);

    NONCLIENTMETRICSW ncm = {};
    ncm.cbSize = sizeof(ncm);
    if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0)) g_uiFont = CreateFontIndirectW(&ncm.lfMessageFont);

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    wc.lpszClassName = L"JiangCangjieSettings";
    wc.hIcon = LoadIconW(hInst, MAKEINTRESOURCEW(1));
    RegisterClassExW(&wc);

    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT rc = {0, 0, S(420), S(614)};
    AdjustWindowRect(&rc, style, FALSE);
    int w = rc.right - rc.left, h = rc.bottom - rc.top;
    int x = (GetSystemMetrics(SM_CXSCREEN) - w) / 2, y = (GetSystemMetrics(SM_CYSCREEN) - h) / 2;
    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"醬倉頡 設定", style, x, y, w, h, nullptr, nullptr, hInst, nullptr);
    if (!hwnd) return 1;
    ShowWindow(hwnd, SW_SHOW);

    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) {
        if (!IsDialogMessageW(hwnd, &m)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }
    if (g_uiFont) DeleteObject(g_uiFont);
    return 0;
}
