// [input] wndproc_on_top (vr/wndproc_top.h): our window procedure first again when another went in over it - every time while ticked, up to
// kMaxRetakes a window; unticked the old rule (once, for [render] vr_resolution's unanswered size); a message that comes back to ours through
// the one ours went in over is seen as such, a nested message of another kind is not.
//
// And the chain itself with real window procedures: ours, then D2RCore's in over it (D2RLoader 1.4.1 - it does not call ours: the keys reached
// the game), then ours in again on top - W is dropped, E reaches the game through D2RCore's; and a D2RCore that DOES keep ours under it sends
// each message back round once, never twice.
//
// And a saved procedure whose code is gone (crash report 500, 0.233.0: D2RLoader 1.4's procedure under ours stopped being executable as the
// game was left - our call to it was the crash): checked before each call, its messages go to the window class's own procedure instead.
#include "wndproc_top.h"

#include <windows.h>
#include <cstdio>

static int g_fail = 0;
static void Check(bool ok, const char* what) {
    std::printf("%s: %s\n", ok ? "ok" : "FAIL", what);
    if (!ok) ++g_fail;
}

using namespace wndproctop;

// ---- a window with the three procedures: the game's, "D2RCore's", ours ----
static int g_gameKeys[256], g_coreCalls, g_oursCalls;
static WNDPROC g_below = nullptr;       // under ours (what ours calls)
static WNDPROC g_belowFirst = nullptr;  // under ours when it first went in
static WNDPROC g_coreBelow = nullptr;   // under D2RCore's, as it keeps it
static bool g_coreKeepsOurs = false;    // D2RCore's calls the one it went in over (ours) - else the game's, as 1.4.1 behaves
static WNDPROC g_gameProc = nullptr;

static LRESULT CALLBACK GameProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_KEYDOWN && w < 256) ++g_gameKeys[w];
    return DefWindowProcW(h, m, w, l);
}
static LRESULT CALLBACK CoreProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    ++g_coreCalls;
    return CallWindowProcW(g_coreKeepsOurs ? g_coreBelow : g_gameProc, h, m, w, l);
}
static LRESULT CALLBACK OursProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    static thread_local Call t_in;
    if (LoopBack(t_in, m, (uintptr_t)w, (intptr_t)l) && g_belowFirst && g_belowFirst != g_below) return CallWindowProcW(g_belowFirst, h, m, w, l);
    ++g_oursCalls;
    if (m == WM_KEYDOWN && w == 'W') return 0;   // W A S D kept from the game
    const Call saved = t_in;
    t_in.msg = m; t_in.w = (uintptr_t)w; t_in.l = (intptr_t)l; ++t_in.depth;
    const LRESULT r = CallWindowProcW(g_below, h, m, w, l);
    t_in = saved;
    return r;
}

static void Reset();

// ---- a saved procedure checked before the call (vr/hud/window.cpp ProcCallable / CallSaved) ----
static bool ProcCallable(WNDPROC p) {
    MEMORY_BASIC_INFORMATION mbi{};
    const bool queried = p && VirtualQuery((const void*)p, &mbi, sizeof mbi) == sizeof mbi;
    return Callable((uintptr_t)p, queried, queried ? (uint32_t)mbi.State : 0u, queried ? (uint32_t)mbi.Protect : 0u);
}
static int g_deadPassed = 0;
static LRESULT CallSaved(WNDPROC p, HWND h, UINT m, WPARAM w, LPARAM l) {
    if (ProcCallable(p)) return CallWindowProcW(p, h, m, w, l);
    ++g_deadPassed;
    const WNDPROC cls = (WNDPROC)GetClassLongPtrW(h, GCLP_WNDPROC);
    const bool clsOk = cls && cls != p && ProcCallable(cls);
    return Pick(false, clsOk) == Target::Class ? CallWindowProcW(cls, h, m, w, l) : DefWindowProcW(h, m, w, l);
}
static WNDPROC g_savedUnder = nullptr;
static LRESULT CALLBACK CheckedProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_KEYDOWN && w == 'W') return 0;
    return CallSaved(g_savedUnder, h, m, w, l);
}

