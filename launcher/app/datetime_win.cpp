#include "datetime_win.h"
#include <algorithm>
#include <string>
#include <uxtheme.h>

namespace {
enum { kDay = 301, kMonth, kYear, kHour, kMinute, kHead = 310 };
const wchar_t* kMonths[] = {L"January", L"February", L"March", L"April", L"May", L"June", L"July", L"August", L"September", L"October", L"November", L"December"};
struct Dialog {
    const WindowLook& look; HWND win = nullptr; bool done = false, saved = false, with_date = true; int height = 208, first_year = 2026;
    int S(int v) const { return MulDiv(v, look.dpi, 96); }
    HWND add(const wchar_t* cls, const std::wstring& text, DWORD style, int x, int y, int w, int h, int id, HFONT f) {
        HWND c = CreateWindowW(cls, text.c_str(), WS_CHILD | WS_VISIBLE | style, S(x), S(y), S(w), S(h), win, reinterpret_cast<HMENU>(INT_PTR(id)), GetModuleHandleW(nullptr), nullptr);
        SendMessageW(c, WM_SETFONT, WPARAM(f), TRUE); return c;
    }
    HWND combo(int id, int x, int y, int w) {
        HWND c = add(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL, x, y, w, 240, id, look.font); SetWindowTheme(c, look.dark ? L"DarkMode_CFD" : L"Explorer", nullptr);
        SendMessageW(c, CB_SETITEMHEIGHT, WPARAM(-1), S(20)); SendMessageW(c, CB_SETITEMHEIGHT, 0, S(22)); return c;
    }
    int get(int id) const { return int(SendDlgItemMessageW(win, id, CB_GETCURSEL, 0, 0)); }
    void days() {   // as many days as the chosen month has
        const int year = first_year + std::max(0, get(kYear)), month = std::max(0, get(kMonth)) + 1, keep = std::max(0, get(kDay));
        static const int len[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31}; const bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0); const int n = len[month - 1] + (month == 2 && leap);
        SendDlgItemMessageW(win, kDay, CB_RESETCONTENT, 0, 0); for (int d = 1; d <= n; d++) SendDlgItemMessageW(win, kDay, CB_ADDSTRING, 0, LPARAM(std::to_wstring(d).c_str()));
        SendDlgItemMessageW(win, kDay, CB_SETCURSEL, std::min(keep, n - 1), 0);
    }
    void build(const SYSTEMTIME& t) {
        first_year = t.wYear; int y = 18;
        if (with_date) { add(L"STATIC", L"DATE", SS_NOPREFIX, 20, y, 200, 18, kHead, look.small_font); combo(kDay, 20, y + 24, 64); combo(kMonth, 92, y + 24, 120); combo(kYear, 220, y + 24, 80); y += 68; }
        add(L"STATIC", L"TIME", SS_NOPREFIX, 20, y, 200, 18, kHead, look.small_font); combo(kHour, 20, y + 24, 64); add(L"STATIC", L":", SS_NOPREFIX | SS_CENTER, 86, y + 28, 12, 18, kHead + 1, look.bold); combo(kMinute, 100, y + 24, 64); y += 74;
        if (with_date) { for (auto* m : kMonths) SendDlgItemMessageW(win, kMonth, CB_ADDSTRING, 0, LPARAM(m));
            for (int k = 0; k < 4; k++) SendDlgItemMessageW(win, kYear, CB_ADDSTRING, 0, LPARAM(std::to_wstring(first_year + k).c_str())); }
        wchar_t b[8]; for (int h = 0; h < 24; h++) { swprintf(b, 8, L"%02d", h); SendDlgItemMessageW(win, kHour, CB_ADDSTRING, 0, LPARAM(b)); }
        for (int m = 0; m < 60; m++) { swprintf(b, 8, L"%02d", m); SendDlgItemMessageW(win, kMinute, CB_ADDSTRING, 0, LPARAM(b)); }
        if (with_date) { SendDlgItemMessageW(win, kMonth, CB_SETCURSEL, t.wMonth - 1, 0); SendDlgItemMessageW(win, kYear, CB_SETCURSEL, 0, 0); days(); SendDlgItemMessageW(win, kDay, CB_SETCURSEL, t.wDay - 1, 0); }
        SendDlgItemMessageW(win, kHour, CB_SETCURSEL, t.wHour, 0); SendDlgItemMessageW(win, kMinute, CB_SETCURSEL, t.wMinute, 0);
        add(L"BUTTON", L"Cancel", BS_OWNERDRAW | WS_TABSTOP, 100, y, 100, 30, IDCANCEL, look.font); add(L"BUTTON", L"OK", BS_OWNERDRAW | WS_TABSTOP, 210, y, 90, 30, IDOK, look.bold); height = y + 48;
    }
};
LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    auto* p = reinterpret_cast<Dialog*>(GetWindowLongPtrW(h, GWLP_USERDATA)); if (!p) return DefWindowProcW(h, msg, wp, lp);
    switch (msg) {
        case WM_ERASEBKGND: { RECT r; GetClientRect(h, &r); FillRect(HDC(wp), &r, p->look.bg_brush); return 1; }
        case WM_CTLCOLORSTATIC: SetBkColor(HDC(wp), p->look.bg); SetTextColor(HDC(wp), GetDlgCtrlID(HWND(lp)) == kHead + 1 ? p->look.text : p->look.muted); return LRESULT(p->look.bg_brush);
        case WM_CTLCOLORLISTBOX: case WM_CTLCOLOREDIT: SetBkColor(HDC(wp), p->look.surface); SetTextColor(HDC(wp), p->look.text); return LRESULT(p->look.surface_brush);
        case WM_DRAWITEM: p->look.draw_button(reinterpret_cast<DRAWITEMSTRUCT*>(lp)); return TRUE;
        case WM_COMMAND: {
            const int id = LOWORD(wp);
            if ((id == kMonth || id == kYear) && HIWORD(wp) == CBN_SELCHANGE) { p->days(); return 0; }
            if (HIWORD(wp) == BN_CLICKED && (id == IDOK || id == IDCANCEL)) { p->saved = id == IDOK; p->done = true; }
            return 0; }
        case WM_CLOSE: p->done = true; return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}
}  // namespace

