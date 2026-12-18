// Copyright (c) 2026 醬倉頡 作者 (Jiang Cangjie authors)
// Free software, released under the MIT License (see LICENSE).
// 免費軟體:任何人、組織、公司皆可免費使用、修改與散布。
#include "CandidateWindow.h"
#include <algorithm>

static const wchar_t kClassName[] = L"CangjieIME_CandidateWindow";
static bool g_classRegistered = false;

bool CandidateWindow::Create() {
    if (hwnd_) return true;
    if (!g_classRegistered) {
        WNDCLASSEXW wc = {};
        wc.cbSize = sizeof(wc);
        wc.style = CS_IME | CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = WndProc;
        wc.hInstance = g_hInst;
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        wc.lpszClassName = kClassName;
        if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return false;
        g_classRegistered = true;
    }
    RebuildFonts();
    hwnd_ = CreateWindowExW(WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, kClassName, L"", WS_POPUP | WS_BORDER,
                            0, 0, 10, 10, nullptr, nullptr, g_hInst, this);
    return hwnd_ != nullptr;
}

void CandidateWindow::RebuildFonts() {
    if (fontCand_) { DeleteObject(fontCand_); fontCand_ = nullptr; }
    if (fontNum_) { DeleteObject(fontNum_); fontNum_ = nullptr; }
    HDC screen = GetDC(nullptr);
    int dpi = GetDeviceCaps(screen, LOGPIXELSY);
    ReleaseDC(nullptr, screen);
    fontCand_ = CreateFontW(-MulDiv(fontPt_, dpi, 72), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH,
                            fontName_.c_str());
    fontNum_ = CreateFontW(-MulDiv(std::max(8, fontPt_ * 2 / 3), dpi, 72), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                           DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                           DEFAULT_PITCH, L"Segoe UI");
}

void CandidateWindow::SetFont(const std::wstring& name, int pt) {
    if (name == fontName_ && pt == fontPt_) return;
    fontName_ = name;
    fontPt_ = pt;
    if (hwnd_) RebuildFonts();
}

void CandidateWindow::Destroy() {
    if (hwnd_) { DestroyWindow(hwnd_); hwnd_ = nullptr; }
    if (fontCand_) { DeleteObject(fontCand_); fontCand_ = nullptr; }
    if (fontNum_) { DeleteObject(fontNum_); fontNum_ = nullptr; }
    visible_ = false;
}

void CandidateWindow::Layout(HDC hdc) {
    cells_.clear();
    const int padX = 8, padY = 4, gap = 10;
    int x = padX, maxH = 0;
    for (size_t i = 0; i < items_.size(); ++i) {
        wchar_t num[4];
        wsprintfW(num, L"%d", static_cast<int>(i) + 1);
        SIZE sn, sc;
        SelectObject(hdc, fontNum_);
        GetTextExtentPoint32W(hdc, num, lstrlenW(num), &sn);
        SelectObject(hdc, fontCand_);
        GetTextExtentPoint32W(hdc, items_[i].c_str(), static_cast<int>(items_[i].size()), &sc);
        int w = sn.cx + 3 + sc.cx + 8;       // 8 = 儲存格內左右留白
        int h = std::max(sn.cy, sc.cy) + 2;
        RECT r = {x, padY, x + w, padY + h};
        cells_.push_back(r);
        x += w + gap;
        maxH = std::max(maxH, h);
    }
    int total = x - gap + padX;
    if (pageCount_ > 1) {
        SelectObject(hdc, fontNum_);
        wchar_t buf[32];
        wsprintfW(buf, L"%d/%d", page_ + 1, pageCount_);
        SIZE sp;
        GetTextExtentPoint32W(hdc, buf, lstrlenW(buf), &sp);
        total += gap + sp.cx;
    }
    width_ = std::max(total, 40);
    height_ = maxH + padY * 2;
}

