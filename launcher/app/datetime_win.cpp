#include "datetime_win.h"
#include <algorithm>
#include <uxtheme.h>

namespace {
enum { kDay = 301, kMonth, kYear, kHour, kMinute, kHour2, kMinute2, kRowLabel = 320, kColon = 330, kNote = 340 };
const wchar_t* kMonths[] = {L"January", L"February", L"March", L"April", L"May", L"June", L"July", L"August", L"September", L"October", L"November", L"December"};
struct Dialog {
    const WindowLook& look; bool dates; HWND win = nullptr; bool done = false, saved = false; int first_year = 2026, height = 180;
    std::function<std::wstring()> note;
    int S(int v) const { return MulDiv(v, look.dpi, 96); }
    HWND add(const wchar_t* cls, const std::wstring& text, DWORD style, int x, int y, int w, int h, int id, HFONT f) {
        HWND c = CreateWindowW(cls, text.c_str(), WS_CHILD | WS_VISIBLE | style, S(x), S(y), S(w), S(h), win, reinterpret_cast<HMENU>(INT_PTR(id)), GetModuleHandleW(nullptr), nullptr);
        SendMessageW(c, WM_SETFONT, WPARAM(f), TRUE); return c;
    }
    HWND combo(int id, int x, int y, int w, int count, int first, int shown) {
        HWND c = add(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL, x, y, w, 260, id, look.font); SetWindowTheme(c, look.dark ? L"DarkMode_CFD" : L"Explorer", nullptr);
        SendMessageW(c, CB_SETITEMHEIGHT, WPARAM(-1), S(20)); SendMessageW(c, CB_SETITEMHEIGHT, 0, S(22));
        wchar_t b[8]; for (int i = 0; i < count; i++) { swprintf(b, 8, L"%02d", first + i); SendMessageW(c, CB_ADDSTRING, 0, LPARAM(b)); } SendMessageW(c, CB_SETCURSEL, shown, 0); return c;
    }
    void clock(int hour_id, int minute_id, int colon_id, int x, int y, int hour, int minute) { combo(hour_id, x, y, 64, 24, 0, hour); add(L"STATIC", L":", SS_NOPREFIX | SS_CENTER, x + 66, y + 4, 12, 18, colon_id, look.bold); combo(minute_id, x + 80, y, 64, 60, 0, minute); }
    int get(int id) const { return int(SendDlgItemMessageW(win, id, CB_GETCURSEL, 0, 0)); }
    void days() {   // as many days as the chosen month has
        const int year = first_year + std::max(0, get(kYear)), month = std::max(0, get(kMonth)) + 1, keep = std::max(0, get(kDay));
        static const int len[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31}; const bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0); const int n = len[month - 1] + (month == 2 && leap);
        SendDlgItemMessageW(win, kDay, CB_RESETCONTENT, 0, 0); wchar_t b[8]; for (int d = 1; d <= n; d++) { swprintf(b, 8, L"%d", d); SendDlgItemMessageW(win, kDay, CB_ADDSTRING, 0, LPARAM(b)); }
        SendDlgItemMessageW(win, kDay, CB_SETCURSEL, std::min(keep, n - 1), 0);
    }
    SYSTEMTIME chosen() const { SYSTEMTIME t{}; t.wYear = WORD(first_year + get(kYear)); t.wMonth = WORD(get(kMonth) + 1); t.wDay = WORD(get(kDay) + 1); t.wHour = WORD(get(kHour)); t.wMinute = WORD(get(kMinute)); return t; }
    void update_note() { if (note) SetDlgItemTextW(win, kNote, note().c_str()); }
    void build_date(const SYSTEMTIME& t) {
        first_year = t.wYear; add(L"STATIC", L"Date", SS_NOPREFIX, 24, 26, 60, 18, kRowLabel, look.font);
        combo(kDay, 90, 22, 64, 31, 1, 0); HWND m = add(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL, 162, 22, 120, 260, kMonth, look.font); SetWindowTheme(m, look.dark ? L"DarkMode_CFD" : L"Explorer", nullptr);
        SendMessageW(m, CB_SETITEMHEIGHT, WPARAM(-1), S(20)); SendMessageW(m, CB_SETITEMHEIGHT, 0, S(22)); for (auto* n : kMonths) SendMessageW(m, CB_ADDSTRING, 0, LPARAM(n));
        HWND y = add(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL, 290, 22, 76, 260, kYear, look.font); SetWindowTheme(y, look.dark ? L"DarkMode_CFD" : L"Explorer", nullptr);
        SendMessageW(y, CB_SETITEMHEIGHT, WPARAM(-1), S(20)); SendMessageW(y, CB_SETITEMHEIGHT, 0, S(22)); for (int k = 0; k < 4; k++) SendMessageW(y, CB_ADDSTRING, 0, LPARAM(std::to_wstring(first_year + k).c_str()));
        SendMessageW(m, CB_SETCURSEL, t.wMonth - 1, 0); SendMessageW(y, CB_SETCURSEL, 0, 0); days(); SendMessageW(GetDlgItem(win, kDay), CB_SETCURSEL, t.wDay - 1, 0);
        add(L"STATIC", L"Time", SS_NOPREFIX, 24, 66, 60, 18, kRowLabel + 1, look.font); clock(kHour, kMinute, kColon, 90, 62, t.wHour, t.wMinute);
    }
    void build_window(int from, int to) {
        add(L"STATIC", L"From", SS_NOPREFIX, 24, 26, 60, 18, kRowLabel, look.font); clock(kHour, kMinute, kColon, 90, 22, from / 60, from % 60);
        add(L"STATIC", L"To", SS_NOPREFIX, 24, 66, 60, 18, kRowLabel + 1, look.font); clock(kHour2, kMinute2, kColon + 1, 90, 62, to / 60, to % 60);
    }
    void finish() {   // the note and the two buttons
        add(L"STATIC", L"", SS_NOPREFIX | SS_ENDELLIPSIS, 24, 108, 342, 18, kNote, look.font); update_note();
        add(L"BUTTON", L"Cancel", BS_OWNERDRAW | WS_TABSTOP, 176, 138, 90, 30, IDCANCEL, look.font); add(L"BUTTON", L"OK", BS_OWNERDRAW | WS_TABSTOP, 276, 138, 90, 30, IDOK, look.bold);
    }
};
LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    auto* p = reinterpret_cast<Dialog*>(GetWindowLongPtrW(h, GWLP_USERDATA)); if (!p) return DefWindowProcW(h, msg, wp, lp);
    switch (msg) {
        case WM_ERASEBKGND: { RECT r; GetClientRect(h, &r); FillRect(HDC(wp), &r, p->look.bg_brush); return 1; }
        case WM_CTLCOLORSTATIC: { const int id = GetDlgCtrlID(HWND(lp)); SetBkColor(HDC(wp), p->look.bg); SetTextColor(HDC(wp), id == kNote ? p->look.muted : p->look.text); return LRESULT(p->look.bg_brush); }
        case WM_CTLCOLORLISTBOX: case WM_CTLCOLOREDIT: SetBkColor(HDC(wp), p->look.surface); SetTextColor(HDC(wp), p->look.text); return LRESULT(p->look.surface_brush);
        case WM_DRAWITEM: p->look.draw_button(reinterpret_cast<DRAWITEMSTRUCT*>(lp)); return TRUE;
        case WM_COMMAND: {
            const int id = LOWORD(wp);
            if (HIWORD(wp) == CBN_SELCHANGE) { if (p->dates && (id == kMonth || id == kYear)) p->days(); p->update_note(); return 0; }
            if (HIWORD(wp) == BN_CLICKED && (id == IDOK || id == IDCANCEL)) { p->saved = id == IDOK; p->done = true; }
            return 0; }
        case WM_CLOSE: p->done = true; return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}
