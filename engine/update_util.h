// Copyright (c) 2026 醬倉頡 作者 (Jiang Cangjie authors)
// Free software, released under the MIT License (see LICENSE).
// 免費軟體:任何人、組織、公司皆可免費使用、修改與散布。
//
// 檢查更新用的純邏輯(版本比較、解析 GitHub Release 資料),不依賴 Windows,可在任何平台測試。
#pragma once
#include <string>

namespace cj {

struct UpdateInfo {
    std::string version;   // 例如 "1.2.0"(已去掉標籤開頭的 v)
    std::string notes;     // 更新說明(UTF-8,可為空)
    std::string url;       // Release 頁面網址(http/https,可為空)
};

// 比較兩個版本號("1.10.0" vs "1.9.0")。回傳 <0: a 較舊, 0: 相同, >0: a 較新。
// 只看以「.」分隔的數字,缺的部分當 0("1.2" == "1.2.0"),數字後面的文字(如 -beta)會被忽略。
int CompareVersions(const std::string& a, const std::string& b);

// 解析 GitHub API「releases/latest」的回應(https://api.github.com/repos/<帳號>/<倉庫>/releases/latest):
//   tag_name -> 版本號(開頭的 v / V 會去掉)   body -> 更新說明   html_url -> Release 頁面
// 只有 tag_name 是必要的。內容不是有效的 Release 資料(例如 {"message":"Not Found"} 或 HTML 網頁)回傳 false,
// 並在 error 說明原因: "empty" / "not-json" / "no-version" / "bad-version"。
bool ParseGitHubRelease(const std::string& utf8, UpdateInfo* out, std::string* error = nullptr);

}  // namespace cj
