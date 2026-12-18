// Copyright (c) 2026 醬倉頡 作者 (Jiang Cangjie authors)
// Free software, released under the MIT License (see LICENSE).
// 免費軟體:任何人、組織、公司皆可免費使用、修改與散布。
// 候選字視窗: 不搶焦點的置頂小視窗,顯示在組字串下方
#pragma once
#include "Globals.h"
#include <string>
#include <vector>

class CandidateWindow {
public:
    CandidateWindow() = default;
    ~CandidateWindow() { Destroy(); }
    CandidateWindow(const CandidateWindow&) = delete;
    CandidateWindow& operator=(const CandidateWindow&) = delete;

    bool Create();
    void Destroy();
    // 設定候選字字型(名稱、pt 大小);已建立視窗時會立即重建字型
    void SetFont(const std::wstring& name, int pt);

    // items: 本頁的候選字(第 1 個編號為 1);selected: 本頁中被選中的索引(-1 = 無)
    void Show(const RECT& anchor, const std::vector<std::wstring>& items, int selected, int page, int pageCount);
    void Hide();
    bool IsVisible() const { return visible_; }
    bool GetRect(RECT* out) const;

private:
    static LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
    void RebuildFonts();
    void Layout(HDC hdc);
    void Paint(HDC hdc);

    HWND hwnd_ = nullptr;
    std::wstring fontName_ = L"Microsoft JhengHei UI";
    int fontPt_ = 14;
    HFONT fontCand_ = nullptr;
    HFONT fontNum_ = nullptr;
    bool visible_ = false;

    std::vector<std::wstring> items_;
    std::vector<RECT> cells_;
    int selected_ = -1;
    int page_ = 0, pageCount_ = 1;
    int width_ = 0, height_ = 0;
};
