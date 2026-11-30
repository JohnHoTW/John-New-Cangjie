// Copyright (c) 2026 醬倉頡 作者 (Jiang Cangjie authors)
// Free software, released under the MIT License (see LICENSE).
// 免費軟體:任何人、組織、公司皆可免費使用、修改與散布。
#include "HistoryStore.h"
#include "Settings.h"

#include <string>

namespace {
// 跨行程的簡單鎖: 讀、追加、整理都在鎖內進行,避免整理檔案時漏掉別人剛追加的記錄
class FileLock {
public:
    FileLock() {
        h_ = CreateMutexW(nullptr, FALSE, L"Local\\JiangCangjieHistory");
        if (h_) WaitForSingleObject(h_, 1000);
    }
    ~FileLock() {
        if (h_) { ReleaseMutex(h_); CloseHandle(h_); }
    }
private:
    HANDLE h_;
};

bool ReadWholeFile(const std::wstring& path, std::string* out) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size;
    if (!GetFileSizeEx(f, &size) || size.QuadPart > 32 * 1024 * 1024) { CloseHandle(f); return false; }
    out->resize(static_cast<size_t>(size.QuadPart));
    DWORD got = 0;
    BOOL ok = size.QuadPart == 0 ? TRUE : ReadFile(f, &(*out)[0], static_cast<DWORD>(size.QuadPart), &got, nullptr);
    CloseHandle(f);
    if (!ok) return false;
    out->resize(got);
    return true;
}
}  // namespace

HistoryStore& HistoryStore::Instance() {
    static HistoryStore store;
    return store;
}

void HistoryStore::Refresh() {
    std::wstring path = HistoryPath();
    if (path.empty()) return;

    WIN32_FILE_ATTRIBUTE_DATA info;
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &info)) {
        // 檔案不存在(從沒記錄過,或被「清除選字記錄」刪掉)
        if (everLoaded_ && lastSize_ != 0) history_.Clear();
        lastSize_ = 0;
        lastWrite_ = {0, 0};
        everLoaded_ = true;
        return;
    }
    ULONGLONG size = (static_cast<ULONGLONG>(info.nFileSizeHigh) << 32) | info.nFileSizeLow;
    if (everLoaded_ && size == lastSize_ && CompareFileTime(&info.ftLastWriteTime, &lastWrite_) == 0) return;

    FileLock lock;
    std::string text;
    if (!ReadWholeFile(path, &text)) return;
    history_.LoadFromText(text);   // 取代記憶體中的內容(檔案裡已包含先前所有記錄)
    lastSize_ = size;
    lastWrite_ = info.ftLastWriteTime;
    everLoaded_ = true;

    // 追加式記錄檔會越來越長: 超過 5000 行就整理成「每個字一行 + 次數」
    size_t lines = 0;
    for (char c : text) if (c == '\n') ++lines;
    if (lines > 5000) {
        std::string compact = history_.ToText();
        std::wstring tmp = path + L".tmp";
        HANDLE f = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (f != INVALID_HANDLE_VALUE) {
            DWORD written = 0;
            BOOL ok = WriteFile(f, compact.data(), static_cast<DWORD>(compact.size()), &written, nullptr);
            CloseHandle(f);
            if (ok && written == compact.size()) MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING);
            else DeleteFileW(tmp.c_str());
            lastSize_ = 0;   // 檔案換過了,下次 Refresh 重新讀(內容相同,只是更短)
        }
    }
}

void HistoryStore::Append(const std::vector<cj::UserHistory::Entry>& entries) {
    if (entries.empty()) return;
    std::wstring path = HistoryPath();
    if (path.empty()) return;
    std::string text;
    for (auto& e : entries)
        text += std::to_string(e.version) + "\t" + e.code + "\t" + cj::U32ToUtf8(std::u32string(1, e.ch)) + "\t1\n";

    FileLock lock;
    HANDLE f = CreateFileW(path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return;
    DWORD written = 0;
    WriteFile(f, text.data(), static_cast<DWORD>(text.size()), &written, nullptr);
    CloseHandle(f);
    lastSize_ = 0;   // 檔案變了: 下次 Refresh 會重新讀入(與記憶體內容一致,不會重複計算)
}
