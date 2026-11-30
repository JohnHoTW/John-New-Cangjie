// Copyright (c) 2026 醬倉頡 作者 (Jiang Cangjie authors)
// Free software, released under the MIT License (see LICENSE).
// 免費軟體:任何人、組織、公司皆可免費使用、修改與散布。
// 檢查更新: 向 GitHub 查詢最新的 Release,和目前版本比較。
#pragma once
#include <string>
#include "../engine/update_util.h"

enum class UpdateStatus { UpToDate, NewVersion, NetworkError, BadFormat };

struct UpdateResult {
    UpdateStatus status = UpdateStatus::NetworkError;
    cj::UpdateInfo info;         // UpToDate / NewVersion 時有效(版本號、更新說明)
    std::wstring pageUrl;        // 發現新版時要用瀏覽器開啟的網址(直接下載安裝檔)
    std::wstring detail;         // 失敗原因(顯示給使用者)
};

// 同步執行(逾時約 8 秒)。
UpdateResult CheckForUpdate();
std::wstring Utf8ToWide(const std::string& s);
