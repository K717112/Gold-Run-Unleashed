#include "controls_win.h"
#include <uxtheme.h>
#include <algorithm>

using namespace gru_controls;

namespace {
enum { kNote = 3900, kReset = 3901, kSave = 3902, kCancel = 3903, kMuted = 3904, kCell = 4000 };   // a cell is kCell + action * 4 + column (0, 1 keys; 2, 3 controller buttons)

bool read_pad(int& buttons) {   // XInput, loaded on demand like the player does
    struct XS { DWORD packet; WORD buttons; BYTE lt, rt; SHORT lx, ly, rx, ry; };
    typedef DWORD(WINAPI * GetStateFn)(DWORD, XS*);
    static GetStateFn fn = [] { for (const wchar_t* n : {L"xinput1_4.dll", L"xinput1_3.dll", L"xinput9_1_0.dll"}) if (HMODULE h = LoadLibraryW(n)) if (auto f = GetProcAddress(h, "XInputGetState")) return reinterpret_cast<GetStateFn>(f); return GetStateFn(nullptr); }();
    if (!fn) return false;
    for (DWORD i = 0; i < 4; i++) { XS st{}; if (fn(i, &st) == 0) { buttons = st.buttons | (st.lt > 85 ? kLT : 0) | (st.rt > 85 ? kRT : 0); return true; } }
    return false;
}

struct Editor {
    const WindowLook& look; Controls c; HWND win = nullptr; bool done = false, saved = false; int capture = -1; int pad_before = 0;

