// [input] wndproc_on_top (vr/wndproc_top.h, vr/wndproc_chain.h - the code the plugin runs, on real windows here): our window procedure first
// again when another went in over it - every time while ticked, up to kMaxRetakes a window; unticked the old rule (once, for [render]
// vr_resolution's unanswered size).
//
// The chain: every message is looked at by the mod once, reaches every procedure on the window once and the game once -
//   - D2RCore's in over ours (D2RLoader 1.4.1), not calling ours: W reached the game (rivas_10); ours in again: W kept, E through D2RCore's;
//   - a plugin in over that through comctl32's SetWindowSubclass (reports 537 - 539, 2026-12-25): until 0.233.4 D2RCore's - the one that
//     calls the game - was left out; with D2RLoader's start-up window there, and with its code freed as the loader does it;
//   - a message the mod changes on its way (a mouse position), and one Windows sends again from inside the game's handling of it (report 500);
//   - programs in at random, some putting themselves in again.
//
// And a saved procedure whose code is gone (crash report 500): checked before each call, passed over downwards.
#include "wndproc_chain.h"

#include <commctrl.h>
#include <cstdio>
#include <cstring>
#include <random>

static int g_fail = 0, g_checks = 0;
static void Check(bool ok, const char* what) {
    ++g_checks;
    std::printf("%s: %s\n", ok ? "ok" : "FAIL", what);
    if (!ok) ++g_fail;
}

using namespace wndproctop;
namespace chain = wndprocchain;

// ---- the game, the mod's body, D2RCore's, D2RLoader's start-up window, a plugin, each counting ----
constexpr UINT kNested = WM_APP + 7;   // the game, handling it, has Windows send the same one again
static int g_game, g_body, g_core, g_start, g_plugin, g_gone, g_back;
static WPARAM g_gameW;
static LPARAM g_gameL;
static UINT g_count = WM_KEYDOWN;      // the message counted
static bool g_nestedOnce = false;
static WNDPROC g_coreSaved = nullptr;  // what D2RCore's went in over
static bool g_startAlive = false;      // D2RLoader's start-up window not retired: D2RCore's hands messages to what it went in over

static void Reset(UINT count) {
    g_game = g_body = g_core = g_start = g_plugin = g_gone = 0;
    g_gameW = 0; g_gameL = 0;
    g_count = count;
}
static LRESULT CALLBACK GameProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == g_count) { ++g_game; g_gameW = w; g_gameL = l; }
    if (m == kNested && !g_nestedOnce) { g_nestedOnce = true; SendMessageW(h, m, w, l); }
    return DefWindowProcW(h, m, w, l);
}
static LRESULT CALLBACK StartProc(HWND h, UINT m, WPARAM w, LPARAM l) {   // D2RLoader's start-up window (0x1A0001030)
    if (m == g_count) ++g_start;
    return DefWindowProcW(h, m, w, l);
}
static LRESULT CALLBACK CoreProc(HWND h, UINT m, WPARAM w, LPARAM l) {   // D2RCore.dll+418630
    if (m == g_count) ++g_core;
    return g_startAlive ? CallWindowProcW(g_coreSaved, h, m, w, l) : GameProc(h, m, w, l);
}
static LRESULT CALLBACK PluginProc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR) {   // a plugin's SetWindowSubclass
    if (m == g_count) ++g_plugin;
    return DefSubclassProc(h, m, w, l);
}
static LRESULT Body(HWND h, UINT m, WPARAM w, LPARAM l) {   // the mod: W kept from the game, a mouse position made the game's pixel (twice the window's)
    if (m == g_count) ++g_body;
    if (m == WM_KEYDOWN && w == 'W') return 0;
    if (m == WM_MOUSEMOVE || m == WM_LBUTTONDOWN) l = MAKELPARAM(LOWORD(l) * 2, HIWORD(l) * 2);
    return chain::CallUnder(h, m, w, l);
}
static void Gone(WNDPROC, UINT, Target, WNDPROC) { ++g_gone; }
static void Back(int, WNDPROC) { ++g_back; }

