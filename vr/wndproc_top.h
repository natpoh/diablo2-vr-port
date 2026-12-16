#pragma once
// [input] wndproc_on_top: our window procedure is the game window's first, again, when another one went in over it.
//
// Every key the plugin keeps from the game (W A S D in flat F2 / F3 - W is the game's Swap Weapons, A its Character Screen -, the view keys,
// F9 - F12, the pick-up key, the belt's refill key) is dropped in OUR window procedure, which must run before the game's. D2RLoader 1.4.x's
// D2RCore.dll puts its own in a few seconds after the window is made (D2RCore.dll+418630 in 1.4.1); on a PC where ours went in first, its
// went in over ours and ours was not called any more (the size [render] vr_resolution asked for "went unanswered under it"): the game got
// W A S D as its own keys in F2 / F3 (rivas_10, 2026-12-14: "the key binds of isometric mode are conflicting with ... WASD"). Ours went in
// again only for vr_resolution's size (VR); a flat game kept D2RCore's on top. Now ours goes in again whenever it is not first - up to
// kMaxRetakes times a window, so two programs that each want to be first do not trade places forever. 0: as before.
//
// Ours on top calls the one it went in over (D2RCore's), which calls what IT went in over. If that is ours (a procedure that keeps the
// one under it), the same message comes back to ours inside our own call: LoopBack sees it and hands it to the procedure that was under
// ours when ours first went in (the game's), so nothing goes round twice.
#include <cstdint>

namespace wndproctop {

constexpr int kMaxRetakes = 5;   // a window: ours in again at most this many times

// Ours not first now: put it in again? on: [input] wndproc_on_top; retakes: how many times so far for this window; sizeUnanswered: the
// sizes [render] vr_resolution asked for that no message answered (the old rule: in again once, after two of those).
inline bool Retake(bool on, int retakes, uint32_t sizeUnanswered) {
    if (on) return retakes < kMaxRetakes;
    return retakes == 0 && sizeUnanswered >= 2;
}

// One message on its way through our procedure (per thread): the same message back while ours is still in it came round through the one
// ours went in over.
struct Call {
    uint32_t msg = 0xFFFFFFFFu;
    uintptr_t w = 0;
    intptr_t l = 0;
    int depth = 0;
};
inline bool LoopBack(const Call& in, uint32_t msg, uintptr_t w, intptr_t l) {
    return in.depth > 0 && in.msg == msg && in.w == w && in.l == l;
}

}  // namespace wndproctop
