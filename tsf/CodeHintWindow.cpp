// Copyright (c) 2026 醬倉頡 作者 (Jiang Cangjie authors)
// Free software, released under the MIT License (see LICENSE).
// 免費軟體:任何人、組織、公司皆可免費使用、修改與散布。
#include "CodeHintWindow.h"
#include <algorithm>

static const wchar_t kHintClassName[] = L"CangjieIME_CodeHintWindow";
static bool g_hintClassRegistered = false;

static constexpr int kPadX = 10;
static constexpr int kPadY = 5;
static constexpr int kCharGap = 4;
static constexpr int kSepPad = 8;
static constexpr int kRowGap = 4;

bool CodeHintWindow::Create() {
    if (hwnd_) return true;
    if (!g_hintClassRegistered) {
        WNDCLASSEXW wc = {};
        wc.cbSize = sizeof(wc);
        wc.style = CS_IME | CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = WndProc;
        wc.hInstance = g_hInst;
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        wc.lpszClassName = kHintClassName;
        if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return false;
        g_hintClassRegistered = true;
    }
    RebuildFonts();
    hwnd_ = CreateWindowExW(WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, kHintClassName, L"",
                            WS_POPUP | WS_BORDER, 0, 0, 10, 10, nullptr, nullptr, g_hInst, this);
    return hwnd_ != nullptr;
}

void CodeHintWindow::RebuildFonts() {
    if (fontChar_) { DeleteObject(fontChar_); fontChar_ = nullptr; }
    if (fontCode_) { DeleteObject(fontCode_); fontCode_ = nullptr; }
    HDC screen = GetDC(nullptr);
    int dpi = GetDeviceCaps(screen, LOGPIXELSY);
    ReleaseDC(nullptr, screen);
    int pt = std::max(9, fontPt_ - 1);
    fontChar_ = CreateFontW(-MulDiv(pt, dpi, 72), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH,
                            fontName_.c_str());
    fontCode_ = CreateFontW(-MulDiv(pt, dpi, 72), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH,
                            fontName_.c_str());
}

void CodeHintWindow::SetFont(const std::wstring& name, int pt) {
    if (name == fontName_ && pt == fontPt_) return;
    fontName_ = name;
    fontPt_ = pt;
    if (hwnd_) RebuildFonts();
}

void CodeHintWindow::Destroy() {
    if (hwnd_) { DestroyWindow(hwnd_); hwnd_ = nullptr; }
    if (fontChar_) { DeleteObject(fontChar_); fontChar_ = nullptr; }
    if (fontCode_) { DeleteObject(fontCode_); fontCode_ = nullptr; }
    visible_ = false;
}

void CodeHintWindow::Layout(HDC hdc, int maxContentWidth) {
    placed_.clear();
    HGDIOBJ oldFont = SelectObject(hdc, fontCode_);
    SIZE sSep = {};
    GetTextExtentPoint32W(hdc, L"│", 1, &sSep);

    int curX = kPadX, curY = kPadY, rowH = 0, maxRight = kPadX;
    bool firstInRow = true;

    for (size_t i = 0; i < entries_.size(); ++i) {
        const Entry& e = entries_[i];
        SIZE sc = {}, sr = {};
        SelectObject(hdc, fontChar_);
        GetTextExtentPoint32W(hdc, e.ch.c_str(), static_cast<int>(e.ch.size()), &sc);
        SelectObject(hdc, fontCode_);
        GetTextExtentPoint32W(hdc, e.radicals.c_str(), static_cast<int>(e.radicals.size()), &sr);

        int itemW = sc.cx + kCharGap + sr.cx;
        int itemH = std::max(sc.cy, sr.cy);
        int sepSpace = firstInRow ? 0 : (kSepPad + sSep.cx + kSepPad);

        if (!firstInRow && curX + sepSpace + itemW + kPadX > maxContentWidth) {
            curY += rowH + kRowGap;
            curX = kPadX;
            rowH = 0;
            firstInRow = true;
            sepSpace = 0;
        }

        PlacedEntry pe;
        pe.index = i;
        if (!firstInRow) {
            pe.drawSep = true;
            pe.sepX = curX + kSepPad;
            curX += sepSpace;
        }
        pe.x = curX;
        pe.y = curY;
        pe.chW = sc.cx;
        pe.h = itemH;
        placed_.push_back(pe);

        curX += itemW;
        rowH = std::max(rowH, itemH);
        maxRight = std::max(maxRight, curX);
        firstInRow = false;
    }

    SelectObject(hdc, oldFont);
    width_ = std::max(maxRight + kPadX, 40);
    height_ = curY + rowH + kPadY;
}