// A window whose class's procedure is a page of code of its own (as D2RLoader's start-up one): it can be freed.
struct Window {
    HWND h = nullptr;
    void* page = nullptr;
    int entries = 0;
    explicit Window(WNDPROC cls, bool freeable = false) {
        for (int k = 0; k < kEntries; ++k) chain::g_under.Put(k, 0);
        if (freeable) {
            page = VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
            unsigned char code[12] = {0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE0};   // mov rax, cls; jmp rax
            std::memcpy(code + 2, &cls, 8);
            std::memcpy(page, code, sizeof code);
            cls = (WNDPROC)page;
        }
        WNDCLASSW wc{};
        wc.lpfnWndProc = cls;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.lpszClassName = L"wndproc_top_test";
        RegisterClassW(&wc);
        h = CreateWindowW(L"wndproc_top_test", L"t", WS_OVERLAPPEDWINDOW, 0, 0, 100, 100, nullptr, nullptr, wc.hInstance, nullptr);
    }
    ~Window() {
        SetWindowLongPtrW(h, GWLP_WNDPROC, (LONG_PTR)&DefWindowProcW);
        DestroyWindow(h);
        UnregisterClassW(L"wndproc_top_test", GetModuleHandleW(nullptr));
        if (page) VirtualFree(page, 0, MEM_RELEASE);
    }
    WNDPROC Top() const { return (WNDPROC)GetWindowLongPtrW(h, GWLP_WNDPROC); }
    WNDPROC Ours() { return chain::PutIn(h, entries++); }
    WNDPROC Put(WNDPROC p) { return (WNDPROC)SetWindowLongPtrW(h, GWLP_WNDPROC, (LONG_PTR)p); }
    // the loader's start-up window retired (D2RCore.dll+5F83D0): the class's procedure Windows' default, the page freed
    void Retire() {
        g_startAlive = false;
        SetClassLongPtrW(h, GCLP_WNDPROC, (LONG_PTR)&DefWindowProcW);
        VirtualFree(page, 0, MEM_RELEASE);
        page = nullptr;
    }
};

static void Say(bool ok, const char* what) {
    char b[400];
    snprintf(b, sizeof b, "%s (body %d, plugin %d, D2RCore's %d, start-up window's %d, game %d)", what, g_body, g_plugin, g_core, g_start, g_game);
    Check(ok, b);
}

static void Rules() {
    Check(Retake(true, 0, 0) && Retake(true, kMaxRetakes - 1, 0), "ticked: in again with no size asked for (a flat game), each time up to the limit");
    Check(!Retake(true, kMaxRetakes, 0) && !Retake(true, kMaxRetakes, 5), "ticked: not past the limit - two that each want to be first do not trade places forever");
    Check(!Retake(false, 0, 0) && !Retake(false, 0, 1), "unticked: not in again for a flat game (as before)");
    Check(Retake(false, 0, 2) && !Retake(false, 1, 9), "unticked: in again once, after two unanswered sizes (as before)");
    Check(!HandedBack(-1, 0) && !HandedBack(-1, 3), "no message in ours: a new one, at whatever entry the window calls");
    Check(HandedBack(2, 1) && HandedBack(2, 0) && HandedBack(1, 0), "at an entry under the one ours is handing it down from: handed back");
    Check(!HandedBack(2, 2), "at the window's own entry from inside our call: a new message (sent while the game handles one)");
    Check(WentRound(1, 1, false, true) && WentRound(0, 1, false, true) && !WentRound(1, 1, true, true) && !WentRound(1, 1, false, false) && !WentRound(-1, 0, false, true) && !WentRound(2, 1, false, true),
          "back at the entry it is handed down from or a newer one, the same, the window calling another: went round - not a message sent anew, not another one");
    bool apart = true, known = true;
    for (int k = 0; k < kEntries; ++k) {
        known = known && chain::IndexOf(chain::EntryAt(k)) == k;
        for (int j = 0; j < k; ++j) apart = apart && chain::EntryAt(j) != chain::EntryAt(k);
    }
    Check(apart && known, "each entry an address of its own (the linker folds none together), and known as ours");
    Check(chain::IndexOf(&GameProc) < 0 && chain::IndexOf(nullptr) < 0 && !chain::EntryAt(kEntries) && !chain::EntryAt(-1), "another's procedure, none, an entry past the end: not ours");
    Under u;
    u.Put(0, 10); u.Put(1, 20); u.Put(2, 30); u.Put(3, 20);
    Check(u.At(0) == 10 && u.At(1) == 10 && u.At(2) == 30 && u.At(3) == 20, "one that put itself in again: only its newest place counts");
    Under v;
    v.Put(0, 10); v.Put(1, 10);
    Check(v.At(0) == 0 && v.At(1) == 10, "the one under ours at first, in again over ours: nothing known under ours at first (the class's gets it)");
}

