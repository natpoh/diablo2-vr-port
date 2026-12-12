// panel_input.cpp - the laser's mouse in the game's controller layout (native OpenXR,
// [openxr] laser; docs/plan_laser_menus.md).
//
// What to hook and why was found by bearstonem/d2r-pcvr (MIT, a fork of D2R VR 0.152: its
// vr/panel_input.cpp), for this same build; written again here on our signatures
// (game_sigs.h, area "Laser menus"), so another build finds them by pattern.
//
// Mouse input switches D2R to its keyboard-and-mouse layout: the panels are laid out anew, the
// pad's focus is gone, and BodyWalk's next pad report switches it all back. While the laser owns
// the pointer (OwnPointer, a lease the draw thread refreshes every frame) and the layout is the
// pad's, it stays the pad's:
//   - the input-event preflight (0x13B480: asks for KB/M through LayoutRequest(0) and clears the
//     pads) is skipped - false is "no layout change pending", the event goes on to the widgets;
//   - LayoutRequest(0) (0x847630) is refused; LayoutRequest(1), the pad's, is left alone. D2RLoader 1.4.1 replaces
//     LayoutRequest with its own code (its bytes int3, its callers sent to relays in the game image) that still ends in the
//     transition behind it (0x8A5440, (UI root, method)): then the transition is hooked instead, the same refusal there, and
//     the pad's layout is asked for through it. The preflight's call is checked without its target, which 1.4.1 points at
//     its own relay. Found by bearstonem/d2r-pcvr #689 (MIT, 2026-12-08); written again here.
// Only the UI's pointer handling sees KB/M - "pointer context", thread-local on the UI thread:
//   - UISystem's six pointer callbacks (move, left down/up, right down/up, wheel), and UI dispatch
//     of InputMessage's mouse commands (FNV-1a of the names at +0 and +0x88, as the game hashes
//     them), run in it: the layout query (0x77E10) says KB/M there, and the focus' snap to the
//     nearest control (0x14F1D0) is off - it took an NPC's Yes/No away to a vendor grid beneath;
//   - FocusManager's update (0x8676E0) runs in it while the laser points, not while the pad
//     navigates (UseController);
//   - a pointer event the UI leaves is taken anyway: a click on a panel's empty part never walks
//     the hero.
// Nothing of the game's is written: no mode byte, no flag. Out of the lease every hook passes
// straight through.
//
// Item tooltips at once ([openxr] laser_tooltips, vr/laser_tooltip.h; also found by d2r-pcvr, its
// InstallTooltips / ControllerMode / OnKey): in the pad's layout the item tooltip waits 1000 ms and
// the equipped-item comparison waits for Shift. The tooltip's producer queues the style with a
// "delayed" flag, which is IsControllerLayout's answer at one call site (0x2C3DCA), and asks the
// key-state query (0x120A100) for Shift at another (0x2C3F07). While the laser hovers, the first
// answers "no" and the second "down" at those two sites only, by the caller's return address; the
// game's own tooltip and comparison, only earlier. Optional: it goes in only after every hook above
// and only when its tick box is on; if anything of it is not found the laser works as before.

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <intrin.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

#include <D2RLPlugin/api.h>

#include "log_async.h"   // [debug] log_async: the plugin's log lines through a ring and a writer thread (vr/log_queue.h); off = ctx->LogInfo as ever
#include "laser_tooltip.h"
#include "typed_keys.h"   // [openxr] laser_typing: a real key lets the keyboard layout in (Keep)
#include "view_gate.h"
#include "panel_input.h"
#include "focus_snap_guard.h"   // the focus code's snap with no pad cursor (the 0.228.0 crash at 0x867C97)
#include "plate_world.h"   // [hud] monster_bar_room: the plate hangs on the anchor only in the pad's layout
#include "sigscan.h"
#include "ally_portraits_wire.h"   // [hud] allies_merc_click: the key (MercKeyOn)

namespace gamestate { bool MercPanelAlone(); }   // vr/gamestate.cpp: the merc's inventory panel (the keyboard's, O) open outside the pad's tabbed menu

using namespace D2RL;

