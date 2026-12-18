// Copyright (c) 2026 醬倉頡 作者 (Jiang Cangjie authors)
// Free software, released under the MIT License (see LICENSE).
// 免費軟體:任何人、組織、公司皆可免費使用、修改與散布。
// 倉頡碼提示浮窗: 簡易模式使用時,在游標旁顯示輸出字的完整倉頡字根,幫助使用者記憶字碼
#pragma once
#include "Globals.h"
#include <string>
#include <vector>

class CodeHintWindow {
public:
    struct Entry {
        std::wstring ch;
        std::wstring radicals;
    };

    CodeHintWindow() = default;
    ~CodeHintWindow() { Destroy(); }
    CodeHintWindow(const CodeHintWindow&) = delete;
    CodeHintWindow& operator=(const CodeHintWindow&) = delete;

    bool Create();
    void Destroy();
    void SetFont(const std::wstring& name, int pt);

    // anchor: 組字串/游標位置;avoidRect: 若候選窗同時顯示,傳入其螢幕矩形以免重疊(否則傳 nullptr)
    void Show(const RECT& anchor, const RECT* avoidRect, const std::vector<Entry>& entries);
    void Hide();
    bool IsVisible() const { return visible_; }

private:
    struct PlacedEntry {
        size_t index = 0;
        int x = 0, y = 0;
        int chW = 0, h = 0;
        bool drawSep = false;
        int sepX = 0;
    };

    static LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
    void RebuildFonts();
    void Layout(HDC hdc, int maxContentWidth);
    void Paint(HDC hdc);

    HWND hwnd_ = nullptr;
    std::wstring fontName_ = L"Microsoft JhengHei UI";
    int fontPt_ = 14;
    HFONT fontChar_ = nullptr;
    HFONT fontCode_ = nullptr;
    bool visible_ = false;

    std::vector<Entry> entries_;
    std::vector<PlacedEntry> placed_;
    int width_ = 0, height_ = 0;
};