// rivas_10: D2RCore's in over ours, not calling it.
static void Core() {
    Window win(&GameProc);
    win.Ours();
    g_coreSaved = win.Put(&CoreProc);
    g_startAlive = false;
    Reset(WM_KEYDOWN);
    SendMessageW(win.h, WM_KEYDOWN, 'W', 0);
    Say(g_game == 1 && g_body == 0, "D2RCore's in over ours, not calling it: W reaches the game (rivas_10's report)");
    Check(win.Ours() == &CoreProc, "ours in again: the one under it is D2RCore's");
    Reset(WM_KEYDOWN);
    SendMessageW(win.h, WM_KEYDOWN, 'W', 0);
    Say(g_game == 0 && g_body == 1, "ours on top again: W kept from the game");
    Reset(WM_KEYDOWN);
    SendMessageW(win.h, WM_KEYDOWN, 'E', 0);
    Say(g_game == 1 && g_body == 1 && g_core == 1, "ours on top again: E reaches the game once, through D2RCore's");
}

// Reports 537 - 539: the start-up window's procedure, ours, D2RCore's, ours, a plugin's SetWindowSubclass, ours.
static void Subclass() {
    Window win(&StartProc, true);
    g_startAlive = true;
    win.Ours();
    g_coreSaved = win.Put(&CoreProc);
    win.Ours();
    Check(SetWindowSubclass(win.h, &PluginProc, 1, 0) != FALSE && chain::IndexOf(win.Top()) < 0, "a plugin's SetWindowSubclass in over ours (comctl32's procedure first)");
    win.Ours();
    Reset(WM_KEYDOWN);
    SendMessageW(win.h, WM_KEYDOWN, 'E', 0);
    Say(g_body == 1 && g_plugin == 1 && g_core == 1 && g_start == 1 && g_game == 0, "the start-up window there: E through all, to it, once each");
    win.Retire();
    Reset(WM_KEYDOWN);
    SendMessageW(win.h, WM_KEYDOWN, 'E', 5);
    Say(g_body == 1 && g_plugin == 1 && g_core == 1 && g_game == 1 && g_gameW == 'E' && g_gameL == 5 && !g_gone, "the start-up window gone: E reaches the game (537 - 539: it did not)");
    Reset(WM_KEYDOWN);
    SendMessageW(win.h, WM_KEYDOWN, 'W', 0);
    Say(g_body == 1 && g_plugin == 0 && g_game == 0, "W kept from the game and from the plugin");
    Reset(WM_LBUTTONDOWN);
    SendMessageW(win.h, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(30, 40));
    Say(g_body == 1 && g_plugin == 1 && g_core == 1 && g_game == 1 && g_gameL == MAKELPARAM(60, 80), "a click: once each, its position made the game's pixel once");
    Reset(WM_SYSCOMMAND);
    SendMessageW(win.h, WM_SYSCOMMAND, 0, 0);
    Say(g_game == 1, "the window's own commands (its X) reach the game");
    // the game has the same message sent again while it handles it (report 500: WM_IME_SETCONTEXT)
    Reset(kNested);
    g_nestedOnce = false;
    SendMessageW(win.h, kNested, 1, (LPARAM)0xC000000F);
    Say(g_body == 2 && g_plugin == 2 && g_core == 2 && g_game == 2 && !g_gone, "the same message sent again from inside the game: the game gets both (500: the second went to the freed code)");
    RemoveWindowSubclass(win.h, &PluginProc, 1);
    Reset(WM_KEYDOWN);
    SendMessageW(win.h, WM_KEYDOWN, 'E', 0);
    Say(g_body == 1 && g_plugin == 0 && g_core == 1 && g_game == 1, "the plugin's subclass taken off again, ours over it: E still reaches the game");
    Check(chain::t_at == -1, "nothing left of a message once it is done");
}