namespace panelinput {
namespace {

// Addresses in 3.3.93787 (the keys of game_sigs.h) and the bytes each starts with there.
constexpr uint64_t RVA_INPUT_ACTIVITY = 0x13B480, RVA_ACTIVITY_ASKS_KBM = 0x13B5EA, RVA_LAYOUT_REQUEST = 0x847630,
                   RVA_IS_CONTROLLER = 0x77E10, RVA_UI_DISPATCH = 0x843D90, RVA_MESSAGE_COMMAND = 0x866FBD,
                   RVA_FOCUS_UPDATE = 0x8676E0, RVA_CURSOR_SNAP = 0x14F1D0, RVA_FOCUS_SNAP_CALL = 0x867BD0;
// move, left down, left up, right down, right up, wheel
constexpr uint64_t RVA_POINTER[6] = {0x83F340, 0x83F400, 0x83F870, 0x83FCC0, 0x840120, 0x840DC0};
// sub rsp, 48h; call; test al, al; jne
const uint8_t kSigInputActivity[17] = {0x48,0x83,0xEC,0x48,0xE8,0xF7,0xC8,0xF3,0xFF,0x84,0xC0,0x0F,0x85,0xC2,0x01,0x00,0x00};
// xor ecx, ecx; call LayoutRequest - the preflight asks for KB/M
// (only checked, never patched; the call's target is not compared: the game's LayoutRequest, or D2RLoader 1.4.1's relay)
const uint8_t kSigActivityAsksKbm[3] = {0x33,0xC9,0xE8};
// lea rdi, [rbx+0E40h]; movzx esi, al - right after that call (its 5 bytes)
const uint8_t kSigAfterAsksKbm[10] = {0x48,0x8D,0xBB,0x40,0x0E,0x00,0x00,0x0F,0xB6,0xF0};
// mov edx, ecx; mov rcx, [manager]; test rcx, rcx; jne transition; xor al, al; ret
const uint8_t kSigLayoutRequest[21] = {0x8B,0xD1,0x48,0x8B,0x0D,0x37,0x8B,0xBF,0x02,0x48,0x85,0xC9,0x0F,0x85,0xFE,0xDD,0x05,0x00,0x32,0xC0,0xC3};
// the transition LayoutRequest jumps to with rcx = the UI root ([UiSystem]), edx = the method: push rbp; push rbx; push rsi;
// lea rbp, [rsp-220h]; sub rsp, 320h - hooked in LayoutRequest's place where D2RLoader 1.4.1 replaced it
constexpr uint64_t RVA_LAYOUT_TRANSITION = 0x8A5440;
const uint8_t kSigLayoutTransition[19] = {0x40,0x55,0x53,0x56,0x48,0x8D,0xAC,0x24,0xE0,0xFD,0xFF,0xFF,0x48,0x81,0xEC,0x20,0x03,0x00,0x00};
// sub rsp, 28h; call GameGlobals; cmp byte [rax+0DC8h], 0; jne; cmp byte [forced], 0
const uint8_t kSigIsController[25] = {0x48,0x83,0xEC,0x28,0xE8,0xF7,0xE1,0xFF,0xFF,0x80,0xB8,0xC8,0x0D,0x00,0x00,0x00,0x75,0x10,
                                      0x80,0x3D,0x4B,0xB4,0x9A,0x02,0x00};
const uint8_t kSigUiDispatch[16] = {0x40,0x53,0x56,0x57,0x48,0x83,0xEC,0x20,0x4C,0x89,0x7C,0x24,0x58,0x4C,0x8B,0xF9};
// mov rax, [rsi+88h]; mov rcx, FNV-1a("RightMouseButtonDown") - the command's hash at +0x88
const uint8_t kSigMessageCommand[17] = {0x48,0x8B,0x86,0x88,0x00,0x00,0x00,0x48,0xB9,0x8C,0x93,0x7C,0xAC,0x2C,0x17,0xD5,0x02};
const uint8_t kSigFocusUpdate[19] = {0x40,0x55,0x41,0x57,0x48,0x8D,0xAC,0x24,0x38,0xFD,0xFF,0xFF,0x48,0x81,0xEC,0xC8,0x03,0x00,0x00};
// movzx eax, byte [snap]; ret
const uint8_t kSigCursorSnap[8] = {0x0F,0xB6,0x05,0x25,0x95,0x93,0x02,0xC3};
// call CursorSnap; test al, al; je
const uint8_t kSigFocusSnapCall[13] = {0xE8,0xFB,0x75,0x8E,0xFF,0x84,0xC0,0x0F,0x84,0xAC,0x01,0x00,0x00};
const uint8_t kSigPointerMove[14] = {0x40,0x57,0x48,0x83,0xEC,0x20,0x48,0x8B,0xF9,0xE8,0x32,0x8A,0x83,0xFF};
// the five button callbacks start alike (a 0x320-byte frame)
const uint8_t kSigPointerButton[21] = {0x48,0x89,0x74,0x24,0x20,0x55,0x48,0x8D,0xAC,0x24,0xE0,0xFD,0xFF,0xFF,0x48,0x81,0xEC,
                                       0x20,0x03,0x00,0x00};
// Item tooltips at once (laser_tooltip.h): two call sites in the item tooltip's producer and the key-state query
constexpr uint64_t RVA_TOOLTIP_DELAY = 0x2C3DCA, RVA_TOOLTIP_COMPARE = 0x2C3F07, RVA_KEY_STATE = 0x120A100;
// call IsControllerLayout; lea r8, [rsp+20h]; mov [rbp+114h], al - the result is the queued tooltip's "delayed" flag
const uint8_t kSigTooltipDelay[16] = {0xE8,0x41,0x40,0xDB,0xFF,0x4C,0x8D,0x44,0x24,0x20,0x88,0x85,0x14,0x01,0x00,0x00};
// mov ecx, 10h (VK_SHIFT); call KeyState; test eax, eax; jne +8; cmp [rdi+632h], al; je - the comparison's Shift
const uint8_t kSigTooltipCompare[22] = {0xB9,0x10,0x00,0x00,0x00,0xE8,0xEF,0x61,0xF4,0x00,0x85,0xC0,0x75,0x08,
                                        0x38,0x87,0x32,0x06,0x00,0x00,0x74,0x72};
// sub rsp, 28h; call [GetAsyncKeyState]; shr eax, 0Fh; and eax, 1; add rsp, 28h; ret
const uint8_t kSigKeyState[21] = {0x48,0x83,0xEC,0x28,0xFF,0x15,0x86,0x6E,0xAA,0x00,0xC1,0xE8,0x0F,0x83,0xE0,0x01,0x48,0x83,0xC4,0x28,0xC3};
// [hud] allies_merc_click: InventoryItemManager::Update (0x1618A0) asks IsControllerLayout here and, in the pad layout, drops a cursor item on the
// ground (0x15BDF0) unless a pad panel holds it - the merc's panel O opens is not one. call IsControllerLayout; test al, al; je past it all
constexpr uint64_t RVA_MERC_CURSOR_DROP = 0x161946;
const uint8_t kSigMercCursorDrop[13] = {0xE8,0xC5,0x64,0xF1,0xFF,0x84,0xC0,0x0F,0x84,0x67,0x04,0x00,0x00};
constexpr ULONGLONG kLeaseMs = 300;
// the UI system's global (game_sigs.h UiSystem): its root panel at +0xC8, the root's pad cursor at +0x178 (vr/focus_snap_guard.h)
constexpr uint64_t RVA_UI_SYSTEM = 0x3440170;

using ActivityFn = bool (*)(void* event);
using RequestFn = bool (*)(int method);
using TransitionFn = bool (*)(void* root, int method);
using QueryFn = bool (*)();
using DispatchFn = void (*)(const void* message);
using FocusFn = void (*)(void* self, bool sound);
using PointerFn = bool (*)(void* event);
using KeyFn = int (*)(int vk);

const PluginContext* g_ctx = nullptr;
ActivityFn g_origActivity = nullptr;
RequestFn g_origRequest = nullptr;
TransitionFn g_origTransition = nullptr;
QueryFn g_origIsController = nullptr, g_origCursorSnap = nullptr;
DispatchFn g_origDispatch = nullptr;
FocusFn g_origFocus = nullptr;
PointerFn g_origPointer[6] = {};
struct In { bool activity, request, transition, controller, dispatch, focus, snap, pointer[6]; };
int g_requestForm = -1;   // the timer thread's: -1 not known yet, 0 the game's LayoutRequest, 1 the transition (D2RLoader 1.4.1 replaced the request)
In g_in{};   // the timer thread's: which hooks are in
std::atomic<bool> g_ready{false};
std::atomic<ULONGLONG> g_until{0};   // GetTickCount64: the laser owns the pointer until then
std::atomic<bool> g_pointing{false};  // the focus follows the pointer (not the pad)
std::atomic<int> g_padLayout{-1};     // UiTick: the game's layout now - 1 the controller's, 0 the mouse's, -1 not known
thread_local bool t_pointer = false;  // inside the UI's pointer handling, the laser's
std::atomic<uintptr_t> g_focusSnapRet{0};   // the focus code's CursorSnap call: its return address (FocusSnapCall + 5)
std::atomic<uintptr_t> g_uiSystem{0};       // the UiSystem global's address (0: not found - the snap as the game answers it)
std::atomic<uint32_t> g_snapGuarded{0};     // the focus code's snaps answered "no" for want of a pad cursor

KeyFn g_origKey = nullptr;
bool g_keyIn = false;                     // the timer thread's: the key-state hook is in
std::atomic<bool> g_tipWanted{false};     // [openxr] laser_tooltips
std::atomic<bool> g_tipReady{false};      // the hooks are in and g_delaySite / g_compareSite are known
uintptr_t g_delaySite = 0, g_compareSite = 0;   // the two queries' return addresses; written before g_tipReady
std::atomic<uintptr_t> g_mercDropSite{0};   // [hud] allies_merc_click: the cursor drop's query, its return address (0: not found yet)
lasertip::HoverLease g_hover;             // the draw thread's: the laser points at the menus' picture, holding nothing
lasertip::HoverLease g_compareHeld;       // ... and the other hand's trigger is held ([openxr] laser_compare_hold)
std::atomic<bool> g_compareHold{true};    // [openxr] laser_compare_hold
std::atomic<bool> g_typingWanted{true};   // [openxr] laser_typing
typedkeys::Typing g_typing;               // the player's own keys: the keyboard layout let in for a moment

void Log(const char* text) { if (g_ctx) logasync::Info(g_ctx, text); }

bool Owns() { return g_ready.load(std::memory_order_acquire) && GetTickCount64() < g_until.load(); }

// The pointer context for one call: on or off, the one around it back after.
struct Context {
    bool was;
    explicit Context(bool on) : was(t_pointer) { t_pointer = on; }
    ~Context() { t_pointer = was; }
    Context(const Context&) = delete;
};

constexpr uint64_t Fnv(const char* s) {
    uint64_t h = 14695981039346656037ull;
    for (; *s; ++s) h = (h ^ (uint8_t)*s) * 1099511628211ull;
    return h;
}
bool MouseMessage(uint64_t target, uint64_t command) {
    static constexpr uint64_t kInput = Fnv("InputMessage");
    static constexpr uint64_t kMouse[] = {Fnv("MouseMove"), Fnv("MouseScroll"), Fnv("LeftMouseButtonDown"), Fnv("LeftMouseButtonUp"),
                                          Fnv("RightMouseButtonDown"), Fnv("RightMouseButtonUp")};
    static_assert(kMouse[4] == 0x02D5172CAC7C938Cull, "the game's hash (kSigMessageCommand)");
    if (target != kInput) return false;
    for (const uint64_t c : kMouse) if (command == c) return true;
    return false;
}

// The pad's layout is on and the laser owns the pointer: what would leave the layout is skipped.
std::atomic<bool> g_padLayoutFree{false};   // SetPadLayoutFree: [campfire] creation's pick - the pad's layout not kept
std::atomic<ULONGLONG> g_textUntil{0};      // TextBoxesOpen: the VR keyboard under the Multiplayer window - not kept either, until then
bool Keep() {
    if (!Owns() || !g_origIsController()) return false;
    if (g_padLayoutFree.load()) return false;   // ([campfire] 3D creation: the game may go to its mouse layout - its pad focus reset the hero's hover)
    if (GetTickCount64() < g_textUntil.load()) {   // [openxr] multiplayer_keyboard: its text boxes take letters only in the mouse layout
        static std::atomic<bool> toldText{false};
        if (!toldText.exchange(true)) Log("vrcam: laser - the VR keyboard under the Multiplayer window: the game's controller layout not kept (its text boxes take no letters there)");
        return false;
    }
    if (g_typingWanted.load() && g_typing.Active(GetTickCount64())) return false;   // [openxr] laser_typing: the player types
    static std::atomic<bool> told{false};
    if (!told.exchange(true)) Log("vrcam: laser - the game kept in its controller layout while the laser is the mouse");
    return true;
}

bool HookActivity(void* event) { return Keep() ? false : g_origActivity(event); }
bool HookRequest(int method) { return method == 0 && Keep() ? false : g_origRequest(method); }
bool HookTransition(void* root, int method) { return method == 0 && Keep() ? false : g_origTransition(root, method); }
// A layout asked for (1 the pad's): through the game's request, or as it does it where D2RLoader replaced the request.
bool RequestLayout(int method) {
    if (g_origRequest) return g_origRequest(method);
    if (!g_origTransition) return false;
    const uintptr_t at = d2rsig::Addr(RVA_UI_SYSTEM);
    void* root = nullptr;
    if (!at) return false;
    memcpy(&root, reinterpret_cast<const void*>(at), sizeof root);
    return root && g_origTransition(root, method);
}
void TellFirst(std::atomic<bool>& told, const char* text) { if (!told.exchange(true)) Log(text); }

bool HookIsController() {
    if (t_pointer) return false;
    // [hud] allies_merc_click: with the merc's panel open (O, no tabbed menu) the cursor drop's query answers "mouse layout" - an item the laser's
    // click put on the cursor stays there, and the next click puts it into his slot (Serg, 0.221.7: it was thrown on the ground). Letting the whole
    // game into its mouse layout instead closed the panel (0.221.8). That one call site only, F4 only.
    if (const uintptr_t site = g_mercDropSite.load(std::memory_order_acquire);
        site && (uintptr_t)_ReturnAddress() == site && viewgate::F4() && allyportraits::MercKeyOn() && gamestate::MercPanelAlone()) {
        static std::atomic<bool> told{false};
        TellFirst(told, "vrcam: laser - the mercenary's inventory open: an item on the cursor is kept (the pad layout's drop asked 'mouse layout' at its call site; [hud] allies_merc_click)");
        return false;
    }
    // the item tooltip's "delayed" flag, asked for at its call site: not delayed while the laser hovers
    const bool at = g_tipReady.load(std::memory_order_acquire) && viewgate::F4() && lasertip::AtSite((uintptr_t)_ReturnAddress(), g_delaySite);   // (F4 only)
    if (at && lasertip::NoDelay(g_hover.Active(GetTickCount64()), at)) {
        static std::atomic<bool> told{false};
        TellFirst(told, "vrcam: laser - an item tooltip shown at once (its delay flag answered 'no delay' under the laser)");
        return false;
    }
    return g_origIsController();
}
// The key-state query: Shift is down for the equipped-item comparison while the laser hovers, nowhere else.
int HookKeyState(int vk) {
    const bool at = g_tipReady.load(std::memory_order_acquire) && viewgate::F4() && lasertip::AtSite((uintptr_t)_ReturnAddress(), g_compareSite);   // (F4 only)
    const uint64_t now = GetTickCount64();
    if (at && lasertip::ShiftDown(g_hover.Active(now), at, vk, !g_compareHold.load() || g_compareHeld.Active(now))) {
        static std::atomic<bool> told{false};
        TellFirst(told, g_compareHold.load() ? "vrcam: laser - the equipped-item comparison shown while the other hand's trigger is held ([openxr] laser_compare_hold)"
                                             : "vrcam: laser - the equipped-item comparison shown with no Shift held (the comparison's Shift query answered 'down' under the laser)");
        return 1;
    }
    return g_origKey(vk);
}
bool ReadPtr(uintptr_t at, uintptr_t* out) {
    __try { *out = *reinterpret_cast<const uintptr_t*>(at); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
// The snap query: no snap inside the laser's pointer handling (as ever); and at the focus code's own call, none while the pad's cursor it
// would snap is not there - that code reads the cursor's snap radius with no check (vr/focus_snap_guard.h: the 0.228.0 crash at 0x867C97).
bool HookCursorSnap() {
    if (t_pointer) return false;
    const bool atFocus = (uintptr_t)_ReturnAddress() == g_focusSnapRet.load(std::memory_order_relaxed);
    if (focussnap::Judge(atFocus, g_uiSystem.load(std::memory_order_relaxed), &ReadPtr) == focussnap::Verdict::NoCursor) {
        const uint32_t n = g_snapGuarded.fetch_add(1, std::memory_order_relaxed) + 1;
        if (n == 1 || n == 100 || n == 10000) {
            char b[300];
            snprintf(b, sizeof b, "vrcam: focus - the game's focus code asked to snap to its pad cursor, and there is none: no snap this time "
                                  "(the game would read the missing cursor - the 0.228.0 crash at 0x867C97; %u time(s) so far)", n);
            Log(b);
        }
        return false;
    }
    return g_origCursorSnap();
}
void HookDispatch(const void* message) {
    uint64_t target = 0, command = 0;
    if (message) { memcpy(&target, message, 8); memcpy(&command, (const char*)message + 0x88, 8); }
    // a nested message (a panel opened by a click) sees the real layout again
    Context c(Owns() && MouseMessage(target, command));
    g_origDispatch(message);
}
void HookFocus(void* self, bool sound) {
    Context c(Owns() && g_pointing.load());
    g_origFocus(self, sound);
}
template <int I> bool HookPointer(void* event) {
    const bool own = Owns();
    Context c(own);
    const bool used = g_origPointer[I](event);
    return own || used;   // what the UI leaves is not passed on to the hero
}
constexpr PointerFn kHookPointer[6] = {&HookPointer<0>, &HookPointer<1>, &HookPointer<2>, &HookPointer<3>, &HookPointer<4>, &HookPointer<5>};

const uint8_t* PointerSig(int i) { return i ? kSigPointerButton : kSigPointerMove; }
uint32_t PointerSigSize(int i) { return i ? sizeof kSigPointerButton : sizeof kSigPointerMove; }

std::atomic<ULONGLONG> g_ownedAt{0};   // the last OwnPointer

// Once the laser's hooks are in, and only while the tick box is on. Optional: what is not found (yet - code the game
// has not run is not readable) leaves the laser with the game's own delay; told once after 30 s.
// [hud] allies_merc_click: the cursor drop's call site, once the IsControllerLayout hook is in (no hook of its own). What is not found leaves the
// game's drop; told once after 30 s.
void InstallMercDrop() {
    if (g_mercDropSite.load() || !g_in.controller) return;
    const uintptr_t at = d2rsig::Check(RVA_MERC_CURSOR_DROP, kSigMercCursorDrop, sizeof kSigMercCursorDrop) ? d2rsig::Addr(RVA_MERC_CURSOR_DROP) : 0;
    if (!at) {
        static ULONGLONG since = 0;
        static bool told = false;
        if (!since) since = GetTickCount64();
        if (!told && GetTickCount64() - since > 30000) {
            told = true;
            Log("vrcam: laser - the pad layout's cursor drop (InventoryItemManager::Update) not found after 30 s: with the mercenary's inventory open a "
                "clicked item is still dropped on the ground ([hud] allies_merc_click)");
        }
        return;
    }
    g_mercDropSite.store(at + 5, std::memory_order_release);   // the call is 5 bytes
    Log("vrcam: laser - the pad layout's cursor drop found: with the mercenary's inventory open a clicked item stays on the cursor ([hud] allies_merc_click)");
}

void InstallTooltips() {
    if (g_tipReady.load() || !g_tipWanted.load()) return;
    std::string missing;
    auto need = [&](const char* name, uint64_t rva, const uint8_t* sig, uint32_t size) {
        if (!d2rsig::Check(rva, sig, size)) missing += std::string(missing.empty() ? "" : ", ") + name;
    };
    need("TooltipDelay", RVA_TOOLTIP_DELAY, kSigTooltipDelay, sizeof kSigTooltipDelay);
    need("TooltipCompare", RVA_TOOLTIP_COMPARE, kSigTooltipCompare, sizeof kSigTooltipCompare);
    if (!g_keyIn) need("KeyState", RVA_KEY_STATE, kSigKeyState, sizeof kSigKeyState);
    const uintptr_t delay = d2rsig::Addr(RVA_TOOLTIP_DELAY), compare = d2rsig::Addr(RVA_TOOLTIP_COMPARE);
    if (missing.empty() && (!delay || !compare)) missing = "TooltipDelay / TooltipCompare (no address)";
    if (missing.empty() && !g_keyIn)
        g_keyIn = d2rsig::Hook(RVA_KEY_STATE, kSigKeyState, sizeof kSigKeyState, (void*)&HookKeyState, (void**)&g_origKey);
    if (!missing.empty() || !g_keyIn) {
        static ULONGLONG since = 0;
        static bool told = false;
        if (!since) since = GetTickCount64();
        if (!told && GetTickCount64() - since > 30000) {
            told = true;
            char b[400];
            snprintf(b, sizeof b, "vrcam: laser - item tooltips at once: %.250s after 30 s - another build, or code the game has not run; "
                     "the laser works, with the game's own tooltip delay and Shift for the comparison",
                     missing.empty() ? "the key-state hook would not go in (tried again)" : ("not found (yet): " + missing).c_str());
            Log(b);
        }
        return;
    }
    g_delaySite = delay + 5;      // the call is 5 bytes
    g_compareSite = compare + 10; // mov ecx, 10h (5) + call (5)
    g_tipReady.store(true, std::memory_order_release);
    Log("vrcam: laser - item tooltips at once: the tooltip's delay flag and the comparison's Shift query answered under the laser, "
        "at their two call sites only ([openxr] laser_tooltips)");
}
}  // namespace

int ControllerLayoutNow() {
    static int checked = 0;   // 1 the bytes are 3.3.93787's, -1 not
    if (!checked) checked = d2rsig::Addr(RVA_IS_CONTROLLER) && (g_in.controller || d2rsig::Check(RVA_IS_CONTROLLER, kSigIsController, sizeof kSigIsController)) ? 1 : -1;
    if (checked < 0) return -1;
    const QueryFn fn = g_origIsController ? g_origIsController : reinterpret_cast<QueryFn>(d2rsig::Addr(RVA_IS_CONTROLLER));
    __try { return fn() ? 1 : 0; } __except (EXCEPTION_EXECUTE_HANDLER) { checked = -1; return -1; }
}

void Init(const PluginContext* ctx) { g_ctx = ctx; }
bool Ready() { return g_ready.load(); }

void Install() {
    if (!g_ctx) return;
    if (g_ready.load()) { InstallTooltips(); InstallMercDrop(); return; }   // the laser's own hooks are in: the tooltips' go in after them
    // Every address first, as expected - not a hook in before all of them are: half of them in
    // would leave the game half in KB/M. What does not read yet (code the game has not run) is
    // looked at again on the next tick.
    struct Need { const char* name; uint64_t rva; const uint8_t* sig; uint32_t size; bool in; };
    const Need need[] = {
        {"InputActivity", RVA_INPUT_ACTIVITY, kSigInputActivity, sizeof kSigInputActivity, g_in.activity},
        {"ActivityAsksKbm", RVA_ACTIVITY_ASKS_KBM, kSigActivityAsksKbm, sizeof kSigActivityAsksKbm, false},
        {"IsControllerLayout", RVA_IS_CONTROLLER, kSigIsController, sizeof kSigIsController, g_in.controller},
        {"UiDispatch", RVA_UI_DISPATCH, kSigUiDispatch, sizeof kSigUiDispatch, g_in.dispatch},
        {"MessageCommand", RVA_MESSAGE_COMMAND, kSigMessageCommand, sizeof kSigMessageCommand, false},
        {"FocusUpdate", RVA_FOCUS_UPDATE, kSigFocusUpdate, sizeof kSigFocusUpdate, g_in.focus},
        {"CursorSnap", RVA_CURSOR_SNAP, kSigCursorSnap, sizeof kSigCursorSnap, g_in.snap},
        {"FocusSnapCall", RVA_FOCUS_SNAP_CALL, kSigFocusSnapCall, sizeof kSigFocusSnapCall, false},
    };
    std::string missing;
    for (const Need& n : need)
        if (!n.in && !d2rsig::Check(n.rva, n.sig, n.size)) missing += std::string(missing.empty() ? "" : ", ") + n.name;
    // the preflight's call: the bytes after it (where this build has the preflight)
    if (const uint64_t asks = d2rsig::Rva(RVA_ACTIVITY_ASKS_KBM); !asks || !d2rsig::Check(asks + 7, kSigAfterAsksKbm, sizeof kSigAfterAsksKbm))
        missing += std::string(missing.empty() ? "" : ", ") + "ActivityAsksKbm (after its call)";
    // the layout request: the game's own, else the transition behind D2RLoader 1.4.1's replacement (once known, not looked at again)
    if (g_requestForm < 0) {
        if (d2rsig::Check(RVA_LAYOUT_REQUEST, kSigLayoutRequest, sizeof kSigLayoutRequest)) {
            g_requestForm = 0;
        } else if (d2rsig::Check(RVA_LAYOUT_TRANSITION, kSigLayoutTransition, sizeof kSigLayoutTransition) && d2rsig::Addr(RVA_UI_SYSTEM)) {
            g_requestForm = 1;
            Log("vrcam: laser - the game's layout request is replaced (D2RLoader 1.4.1): the controller layout is kept at the transition behind it");
        } else {
            missing += std::string(missing.empty() ? "" : ", ") + "LayoutRequest (or the transition behind it, with UiSystem)";
        }
    }
    static const char* const kPointerName[6] = {"UiPointerMove", "UiLeftDown", "UiLeftUp", "UiRightDown", "UiRightUp", "UiScroll"};
    for (int i = 0; i < 6; ++i)
        if (!g_in.pointer[i] && !d2rsig::Check(RVA_POINTER[i], PointerSig(i), PointerSigSize(i)))
            missing += std::string(missing.empty() ? "" : ", ") + kPointerName[i];
    if (!missing.empty()) {
        static ULONGLONG since = 0;
        static bool told = false;
        if (!since) since = GetTickCount64();
        if (!told && GetTickCount64() - since > 30000) {
            told = true;
            char b[400];
            snprintf(b, sizeof b, "vrcam: laser - not found (yet) after 30 s: %.250s - another build, or code the game has not run; "
                     "the laser still clicks, but the game switches to its mouse layout on it", missing.c_str());
            Log(b);
        }
        return;
    }
    if (!g_in.controller) g_in.controller = d2rsig::Hook(RVA_IS_CONTROLLER, kSigIsController, sizeof kSigIsController, (void*)&HookIsController, (void**)&g_origIsController);
    if (g_requestForm == 0 && !g_in.request)
        g_in.request = d2rsig::Hook(RVA_LAYOUT_REQUEST, kSigLayoutRequest, sizeof kSigLayoutRequest, (void*)&HookRequest, (void**)&g_origRequest);
    if (g_requestForm == 1 && !g_in.transition)
        g_in.transition = d2rsig::Hook(RVA_LAYOUT_TRANSITION, kSigLayoutTransition, sizeof kSigLayoutTransition, (void*)&HookTransition, (void**)&g_origTransition);
    if (!g_in.activity) g_in.activity = d2rsig::Hook(RVA_INPUT_ACTIVITY, kSigInputActivity, sizeof kSigInputActivity, (void*)&HookActivity, (void**)&g_origActivity);
    if (!g_in.dispatch) g_in.dispatch = d2rsig::Hook(RVA_UI_DISPATCH, kSigUiDispatch, sizeof kSigUiDispatch, (void*)&HookDispatch, (void**)&g_origDispatch);
    if (!g_in.focus) g_in.focus = d2rsig::Hook(RVA_FOCUS_UPDATE, kSigFocusUpdate, sizeof kSigFocusUpdate, (void*)&HookFocus, (void**)&g_origFocus);
    if (!g_in.snap) {
        // the focus code's guard, before the snap's hook can be called: its call site (checked above with the rest) and the UI system's global
        if (const uintptr_t call = d2rsig::Addr(RVA_FOCUS_SNAP_CALL)) g_focusSnapRet.store(call + 5);   // (the call is 5 bytes)
        g_uiSystem.store(d2rsig::Addr(RVA_UI_SYSTEM));
        static bool told = false;
        if (!told) {
            told = true;
            Log(g_uiSystem.load() ? "vrcam: focus - the focus code's snap is skipped while the game has no pad cursor to snap (UiSystem found)"
                                  : "vrcam: focus - UiSystem NOT found: the focus code's snap as the game answers it, with or without a pad cursor");
        }
        g_in.snap = d2rsig::Hook(RVA_CURSOR_SNAP, kSigCursorSnap, sizeof kSigCursorSnap, (void*)&HookCursorSnap, (void**)&g_origCursorSnap);
    }
    // D2RLoader 1.4 hooks the UI dispatch itself (its UI message listeners). Ours goes on top of it; where the loader will not
    // have that, the laser goes in without it rather than not at all (without any of them every menu is in the mouse layout):
    // the dispatch's own Context is then missing - a panel a laser click opens may see the mouse layout for that message.
    const bool dispatchGone = !g_in.dispatch && d2rsig::HookGivenUp(RVA_UI_DISPATCH);
    if (dispatchGone) {
        static bool told = false;
        if (!told) {
            told = true;
            Log("vrcam: laser - the UI dispatch's hook would not go in on top of D2RLoader's own: the laser goes in without it "
                "(a panel a laser click opens may flip to the mouse layout for that click)");
        }
    }
    bool all = g_in.controller && (g_in.request || g_in.transition) && g_in.activity && (g_in.dispatch || dispatchGone) && g_in.focus && g_in.snap;
    for (int i = 0; i < 6; ++i) {
        if (!g_in.pointer[i])
            g_in.pointer[i] = d2rsig::Hook(RVA_POINTER[i], PointerSig(i), PointerSigSize(i), (void*)kHookPointer[i], (void**)&g_origPointer[i]);
        all = all && g_in.pointer[i];
    }
    if (!all) {
        static bool told = false;
        if (!told) {
            told = true;
            char b[300];
            snprintf(b, sizeof b, "vrcam: laser - a hook would not go in (tried again): the game may switch to its mouse layout on the laser's clicks - in: "
                     "layout query %d, request %d, transition %d, preflight %d, dispatch %d (given up %d), focus %d, snap %d, pointers %d%d%d%d%d%d",
                     g_in.controller, g_in.request, g_in.transition, g_in.activity, g_in.dispatch, (int)dispatchGone, g_in.focus, g_in.snap,
                     g_in.pointer[0], g_in.pointer[1], g_in.pointer[2], g_in.pointer[3], g_in.pointer[4], g_in.pointer[5]);
            Log(b);
        }
        return;
    }
    g_ready.store(true, std::memory_order_release);
    {
        char b[300];
        snprintf(b, sizeof b, "vrcam: laser - the controller layout is kept while the laser is the mouse: preflight, %s, layout query, %s"
                 "focus and its snap, and the six pointer callbacks hooked%s",
                 g_in.transition ? "layout transition (D2RLoader 1.4.1)" : "layout request", g_in.dispatch ? "UI dispatch, " : "",
                 g_in.dispatch ? "" : " (not the UI dispatch)");
        Log(b);
    }
    InstallTooltips();
}

void OwnPointer() {
    const ULONGLONG now = GetTickCount64();
    g_pointing.store(true);
    g_until.store(now + kLeaseMs);
    g_ownedAt.store(now);
}

void SetPadLayoutFree(bool on) {
    if (g_padLayoutFree.exchange(on) != on)
        Log(on ? "vrcam: laser - 3D character creation: the game's controller layout not kept (its pad focus took the hero's hover off) ([campfire])"
               : "vrcam: laser - the game's controller layout kept again while the laser is the mouse");
}

void TextBoxesOpen() { g_textUntil.store(GetTickCount64() + 500); }
bool TextBoxesNow() { return GetTickCount64() < g_textUntil.load(); }

void UseController() {
    g_pointing.store(false);
    g_hover.Update(GetTickCount64(), false);   // the pad's focus is the game's own tooltip, with its delay
}

void WantTooltips(bool on) { g_tipWanted.store(on); }

void WantTyping(bool on) { g_typingWanted.store(on); }

void Typed(uintptr_t extra) {
    if (!g_typingWanted.load()) return;
    const ULONGLONG now = GetTickCount64();
    static std::atomic<bool> told{false};
    if (g_typing.Key(now, extra) && Owns() && !told.exchange(true))
        Log("vrcam: laser - a key typed on the keyboard: the game may take its keyboard layout for its text boxes ([openxr] laser_typing)");
}
void ItemHover(bool hovering) { g_hover.Update(GetTickCount64(), hovering); }
void CompareHeld(bool held) { g_compareHeld.Update(GetTickCount64(), held); }
void WantCompareHold(bool on) { g_compareHold.store(on); }

// [hud] monster_bar_room: the monster's plate hangs on the anchor the game is given only in its controller layout; in the mouse layout it sits at the
// top and ignores it (a test of test-54: "the bar stays at the top"). While the world bar is on and the game has been in the mouse layout for half a second
// with no panel open and the laser not the mouse, the pad's layout is asked for (the same request as below; no oftener than every 3 s).
static void KeepPadForPlate(bool inGame, bool menu) {
    static uint64_t since = 0, last = 0;
    // (not with our own plate on: it hangs on the target itself - the game's plate is not drawn, its layout nothing of ours to ask for)
    if (!plateworld::ShouldAskPad(!plateworld::Ours() && (plateworld::Active() || (plateworld::LiftWanted() && viewgate::F4())), inGame, menu, Owns(), g_padLayout.load(), GetTickCount64(), &since, &last)) return;
    static std::atomic<int> told{0};
    if (told.fetch_add(1) < 6) Log("vrcam: monster_over_head - the game has been in its mouse layout (the plate would sit at the top, ignoring its anchor): the controller layout asked for");
    RequestLayout(1);
}

int PadLayout() { return g_ready.load(std::memory_order_acquire) ? g_padLayout.load() : -1; }

void UiTick(bool inGame, bool menu) {
    if (g_ready.load()) {
        g_padLayout.store(g_origIsController() ? 1 : 0);
        KeepPadForPlate(inGame, menu);
    }
    static ULONGLONG done = 0;   // the lease answered (its last OwnPointer)
    const ULONGLONG at = g_ownedAt.load();
    if (!g_ready.load() || !at || at == done || Owns() || menu || !inGame) return;
    done = at;
    if (GetTickCount64() - at > 10000 || g_origIsController()) return;   // long ago (the pad has pressed since), or the pad's already
    Log("vrcam: laser - in a game with no panel open in the mouse layout after the laser: the controller layout asked for "
        "(the pad's aim and pick-up targets)");
    RequestLayout(1);
}

}  // namespace panelinput
