#pragma once
// [render] vram_guard (off = as before): the render size lowered when the game's video memory runs over the budget Windows gives it.
//
// Crash report 400 (0.221.0, RTX 3070 Ti 8 GB, Oculus OpenXR, 2026-11-21): the slider at 4096 - the game asked for 4096x2304 in the menus
// ([render] menu_wide) and 4096x4096 in a game. Its 10 s lines read "video memory 5915 of 6259 MiB" at the first one in the world, then 7640 of
// 6131, 7854 of 6131 ... 8612 of 5972 - the process over its budget (QueryVideoMemoryInfo, the local segment) for a minute, the game asking its
// budget thousands of times every 10 s, 5-20 presents a second (paging), and then DXGI_ERROR_DEVICE_HUNG. The same card sent 270, 271 and 329
// before (329: 5733 of 5730). Nothing in the plugin looked at the budget: the size picked was asked for whatever the card held.
//
// The guard: the usage and the budget read every couple of seconds; over the budget kOverSamples readings in a row while a render size of ours
// is in force -> a cap on the picture's long side, one step under the size in force or more (as far as the reading says the pixels must
// shrink to bring the usage to kAim of the budget, on the steps players know from the slider), never under kFloor. After a step it waits
// kQuietMs (the game frees the old size's buffers, Windows moves the budget) before it judges again. The cap holds until the size picked
// changes (the player moves the slider or ticks the headset's size) - no stepping back up by itself: each resize is a rebuild of the game's
// picture, and a size that ran out once will run out again.
//
// No Windows in here: time and the readings are handed in, so tools/vram_guard_test.cpp drives it. vr/render_resolution.cpp keeps one,
// fed from the 10 s line's thread (vr/render/effects/effects.cpp), and applies Cap() to the size picked.

#include <cmath>
#include <cstdint>

#include "vr_resolution.h"

