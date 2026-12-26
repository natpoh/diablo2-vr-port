#pragma once
// Our window procedure on the game's window, with others over and under it (the rules: vr/wndproc_top.h; wired in vr/hud/window.cpp).
//
// Each time ours goes in it is another entry (EntryAt 0, 1, ...). The window calls the newest: that message is new, the mod's body looks at
// it. A procedure between two of ours hands its messages back to the entry it went in over: the body had them already, they go on down.
//
//   the window -> entry 2 (body) -> comctl32 (a plugin's SetWindowSubclass) -> entry 1 -> D2RCore's -> the game
//                                                                        (while D2RLoader's start-up window lives: -> entry 0 -> that)
//
// Header only, with real windows in cleanroom/tests/wndproc_top_test.cpp.

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <atomic>
#include <utility>

#include "wndproc_top.h"

namespace wndprocchain {

struct Hooks {
    LRESULT (*body)(HWND, UINT, WPARAM, LPARAM) = nullptr;   // a new message: the mod's look at it; CallUnder hands it on
    void (*handedBack)(int entry, WNDPROC under) = nullptr;  // (the log) a message came back to an older entry
    // (the log) `gone` has no code any more, its message goes to `to` instead; what `to` is: `kind`
    void (*noCode)(WNDPROC gone, UINT msg, wndproctop::Target kind, WNDPROC to) = nullptr;
};
inline Hooks g_hooks;               // set before entry 0 goes in
inline wndproctop::Under g_under;   // the procedure under each entry
inline thread_local int t_at = -1;  // the entry this thread's message is at (-1: none)
struct Message {
    UINT msg = 0;
    WPARAM w = 0;
    LPARAM l = 0;
    bool operator==(const Message&) const = default;
};
inline thread_local Message t_down;   // ... and as it was handed down from there

template <class T>
struct Restore {   // a thread's value for one call, the one before back after it
    T& at;
    const T was;
    Restore(T& v, const T& now) : at(v), was(v) { at = now; }
    ~Restore() { at = was; }
    Restore(const Restore&) = delete;
    Restore& operator=(const Restore&) = delete;
};

// A saved procedure's code still there (vr/wndproc_top.h Callable).
inline bool ProcCallable(WNDPROC p) {
    MEMORY_BASIC_INFORMATION mbi{};
    const bool queried = p && VirtualQuery((const void*)p, &mbi, sizeof mbi) == sizeof mbi;
    return wndproctop::Callable((uintptr_t)p, queried, queried ? (uint32_t)mbi.State : 0u, queried ? (uint32_t)mbi.Protect : 0u);
}

inline int IndexOf(WNDPROC p);      // which entry of ours `p` is, -1: none (below)
inline WNDPROC EntryAt(int entry);  // (below)

// The message to the procedure under the entry it is at. Crash report 500: that one's code may be gone. A page being rewritten may be
// unexecutable for a moment: looked at twice more, the thread yielding, before the one a step further down gets the message.
inline LRESULT CallUnder(HWND h, UINT msg, WPARAM w, LPARAM l) {
    const Restore down(t_down, Message{msg, w, l});
    WNDPROC gone = nullptr;
    for (int k = t_at; k >= 0; --k) {
        const WNDPROC p = (WNDPROC)g_under.At(k);
        if (!p) continue;
        bool ok = ProcCallable(p);
        for (int i = 0; !ok && i < 2; ++i) { SwitchToThread(); ok = ProcCallable(p); }
        if (ok) {
            if (gone && g_hooks.noCode) g_hooks.noCode(gone, msg, wndproctop::Target::Saved, p);
            return CallWindowProcW(p, h, msg, w, l);
        }
        if (!gone) gone = p;
    }
    const WNDPROC cls = (WNDPROC)GetClassLongPtrW(h, GCLP_WNDPROC);
    const bool clsOk = cls && IndexOf(cls) < 0 && ProcCallable(cls);
    const wndproctop::Target to = wndproctop::Pick(false, clsOk);
    if (gone && g_hooks.noCode) g_hooks.noCode(gone, msg, to, cls);
    return to == wndproctop::Target::Class ? CallWindowProcW(cls, h, msg, w, l) : DefWindowProcW(h, msg, w, l);
}

inline LRESULT Arrive(int entry, HWND h, UINT msg, WPARAM w, LPARAM l) {
    const bool same = t_at >= 0 && t_down == Message{msg, w, l};   // (the window asked only then: a message inside another of ours, the same one)
    if (same && wndproctop::WentRound(t_at, entry, (WNDPROC)GetWindowLongPtrW(h, GWLP_WNDPROC) == EntryAt(entry), same)) {
        const Restore past(t_at, t_at - 1);   // (an entry less each time: it ends)
        return CallUnder(h, msg, w, l);
    }
    const bool back = wndproctop::HandedBack(t_at, entry);
    const Restore at(t_at, entry);
    if (!back && g_hooks.body) return g_hooks.body(h, msg, w, l);
    if (back && g_hooks.handedBack) g_hooks.handedBack(entry, (WNDPROC)g_under.At(entry));
    return CallUnder(h, msg, w, l);
}

// The entries: the same code, an address each - (K kept in a volatile, so no linker folds them into one).
template <int K>
LRESULT CALLBACK Entry(HWND h, UINT msg, WPARAM w, LPARAM l) {
    const volatile int entry = K;
    return Arrive(entry, h, msg, w, l);
}
template <int... K>
WNDPROC EntryOf(int entry, std::integer_sequence<int, K...>) {
    static constexpr WNDPROC all[] = {&Entry<K>...};
    return entry >= 0 && entry < (int)sizeof...(K) ? all[entry] : nullptr;
}
inline WNDPROC EntryAt(int entry) { return EntryOf(entry, std::make_integer_sequence<int, wndproctop::kEntries>{}); }
inline int IndexOf(WNDPROC p) {
    for (int k = 0; k < wndproctop::kEntries; ++k)
        if (p && p == EntryAt(k)) return k;
    return -1;
}

// Ours onto the window as `entry`; the procedure it went in over, nullptr: Windows refused. What is under it is known before it is in: a
// message may come at once.
inline WNDPROC PutIn(HWND h, int entry) {
    const WNDPROC ours = EntryAt(entry), now = (WNDPROC)GetWindowLongPtrW(h, GWLP_WNDPROC);
    if (!ours || !now) return nullptr;
    g_under.Put(entry, (uintptr_t)now);
    const WNDPROC before = (WNDPROC)SetWindowLongPtrW(h, GWLP_WNDPROC, (LONG_PTR)ours);
    if (before && before != now) g_under.Put(entry, (uintptr_t)before);
    return before;
}

}  // namespace wndprocchain