bool pick_date_time(const WindowLook& look, const wchar_t* title, SYSTEMTIME& when, bool with_date) {
    static const bool registered = [] { WNDCLASSW wc{}; wc.lpfnWndProc = proc; wc.hInstance = GetModuleHandleW(nullptr); wc.lpszClassName = L"GoldRunUnleashedDateTime"; wc.hIcon = LoadIconW(wc.hInstance, MAKEINTRESOURCEW(1)); wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512)); return RegisterClassW(&wc) != 0; }();
    if (!registered) return false;
    Dialog d{look}; d.with_date = with_date; const DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN;
    d.win = CreateWindowW(L"GoldRunUnleashedDateTime", title, style, 0, 0, 100, 100, look.owner, nullptr, GetModuleHandleW(nullptr), nullptr); if (!d.win) return false;
    SetWindowLongPtrW(d.win, GWLP_USERDATA, LONG_PTR(&d));
    using F = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD); static F dwm = reinterpret_cast<F>(GetProcAddress(LoadLibraryW(L"dwmapi.dll"), "DwmSetWindowAttribute")); BOOL dark = look.dark; if (dwm) dwm(d.win, 20, &dark, sizeof dark);
    d.build(when);
    RECT r{0, 0, d.S(320), d.S(d.height)}, o; AdjustWindowRect(&r, style, FALSE); GetWindowRect(look.owner, &o); const int w = r.right - r.left, h = r.bottom - r.top;
    SetWindowPos(d.win, nullptr, std::max(0L, o.left + (o.right - o.left - w) / 2), std::max(0L, o.top + (o.bottom - o.top - h) / 2), w, h, SWP_NOZORDER);
    EnableWindow(look.owner, FALSE); ShowWindow(d.win, SW_SHOW); SetFocus(GetDlgItem(d.win, with_date ? kDay : kHour));
    for (MSG m; !d.done;) { const BOOL got = GetMessageW(&m, nullptr, 0, 0); if (got <= 0) { if (got == 0) PostQuitMessage(int(m.wParam)); break; } if (!IsDialogMessageW(d.win, &m)) { TranslateMessage(&m); DispatchMessageW(&m); } }
    if (d.saved) { if (with_date) { when.wYear = WORD(d.first_year + d.get(kYear)); when.wMonth = WORD(d.get(kMonth) + 1); when.wDay = WORD(d.get(kDay) + 1); } when.wHour = WORD(d.get(kHour)); when.wMinute = WORD(d.get(kMinute)); when.wSecond = 0; when.wMilliseconds = 0; }
    EnableWindow(look.owner, TRUE); SetWindowLongPtrW(d.win, GWLP_USERDATA, 0); DestroyWindow(d.win); SetForegroundWindow(look.owner); return d.saved;
}