// Report 500's own chain: the start-up window's, ours, D2RCore's, ours, and the same message sent again from inside the game.
static void Nested() {
    Window win(&StartProc, true);
    g_startAlive = true;
    win.Ours();
    g_coreSaved = win.Put(&CoreProc);
    win.Ours();
    win.Retire();
    Reset(kNested);
    g_nestedOnce = false;
    SendMessageW(win.h, kNested, 1, (LPARAM)0xC000000F);
    Say(g_body == 2 && g_core == 2 && g_game == 2 && !g_gone, "report 500's chain (no plugin): the game gets both, the freed code is never asked for");
}

// One that takes itself out by putting back what it went in over: the window calls an older entry of ours.
static WNDPROC g_outSaved = nullptr;
static LRESULT CALLBACK OutProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == g_count) ++g_plugin;
    return CallWindowProcW(g_outSaved, h, m, w, l);
}
static void TakenOut() {
    Window win(&GameProc);
    win.Ours();
    g_outSaved = win.Put(&OutProc);
    win.Ours();
    win.Put(g_outSaved);
    Check(chain::IndexOf(win.Top()) == 0, "one that went in over ours put it back: the window calls ours, its first entry");
    Reset(WM_KEYDOWN);
    SendMessageW(win.h, WM_KEYDOWN, 'W', 0);
    Say(g_body == 1 && g_game == 0 && g_plugin == 0, "W still kept");
    Reset(WM_KEYDOWN);
    SendMessageW(win.h, WM_KEYDOWN, 'E', 0);
    Say(g_body == 1 && g_game == 1 && g_plugin == 0, "E reaches the game, not the one that left");
}

// One that keeps itself first, as ours does: under ours, then in again over it, before ours is in again.
static void Again() {
    for (int before = 0; before < 2; ++before) {
        Window win(&GameProc);
        if (!before) win.Ours();
        g_outSaved = win.Put(&OutProc);
        win.Ours();
        g_outSaved = win.Put(&OutProc);
        Reset(WM_KEYDOWN);
        SendMessageW(win.h, WM_KEYDOWN, 'E', 0);
        Say(g_body == 1 && g_game == 1 && g_plugin <= 2, before ? "one there before ours, in again over it: E reaches the game once, no going round"
                                                                : "one in over ours, ours over it, that one in again: E reaches the game once, no going round");
        win.Ours();
        Reset(WM_KEYDOWN);
        SendMessageW(win.h, WM_KEYDOWN, 'E', 0);
        Say(g_body == 1 && g_game == 1 && g_plugin == 1, "... ours in again: once each");
    }
}

// ---- a saved procedure whose code is gone ----
static void NoCode() {
    using chain::ProcCallable;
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
    {
        Window win(&GameProc);
        win.Ours();
        chain::g_under.Put(0, (uintptr_t)rw);
        Reset(WM_KEYDOWN);
        SendMessageW(win.h, WM_KEYDOWN, 'E', 0);
        Say(g_game == 1 && g_gone == 1, "the only one under ours gone: no crash, E reaches the window class's procedure");
        Reset(WM_KEYDOWN);
        SendMessageW(win.h, WM_KEYDOWN, 'W', 0);
        Say(g_game == 0, "... and W is still kept");
    }
    {
        Window win(&StartProc);   // (the class's procedure is not the game's)
        win.Put(&GameProc);
        win.Ours();
        win.Put(&OutProc);
        win.Ours();
        chain::g_under.Put(1, (uintptr_t)rw);
        Reset(WM_KEYDOWN);
        SendMessageW(win.h, WM_KEYDOWN, 'E', 0);
        Say(g_game == 1 && g_start == 0 && g_gone == 1, "the newest under ours gone (a plugin unloaded): E reaches the one under that, the game's - not the class's");
    }
    VirtualFree(rw, 0, MEM_RELEASE);
}

