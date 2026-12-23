// Windows' part of plug_snap.h: the window prints itself, also what the graphics card drew (PW_RENDERFULLCONTENT).
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>   // (it makes "small" a macro)
#include "plug_snap.h"
#include <algorithm>

namespace al {
bool plugSnapView(void* view, int, int, const std::string& file, std::string& err) {
    HWND h = (HWND)view;
    RECT r{};
    if (!h || !GetClientRect(h, &r) || r.right < 16 || r.bottom < 16) { err = "the window has no size"; return false; }
    const int w0 = r.right, h0 = r.bottom, big = std::max(w0, h0);
    const int W = big > 640 ? std::max(1, MulDiv(w0, 640, big)) : w0, H = big > 640 ? std::max(1, MulDiv(h0, 640, big)) : h0;
    HDC scr = GetDC(nullptr), a = CreateCompatibleDC(scr), b = CreateCompatibleDC(scr);
    HBITMAP full = CreateCompatibleBitmap(scr, w0, h0);
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(bi.bmiHeader); bi.bmiHeader.biWidth = W; bi.bmiHeader.biHeight = -H;
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HBITMAP shrunk = CreateDIBSection(scr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    bool ok = false;
    if (a && b && full && shrunk && bits) {
        HGDIOBJ oa = SelectObject(a, full), ob = SelectObject(b, shrunk);
        if (PrintWindow(h, a, PW_CLIENTONLY | 2 /* PW_RENDERFULLCONTENT */)) {
            SetStretchBltMode(b, HALFTONE);
            SetBrushOrgEx(b, 0, 0, nullptr);
            ok = StretchBlt(b, 0, 0, W, H, a, 0, 0, w0, h0, SRCCOPY) != 0;
            GdiFlush();
        }
        if (ok) {
            std::vector<unsigned char> px((size_t)W * H * 4);
            const auto* s = (const unsigned char*)bits;
            for (size_t i = 0; i < px.size(); i += 4) { px[i] = s[i + 2]; px[i + 1] = s[i + 1]; px[i + 2] = s[i]; px[i + 3] = 255; }
            ok = plugSnapWrite(file, W, H, px);
        }
        SelectObject(a, oa); SelectObject(b, ob);
    }
    if (shrunk) DeleteObject(shrunk);
    if (full) DeleteObject(full);
    if (a) DeleteDC(a);
    if (b) DeleteDC(b);
    ReleaseDC(nullptr, scr);
    if (!ok) err = "Windows gave no picture";
    return ok;
}

void plugShotStart() {}

void plugShotRun(double seconds) {
    const ULONGLONG end = GetTickCount64() + (ULONGLONG)(seconds * 1000);
    for (ULONGLONG t; (t = GetTickCount64()) < end;) {
        MSG m;
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
        MsgWaitForMultipleObjects(0, nullptr, FALSE, (DWORD)std::min<ULONGLONG>(20, end - t), QS_ALLINPUT);
    }
}
}  // namespace al