namespace vrres {
namespace vramguard {

inline constexpr uint32_t kSteps[] = {4096, 3584, 3072, 2816, 2560, 2304, 2048, 1792, 1536, 1280, 1024};   // a long side, high to low
inline constexpr uint32_t kFloor = 1536;          // never lower than this (the hang advice's lowest step too, shared/hang_advice.h)
// [render] vram_guard_small_floor (off = kFloor as before). The small PC (GTX 1050 Ti 4 GB under Virtual Desktop, 2026-12-10): Windows gave
// the game 2.8 GB; at 1536 x 1536 the game read 2680 of 2830 MiB and ran at 5-10 frames a second, the guard "already at its least". On a card
// with under kSmallCardBytes of its own memory the floor is kFloorSmall.
inline constexpr uint32_t kFloorSmall = 1024;
inline constexpr int kOverSamples = 3;            // readings over the budget in a row before a step
inline constexpr uint64_t kSampleMs = 2000;       // how often the 10 s line's thread reads with the guard on
inline constexpr uint64_t kQuietMs = 15000;      // after a step: no judging for this long
inline constexpr double kAim = 0.85;              // a step aims the usage at this share of the budget
inline constexpr uint32_t kNear = 32;             // a side within this of a step is that step

inline uint32_t LongSide(Size s) { return s.w > s.h ? s.w : s.h; }

// The cap for a picture of long side `side` whose process uses `usage` of `budget`: the largest step under `side` (by more than kNear) that is
// not above side x sqrt(kAim x budget / usage) - the pixels shrunk by the share the usage must lose (all of it as if the picture made it: the
// rest does not shrink, so a second step may follow). Under kFloor: kFloor if that is still a step down; 0 = no step left.
inline uint32_t Target(uint32_t side, uint64_t usage, uint64_t budget, uint32_t floor = kFloor) {
    if (!side || !budget || !usage) return 0;
    const double want = (double)side * std::sqrt(kAim * (double)budget / (double)usage);
    for (const uint32_t s : kSteps)
        if (s + kNear < side && (double)s <= want && s >= floor) return s;
    return floor + kNear < side ? floor : 0;
}

// The size picked with the cap on its long side (its shape kept, even sides); the size as it was with no cap.
inline Size Capped(Size sel, uint32_t cap) {
    if (!sel || !cap || LongSide(sel) <= cap) return sel;
    return Fit(sel, {cap, cap});
}

// [render] vram_guard_early (off = as before: over the budget itself). Crash report 466 (0.230.1, GTX 1660 SUPER 6 GB, the headset at
// 2112x2304, 2026-12-09): "video memory 4205 of 4608 MiB" for half a minute, then the game's "Failed to create index buffer" and its Present
// DXGI_ERROR_DEVICE_REMOVED - the card ran out at 91 % of the budget, never over it, and the guard never judged. On a card with under
// kSmallCardBytes of its own memory (6 GB and less, integrated graphics too) the guard judges at kEarlyShare of the budget.
inline constexpr uint64_t kSmallCardBytes = 7ull << 30;   // under 7 GiB of its own memory: a 6 GB card (5.8-6.0 GiB reported) and less
inline constexpr double kEarlyShare = 0.90;
inline constexpr double Trigger(bool early, uint64_t dedicatedBytes) {
    return early && dedicatedBytes && dedicatedBytes < kSmallCardBytes ? kEarlyShare : 1.0;
}
inline constexpr uint32_t Floor(bool smallFloor, uint64_t dedicatedBytes) {
    return smallFloor && dedicatedBytes && dedicatedBytes < kSmallCardBytes ? kFloorSmall : kFloor;
}

// [render] vram_guard_precheck (off = as before: a bigger size asked for at once, judged after). The small PC's first start (2026-12-10):
// 987 x 987 at 2243 of 2830 MiB, then 2176 x 2176 asked for - the card hung 3 s later (DEVICE_HUNG), before the guard read it once. A new
// size is judged before it is asked for: the game's video memory grows by about kBytesPerPixel a pixel of the picture (its render targets,
// DLSS's, our swapchains) - the small PC read 2697 MiB at 1536 x 1536 and 3733 at 2560 x 2560: 259 bytes a pixel. The picture may grow only
// as far as kAim of the budget holds; the cap is a step (kSteps), never under `floor` and never under the side in force now.
inline constexpr double kBytesPerPixel = 256.0;   // until a resize of the session's own is read (Guard::Learn)
inline constexpr double kBppLow = 100.0, kBppHigh = 800.0;
inline uint64_t Pixels(Size s) { return (uint64_t)s.w * s.h; }
// The cap on `want`'s long side so that usage + (want's pixels - now's pixels) x bpp stays within kAim x budget (`now`: the size in force, or
// the window's own); 0 = no cap needed (or nothing known: no reading). Shape kept (Capped). A cap never under now's long side, nor `floor`.
inline uint32_t PreCap(Size want, Size now, uint64_t usage, uint64_t budget, double bpp, uint32_t floor = kFloor) {
    if (!want || !budget || !usage || bpp <= 0.0) return 0;
    const uint64_t wantPx = Pixels(want), nowPx = Pixels(now);
    if (wantPx <= nowPx) return 0;
    const double room = kAim * (double)budget - (double)usage;   // bytes the picture may still take
    if ((double)(wantPx - nowPx) * bpp <= room) return 0;
    const uint32_t nowSide = LongSide(now), wantSide = LongSide(want);
    const double aspect = (double)LongSide(want) * LongSide(want) / (double)wantPx;   // long side^2 / pixels (1 for a square)
    const double maxPx = (double)nowPx + (room > 0.0 ? room / bpp : 0.0);
    const double maxSide = std::sqrt(maxPx * aspect);
    uint32_t cap = 0;
    for (const uint32_t s : kSteps)
        if (s < wantSide && (double)s <= maxSide) { cap = s; break; }
    if (!cap || cap < floor) cap = floor;
    if (cap < nowSide) cap = nowSide;   // (never lower than what runs: the guard's own judging does that)
    return cap < wantSide ? cap : 0;
}

// [render] vram_guard_game_scale (off = as before: nothing to lower with no render size of ours). Crash report 464 (0.230.1, RTX 2060 6 GB
// laptop, no render size of ours - the window's own picture, 2026-12-08): "4823 of 5187 MiB", then the budget Windows gave fell to 3234 and
// 2218 in 20 s (another program took the card's memory), 17 presents a second and DXGI_ERROR_DEVICE_HUNG. With no render size of ours the
// guard asks the game's own Resolution Scale (its Options > Video, 50-200, 100 native) down a step instead - through the game's own setter on
// its UI thread (vr/patch_hunt.cpp LowerResolutionScale), as the player's own pick in the menu would; the game keeps it in its Settings.json.
inline constexpr int kScaleSteps[] = {90, 80, 70, 60, 50};   // high to low
inline constexpr int kScaleFloor = 50;                         // the game's own least
// The game's Resolution Scale for one at `was` whose pixels must shrink by `factor` (the share of a side: sqrt(kAim x budget / usage)): the
// largest step under `was` not above was x factor; kScaleFloor if that is still a step down; 0 = no step left.
inline int ScaleTarget(int was, double factor) {
    if (was <= kScaleFloor) return 0;
    const double want = (double)was * factor;
    for (const int s : kScaleSteps)
        if (s < was && (double)s <= want) return s;
    return kScaleFloor;
}

enum class Event { None, Lowered, AtFloor, ScaleDue };
struct Step {
    Event event = Event::None;
    uint32_t from = 0, to = 0;     // the long side in force, and the cap now (Lowered)
    uint64_t usage = 0, budget = 0;
    double factor = 1.0;           // ScaleDue: the share of a side the pixels must shrink to (ScaleTarget)
};

class Guard {
    uint32_t cap_ = 0;
    int over_ = 0;
    uint64_t quietUntil_ = 0;
    bool floorTold_ = false;

public:
    // A reading (bytes; `inForce` the size the game is asked for now by us, {} = none - the window's own size; `trigger` the share of the
    // budget judged as over (Trigger); `gameScale` [render] vram_guard_game_scale: with no size of ours in force, ScaleDue instead of nothing).
    Step Sample(uint64_t now, uint64_t usage, uint64_t budget, Size inForce, double trigger = 1.0, bool gameScale = false, uint32_t floor = kFloor) {
        Step st;
        if (!budget || (!inForce && !gameScale)) { over_ = 0; return st; }
        if (now < quietUntil_) return st;
        if ((double)usage > (double)budget * trigger) ++over_;
        else { over_ = 0; return st; }
        if (over_ < kOverSamples) return st;
        over_ = 0;
        if (!inForce) {   // the game's own Resolution Scale: the UI thread reads it and picks the step (ScaleTarget)
            st.event = Event::ScaleDue;
            st.usage = usage;
            st.budget = budget;
            st.factor = usage ? std::sqrt(kAim * (double)budget / (double)usage) : 1.0;
            quietUntil_ = now + kQuietMs;
            return st;
        }
        const uint32_t side = LongSide(inForce);
        const uint32_t to = Target(side, usage, budget, floor);
        st.usage = usage;
        st.budget = budget;
        st.from = side;
        if (!to) {
            quietUntil_ = now + kQuietMs;
            if (gameScale) {   // at the floor: the game's own Resolution Scale next ([render] vram_guard_game_scale; it scales our size too)
                st.event = Event::ScaleDue;
                st.factor = std::sqrt(kAim * (double)budget / (double)usage);
                return st;
            }
            if (!floorTold_) { floorTold_ = true; st.event = Event::AtFloor; }
            return st;
        }
        cap_ = to;
        quietUntil_ = now + kQuietMs;
        st.event = Event::Lowered;
        st.to = to;
        return st;
    }
    uint32_t Cap() const { return cap_; }
    // [render] vram_guard_precheck: the cap the pre-check put (PreCap), held like the guard's own until another size is picked.
    void SetCap(uint32_t cap) { cap_ = cap; }
    // The size picked changed (or the guard was switched off): no cap, judged afresh. (The cost learnt stays: it is the session's card.)
    void Reset() { cap_ = 0; over_ = 0; quietUntil_ = 0; floorTold_ = false; }

