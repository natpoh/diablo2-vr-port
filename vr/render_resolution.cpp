// [render] vr_resolution - see render_resolution.h. The real thing: the game's window, and the two user32 calls
// the game reads its cursor by. Shape after bearstonem/d2r-pcvr's steamvr/render_resolution.cpp (MIT).

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "render_resolution.h"

#include <intrin.h>
#include <MinHook.h>

#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <mutex>

#include "band_icons.h"
#include "render_window.h"
#include "vram_guard.h"

namespace vrres {
namespace {

void (*g_log)(const char*) = nullptr;
void Say(const char* fmt, ...) {
    if (!g_log) return;
    char b[512];
    va_list a;
    va_start(a, fmt);
    vsnprintf(b, sizeof b, fmt, a);
    va_end(a);
    g_log(b);
}

RenderWindow g_window;
Controller g_ctl;
Fallback g_fallback;                 // (the draw thread's)
std::atomic<bool> g_forgetFallback{false};
std::atomic<HWND> g_attached{nullptr};
std::atomic<bool> g_hero{false};
std::atomic<bool> g_frontend{false};   // [render] menu_wide: the menus' scene has stood a while
std::atomic<bool> g_reshade{true};     // ReShade drives the present: [render] menu_wide stands down (until vrcam says otherwise)
MenuWide g_menuWide;                   // (the draw thread's)
// [render] vram_guard (vram_guard.h): the guard under its lock (the 10 s line's thread reads, the draw thread resets), its cap mirrored for Update
std::mutex g_guardLock;
vramguard::Guard g_guard;
std::atomic<bool> g_guardOn{false};
std::atomic<uint32_t> g_guardCap{0};
std::atomic<bool> g_guardEarly{false};   // [render] vram_guard_early
std::atomic<bool> g_guardScale{false};   // [render] vram_guard_game_scale
std::atomic<bool> g_guardSmallFloor{false};   // [render] vram_guard_small_floor
std::atomic<bool> g_guardPrecheck{false};     // [render] vram_guard_precheck
std::atomic<uint64_t> g_lastUsage{0}, g_lastBudget{0}, g_dedicated{0};   // the last reading (the 10 s line's thread) and the card's own memory
std::atomic<bool> g_precheckDue{false};       // a new size picked: judged before it is asked for (the draw thread's)
uint64_t g_precheckSince = 0;
constexpr uint64_t kPrecheckWaitMs = 5000;    // no reading yet: the size held back this long at most, then asked for as before

// -- the pointer: the game reads its cursor as GetCursorPos + ScreenToClient and moves it as ClientToScreen +
// SetCursorPos (D2R.exe 3.3.93787 under D2RLoader 1.3.1: 0x14120A020 and 0x14120A290, read off the memory image).
// Called from the game's own code the point is mapped between the window's pixels and the game's; called from
// anything else (ReShade, D2RLoader, this plugin's laser and mouse look) it is the window's, as it always was.
using Convert = BOOL(WINAPI*)(HWND, LPPOINT);
Convert g_screenToClient = nullptr, g_clientToScreen = nullptr;
uintptr_t g_gameBegin = 0, g_gameEnd = 0;
std::atomic<bool> g_hooksReady{false};
std::once_flag g_setup;
std::atomic<uint32_t> g_fromGame{0};

bool FromGame(void* address) {
    const auto p = reinterpret_cast<uintptr_t>(address);
    return p >= g_gameBegin && p < g_gameEnd;
}
void TellFirstCall(void* address, const char* name) {
    if (g_fromGame.fetch_add(1) != 0) return;
    Say("vrcam: render size - the game's own %s call is mapped (first from D2R.exe+%llX)", name,
        (unsigned long long)(reinterpret_cast<uintptr_t>(address) - g_gameBegin));
}
BOOL WINAPI ScreenToClientHook(HWND h, LPPOINT p) {
    void* const from = _ReturnAddress();
    const BOOL ok = g_screenToClient(h, p);
    if (ok && p && FromGame(from)) {
        Pt q{p->x, p->y};
        if (g_window.Remap(h, &q, true)) { p->x = q.x; p->y = q.y; TellFirstCall(from, "ScreenToClient"); }
    }
    return ok;
}
BOOL WINAPI ClientToScreenHook(HWND h, LPPOINT p) {
    void* const from = _ReturnAddress();
    if (p && FromGame(from)) {
        Pt q{p->x, p->y};
        if (g_window.Remap(h, &q, false)) { p->x = q.x; p->y = q.y; TellFirstCall(from, "ClientToScreen"); }
    }
    return g_clientToScreen(h, p);
}

void Setup() {
    g_gameBegin = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(g_gameBegin);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(g_gameBegin + dos->e_lfanew);
    g_gameEnd = g_gameBegin + nt->OptionalHeader.SizeOfImage;
    HMODULE user = GetModuleHandleW(L"user32.dll");
    void* a = user ? reinterpret_cast<void*>(GetProcAddress(user, "ScreenToClient")) : nullptr;
    void* b = user ? reinterpret_cast<void*>(GetProcAddress(user, "ClientToScreen")) : nullptr;
    if (!a || !b) { Say("vrcam: render size - user32 has no ScreenToClient / ClientToScreen to map: the window's own size stays"); return; }
    const MH_STATUS init = MH_Initialize();
    if (init != MH_OK && init != MH_ERROR_ALREADY_INITIALIZED) { Say("vrcam: render size - MinHook did not start (%d): the window's own size stays", (int)init); return; }
    if (MH_CreateHook(a, reinterpret_cast<void*>(&ScreenToClientHook), reinterpret_cast<void**>(&g_screenToClient)) != MH_OK) {
        Say("vrcam: render size - ScreenToClient could not be hooked: the window's own size stays");
        return;
    }
    if (MH_CreateHook(b, reinterpret_cast<void*>(&ClientToScreenHook), reinterpret_cast<void**>(&g_clientToScreen)) != MH_OK) {
        MH_RemoveHook(a);
        Say("vrcam: render size - ClientToScreen could not be hooked: the window's own size stays");
        return;
    }
    const bool ok = MH_EnableHook(a) == MH_OK && MH_EnableHook(b) == MH_OK;
    if (!ok) { MH_DisableHook(a); MH_DisableHook(b); MH_RemoveHook(a); MH_RemoveHook(b); }
    g_hooksReady.store(ok);
    Say(ok ? "vrcam: render size - the game's cursor calls (ScreenToClient, ClientToScreen) are watched, D2R.exe %p-%p"
           : "vrcam: render size - the cursor hooks did not enable: the window's own size stays",
        (void*)g_gameBegin, (void*)g_gameEnd);
}

std::atomic<bool> g_uiBand{false};   // [render] ui_band_16x9
// [frontend] / [campfire]: the menu scene round you - the band answered from the window's own size too, no render size in force (the main menu
// had none: the band never reached its layout, laid out on the square window - narrow, and cut off below the band; Serg 2026-11-26)
std::atomic<bool> g_bandNoSize{false};
// [frontend] scene_3d: the menu scenes at the size picked, as soon as the menus' scene has stood a while - a render size in force there as in a
// game (else the main menu kept the window's own size until a game had been entered), so the 16:9 band reaches its layout by the game's own path
std::atomic<bool> g_menusPicked{false};
std::atomic<uint32_t> g_clientSizeTold{0};   // [render] vr_resolution_ui: said once for the interface (1) and the cursor (2)

}  // namespace

uint64_t ClientSizeAnswer(Asker asker, uint64_t native, bool on) {
    Size game = g_window.Logical(g_attached.load());
    if (!game && g_bandNoSize.load() && g_uiBand.load()) game = FromNative(native);   // (the cursor's answer stays the window's own then)
    const uint64_t answer = CanvasAnswer(asker, game, native, on, g_uiBand.load());
    if (answer != native) {   // said once for the interface and once for the cursor
        const uint32_t bit = asker == Asker::Ui ? 1u : 2u;
        if (!(g_clientSizeTold.fetch_or(bit) & bit)) {
            const Size n = FromNative(native), a = FromNative(answer);
            Say("vrcam: render size - the game's %s is given %ux%u, not the window's %ux%u ([render] vr_resolution_ui)",
                asker == Asker::Ui ? (g_uiBand.load() ? "interface (a 16:9 band at the picture's top, [render] ui_band_16x9)" : "interface (the whole picture)")
                                   : "cursor clamp (the whole picture)", a.w, a.h, n.w, n.h);
        }
    }
    return answer;
}
void SetUiBand(bool on) {
    if (g_uiBand.exchange(on) == on) return;
    g_clientSizeTold.store(0);   // the interface's answer said again
    Say("vrcam: render size - the interface %s ([render] ui_band_16x9): laid out again", on ? "in a 16:9 band at the picture's top, as d2r-pcvr" : "over the whole picture");
    ClientSizeReflow();
}
// [render] ui_band_16x9 2: the band only while the inventory is open (alone, or beside the stash, a trader, the cube, the tabbed menu's pages) - in the
// world the interface is the whole picture and the toolbar at its bottom (with the band always on, 1, the toolbar sat mid-picture: test 0.213.4, as test-33).
// Each switch lays the interface out again: one WM_SIZE of the same size (ClientSizeReflow) as the panel opens and as it closes.
std::atomic<int> g_uiBandMode{0};
std::mutex g_bandPickLock;
bandicons::Hold g_bandPick;   // [render] ui_band_corner_icons: the icon's click in force until the ini says the same (PickUiBandMode)
void SetUiBandMode(int mode) {
    mode = mode < 0 || mode > 2 ? 0 : mode;
    {
        std::lock_guard<std::mutex> g(g_bandPickLock);
        const int held = g_bandPick.Apply(mode, GetTickCount64());
        if (held != mode) return;   // (the click's own write not read back yet)
    }
    if (g_uiBandMode.exchange(mode) != mode)
        Say("vrcam: render size - [render] ui_band_16x9 %d: the interface %s", mode,
            mode == 1 ? "in a 16:9 band always" : mode == 2 ? "in a 16:9 band while the inventory (stash, trader, cube, the tabbed menu) is open, the whole picture otherwise"
                      : "over the whole picture");
}
void PickUiBandMode(int mode) {
    mode = mode < 0 || mode > 2 ? 0 : mode;
    {
        std::lock_guard<std::mutex> g(g_bandPickLock);
        g_bandPick.Pick(mode, GetTickCount64());
    }
    if (g_uiBandMode.exchange(mode) != mode)
        Say("vrcam: render size - [render] ui_band_16x9 %d picked by the icon over the menu ([render] ui_band_corner_icons): the interface %s", mode,
            mode == 1 ? "in a 16:9 band always" : mode == 2 ? "in a 16:9 band while the inventory is open" : "over the whole picture");
}
int UiBandMode() { return g_uiBandMode.load(); }
void SetMenusAtPickedSize(bool on) { g_menusPicked.store(on); }
std::atomic<bool> g_bandHelpers{false};
void SetBandForHelpers(bool on) {
    if (g_bandHelpers.exchange(on) == on) return;
    g_clientSizeTold.store(0);
    Say("vrcam: render size - the interface <-> client helpers %s ([frontend] band_all)", on ? "answered the 16:9 band too (the main menu laid out 16:9)" : "answered the whole picture again");
    if (g_uiBand.load()) ClientSizeReflow();
}
bool BandForHelpers() { return g_bandHelpers.load() && g_uiBand.load(); }
bool RenderSizeInForce() { return (bool)g_window.Logical(g_attached.load()); }
uint32_t SizeUnanswered() { return g_window.Unanswered(); }
void AskAgain() {
    g_window.Unstick();
    g_ctl.OptionsApplied(GetTickCount64());   // (sent again forced once it has settled; its retries begin again)
}
void SetBandWithoutSize(bool on) {
    if (g_bandNoSize.exchange(on) == on) return;
    g_clientSizeTold.store(0);
    if (g_uiBand.load()) ClientSizeReflow();   // (laid out again with the new answer)
}
bool UiBandActive() { return g_uiBand.load(); }
void UiBandTick(bool inventoryOpen) {
    const int m = g_uiBandMode.load();
    SetUiBand(m == 1 || (m == 2 && inventoryOpen));
}
void ClientSizeReflow() {
    if (const HWND h = g_attached.load(); h && g_window.Logical(h)) g_window.Request(h, g_window.Logical(h), true);
}

void SetLogger(void (*log)(const char*)) { g_log = log; }
void Attach(HWND window) { g_attached.store(window); }
void SetHeroReady(bool ready) { g_hero.store(ready); }
void SetFrontendReady(bool ready) { g_frontend.store(ready); }
void SetReShade(bool on) { g_reshade.store(on); }
bool Handle(HWND window, UINT message, WPARAM w, LPARAM& l, WNDPROC original, LRESULT& result) {
    return g_window.Handle(window, message, w, l, original, result);
}

void Update(HWND window, bool running, Size recommended, Size maximum, Size output, const rendersize::Pick& pick, bool menuWide) {
    static Size toldWant, toldSel, toldWide;
    static rendersize::Pick toldPick;
    if (!window || window != g_attached.load()) return;   // vrcam's window procedure is not on this window (yet)
    if (menuWide && !MenuWideApplies(menuWide, g_reshade.load())) {
        static bool told = false;
        if (!told) {
            told = true;
            Say("vrcam: render size - the menus stay in the picture's shape: [render] menu_wide works only without ReShade ([render] no_reshade=1) - "
                "under ReShade a resize of the character screen froze a player's game (0.186)");
        }
        menuWide = false;
    }
    if (g_forgetFallback.exchange(false)) g_fallback.Reset();
    // Desktop with nothing of ours in force - the default - is no work at all, present after present.
    if (pick.kind == rendersize::Kind::Desktop && !menuWide && !g_ctl.InForce() && !g_window.Logical(window)) return;
    Size sel = Select(pick, recommended, maximum);
    // [render] vram_guard: a new size picked (the slider, the headset's box) is the player's word again - the guard's cap goes
    static rendersize::Pick guardPick;
    if (!(pick == guardPick)) {
        const bool had = g_guardCap.load() != 0;
        guardPick = pick;
        {
            std::lock_guard<std::mutex> g(g_guardLock);   // (the cap's mirror under the lock too: a reading between the two would leave one)
            g_guard.Reset();
            g_guardCap.store(0);
        }
        if (had) Say("vrcam: render size - a new size picked: the video memory guard's cap let go ([render] vram_guard)");
        g_precheckDue.store(true);
        g_precheckSince = GetTickCount64();
    }
    // [render] vram_guard_precheck (vram_guard.h PreCap): a size bigger than what runs is judged against the last reading before it is asked
    // for - the picture grows only as far as the budget holds (the guard's own cap, let go with the next pick). No reading yet: held back a
    // few seconds (the window's own size meanwhile), then asked for as before.
    bool precheckHold = false;
    if (g_precheckDue.load() && sel) {
        if (!g_guardOn.load() || !g_guardPrecheck.load() || !running) {
            if (!running) { /* no session: judged when one runs */ } else g_precheckDue.store(false);
        } else if (const uint64_t budget = g_lastBudget.load(); budget) {
            g_precheckDue.store(false);
            Size now = g_ctl.InForce();
            RECT rc{};
            if (!now && GetClientRect(window, &rc)) now = {(uint32_t)rc.right, (uint32_t)rc.bottom};
            const uint64_t usage = g_lastUsage.load(), own = g_dedicated.load();
            double bpp;
            uint32_t pre;
            {
                std::lock_guard<std::mutex> g(g_guardLock);
                bpp = g_guard.Bpp();
                pre = vramguard::PreCap(sel, now, usage, budget, bpp, vramguard::Floor(g_guardSmallFloor.load(), own));
                if (pre && (!g_guard.Cap() || pre < g_guard.Cap())) { g_guard.SetCap(pre); g_guardCap.store(pre); }
            }
            if (pre)
                Say("vrcam: render size - %ux%u judged before it is asked for: %llu of %llu MiB now at %ux%u, about %.0f bytes a pixel more - it "
                    "would not fit in %.0f %% of the budget: a long side of %u at most ([render] vram_guard_precheck; a new pick judges again)",
                    sel.w, sel.h, (unsigned long long)(usage >> 20), (unsigned long long)(budget >> 20), now.w, now.h, bpp, vramguard::kAim * 100.0, pre);
        } else if (GetTickCount64() - g_precheckSince < kPrecheckWaitMs) {
            precheckHold = true;
        } else {
            g_precheckDue.store(false);
            Say("vrcam: render size - no video memory reading in %llu s: the size asked for unjudged ([render] vram_guard_precheck)",
                (unsigned long long)(kPrecheckWaitMs / 1000));
        }
    }
    const uint32_t cap = g_guardOn.load() ? g_guardCap.load() : 0;
    const Size uncapped = sel;
    sel = vramguard::Capped(sel, cap);
    if (precheckHold) sel = {};   // (the window's own size until a reading judges it)
    // [render] menu_wide: the menus' 16:9 picture, as wide as the size picked - or the window, the window's own size picked
    Size wide;
    if (menuWide && running && maximum) {
        Size base = sel;
        RECT rc{};
        if (!base && GetClientRect(window, &rc)) base = vramguard::Capped({(uint32_t)rc.right, (uint32_t)rc.bottom}, cap);
        wide = Fit(Wide(base), maximum);
    }
    if (sel || wide) std::call_once(g_setup, Setup);
    if (!g_hooksReady.load()) sel = wide = {};   // no way to map the cursor: the window's own size stays
    const Size asked = sel;
    sel = g_fallback.Apply(sel);                 // a size the runtime refused: the last one it took
    if (wide && g_fallback.Apply(wide) != wide) wide = {};   // a refused menus' size: the menus as the size picked has them
    if (maximum && (!(pick == toldPick) || sel != toldSel)) {   // (the runtime's limits come with its session: nothing to say before)
        toldPick = pick;
        toldSel = sel;
        char what[48];
        if (pick.kind == rendersize::Kind::Headset) snprintf(what, sizeof what, "the headset's recommendation");
        else snprintf(what, sizeof what, "a square of %d", pick.side);
        if (pick.kind == rendersize::Kind::Desktop) { /* Desktop: nothing to say unless a size was in force (below) */ }
        else if (!sel)
            Say("vrcam: render size - %s asked for, but none can be had (%s): the window's own size stays", what,
                !g_hooksReady.load() && Select(pick, recommended, maximum) ? "no cursor hooks"
                : asked ? "the runtime refused it and took none before" : "below the least or no recommendation");
        else if (sel != uncapped && uncapped)
            Say("vrcam: render size - %s: %ux%u, lowered from %ux%u by the video memory guard ([render] vram_guard, a long side of %u at most) "
                "(the headset recommends %ux%u, takes %ux%u at most)", what, sel.w, sel.h, uncapped.w, uncapped.h, cap,
                recommended.w, recommended.h, maximum.w, maximum.h);
        else
            Say("vrcam: render size - %s: %ux%u (the headset recommends %ux%u, takes %ux%u at most)", what, sel.w, sel.h,
                recommended.w, recommended.h, maximum.w, maximum.h);
    }
    const uint64_t now = GetTickCount64();
    const Ask ask = g_menusPicked.load() && g_frontend.load() && sel ? Ask{sel, true}
                                                                    : g_menuWide.Step(now, menuWide, g_frontend.load(), g_hero.load(), sel, wide, g_ctl.InForce());
    if (ask.want == wide && wide && wide != toldWide)
        Say("vrcam: render size - the game's menus at 16:9: %ux%u ([render] menu_wide; %s in a game)", wide.w, wide.h,
            sel ? "the size picked" : "the window's own size");
    toldWide = ask.want == wide ? wide : Size{};
    Inputs in;
    in.now = now;
    in.running = running;
    in.hero = ask.now;
    in.want = ask.want;
    in.output = output;
    const Decision d = g_ctl.Step(in);
    g_window.Request(window, d.want, d.force);
    {   // a request the window's procedure did not answer: sent again (render_window.h) - said for the first few
        static uint32_t toldResends = 0;
        const uint32_t resends = g_window.Unanswered();
        if (resends != toldResends && toldResends < 6) {
            toldResends = resends;
            Say("vrcam: render size - the game's window did not answer the size asked for in %llu s (posted to it): posted again "
                "(%u time(s) so far this game)", (unsigned long long)(RenderWindow::kUnansweredMs / 1000), resends);
        }
    }
    if (d.want != toldWant) {
        RECT rc{};
        GetClientRect(window, &rc);
        if (d.want) Say("vrcam: render size - the game is asked for %ux%u (its window stays %ldx%ld)", d.want.w, d.want.h, rc.right, rc.bottom);
        else if (toldWant) Say("vrcam: render size - the window's own size back (%ldx%ld)", rc.right, rc.bottom);
        toldWant = d.want;
    }
    if (d.note == Note::Retry) Say("vrcam: render size - the game's output is %ux%u, not %ux%u: asked again", output.w, output.h, d.want.w, d.want.h);
    else if (d.note == Note::GaveUp)
        Say("vrcam: render size - the game's output stays %ux%u, not %ux%u: given up until the choice or the game's options change",
            output.w, output.h, d.want.w, d.want.h);
}

void SetVramGuard(bool on) {
    if (g_guardOn.exchange(on) == on) return;
    if (!on) {   // off: as before - the size picked, whatever the card holds
        std::lock_guard<std::mutex> g(g_guardLock);
        const bool had = g_guardCap.exchange(0) != 0;
        g_guard.Reset();
        if (had) Say("vrcam: render size - the video memory guard off ([render] vram_guard=0): its cap let go, the size picked again");
        return;
    }
    Say("vrcam: render size - the video memory guard on ([render] vram_guard): the game's use of its video memory budget read every %u s; over it %d "
        "times in a row with a render size of ours in force - the size lowered (a long side of %u at the least), kept until another size is picked",
        (unsigned)(vramguard::kSampleMs / 1000), vramguard::kOverSamples, vramguard::kFloor);
}
bool VramGuardOn() { return g_guardOn.load(); }
void SetVramGuardOptions(bool early, bool gameScale, bool smallFloor, bool precheck) {
    const bool e = g_guardEarly.exchange(early), s = g_guardScale.exchange(gameScale);
    const bool f = g_guardSmallFloor.exchange(smallFloor), p = g_guardPrecheck.exchange(precheck);
    if (e == early && s == gameScale && f == smallFloor && p == precheck) return;
    Say("vrcam: render size - the video memory guard: a bigger size %s ([render] vram_guard_precheck); on a card under 7 GB its least is %u a side "
        "([render] vram_guard_small_floor), the game's Resolution Scale next %s", precheck ? "judged before it is asked for" : "asked for at once, judged after",
        vramguard::Floor(smallFloor, 1), gameScale ? "(vram_guard_game_scale)" : "- off");
    Say("vrcam: render size - the video memory guard: on a graphics card with under 7 GB of its own memory it judges at %s ([render] "
        "vram_guard_early); with no render size of ours (the flat game, the window's own picture) %s ([render] vram_guard_game_scale)",
        early ? "90 % of the budget" : "the budget itself", gameScale ? "the game's own Resolution Scale goes down a step" : "nothing to lower");
}
uint32_t VramCap() { return g_guardOn.load() ? g_guardCap.load() : 0; }
double VramSample(uint64_t usage, uint64_t budget, uint64_t dedicatedBytes) {
    if (!g_guardOn.load()) return 0.0;
    const Size inForce = g_ctl.InForce();
    g_lastUsage.store(usage);
    g_lastBudget.store(budget);
    g_dedicated.store(dedicatedBytes);
    const double trigger = vramguard::Trigger(g_guardEarly.load(), dedicatedBytes);
    const uint32_t floor = vramguard::Floor(g_guardSmallFloor.load(), dedicatedBytes);
    vramguard::Step st;
    double learnt;
    {
        std::lock_guard<std::mutex> g(g_guardLock);
        const uint64_t now = GetTickCount64();
        learnt = g_guard.Learn(now, usage, inForce);
        st = g_guard.Sample(now, usage, budget, inForce, trigger, g_guardScale.load(), floor);
        if (st.event == vramguard::Event::Lowered) g_guardCap.store(g_guard.Cap());
    }
    if (learnt > 0.0)
        Say("vrcam: render size - a resize read: about %.0f bytes of video memory a pixel of the picture on this card ([render] vram_guard_precheck "
            "judges the next bigger size by it)", learnt);
    if (st.event == vramguard::Event::ScaleDue) {
        Say("vrcam: render size - video memory at %llu of the game's budget of %llu MiB (%d readings in a row over %.0f %%) %s: the game's own "
            "Resolution Scale asked down ([render] vram_guard_game_scale; a side x %.2f)",
            (unsigned long long)(st.usage >> 20), (unsigned long long)(st.budget >> 20), vramguard::kOverSamples, trigger * 100.0,
            inForce ? "with the render size at the guard's least" : "with no render size of ours", st.factor);
        return st.factor;
    }
    if (st.event == vramguard::Event::Lowered) {
        const Size to = vramguard::Capped(inForce, st.to);
        Say("vrcam: render size - video memory over %.0f %% of the game's budget (%llu of %llu MiB, %d readings in a row) with %ux%u in force: lowered to "
            "%ux%u, a long side of %u ([render] vram_guard; the ini keeps the size picked - a new pick lets the cap go)",
            trigger * 100.0, (unsigned long long)(st.usage >> 20), (unsigned long long)(st.budget >> 20), vramguard::kOverSamples, inForce.w, inForce.h, to.w, to.h, st.to);
    } else if (st.event == vramguard::Event::AtFloor) {
        Say("vrcam: render size - video memory over %.0f %% of the game's budget (%llu of %llu MiB) with %ux%u in force, already at the guard's least (%u a "
            "side): nothing lower to ask ([render] vram_guard) - other settings (the game's texture quality, DLSS, shadows) must give room",
            trigger * 100.0, (unsigned long long)(st.usage >> 20), (unsigned long long)(st.budget >> 20), inForce.w, inForce.h, floor);
    }
    return 0.0;
}

void OptionsApplied() { g_ctl.OptionsApplied(GetTickCount64()); }
void SessionEnded() {
    g_ctl.Ended();
    g_forgetFallback.store(true);   // (a new session may hold what this one refused)
    g_window.Restore();
}
void SwapchainMade(uint32_t width, uint32_t height, bool ok) {
    const Size made{width, height}, asked = g_ctl.InForce();
    if (!asked || made != asked) return;   // not the size we asked for: the window's own, or one on its way out
    if (ok) { g_fallback.Took(made); return; }
    if (g_fallback.Refused(made)) {
        const Size back = g_fallback.Good();
        if (back) Say("vrcam: render size - the headset's runtime would not make swapchains of %ux%u: back to %ux%u, the last it took", made.w, made.h, back.w, back.h);
        else Say("vrcam: render size - the headset's runtime would not make swapchains of %ux%u and took none before: the window's own size", made.w, made.h);
    }
}
bool Active() { return (bool)g_ctl.InForce(); }
Size InForce() { return g_ctl.InForce(); }
bool GameSize(HWND window, Size* out) {
    const Size s = g_window.Logical(window);
    if (!s || !out) return false;
    *out = s;
    return true;
}

}  // namespace vrres
