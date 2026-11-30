// Copyright (c) 2026 醬倉頡 作者 (Jiang Cangjie authors)
// Free software, released under the MIT License (see LICENSE).
// 免費軟體:任何人、組織、公司皆可免費使用、修改與散布。
// 共用宣告: GUID、DLL 實體控制代碼、DLL 參考計數、資料檔路徑
#pragma once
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
#include <msctf.h>
#include <filesystem>

// 輸入法本體 CLSID
extern const CLSID c_clsidCangjieTextService;
// 輸入法設定檔(語言設定檔)GUID
extern const GUID c_guidProfile;
// 第二個輸入法設定檔: 「醬倉頡 簡易」(只打首尾碼)。同一個 CLSID,Windows 鍵盤清單會多一個項目
extern const GUID c_guidProfileQuick;
// 組字串顯示屬性: 一般輸入(底線)、作用中字槽(粗底線+底色)
extern const GUID c_guidDisplayAttrInput;
extern const GUID c_guidDisplayAttrActive;
// 中/英切換熱鍵(Ctrl+Space)
extern const GUID c_guidPreservedKeyToggle;
// Windows 8+ 系統匣「輸入模式」圖示的語言列項目 GUID(GUID_LBI_INPUTMODE;SDK 標頭不一定有宣告,所以自己定義)
extern const GUID c_guidLbiInputMode;

#define TEXTSERVICE_DESC L"醬倉頡"
#define TEXTSERVICE_DESC_QUICK L"醬倉頡 簡易"
#define TEXTSERVICE_LANGID MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_TRADITIONAL)

extern HINSTANCE g_hInst;

void DllAddRef();
void DllRelease();
long DllRefCount();

// DLL 所在資料夾(cangjie5.txt / cangjie3.txt / phrases.txt 放在同一個資料夾)
std::filesystem::path ModuleDir();
