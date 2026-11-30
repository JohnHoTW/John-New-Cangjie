// Copyright (c) 2026 醬倉頡 作者 (Jiang Cangjie authors)
// Free software, released under the MIT License (see LICENSE).
// 免費軟體:任何人、組織、公司皆可免費使用、修改與散布。
#include "UpdateCheck.h"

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
#include <winhttp.h>

#include <vector>

#include "../tsf/Version.h"

// ---------------------------------------------------------------------------
// 更新來源: GitHub 倉庫 JohnHoTw/John-New-Cangjie(必須是公開倉庫)
//   查詢最新版本: https://api.github.com/repos/JohnHoTw/John-New-Cangjie/releases/latest
//   下載安裝檔:   https://github.com/JohnHoTw/John-New-Cangjie/releases/latest/download/CangjieIME-Setup.exe
// 每個 Release 都必須附上檔名固定為 CangjieIME-Setup.exe 的安裝檔,「latest/download」才會指到它。
// ---------------------------------------------------------------------------
static const wchar_t kLatestReleaseApi[] = L"https://api.github.com/repos/JohnHoTw/John-New-Cangjie/releases/latest";
static const wchar_t kInstallerUrl[] =
    L"https://github.com/JohnHoTw/John-New-Cangjie/releases/latest/download/CangjieIME-Setup.exe";

std::wstring Utf8ToWide(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), &w[0], n);
    return w;
}

static bool HttpGet(const std::wstring& url, std::string* body, DWORD* status, DWORD* lastError) {
    *status = 0;
    *lastError = 0;
    wchar_t host[256] = {0}, path[2048] = {0}, extra[2048] = {0};
    URL_COMPONENTSW uc = {};
    uc.dwStructSize = sizeof(uc);
    uc.lpszHostName = host;
    uc.dwHostNameLength = 256;
    uc.lpszUrlPath = path;
    uc.dwUrlPathLength = 2048;
    uc.lpszExtraInfo = extra;
    uc.dwExtraInfoLength = 2048;
    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &uc)) { *lastError = GetLastError(); return false; }
    std::wstring fullPath = std::wstring(uc.lpszUrlPath, uc.dwUrlPathLength) + std::wstring(uc.lpszExtraInfo, uc.dwExtraInfoLength);
    if (fullPath.empty()) fullPath = L"/";

    // GitHub API 要求有 User-Agent
    HINTERNET ses = WinHttpOpen(L"JiangCangjie/" JC_VERSION_STR, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME,
                                WINHTTP_NO_PROXY_BYPASS, 0);
    if (!ses) { *lastError = GetLastError(); return false; }
    WinHttpSetTimeouts(ses, 8000, 8000, 8000, 8000);
    bool ok = false;
    HINTERNET con = WinHttpConnect(ses, host, uc.nPort, 0);
    HINTERNET req = con ? WinHttpOpenRequest(con, L"GET", fullPath.c_str(), nullptr, WINHTTP_NO_REFERER,
                                             WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE)
                        : nullptr;
    if (req) {
        static const wchar_t kHeaders[] =
            L"Accept: application/vnd.github+json\r\nX-GitHub-Api-Version: 2022-11-28\r\nCache-Control: no-cache\r\n";
        if (WinHttpSendRequest(req, kHeaders, static_cast<DWORD>(-1L), WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
            WinHttpReceiveResponse(req, nullptr)) {
            DWORD code = 0, size = sizeof(code);
            WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX,
                                &code, &size, WINHTTP_NO_HEADER_INDEX);
            *status = code;
            body->clear();
            for (;;) {
                DWORD avail = 0;
                if (!WinHttpQueryDataAvailable(req, &avail) || avail == 0) break;
                std::vector<char> buf(avail);
                DWORD got = 0;
                if (!WinHttpReadData(req, buf.data(), avail, &got) || got == 0) break;
                body->append(buf.data(), got);
                if (body->size() > 512 * 1024) break;   // Release 資料不會這麼大;避免讀到巨大內容
            }
            ok = true;
        } else {
            *lastError = GetLastError();
        }
        WinHttpCloseHandle(req);
    } else {
        *lastError = GetLastError();
    }
    if (con) WinHttpCloseHandle(con);
    WinHttpCloseHandle(ses);
    return ok;
}

UpdateResult CheckForUpdate() {
    UpdateResult r;
    r.pageUrl = kInstallerUrl;

    std::string body;
    DWORD status = 0, err = 0;
    if (!HttpGet(kLatestReleaseApi, &body, &status, &err)) {
        r.status = UpdateStatus::NetworkError;
        r.detail = L"無法連線到 GitHub(錯誤碼 " + std::to_wstring(err) + L")。\n請檢查網路連線,稍後再試。";
        return r;
    }
    if (status == 404) {
        r.status = UpdateStatus::NetworkError;
        r.detail = L"GitHub 倉庫還沒有發佈任何版本(Release),或倉庫不是公開的。";
        return r;
    }
    if (status == 403 || status == 429) {
        r.status = UpdateStatus::NetworkError;
        r.detail = L"GitHub 暫時限制了查詢次數,請過一段時間再試。";
        return r;
    }
    if (status != 200) {
        r.status = UpdateStatus::NetworkError;
        r.detail = L"GitHub 回應 HTTP " + std::to_wstring(status) + L"。請稍後再試。";
        return r;
    }
    std::string why;
    if (!cj::ParseGitHubRelease(body, &r.info, &why)) {
        r.status = UpdateStatus::BadFormat;
        r.detail = L"讀到的 Release 資料格式不正確(" + Utf8ToWide(why) +
                   L")。\n請確認最新 Release 的標籤是版本號,例如 v1.3.0。";
        return r;
    }
    r.status = cj::CompareVersions(r.info.version, JC_VERSION_NARROW) > 0 ? UpdateStatus::NewVersion : UpdateStatus::UpToDate;
    return r;
}