void CandidateWindow::Paint(HDC hdc) {
    RECT rc;
    GetClientRect(hwnd_, &rc);
    FillRect(hdc, &rc, GetSysColorBrush(COLOR_WINDOW));
    SetBkMode(hdc, TRANSPARENT);
    for (size_t i = 0; i < items_.size(); ++i) {
        RECT cell = cells_[i];
        bool sel = (static_cast<int>(i) == selected_);
        if (sel) {
            HBRUSH b = CreateSolidBrush(RGB(0, 120, 215));
            RECT bg = {cell.left - 2, cell.top - 1, cell.right, cell.bottom + 1};
            FillRect(hdc, &bg, b);
            DeleteObject(b);
        }
        wchar_t num[4];
        wsprintfW(num, L"%d", static_cast<int>(i) + 1);
        SelectObject(hdc, fontNum_);
        SetTextColor(hdc, sel ? RGB(255, 255, 255) : RGB(0, 110, 200));
        SIZE sn;
        GetTextExtentPoint32W(hdc, num, lstrlenW(num), &sn);
        TextOutW(hdc, cell.left, cell.top + 1, num, lstrlenW(num));
        SelectObject(hdc, fontCand_);
        SetTextColor(hdc, sel ? RGB(255, 255, 255) : GetSysColor(COLOR_WINDOWTEXT));
        TextOutW(hdc, cell.left + sn.cx + 3, cell.top, items_[i].c_str(), static_cast<int>(items_[i].size()));
    }
    if (pageCount_ > 1) {
        wchar_t buf[32];
        wsprintfW(buf, L"%d/%d", page_ + 1, pageCount_);
        SelectObject(hdc, fontNum_);
        SetTextColor(hdc, RGB(120, 120, 120));
        SIZE sp;
        GetTextExtentPoint32W(hdc, buf, lstrlenW(buf), &sp);
        TextOutW(hdc, rc.right - sp.cx - 8, (rc.bottom - sp.cy) / 2, buf, lstrlenW(buf));
    }
}

void CandidateWindow::Show(const RECT& anchor, const std::vector<std::wstring>& items, int selected, int page,
                           int pageCount) {
    if (!hwnd_ && !Create()) return;
    if (items.empty()) { Hide(); return; }
    items_ = items;
    selected_ = selected;
    page_ = page;
    pageCount_ = pageCount;

    HDC hdc = GetDC(hwnd_);
    Layout(hdc);
    ReleaseDC(hwnd_, hdc);

    // 視窗外框大小 = 客戶區 + 邊框
    RECT frame = {0, 0, width_, height_};
    AdjustWindowRectEx(&frame, WS_POPUP | WS_BORDER, FALSE, WS_EX_TOPMOST | WS_EX_TOOLWINDOW);
    int w = frame.right - frame.left, h = frame.bottom - frame.top;

    int x = anchor.left, y = anchor.bottom + 2;
    HMONITOR mon = MonitorFromRect(&anchor, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi = {};
    mi.cbSize = sizeof(mi);
    if (GetMonitorInfoW(mon, &mi)) {
        const RECT& wa = mi.rcWork;
        if (y + h > wa.bottom) y = anchor.top - h - 2;   // 下方放不下就放上方
        if (x + w > wa.right) x = wa.right - w;
        if (x < wa.left) x = wa.left;
        if (y < wa.top) y = wa.top;
    }
    SetWindowPos(hwnd_, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    InvalidateRect(hwnd_, nullptr, TRUE);
    visible_ = true;
}

void CandidateWindow::Hide() {
    if (hwnd_ && visible_) ShowWindow(hwnd_, SW_HIDE);
    visible_ = false;
}

bool CandidateWindow::GetRect(RECT* out) const {
    if (!hwnd_ || !visible_ || !out) return false;
    return ::GetWindowRect(hwnd_, out) != FALSE;
}

LRESULT CALLBACK CandidateWindow::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    CandidateWindow* self = reinterpret_cast<CandidateWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
        case WM_NCCREATE: {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
            break;
        }
        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE;
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            if (self) self->Paint(hdc);
            EndPaint(hwnd, &ps);
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}