static void Gone() {
    // the check on real pages
    Check(ProcCallable(&GameProc), "a procedure in this program: callable");
    void* rw = VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    Check(rw && !ProcCallable((WNDPROC)rw), "a page with no execute right (report 500's DEP fault): not callable");
    DWORD old = 0;
    VirtualProtect(rw, 4096, PAGE_EXECUTE_READ, &old);
    Check(ProcCallable((WNDPROC)rw), "the same page made executable: callable");
    VirtualProtect(rw, 4096, PAGE_NOACCESS, &old);
    Check(!ProcCallable((WNDPROC)rw), "no access: not callable");
    void* reserved = VirtualAlloc(nullptr, 65536, MEM_RESERVE, PAGE_EXECUTE_READ);
    Check(reserved && !ProcCallable((WNDPROC)reserved), "reserved, not committed: not callable");
    VirtualFree(reserved, 0, MEM_RELEASE);
    Check(!ProcCallable((WNDPROC)reserved), "freed: not callable");
    Check(!ProcCallable(nullptr), "none: not callable");
    Check(Callable(0xFFFF0520u, false, 0, 0), "Windows' ANSI / Unicode thunk handle: left to CallWindowProc");
    Check(!Callable(0x1FFFF0520ull, false, 0, 0), "an address above 4 GB is never such a handle");
    Check(Pick(true, true) == Target::Saved && Pick(false, true) == Target::Class && Pick(false, false) == Target::Default, "saved, else the class's, else Windows'");

    // a window whose procedure under ours lost its code
    WNDCLASSW wc{};
    wc.lpfnWndProc = GameProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"wndproc_top_gone";
    RegisterClassW(&wc);
    HWND h = CreateWindowW(L"wndproc_top_gone", L"t", WS_OVERLAPPEDWINDOW, 0, 0, 100, 100, nullptr, nullptr, wc.hInstance, nullptr);
    SetWindowLongPtrW(h, GWLP_WNDPROC, (LONG_PTR)&CheckedProc);
    g_savedUnder = &GameProc;
    Reset();
    g_deadPassed = 0;
    SendMessageW(h, WM_KEYDOWN, 'E', 0);
    Check(g_gameKeys['E'] == 1 && g_deadPassed == 0, "the procedure under ours alive: E reaches it through it");
    VirtualProtect(rw, 4096, PAGE_READWRITE, &old);
    g_savedUnder = (WNDPROC)rw;   // the one under ours now a page with no code (as report 500's 0x1A0001030)
    Reset();
    SendMessageW(h, WM_KEYDOWN, 'E', 0);
    SendMessageW(h, WM_KEYDOWN, 'W', 0);
    char b[200];
    snprintf(b, sizeof b, "the one under ours gone: no crash, E reaches the window class's procedure (%d), W still kept (%d), passed over %d",
             g_gameKeys['E'], g_gameKeys['W'], g_deadPassed);
    Check(g_gameKeys['E'] == 1 && g_gameKeys['W'] == 0 && g_deadPassed >= 1, b);
    DestroyWindow(h);
    UnregisterClassW(L"wndproc_top_gone", wc.hInstance);
    VirtualFree(rw, 0, MEM_RELEASE);
}

static void Reset() {
    for (int& k : g_gameKeys) k = 0;
    g_coreCalls = g_oursCalls = 0;
}

static void Chain(bool coreKeepsOurs) {
    WNDCLASSW wc{};
    wc.lpfnWndProc = GameProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"wndproc_top_test";
    RegisterClassW(&wc);
    HWND h = CreateWindowW(L"wndproc_top_test", L"t", WS_OVERLAPPEDWINDOW, 0, 0, 100, 100, nullptr, nullptr, wc.hInstance, nullptr);
    g_gameProc = (WNDPROC)GetWindowLongPtrW(h, GWLP_WNDPROC);
    g_coreKeepsOurs = coreKeepsOurs;
    // ours first in, then D2RCore's over it
    g_below = g_belowFirst = (WNDPROC)SetWindowLongPtrW(h, GWLP_WNDPROC, (LONG_PTR)&OursProc);
    g_coreBelow = (WNDPROC)SetWindowLongPtrW(h, GWLP_WNDPROC, (LONG_PTR)&CoreProc);
    Reset();
    SendMessageW(h, WM_KEYDOWN, 'W', 0);
    if (!coreKeepsOurs) Check(g_gameKeys['W'] == 1 && g_oursCalls == 0, "D2RCore's in over ours, not calling it: W reaches the game (rivas_10's report)");
    else Check(g_gameKeys['W'] == 0 && g_oursCalls == 1, "D2RCore's in over ours, calling it: W kept, as before");
    // ours in again on top
    g_below = (WNDPROC)SetWindowLongPtrW(h, GWLP_WNDPROC, (LONG_PTR)&OursProc);
    Check(g_below == &CoreProc, "ours in again: the one under it is D2RCore's");
    Reset();
    SendMessageW(h, WM_KEYDOWN, 'W', 0);
    SendMessageW(h, WM_KEYDOWN, 'E', 0);
    char b[200];
    snprintf(b, sizeof b, "%s, ours on top again: W kept from the game (%d), E reaches it once (%d) through D2RCore's (%d calls), ours %d calls",
             coreKeepsOurs ? "D2RCore keeping ours" : "D2RCore not calling ours", g_gameKeys['W'], g_gameKeys['E'], g_coreCalls, g_oursCalls);
    Check(g_gameKeys['W'] == 0 && g_gameKeys['E'] == 1 && g_coreCalls == 1 && g_oursCalls == 2, b);
    DestroyWindow(h);
    UnregisterClassW(L"wndproc_top_test", wc.hInstance);
}

int main() {
    // the rule
    Check(Retake(true, 0, 0) && Retake(true, kMaxRetakes - 1, 0), "ticked: in again with no size asked for (a flat game), each time up to the limit");
    Check(!Retake(true, kMaxRetakes, 0) && !Retake(true, kMaxRetakes, 5), "ticked: not past the limit - two that each want to be first do not trade places forever");
    Check(!Retake(false, 0, 0) && !Retake(false, 0, 1), "unticked: not in again for a flat game (as before)");
    Check(Retake(false, 0, 2) && !Retake(false, 1, 9), "unticked: in again once, after two unanswered sizes (as before)");
    // the message that came back round
    Call c;
    Check(!LoopBack(c, WM_KEYDOWN, 'W', 0), "no message in ours: nothing came back");
    c.msg = WM_KEYDOWN; c.w = 'W'; c.l = 7; c.depth = 1;
    Check(LoopBack(c, WM_KEYDOWN, 'W', 7), "the same message inside ours: came back round");
    Check(!LoopBack(c, WM_SIZE, 0, 0) && !LoopBack(c, WM_KEYDOWN, 'W', 8), "another message inside ours (sent while the game handles one): not a loop");
    // the chain
    Chain(false);
    Chain(true);
    Gone();
    std::printf("wndproc_top_test: %s\n", g_fail ? "FAILED" : "all passed");
    return g_fail ? 1 : 0;
}