    // [render] vram_guard_precheck: the cost of a pixel read off the session's own resizes - every reading hands in the size in force; once
    // the size has changed by kLearnPixels or more and held kLearnMs, (usage now - usage before) / (pixels now - pixels before) is a sample,
    // kept if within kBppLow - kBppHigh and averaged in. Returns the sample taken (0 none).
    static constexpr uint64_t kLearnPixels = 1000000;
    static constexpr uint64_t kLearnMs = 6000;
    double Learn(uint64_t now, uint64_t usage, Size inForce) {
        const uint64_t px = Pixels(inForce);
        if (px != curPx_) {   // a change: the last reading at the old size is the "before"
            if (curPx_ && lastUsage_) { beforePx_ = curPx_; beforeUsage_ = lastUsage_; }
            curPx_ = px;
            changedAt_ = now;
        }
        lastUsage_ = usage;
        if (!beforePx_ || !px || now < changedAt_ + kLearnMs) return 0.0;
        const int64_t dpx = (int64_t)px - (int64_t)beforePx_;
        const double sample = (dpx >= (int64_t)kLearnPixels || -dpx >= (int64_t)kLearnPixels)
                                  ? ((double)usage - (double)beforeUsage_) / (double)dpx : 0.0;
        beforePx_ = 0;   // (one sample a change)
        if (sample < kBppLow || sample > kBppHigh) return 0.0;
        bpp_ = learnt_ ? 0.5 * (bpp_ + sample) : sample;
        learnt_ = true;
        return sample;
    }
    double Bpp() const { return bpp_; }

private:
    double bpp_ = kBytesPerPixel;
    bool learnt_ = false;
    uint64_t curPx_ = 0, lastUsage_ = 0, beforePx_ = 0, beforeUsage_ = 0, changedAt_ = 0;
};

}  // namespace vramguard
}  // namespace vrres