// ---- programs in at random, each keeping what it went in over; some put themselves in again ----
constexpr int kPrograms = 4;
static WNDPROC g_saved[kPrograms];
static int g_seen[kPrograms];
template <int I>
static LRESULT CALLBACK Program(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == g_count) ++g_seen[I];
    return CallWindowProcW(g_saved[I], h, m, w, l);
}
static void Random() {
    const WNDPROC programs[kPrograms] = {&Program<0>, &Program<1>, &Program<2>, &Program<3>};
    std::mt19937 rng(20261225);
    int runs = 0, bad = 0, again = 0, exact = 0, gaps = 0, badGaps = 0;
    for (int run = 0; run < 500; ++run) {
        Window win(&GameProc);
        bool in[kPrograms]{}, twice = false;
        auto putIn = [&](int i) { again += in[i]; in[i] = true; g_saved[i] = win.Put(programs[i]); };
        auto held = [&](int i) { for (int j = 0; j < kPrograms; ++j) if (in[j] && g_saved[j] == programs[i]) return true; return false; };
        if (rng() % 2) putIn((int)(rng() % kPrograms));   // one there before ours
        win.Ours();
        for (int step = 0; step < kMaxRetakes; ++step) {
            bool lastAgain = false;
            for (int n = 1 + (int)(rng() % 2), last = -1; n > 0; --n) {   // one or two before ours is in again
                int i = (int)(rng() % kPrograms);
                if (i == last) continue;
                // (in again: only one that went in over ours. Over or under another program's, those two go round without us as well)
                if (in[i] && (last >= 0 || held(i) || chain::IndexOf(g_saved[i]) < 0)) continue;
                twice = twice || lastAgain;   // (one in again and another over it at once: ours never saw it first, its old place stays - it may see a message more than once)
                lastAgain = in[i];
                putIn(last = i);
                Reset(WM_LBUTTONDOWN);   // before ours is in again: no going round, the mod and the game each have it once
                SendMessageW(win.h, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(3, 4));
                ++gaps;
                badGaps += !(g_body == 1 && g_game == 1 && g_gameL == MAKELPARAM(6, 8) && !g_gone);
            }
            win.Ours();
            Reset(WM_LBUTTONDOWN);
            for (int& s : g_seen) s = 0;
            SendMessageW(win.h, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(3, 4));
            bool ok = g_body == 1 && g_game == 1 && g_gameL == MAKELPARAM(6, 8) && !g_gone;
            for (int i = 0; i < kPrograms; ++i) ok = ok && (g_seen[i] == (in[i] ? 1 : 0) || (twice && in[i] && g_seen[i] >= 1 && g_seen[i] <= 3));
            exact += !twice;
            ++runs;
            bad += !ok;
        }
    }
    char b[200];
    snprintf(b, sizeof b, "programs in at random, %d of them again over ours: a click seen once by the mod, by the game and by each (%d chains, %d wrong; in %d of them one may see it again)", again, runs, bad, runs - exact);
    Check(!bad && runs == 2500 && again > 500 && exact > 1500, b);
    snprintf(b, sizeof b, "... and in the moment before ours is in again: by the mod and by the game once (%d, %d wrong)", gaps, badGaps);
    Check(!badGaps && gaps > 2000, b);
}

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    chain::g_hooks = {&Body, &Back, &Gone};
    Rules();
    Core();
    Subclass();
    Nested();
    TakenOut();
    Again();
    NoCode();
    Random();
    Check(g_back > 0, "the log's word for a message handed back was asked for");
    std::printf("wndproc_top_test: %s (%d checks)\n", g_fail ? "FAILED" : "all passed", g_checks);
    return g_fail ? 1 : 0;
}
