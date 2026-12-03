// npc_box.cpp - [hud] npc_dialog_box_middle: an NPC's talk box placed in the middle of the view while the stereo view is kept for it
// ([hud] npc_dialog_keep_view). Why and where: vr/npc_box_place.h.
//
// One hook, NpcDialogPanel's placement of its box (0x2BC740 in 3.3.93787, game_sigs.h "NpcBoxPlace"; this, the panel). The game's own
// placement runs first, as ever; then, only while wanted, the box is placed again by the game's own SetPosition, read with the interface's
// scale and the box's rect by the game's own calls - their addresses taken from the placement's own call sites (npcbox::kGetRectAt...),
// each checked against its twin. The game's widget then draws the box there and takes its clicks there. Nothing else is written.
// Off (the key, or not a kept view): the call passes straight through.

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include <D2RLPlugin/api.h>

#include "log_async.h"
#include "npc_box.h"
#include "npc_box_place.h"
#include "sigscan.h"

using namespace D2RL;

namespace npcbox {
namespace {

constexpr uint64_t RVA_NPC_BOX_PLACE = kPlaceRva;

using PlaceFn = uintptr_t (*)(void* panel);
using GetRectFn = int32_t* (*)(void* widget, int32_t* out);
using SetPosFn = uintptr_t (*)(void* widget, const int32_t* rect);   // all four: x, y, width, height (0x857000 copies 16 bytes)
using UiScaleFn = float (*)();
using RootOffFn = uint64_t (*)();

std::atomic<bool> g_want{false};
std::atomic<float> g_across{kPctDefault}, g_down{kPctDefault};
std::atomic<float> g_uv[4] = {};                // [hud] npc_dialog_box_depth: where the box was placed last (uv of the interface's picture) ...
std::atomic<ULONGLONG> g_uvAt{0};               // ... and when (the game places it every frame it is open: stale = closed)
std::atomic<bool> g_in{false};
bool g_failed = false;
PlaceFn g_orig = nullptr;
GetRectFn g_getRect = nullptr;
SetPosFn g_setPos = nullptr;
UiScaleFn g_uiScale = nullptr;
RootOffFn g_rootOff = nullptr;
uint64_t (*g_uiSize)() = nullptr;
const PluginContext* g_ctx = nullptr;

void Log(const char* text) { if (g_ctx) logasync::Info(g_ctx, text); }

#pragma optimize("", off)
bool SafeRead(void* d, const void* s, size_t n) noexcept { __try { memcpy(d, s, n); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
#pragma optimize("", on)

// The target of the E8 call at `site` (0: not such a call).
uintptr_t CallTarget(uintptr_t site) {
    uint8_t b[5];
    if (!SafeRead(b, reinterpret_cast<const void*>(site), sizeof b) || b[0] != 0xE8) return 0;
    int32_t rel;
    memcpy(&rel, b + 1, 4);
    return site + 5 + static_cast<intptr_t>(rel);
}
// The one function every listed call site of the placement calls (0: a site not a call, or two different targets).
template <size_t N>
uintptr_t SameTarget(uintptr_t place, const uint32_t (&at)[N]) {
    uintptr_t t = 0;
    for (uint32_t off : at) {
        const uintptr_t c = CallTarget(place + off);
        if (!c || (t && c != t)) return 0;
        t = c;
    }
    return t;
}

uintptr_t HookPlace(void* panel) {
    const uintptr_t r = g_orig(panel);
    if (!g_want.load(std::memory_order_relaxed) || !panel || !g_uiSize) return r;
    int32_t rect[4] = {};
    g_getRect(panel, rect);
    const uint64_t size = g_uiSize();
    const int32_t w = static_cast<int32_t>(static_cast<uint32_t>(size)), h = static_cast<int32_t>(static_cast<uint32_t>(size >> 32));
    const float scale = g_uiScale();
    const uint64_t off = g_rootOff();
    const int32_t offX = static_cast<int32_t>(static_cast<uint32_t>(off)), offY = static_cast<int32_t>(static_cast<uint32_t>(off >> 32));
    int32_t pos[4];   // the whole rect: SetPosition takes x, y AND the width and height (0.228.2 gave it two: the box went left)
    const float across = g_across.load(std::memory_order_relaxed), down = g_down.load(std::memory_order_relaxed);
    if (!Place(rect, w, h, scale, across, down, pos, offX, offY)) return r;
    float uv[4];
    if (BoxUv(pos, w, h, scale, offX, offY, uv)) {   // (for the cut that moves it in depth: vr/hud.cpp CutTalkBox)
        for (int i = 0; i < 4; ++i) g_uv[i].store(uv[i], std::memory_order_relaxed);
        g_uvAt.store(GetTickCount64(), std::memory_order_release);
    }
    if (pos[0] == rect[0] && pos[1] == rect[1]) return r;
    g_setPos(panel, pos);
    // one line the first time and again whenever the sliders moved (not every frame: the game places the box every frame it is open)
    static float toldAcross = -1.0f, toldDown = -1.0f;
    if (across != toldAcross || down != toldDown) {
        toldAcross = across;
        toldDown = down;
        char b[300];
        snprintf(b, sizeof b, "vrcam: an NPC's talk box - the game placed it at %d,%d (%dx%d, layout units); moved to %d,%d: its middle %.0f %% across, "
                 "%.0f %% down the picture (%dx%d px, interface scale %.3f, its root at %d,%d px) ([hud] npc_dialog_box_x / _y)", rect[0], rect[1],
                 rect[2], rect[3], pos[0], pos[1], across, down, w, h, scale, offX, offY);
        Log(b);
    }
    return r;
}

}  // namespace

void SetWanted(bool want, float acrossPct, float downPct) {
    g_across.store(ClampPct(acrossPct), std::memory_order_relaxed);
    g_down.store(ClampPct(downPct), std::memory_order_relaxed);
    g_want.store(want && g_in.load(std::memory_order_relaxed), std::memory_order_relaxed);
}

bool Hooked() { return g_in.load(); }

bool PlacedUv(float uv[4]) {
    const ULONGLONG at = g_uvAt.load(std::memory_order_acquire), now = GetTickCount64();
    if (!uv || !at || now < at || now - at > 150 || !g_want.load(std::memory_order_relaxed)) return false;
    for (int i = 0; i < 4; ++i) uv[i] = g_uv[i].load(std::memory_order_relaxed);
    return true;
}

void Install(const PluginContext* ctx, uint64_t (*uiSize)()) {
    if (!ctx || !uiSize || g_in.load() || g_failed) return;
    g_ctx = ctx;
    g_uiSize = uiSize;
    static ULONGLONG since = 0;
    static bool told = false;
    if (!since) since = GetTickCount64();
    if (d2rsig::NotInBuild(RVA_NPC_BOX_PLACE)) {
        g_failed = true;
        Log("vrcam: an NPC's talk box - the game's placement of it is not in this build (another game version?): the box stays where the game puts it "
            "([hud] npc_dialog_box_middle does nothing)");
        return;
    }
    // The code is decrypted page by page the first time the game runs it (here: the first talk): not readable yet is tried again.
    const uintptr_t place = d2rsig::Addr(RVA_NPC_BOX_PLACE);
    if (!place || !d2rsig::Check(RVA_NPC_BOX_PLACE, kSigPlace, sizeof kSigPlace)) {
        if (!told && GetTickCount64() - since > 30000) {
            told = true;
            Log("vrcam: an NPC's talk box - the game's placement not found (yet) after 30 s: it is looked for again (its code runs at the first talk)");
        }
        return;
    }
    const uintptr_t getRect = SameTarget(place, kGetRectAt), setPos = SameTarget(place, kSetPosAt), uiScale = SameTarget(place, kUiScaleAt),
                    rootOff = CallTarget(place + kRootOffAt);
    if (!getRect || !setPos || !uiScale || !rootOff) {
        g_failed = true;
        Log("vrcam: an NPC's talk box - the placement's own calls are not where 3.3.93787 has them: the box stays where the game puts it "
            "([hud] npc_dialog_box_middle does nothing)");
        return;
    }
    g_getRect = reinterpret_cast<GetRectFn>(getRect);
    g_setPos = reinterpret_cast<SetPosFn>(setPos);
    g_uiScale = reinterpret_cast<UiScaleFn>(uiScale);
    g_rootOff = reinterpret_cast<RootOffFn>(rootOff);
    const bool in = d2rsig::Hook(RVA_NPC_BOX_PLACE, kSigPlace, sizeof kSigPlace, (void*)&HookPlace, (void**)&g_orig);
    g_failed = !in;
    g_in.store(in);
    Log(in ? "vrcam: an NPC's talk box - the game's placement hooked: with the stereo view kept for the talk the box goes to the view's middle "
             "([hud] npc_dialog_box_middle)"
           : "vrcam: an NPC's talk box - the hook would not go in: the box stays where the game puts it");
}

}  // namespace npcbox