void CodeHintWindow::Paint(HDC hdc) {
    RECT rc;
    GetClientRect(hwnd_, &rc);
    HBRUSH bg = CreateSolidBrush(RGB(246, 250, 255));
    FillRect(hdc, &rc, bg);
    DeleteObject(bg);

    SetBkMode(hdc, TRANSPARENT);
    HGDIOBJ oldFont = SelectObject(hdc, fontCode_);

    for (const PlacedEntry& pe : placed_) {
        const Entry& e = entries_[pe.index];
        if (pe.drawSep) {
            SelectObject(hdc, fontCode_);
            SetTextColor(hdc, RGB(180, 192, 208));
            TextOutW(hdc, pe.sepX, pe.y, L"│", 1);
        }
        SelectObject(hdc, fontChar_);
        SetTextColor(hdc, RGB(30, 30, 30));
        TextOutW(hdc, pe.x, pe.y, e.ch.c_str(), static_cast<int>(e.ch.size()));

        SelectObject(hdc, fontCode_);
        SetTextColor(hdc, RGB(0, 102, 184));
        TextOutW(hdc, pe.x + pe.chW + kCharGap, pe.y, e.radicals.c_str(), static_cast<int>(e.radicals.size()));
    }

    SelectObject(hdc, oldFont);
}

void CodeHintWindow::Show(const RECT& anchor, const RECT* avoidRect, const std::vector<Entry>& entries) {
    if (!hwnd_ && !Create()) return;
    if (entries.empty()) { Hide(); return; }
    entries_ = entries;

    HMONITOR mon = MonitorFromRect(&anchor, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi = {};
    mi.cbSize = sizeof(mi);
    RECT wa = {0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
    if (GetMonitorInfoW(mon, &mi)) wa = mi.rcWork;

    HDC hdc = GetDC(hwnd_);
    int dpi = GetDeviceCaps(hdc, LOGPIXELSX);
    int maxContentW = std::max(220, std::min(static_cast<int>(wa.right - wa.left) - 40, MulDiv(560, dpi, 96)));
    Layout(hdc, maxContentW);
    ReleaseDC(hwnd_, hdc);

    RECT frame = {0, 0, width_, height_};
    AdjustWindowRectEx(&frame, WS_POPUP | WS_BORDER, FALSE, WS_EX_TOPMOST | WS_EX_TOOLWINDOW);
    int w = frame.right - frame.left, h = frame.bottom - frame.top;

    int x = anchor.left;
    int y = anchor.bottom + 2;
    if (avoidRect) {
        // 避開同時顯示的候選字視窗
        if (avoidRect->top >= anchor.bottom - 2) {
            y = avoidRect->bottom + 2;
            if (y + h > wa.bottom) y = anchor.top - h - 2;
        } else {
            y = avoidRect->top - h - 2;
            if (y < wa.top) y = anchor.bottom + 2;
        }
    } else {
        if (y + h > wa.bottom) y = anchor.top - h - 2;
    }

    if (x + w > wa.right) x = wa.right - w;
    if (x < wa.left) x = wa.left;
    if (y + h > wa.bottom) y = wa.bottom - h;
    if (y < wa.top) y = wa.top;

    SetWindowPos(hwnd_, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    InvalidateRect(hwnd_, nullptr, TRUE);
    visible_ = true;
}

void CodeHintWindow::Hide() {
    if (hwnd_ && visible_) ShowWindow(hwnd_, SW_HIDE);
    visible_ = false;
}

LRESULT CALLBACK CodeHintWindow::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    CodeHintWindow* self = reinterpret_cast<CodeHintWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
        case WM_NCCREATE: {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
            break;
        }
        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE;
        case WM_LBUTTONDOWN:
            if (self) self->Hide();
            return 0;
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
