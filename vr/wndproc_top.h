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
// Ours on top calls the one it went in over, which calls what IT went in over - and that may be ours (the mod already had the message then).
// So ours goes in through an entry of its own each time (vr/wndproc_chain.h): entry 0 at first, 1 the first time again, and so on. One that
// went in over entry k keeps entry k and hands its messages back THERE, while the window always calls the newest: a message at an entry
// under the one ours is handing it down from was handed back (HandedBack) and goes on to what is under that entry - one step down each time.
// Until 0.233.4 all of them were one procedure and a message that came back was known by being the same one again; it then went to the
// procedure under ours at FIRST. Wrong twice (2026-12-25, reports 537 - 539; 500):
//   - with a plugin that goes in through comctl32 (SetWindowSubclass) after D2RCore's, ours -> comctl32 -> ours -> the first one: D2RCore's, the
//     one that calls the game, was left out. The first is D2RLoader's start-up window, gone by then: a crash (0.233.0), or no mouse and no
//     keys in the game at all (0.233.1);
//   - Windows sends the same message once more from inside the game's handling of it (WM_IME_SETCONTEXT, report 500): taken for one handed back.
#include <atomic>
#include <cstdint>

namespace wndproctop {

constexpr int kMaxRetakes = 5;   // a window: ours in again at most this many times

// Ours not first now: put it in again? on: [input] wndproc_on_top; retakes: how many times so far for this window; sizeUnanswered: the
// sizes [render] vr_resolution asked for that no message answered (the old rule: in again once, after two of those).
inline bool Retake(bool on, int retakes, uint32_t sizeUnanswered) {
    if (on) return retakes < kMaxRetakes;
    return retakes == 0 && sizeUnanswered >= 2;
}

constexpr int kEntries = kMaxRetakes + 1;   // ours at first, and each time again

// at: the entry the message ours is handing down on this thread came in through (-1: none); entry: the one a message arrives at now. The window
// calls the newest entry, so a message at an older one than `at` was handed back by a procedure that sits between the two.
inline bool HandedBack(int at, int entry) { return at > entry; }

// The one under entry `at` put itself in again, over ours: the window calls it, it calls ours, ours calls it... until ours is in again (2 s at
// most). A message at the entry it is handed down from or a newer one, just as it was handed down, while the window does not call that entry (it
// would be one sent anew from inside the game then): it goes on past the one under entry `at`. (With another program in
// over ours for good - past kMaxRetakes - one sent anew is taken for this too, as it was before 0.233.5: it reaches the ones further down only.)
inline bool WentRound(int at, int entry, bool windowCallsEntry, bool asHandedDown) {
    return at >= 0 && at <= entry && !windowCallsEntry && asHandedDown;
}

// What is under each entry. Written by the plugin's tick, read by the window's thread.
class Under {
    std::atomic<uintptr_t> p_[kEntries]{};

public:
    uintptr_t At(int entry) const { return entry >= 0 && entry < kEntries ? p_[entry].load() : 0; }
    // Entry `entry` goes in over `below`. One that was under an older entry already and put itself in again keeps only the last procedure it went
    // in over (ours): its old place is left out, or the message would go round between the two for ever.
    void Put(int entry, uintptr_t below) {
        if (entry < 0 || entry >= kEntries) return;
        for (int j = 0; j < entry; ++j)
            if (below && p_[j].load() == below) p_[j].store(j ? p_[j - 1].load() : 0);
        p_[entry].store(below);
    }
};

// A saved window procedure (the one under ours, the one under ours at first) is called only while its code is there. Crash report 500
// (0.233.0, D2RLoader 1.4.1, Steam overlay): the one under ours at first - D2RLoader 1.4's 0x1A0001030, not in a module - was no longer
// executable a minute later, as the game was left, and our call to it was the crash (DEP). Every procedure ours calls is checked first;
// a dead one is passed over to the one under the entry below, then the window class's own procedure, then Windows' default.
//
// p: the procedure; queried: VirtualQuery answered for its address; state / protect: what it answered.
constexpr uint32_t kMemCommit = 0x1000;
inline bool CallProcHandle(uintptr_t p) {   // Windows' handle for an ANSI / Unicode thunk (GetWindowLongPtr gives it): CallWindowProc resolves it
    return (p >> 32) == 0 && (p & 0xFFFF0000u) == 0xFFFF0000u;
}
inline bool Callable(uintptr_t p, bool queried, uint32_t state, uint32_t protect) {
    if (!p) return false;
    if (CallProcHandle(p)) return true;
    if (!queried || state != kMemCommit) return false;
    if (protect & (0x01u /*PAGE_NOACCESS*/ | 0x100u /*PAGE_GUARD*/)) return false;
    return (protect & (0x10u | 0x20u | 0x40u | 0x80u)) != 0;   // PAGE_EXECUTE, _READ, _READWRITE, _WRITECOPY
}

// Which one gets the message: a saved procedure if one can be called, else the class's (callable, not ours), else Windows'.
enum class Target { Saved, Class, Default };
inline Target Pick(bool savedOk, bool classOk) {
    return savedOk ? Target::Saved : classOk ? Target::Class : Target::Default;
}

}  // namespace wndproctop