    int S(int v) const { return MulDiv(v, look.dpi, 96); }
    static std::wstring wide(const std::string& s) { int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0); std::wstring w(size_t(n), 0); MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, w.data(), n); w.pop_back(); return w; }
    HWND item(int id) const { return GetDlgItem(win, id); }
    HWND add(const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int w, int h, int id, HFONT f = nullptr) {
        HWND h2 = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, S(x), S(y), S(w), S(h), win, reinterpret_cast<HMENU>(INT_PTR(id)), GetModuleHandleW(nullptr), nullptr);
        SendMessageW(h2, WM_SETFONT, WPARAM(f ? f : look.font), TRUE); return h2;
    }
    void say(const std::string& t) { SetWindowTextW(item(kNote), wide(t).c_str()); }

    std::wstring cell_text(int action, int col) const {
        if (capture == kCell + action * 4 + col) return col < 2 ? L"Press a key..." : L"Press a button...";
        const std::string t = col < 2 ? key_name(c.b[action].keys[col]) : pad_name(c.b[action].pads[col - 2]);
        return t.empty() ? L"-" : wide(t);
    }
    void refresh() { for (int a = 0; a < kActionCount; a++) for (int col = 0; col < 4; col++) if (HWND h = item(kCell + a * 4 + col)) { SetWindowTextW(h, cell_text(a, col).c_str()); InvalidateRect(h, nullptr, FALSE); } }

    void build() {
        add(L"STATIC", L"Action", SS_NOPREFIX, 20, 14, 150, 16, kMuted, look.small_font); add(L"STATIC", L"Key 1", SS_NOPREFIX, 180, 14, 92, 16, kMuted, look.small_font); add(L"STATIC", L"Key 2", SS_NOPREFIX, 280, 14, 92, 16, kMuted, look.small_font);
        add(L"STATIC", L"Controller button 1", SS_NOPREFIX, 380, 14, 92, 16, kMuted, look.small_font); add(L"STATIC", L"Button 2", SS_NOPREFIX, 480, 14, 92, 16, kMuted, look.small_font);
        for (int a = 0; a < kActionCount; a++) {
            const int y = 38 + a * 36; add(L"STATIC", wide(actions()[a].name).c_str(), SS_NOPREFIX, 20, y + 6, 156, 18, 0);
            for (int col = 0; col < 2; col++) add(L"BUTTON", L"", BS_OWNERDRAW | WS_TABSTOP, 180 + col * 100, y, 92, 28, kCell + a * 4 + col);
            if (actions()[a].pad_rebindable) for (int col = 2; col < 4; col++) add(L"BUTTON", L"", BS_OWNERDRAW | WS_TABSTOP, 180 + col * 100, y, 92, 28, kCell + a * 4 + col);
            else add(L"STATIC", L"D-pad / left stick", SS_NOPREFIX, 380, y + 8, 192, 16, kMuted, look.small_font);
        }
        add(L"STATIC", L"Click a box, then press the key or controller button you want. Backspace clears it, Esc cancels.", SS_NOPREFIX, 20, 408, 560, 16, kMuted, look.small_font);
        add(L"STATIC", L"", SS_NOPREFIX, 20, 430, 560, 16, kNote, look.small_font);
        add(L"BUTTON", L"Reset to defaults", BS_OWNERDRAW | WS_TABSTOP, 20, 458, 150, 30, kReset); add(L"BUTTON", L"Save", BS_OWNERDRAW | WS_TABSTOP, 392, 458, 90, 30, kSave); add(L"BUTTON", L"Cancel", BS_OWNERDRAW | WS_TABSTOP, 490, 458, 90, 30, kCancel);
        refresh();
    }
    void stop_capture() { if (capture >= 0) { capture = -1; refresh(); } }
    void command(int id) {
        if (id == kSave) { saved = true; done = true; return; }
        if (id == kCancel) { done = true; return; }
        if (id == kReset) { stop_capture(); c = defaults(); say("Back to the defaults. Nothing is kept until you press Save."); refresh(); return; }
        if (id >= kCell && id < kCell + kActionCount * 4) {
            stop_capture(); capture = id; say(""); refresh(); SetFocus(win);
            if (((id - kCell) % 4) >= 2) { int b = 0; pad_before = read_pad(b) ? b : 0; }
        }
    }
    void assigned(int took, int action) { if (took >= 0) say(std::string("Moved from \"") + actions()[took].name + "\" to \"" + actions()[action].name + "\"."); else say(""); }
    bool key(int vk) {   // while a box is waiting; true if the key was used
        if (capture < 0) return false;
        const int a = (capture - kCell) / 4, col = (capture - kCell) % 4;
        if (col >= 2) { if (vk == VK_ESCAPE) { stop_capture(); return true; } if (vk == VK_BACK || vk == VK_DELETE) { c.b[a].pads[col - 2] = 0; stop_capture(); say(""); return true; } return true; }
        if (vk == VK_ESCAPE) { stop_capture(); return true; }
        if (vk == VK_BACK || vk == VK_DELETE) { c.b[a].keys[col] = 0; stop_capture(); say(""); return true; }
        if (reserved_key(vk)) { say(std::string(key_name(vk)) + " is used by the game window itself (or is a modifier) and cannot be chosen."); return true; }
        if (!valid_key(vk)) return true;
        const int took = assign_key(c, a, col, vk); stop_capture(); assigned(took, a); return true;
    }
    void tick() {   // a controller press while a button box is waiting
        if (capture < 0 || (capture - kCell) % 4 < 2) return;
        int b = 0; if (!read_pad(b)) return;
        const int fresh = b & ~pad_before; pad_before = b; if (!fresh) return;
        const int a = (capture - kCell) / 4, col = (capture - kCell) % 4 - 2;
        for (int bit = 1; bit <= kRT; bit <<= 1) if (fresh & bit) {
            if (bit == kDpadUp || bit == kDpadDown || bit == kDpadLeft || bit == kDpadRight) { say("The D-pad always moves and cannot be changed."); return; }
            if (!valid_pad(bit)) continue;
            const int took = assign_pad(c, a, col, bit); stop_capture(); assigned(took, a); return;
        }
    }
};

LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    auto* e = reinterpret_cast<Editor*>(GetWindowLongPtrW(h, GWLP_USERDATA)); if (!e) return DefWindowProcW(h, msg, wp, lp);
    switch (msg) {
        case WM_ERASEBKGND: { RECT r; GetClientRect(h, &r); FillRect(HDC(wp), &r, e->look.bg_brush); return 1; }
        case WM_CTLCOLORSTATIC: { HDC dc = HDC(wp); const int id = GetDlgCtrlID(HWND(lp)); SetBkColor(dc, e->look.bg); SetTextColor(dc, id == kNote ? e->look.text : id == kMuted ? e->look.muted : e->look.text); return LRESULT(e->look.bg_brush); }
        case WM_DRAWITEM: e->look.draw_button(reinterpret_cast<DRAWITEMSTRUCT*>(lp)); return TRUE;
        case WM_COMMAND: if (HIWORD(wp) == BN_CLICKED) e->command(LOWORD(wp)); return 0;
        case WM_KEYDOWN: case WM_SYSKEYDOWN: if (e->key(int(wp))) return 0; break;
        case WM_TIMER: e->tick(); return 0;
        case WM_CLOSE: e->done = true; return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}
}  // namespace

bool edit_controls(const WindowLook& look, Controls& controls) {
    static const bool registered = [] { WNDCLASSW wc{}; wc.lpfnWndProc = proc; wc.hInstance = GetModuleHandleW(nullptr); wc.lpszClassName = L"GoldRunUnleashedControls"; wc.hIcon = LoadIconW(wc.hInstance, MAKEINTRESOURCEW(1)); wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512)); return RegisterClassW(&wc) != 0; }();
    if (!registered) return false;
    Editor e{look, controls}; const DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN; RECT r{0, 0, e.S(600), e.S(504)}, o; AdjustWindowRect(&r, style, FALSE); GetWindowRect(look.owner, &o);
    const int w = r.right - r.left, h = r.bottom - r.top;
    e.win = CreateWindowW(L"GoldRunUnleashedControls", L"Controls", style, std::max(0L, o.left + (o.right - o.left - w) / 2), std::max(0L, o.top + (o.bottom - o.top - h) / 2), w, h, look.owner, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!e.win) return false; SetWindowLongPtrW(e.win, GWLP_USERDATA, LONG_PTR(&e));
    using F = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD); static F dwm = reinterpret_cast<F>(GetProcAddress(LoadLibraryW(L"dwmapi.dll"), "DwmSetWindowAttribute")); BOOL dark = look.dark; if (dwm) dwm(e.win, 20, &dark, sizeof dark);   // dark title bar
    e.build(); SetTimer(e.win, 1, 30, nullptr); EnableWindow(look.owner, FALSE); ShowWindow(e.win, SW_SHOW);
    for (MSG m; !e.done;) {
        const BOOL got = GetMessageW(&m, nullptr, 0, 0); if (got <= 0) { if (got == 0) PostQuitMessage(int(m.wParam)); break; }
        if (e.capture >= 0 && (m.message == WM_KEYDOWN || m.message == WM_SYSKEYDOWN)) { e.key(int(m.wParam)); continue; }   // a waiting box takes every key itself, including Tab and Enter
        if (!IsDialogMessageW(e.win, &m)) { TranslateMessage(&m); DispatchMessageW(&m); }
    }
    KillTimer(e.win, 1); EnableWindow(look.owner, TRUE); SetWindowLongPtrW(e.win, GWLP_USERDATA, 0); DestroyWindow(e.win); SetForegroundWindow(look.owner);
    if (!e.saved) return false;
    bool same = true; for (int i = 0; i < kActionCount; i++) for (int s = 0; s < 2; s++) if (e.c.b[i].keys[s] != controls.b[i].keys[s] || e.c.b[i].pads[s] != controls.b[i].pads[s]) same = false;
    if (same) return false; controls = e.c; return true;
}
