// Copyright (c) 2026 醬倉頡 作者 (Jiang Cangjie authors)
// Free software, released under the MIT License (see LICENSE).
// 免費軟體:任何人、組織、公司皆可免費使用、修改與散布。
// 檢查更新邏輯測試: 版本比較、解析 GitHub Release 資料
#include <cstdio>
#include <string>
#include "../engine/update_util.h"
using namespace cj;

static int g_fail = 0;
#define CHECK(cond, msg) do { if (!(cond)) { std::printf("  FAIL: %s\n", msg); ++g_fail; } else std::printf("  ok:   %s\n", msg); } while (0)

int main() {
    std::printf(u8"[版本比較]\n");
    CHECK(CompareVersions("1.2.0", "1.1.9") > 0, "1.2.0 > 1.1.9");
    CHECK(CompareVersions("1.1.0", "1.2.0") < 0, "1.1.0 < 1.2.0");
    CHECK(CompareVersions("1.10.0", "1.9.0") > 0, u8"1.10.0 > 1.9.0(不是字串比較)");
    CHECK(CompareVersions("1.2", "1.2.0") == 0, "1.2 == 1.2.0");
    CHECK(CompareVersions("2.0", "1.99.99") > 0, "2.0 > 1.99.99");
    CHECK(CompareVersions("1.2.0-beta", "1.2.0") == 0, u8"忽略 -beta 之類的後綴");
    CHECK(CompareVersions("", "0.0.1") < 0, u8"空字串視為最舊");

    std::printf(u8"[解析 GitHub Release]\n");
    UpdateInfo u; std::string err;
    // 仿真實的 GitHub API 回應: 有巢狀的 author 物件、assets 陣列(裡面也有 name / url 之類的欄位)、含換行與引號的 body
    const char* kRelease = u8R"({
      "url": "https://api.github.com/repos/JohnHoTw/John-New-Cangjie/releases/123",
      "html_url": "https://github.com/JohnHoTw/John-New-Cangjie/releases/tag/v1.3.0",
      "id": 123,
      "author": {"login": "JohnHoTw", "id": 1, "html_url": "https://github.com/JohnHoTw", "type": "User"},
      "tag_name": "v1.3.0",
      "name": "醬倉頡 1.3.0",
      "draft": false,
      "prerelease": false,
      "assets": [{"name": "CangjieIME-Setup.exe", "tag_name": "bogus", "browser_download_url": "https://github.com/JohnHoTw/John-New-Cangjie/releases/download/v1.3.0/CangjieIME-Setup.exe"}],
      "body": "## 更新內容\r\n- 新增 \"檢查更新\"\n- 修正問題 \u2728"
    })";
    CHECK(ParseGitHubRelease(kRelease, &u, &err) && u.version == "1.3.0", u8"標籤 v1.3.0 -> 版本 1.3.0(去掉開頭的 v)");
    CHECK(u.notes == u8"## 更新內容\r\n- 新增 \"檢查更新\"\n- 修正問題 \u2728", u8"更新說明(body)的換行、引號與 \\uXXXX 都正確還原");
    CHECK(u.url == "https://github.com/JohnHoTw/John-New-Cangjie/releases/tag/v1.3.0", u8"html_url 取最上層的,不是 author 裡的");
    CHECK(ParseGitHubRelease("{\"assets\":[{\"tag_name\":\"v9.9.9\"}],\"tag_name\":\"v1.2.0\"}", &u, &err) && u.version == "1.2.0",
          u8"只讀最上層的 tag_name,不被 assets 裡的欄位誤導");
    CHECK(ParseGitHubRelease("{\"tag_name\":\"1.4.0\",\"body\":null}", &u, &err) && u.version == "1.4.0" && u.notes.empty(),
          u8"沒有 v 前綴、body 為 null 也可以");
    CHECK(ParseGitHubRelease("{\"tag_name\":\"V2.0.0\"}", &u, &err) && u.version == "2.0.0", u8"大寫 V 也可以");
    CHECK(ParseGitHubRelease("\xEF\xBB\xBF {\"tag_name\":\"v1.3.0\"}", &u, &err) && u.version == "1.3.0", u8"容許 UTF-8 BOM 與前面的空白");
    CHECK(ParseGitHubRelease("{\"tag_name\":\"v1.2.0\",\"html_url\":\"javascript:alert(1)\"}", &u, &err) && u.url.empty(),
          u8"非 http/https 的網址會被忽略");
    CHECK(!ParseGitHubRelease("{\"message\":\"Not Found\",\"documentation_url\":\"https://docs.github.com/rest\"}", &u, &err) && err == "no-version",
          u8"倉庫還沒有 Release(GitHub 回 Not Found)-> 失敗");
    CHECK(!ParseGitHubRelease("<!DOCTYPE html><html>...</html>", &u, &err) && err == "not-json", u8"拿到 HTML 網頁 -> 判定格式錯誤");
    CHECK(!ParseGitHubRelease("{\"tag_name\":\"nightly\"}", &u, &err) && err == "bad-version", u8"標籤不是版本號(例如 nightly)-> 失敗");
    CHECK(!ParseGitHubRelease("", &u, &err) && err == "empty", u8"空內容 -> 失敗");
    CHECK(!ParseGitHubRelease("{\"tag_name\":\"v1.2.0", &u, &err), u8"壞掉的 JSON(字串沒結尾)-> 失敗");

    std::printf(g_fail ? u8"\n有 %d 項失敗\n" : u8"\n全部通過\n", g_fail);
    return g_fail ? 1 : 0;
}