bool run(Dialog& d) {
    static const bool registered = [] { WNDCLASSW wc{}; wc.lpfnWndProc = proc; wc.hInstance = GetModuleHandleW(nullptr); wc.lpszClassName = L"GoldRunUnleashedDateTime"; wc.hIcon = LoadIconW(wc.hInstance, MAKEINTRESOURCEW(1)); wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512)); return RegisterClassW(&wc) != 0; }();
    if (!registered) return false;
    const DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN; const WindowLook& look = d.look;
    d.win = CreateWindowW(L"GoldRunUnleashedDateTime", d.dates ? L"Date selection" : L"Time selection", style, 0, 0, 100, 100, look.owner, nullptr, GetModuleHandleW(nullptr), nullptr); if (!d.win) return false;
    SetWindowLongPtrW(d.win, GWLP_USERDATA, LONG_PTR(&d));
    using F = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD); static F dwm = reinterpret_cast<F>(GetProcAddress(LoadLibraryW(L"dwmapi.dll"), "DwmSetWindowAttribute")); BOOL dark = look.dark; if (dwm) dwm(d.win, 20, &dark, sizeof dark);
    return true;
}
void show(Dialog& d) {
    const WindowLook& look = d.look; const DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN;
    RECT r{0, 0, d.S(390), d.S(d.height)}, o; AdjustWindowRect(&r, style, FALSE); GetWindowRect(look.owner, &o); const int w = r.right - r.left, h = r.bottom - r.top;
    SetWindowPos(d.win, nullptr, std::max(0L, o.left + (o.right - o.left - w) / 2), std::max(0L, o.top + (o.bottom - o.top - h) / 2), w, h, SWP_NOZORDER);
    EnableWindow(look.owner, FALSE); ShowWindow(d.win, SW_SHOW); SetFocus(GetDlgItem(d.win, d.dates ? kDay : kHour));
    for (MSG m; !d.done;) { const BOOL got = GetMessageW(&m, nullptr, 0, 0); if (got <= 0) { if (got == 0) PostQuitMessage(int(m.wParam)); break; } if (!IsDialogMessageW(d.win, &m)) { TranslateMessage(&m); DispatchMessageW(&m); } }
}
void close(Dialog& d) { EnableWindow(d.look.owner, TRUE); SetWindowLongPtrW(d.win, GWLP_USERDATA, 0); DestroyWindow(d.win); SetForegroundWindow(d.look.owner); }
}  // namespace

bool pick_date_time(const WindowLook& look, SYSTEMTIME& when, const std::function<std::wstring(const SYSTEMTIME&)>& note) {
    Dialog d{look, true}; if (!run(d)) return false;
    d.note = [&] { return note ? note(d.chosen()) : std::wstring(); }; d.build_date(when); d.finish(); show(d);
    if (d.saved) { const SYSTEMTIME t = d.chosen(); when.wYear = t.wYear; when.wMonth = t.wMonth; when.wDay = t.wDay; when.wHour = t.wHour; when.wMinute = t.wMinute; when.wSecond = 0; when.wMilliseconds = 0; }
    close(d); return d.saved;
}
bool pick_time_window(const WindowLook& look, int& from, int& to, const std::function<std::wstring(int, int)>& note) {
    Dialog d{look, false}; if (!run(d)) return false;
    d.note = [&] { return note ? note(d.get(kHour) * 60 + d.get(kMinute), d.get(kHour2) * 60 + d.get(kMinute2)) : std::wstring(); }; d.build_window(from, to); d.finish(); show(d);
    if (d.saved) { from = d.get(kHour) * 60 + d.get(kMinute); to = d.get(kHour2) * 60 + d.get(kMinute2); }
    close(d); return d.saved;
}
