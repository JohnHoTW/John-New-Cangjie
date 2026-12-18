// Copyright (c) 2026 醬倉頡 作者 (Jiang Cangjie authors)
// Free software, released under the MIT License (see LICENSE).
// 免費軟體:任何人、組織、公司皆可免費使用、修改與散布。
// 使用者設定: 輸入法 DLL 與設定程式共用,存放在 HKCU\Software\JiangCangjie
#pragma once
#include <string>

struct Settings {
    int cangjieVersion = 3;          // 倉頡版本: 3 = 三代(預設), 5 = 五代
    bool defaultEnglish = false;     // 啟動時的預設模式: false = 中文, true = 英文
    bool fullWidthPunct = true;      // 標點符號: true = 全形(，。), false = 半形(,.)
    int toggleKey = 3;               // 中/英切換鍵: bit0 = 單獨按 Shift, bit1 = Ctrl+Space(0 = 不使用)
    int candPerPage = 9;             // 每頁候選字數: 5 / 7 / 9
    bool spaceCycles = true;         // 沒有待輸入碼時,空白鍵 = 換下一個候選字
    bool autoUpdateCheck = true;     // 每週自動檢查一次更新(有新版才提示)
    bool learnHistory = true;        // 記憶選字習慣: 手動選過的字,之後排在候選窗前面
    bool smartRevise = true;         // 智慧選字: 後面的字回頭修正前面的字
    bool quickCodeHint = true;       // 簡易模式: 輸出時顯示完整倉頡字碼
    std::wstring fontName = L"Microsoft JhengHei UI";   // 候選窗字型
    int fontSize = 14;               // 候選窗字型大小(pt)

    bool ShiftToggles() const { return (toggleKey & 1) != 0; }
    bool CtrlSpaceToggles() const { return (toggleKey & 2) != 0; }
};

Settings LoadSettings();
bool SaveSettings(const Settings& s);

// 檢查更新的狀態(存在登錄檔,所有程式共用)
unsigned long long NowFileTime();                         // 現在時間(FILETIME,100 奈秒單位)
unsigned long long GetLastUpdateCheck();                  // 上次檢查的時間,0 = 從沒檢查過
bool SetLastUpdateCheck(unsigned long long ticks);
std::wstring GetLastNotifiedVersion();                    // 上次已經提示過的新版本號(同一版自動檢查只提示一次)
bool SetLastNotifiedVersion(const std::wstring& version);

// 選字記錄檔(%LOCALAPPDATA%\\JiangCangjie\\history.txt)
std::wstring HistoryPath();         // 回傳完整路徑(資料夾不存在時會建立);失敗回傳空字串
bool ClearHistoryFile();            // 刪除記錄檔
