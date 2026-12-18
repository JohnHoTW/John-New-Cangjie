// Copyright (c) 2026 醬倉頡 作者 (Jiang Cangjie authors)
// Free software, released under the MIT License (see LICENSE).
// 免費軟體:任何人、組織、公司皆可免費使用、修改與散布。
#include "Settings.h"
#include <windows.h>
#include <shlobj.h>

static const wchar_t kKey[] = L"Software\\JiangCangjie";

static bool ReadDword(HKEY key, const wchar_t* name, DWORD* out) {
    DWORD type = 0, size = sizeof(DWORD), v = 0;
    if (RegQueryValueExW(key, name, nullptr, &type, reinterpret_cast<BYTE*>(&v), &size) == ERROR_SUCCESS &&
        type == REG_DWORD) {
        *out = v;
        return true;
    }
    return false;
}

Settings LoadSettings() {
    Settings s;
    HKEY key;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kKey, 0, KEY_READ, &key) != ERROR_SUCCESS) return s;
    DWORD v;
    if (ReadDword(key, L"CangjieVersion", &v) && (v == 3 || v == 5)) s.cangjieVersion = static_cast<int>(v);
    if (ReadDword(key, L"DefaultEnglish", &v)) s.defaultEnglish = v != 0;
    if (ReadDword(key, L"FullWidthPunct", &v)) s.fullWidthPunct = v != 0;
    if (ReadDword(key, L"ToggleKey", &v) && v <= 3) s.toggleKey = static_cast<int>(v);
    if (ReadDword(key, L"CandPerPage", &v) && (v == 5 || v == 7 || v == 9)) s.candPerPage = static_cast<int>(v);
    if (ReadDword(key, L"SpaceCycles", &v)) s.spaceCycles = v != 0;
    if (ReadDword(key, L"SmartRevise", &v)) s.smartRevise = v != 0;
    if (ReadDword(key, L"LearnHistory", &v)) s.learnHistory = v != 0;
    if (ReadDword(key, L"QuickCodeHint", &v)) s.quickCodeHint = v != 0;
    if (ReadDword(key, L"AutoUpdateCheck", &v)) s.autoUpdateCheck = v != 0;
    if (ReadDword(key, L"FontSize", &v) && v >= 8 && v <= 48) s.fontSize = static_cast<int>(v);
    wchar_t font[64] = {0};
    DWORD size = sizeof(font) - sizeof(wchar_t), type = 0;
    if (RegQueryValueExW(key, L"FontName", nullptr, &type, reinterpret_cast<BYTE*>(font), &size) == ERROR_SUCCESS &&
        type == REG_SZ && font[0])
        s.fontName = font;
    RegCloseKey(key);
    return s;
}

static bool WriteDword(HKEY key, const wchar_t* name, DWORD v) {
    return RegSetValueExW(key, name, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&v), sizeof(v)) == ERROR_SUCCESS;
}

bool SaveSettings(const Settings& s) {
    HKEY key;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kKey, 0, nullptr, 0, KEY_WRITE, nullptr, &key, nullptr) != ERROR_SUCCESS)
        return false;
    bool ok = true;
    ok &= WriteDword(key, L"CangjieVersion", static_cast<DWORD>(s.cangjieVersion));
    ok &= WriteDword(key, L"DefaultEnglish", s.defaultEnglish);
    ok &= WriteDword(key, L"FullWidthPunct", s.fullWidthPunct);
    ok &= WriteDword(key, L"ToggleKey", static_cast<DWORD>(s.toggleKey));
    ok &= WriteDword(key, L"CandPerPage", static_cast<DWORD>(s.candPerPage));
    ok &= WriteDword(key, L"SpaceCycles", s.spaceCycles);
    ok &= WriteDword(key, L"SmartRevise", s.smartRevise);
    ok &= WriteDword(key, L"LearnHistory", s.learnHistory);
    ok &= WriteDword(key, L"QuickCodeHint", s.quickCodeHint);
    ok &= WriteDword(key, L"AutoUpdateCheck", s.autoUpdateCheck);
    ok &= WriteDword(key, L"FontSize", static_cast<DWORD>(s.fontSize));
    ok &= RegSetValueExW(key, L"FontName", 0, REG_SZ, reinterpret_cast<const BYTE*>(s.fontName.c_str()),
                         static_cast<DWORD>((s.fontName.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
    RegCloseKey(key);
    return ok;
}

std::wstring HistoryPath() {
    wchar_t base[MAX_PATH] = {0};
    if (FAILED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, SHGFP_TYPE_CURRENT, base))) return L"";
    std::wstring dir = std::wstring(base) + L"\\JiangCangjie";
    CreateDirectoryW(dir.c_str(), nullptr);   // 已存在時會失敗,沒關係
    return dir + L"\\history.txt";
}

bool ClearHistoryFile() {
    std::wstring p = HistoryPath();
    if (p.empty()) return false;
    HANDLE mutex = CreateMutexW(nullptr, FALSE, L"Local\\JiangCangjieHistory");
    if (mutex) WaitForSingleObject(mutex, 1000);
    BOOL ok = DeleteFileW(p.c_str());
    bool result = ok || GetLastError() == ERROR_FILE_NOT_FOUND;
    if (mutex) { ReleaseMutex(mutex); CloseHandle(mutex); }
    return result;
}

unsigned long long NowFileTime() {
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    return (static_cast<unsigned long long>(ft.dwHighDateTime) << 32) | ft.dwLowDateTime;
}

unsigned long long GetLastUpdateCheck() {
    HKEY key;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kKey, 0, KEY_READ, &key) != ERROR_SUCCESS) return 0;
    unsigned long long v = 0;
    DWORD type = 0, size = sizeof(v);
    if (RegQueryValueExW(key, L"LastUpdateCheck", nullptr, &type, reinterpret_cast<BYTE*>(&v), &size) != ERROR_SUCCESS ||
        type != REG_QWORD)
        v = 0;
    RegCloseKey(key);
    return v;
}

bool SetLastUpdateCheck(unsigned long long ticks) {
    HKEY key;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kKey, 0, nullptr, 0, KEY_WRITE, nullptr, &key, nullptr) != ERROR_SUCCESS)
        return false;
    bool ok = RegSetValueExW(key, L"LastUpdateCheck", 0, REG_QWORD, reinterpret_cast<const BYTE*>(&ticks),
                             sizeof(ticks)) == ERROR_SUCCESS;
    RegCloseKey(key);
    return ok;
}

std::wstring GetLastNotifiedVersion() {
    HKEY key;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kKey, 0, KEY_READ, &key) != ERROR_SUCCESS) return L"";
    wchar_t buf[64] = {0};
    DWORD size = sizeof(buf) - sizeof(wchar_t), type = 0;
    if (RegQueryValueExW(key, L"LastNotifiedVersion", nullptr, &type, reinterpret_cast<BYTE*>(buf), &size) !=
            ERROR_SUCCESS || type != REG_SZ)
        buf[0] = 0;
    RegCloseKey(key);
    return buf;
}

bool SetLastNotifiedVersion(const std::wstring& version) {
    HKEY key;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kKey, 0, nullptr, 0, KEY_WRITE, nullptr, &key, nullptr) != ERROR_SUCCESS)
        return false;
    bool ok = RegSetValueExW(key, L"LastNotifiedVersion", 0, REG_SZ, reinterpret_cast<const BYTE*>(version.c_str()),
                             static_cast<DWORD>((version.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
    RegCloseKey(key);
    return ok;
}
