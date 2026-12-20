#pragma once
// The game's window and the size it is told it has (vr_resolution.h, render_resolution.h).
//
// Shape after bearstonem/d2r-pcvr's steamvr/render_window.h (MIT); written again here, with the window
// calls behind an "environment" so the tests can drive it with fake windows.
//
// The draw thread only POSTS (Request): the game's window procedure may take renderer locks, and the
// window's thread may be waiting on ours. The message comes back through Handle on the window's own thread,
// where the game's procedure is called with a WM_SIZE of the size asked for. The window keeps its real size.

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <atomic>
#include <utility>

#include "vr_resolution.h"

namespace vrres {

// [openxr] square_window_one_step (vr/hud/window.cpp SquareFollowNow): on the window's own thread, as a new render size is handed to the game, the
// square window made that size at once (SetWindowPos, not posted) - true when it resized the window. nullptr / false: the window is left to its own tick.
inline std::atomic<bool (*)(HWND, Size)> g_windowFollow{nullptr};
// The window procedure under ours called through the plugin's check (vr/hud/window.cpp CallSaved, vr/wndproc_top.h Callable: crash report 500 - a
// saved procedure whose code was gone). nullptr: called as is.
inline std::atomic<LRESULT (*)(WNDPROC, HWND, UINT, WPARAM, LPARAM)> g_callSaved{nullptr};

// The real window calls.
struct Win32Env {
    UINT Message() const {
        static const UINT id = RegisterWindowMessageW(L"D2RVR.RenderSize.v1");
        return id;
    }
    bool IsWindow(HWND h) const { return ::IsWindow(h) != FALSE; }
    bool Post(HWND h, UINT m) const { return PostMessageW(h, m, 0, 0) != FALSE; }
    // The request again (an unanswered one, Request): POSTED again, like the first. 0.229.0 sent it (SendNotifyMessageW), and a sent message runs
    // the window's procedure inside whatever call of the window's thread takes sent messages - in the middle of the game's loading or drawing.
    // The game's WM_SIZE there waited for a lock its own thread held: 4 of 5 hang reports on 0.229.0 (2026-12-04, three players; the draw thread
    // in Handle's WM_SIZE call under KiUserCallbackDispatcher, 30 - 100 s after the start, right after the interface was laid out again). A post
    // is taken only by the game's own loop, at its own time, as every request before 0.229 was.
    bool Send(HWND h, UINT m) const { return PostMessageW(h, m, 0, 0) != FALSE; }
    uint64_t Now() const { return GetTickCount64(); }
    bool Client(HWND h, Size* out) const {
        RECT rc{};
        if (!GetClientRect(h, &rc) || rc.right < 1 || rc.bottom < 1) return false;
        *out = {(uint32_t)rc.right, (uint32_t)rc.bottom};
        return true;
    }
    bool Iconic(HWND h) const { return IsIconic(h) != FALSE; }
    bool Zoomed(HWND h) const { return IsZoomed(h) != FALSE; }
    LRESULT Call(WNDPROC proc, HWND h, UINT m, WPARAM w, LPARAM l) const {
        LRESULT (*c)(WNDPROC, HWND, UINT, WPARAM, LPARAM) = g_callSaved.load();
        return c ? c(proc, h, m, w, l) : CallWindowProcW(proc, h, m, w, l);
    }
    bool Follow(HWND h, Size next) const {
        bool (*f)(HWND, Size) = g_windowFollow.load();
        return f && f(h, next);
    }
};

template <class Env>
class RenderWindowT {
    Env env_;
    std::atomic<HWND> target_{nullptr};
    std::atomic<uint64_t> desired_{0}, logical_{0};
    std::atomic<bool> queued_{false}, reapply_{false};
    // A request in flight that the window's procedure never answered (urzhya 2026-12-03, 0.228.0: the first post of 2048x2048 never reached
    // Handle, `queued_` stayed set, and every "asked again" after it posted nothing - the game kept 1920x1080 for the whole session, its
    // interface, the hand's map and the big map drawn for the wrong picture). Past kUnansweredMs it is sent again (Env::Send), at most
    // kMaxResends times for one wish.
    std::atomic<uint64_t> queuedAt_{0};
    std::atomic<int> resends_{0};
    std::atomic<uint32_t> unanswered_{0};   // resends made, for the log
    bool inFollow_ = false, sizeSeen_ = false;   // (the window's thread only) the window being made the new size's square / a WM_SIZE came in it

    static bool IsMouse(UINT m) {   // the wheel's position is in screen pixels, every other button/move message's in the client's
        return m >= WM_MOUSEFIRST && m <= WM_MOUSELAST && m != WM_MOUSEWHEEL && m != WM_MOUSEHWHEEL;
    }

public:
    static constexpr uint64_t kUnansweredMs = 1000;
    static constexpr int kMaxResends = 5;

    explicit RenderWindowT(Env env = Env{}) : env_(std::move(env)) {}
    Env& Environment() { return env_; }

    HWND Window() const { return target_.load(); }
    // The size the game was last told for this window ({}: its own).
    Size Logical(HWND h) const { return h && h == Window() ? Unpack(logical_.load()) : Size{}; }

    // Draw thread. `size` {} = the window's own. `force`: send it even if it is the size the game was told
    // last (the game's options reset its render state without a WM_SIZE).
    bool Request(HWND h, Size size, bool force = false) {
        if (!h || !env_.IsWindow(h) || !env_.Message()) return false;
        if (target_.load() != h) { target_.store(h); logical_.store(0); queued_.store(false); reapply_.store(false); resends_.store(0); }
        if (desired_.exchange(Pack(size)) != Pack(size)) resends_.store(0);   // a new wish: its own resends
        if (!size) reapply_.store(false);
        else if (force) reapply_.store(true);
        if (logical_.load() == desired_.load() && !reapply_.load()) return true;
        const uint64_t now = env_.Now();
        if (queued_.exchange(true)) {
            // in flight: answered within kUnansweredMs as a rule (the window's thread idle in its loop, or busy loading a while)
            if (now - queuedAt_.load() < kUnansweredMs || resends_.load() >= kMaxResends) return true;
            queuedAt_.store(now);
            resends_.fetch_add(1);
            unanswered_.fetch_add(1);
            env_.Send(h, env_.Message());   // (the post may still come too: Handle takes a second one as nothing to do)
            return true;
        }
        queuedAt_.store(now);
        if (env_.Post(h, env_.Message())) return true;
        queued_.store(false);
        return false;
    }
    // How many requests were sent again because the window's procedure had not answered one (Request): for the log.
    uint32_t Unanswered() const { return unanswered_.load(); }
    // A request in flight forgotten (our procedure went in again: what was sent before never reached it) - the next Request posts anew.
    void Unstick() { queued_.store(false); resends_.store(0); }
    void Restore() { if (HWND h = Window()) Request(h, {}); }

    // A point of the window's client area <-> the game's picture (a native ScreenToClient / ClientToScreen
    // made by the game). False: no size is in force, nothing was changed.
    bool Remap(HWND h, Pt* p, bool toGame) const {
        const Size game = Logical(h);
        Size client;
        if (!p || !game || !env_.Client(h, &client)) return false;
        *p = toGame ? ToGame(*p, client, game) : ToClient(*p, client, game);
        return true;
    }

    // The window's procedure, first. True: handled (`result`); false: go on with the message - possibly
    // with `l` changed (a WM_SIZE of the system carries the size the game was told, a mouse message's
    // position is the game's pixel, not the window's).
    bool Handle(HWND h, UINT message, WPARAM w, LPARAM& l, WNDPROC original, LRESULT& result) {
        if (!h || h != Window()) return false;
        if (message == env_.Message()) {
            queued_.store(false);
            resends_.store(0);
            Size client;
            if (!env_.Client(h, &client) || env_.Iconic(h)) return true;   // asked for again by the next Request
            const Size next = Unpack(desired_.load());
            const bool forced = reapply_.exchange(false);
            if (next == Unpack(logical_.load()) && !forced) return true;
            logical_.store(Pack(next));
            // [openxr] square_window_one_step (2026-11-25: each render size change froze twice - the game's swap chain ~400 ms, then the square
            // window following it ~1.6 s later ~300 ms): the window is made the new size's square in this same step. Its own WM_SIZE comes back
            // through here (below) carrying `next`: that is the game's one resize, and no second one is sent. A move that brought no WM_SIZE (the
            // game took WM_WINDOWPOSCHANGED itself) or no move: the WM_SIZE is sent as before.
            if (next) {
                inFollow_ = true;
                sizeSeen_ = false;
                const bool moved = env_.Follow(h, next);
                inFollow_ = false;
                if (moved && sizeSeen_ && Unpack(logical_.load()) == next) return true;
                logical_.store(Pack(next));   // (a WM_SIZE in the move took a newer wish: the game is told `next` below, the newer one is posted again)
            }
            const Size size = next ? next : client;
            result = env_.Call(original, h, WM_SIZE, env_.Zoomed(h) ? SIZE_MAXIMIZED : SIZE_RESTORED, MAKELPARAM(size.w, size.h));
            return true;
        }
        if (message == WM_CLOSE || message == WM_DESTROY) {
            // The window's own size back before the game can write a windowed size of the render size into its options.
            desired_.store(0);
            queued_.store(false);
            reapply_.store(false);
            if (logical_.exchange(0) && message == WM_CLOSE) {
                Size client;
                if (env_.Client(h, &client)) env_.Call(original, h, WM_SIZE, SIZE_RESTORED, MAKELPARAM(client.w, client.h));
            }
            return false;
        }
        if (message == WM_SIZE && w != SIZE_MINIMIZED) {
            // A real resize of the window (a drag, a monitor change) must not take the game off its size.
            if (inFollow_) sizeSeen_ = true;
            logical_.store(desired_.load());
            if (const Size s = Unpack(logical_.load())) l = MAKELPARAM(s.w, s.h);
            return false;
        }
        if (IsMouse(message)) {
            Pt p{(short)LOWORD(l), (short)HIWORD(l)};
            if (Remap(h, &p, true)) l = MAKELPARAM((WORD)(short)p.x, (WORD)(short)p.y);
        }
        return false;
    }
};

using RenderWindow = RenderWindowT<Win32Env>;

}  // namespace vrres
