// wasd_guard.h - [input] wasd_guard: while W A S D walk the hero (flat F2 / F3 mouse look, VR F2 with vr_keys_walk), the game sees none of
// their presses - not with Alt held, not a held key's repeats after a menu, a load or a view change took the walk away for a moment.
//
// Players: "the original buttons from the isometric view conflict with W A S D to move" (rivas_10, #support 2026-12-05, 0.229), "W sometimes
// swaps weapons I / II while walking in first person" (2026-11-01). The game has its own commands on these keys (W swaps weapons), so the game's
// window procedure (vr/hud/window.cpp GameWndProc) drops their key-down and their letter while the walk is ours (ShooterActive / VrKeyWalk, the
// chat line shut); a key-up always goes through (a release lost left the game's Move byte set: the hero walked by himself, 2026-10-07). Two ways
// a press still reached the game:
//   1. Alt held (it shows the items' names on the ground - held while walking to loot): with Alt down Windows sends W as WM_SYSKEYDOWN and
//      WM_SYSCHAR, which the drop never looked at; the game takes a system key-down as a key-down - every step with Alt held swapped weapons.
//   2. A held key's repeats: Windows sends WM_KEYDOWN again and again (bit 30 set) while a key is held. The press itself was dropped, so for the
//      game the key is up; when the walk stops being ours for a moment with the key still held - a panel opening, the hero's area changing,
//      mouse look toggled (F9), a view key - the next repeat goes through, and for the game that is a new press: weapons swapped, mid-walk.
// The guard: (1) the system key-down and letter are dropped like the plain ones; (2) a press that was dropped stays dropped until its key is let
// go - its repeats and letters dropped whatever the walk does meanwhile (a press made while the walk was NOT ours is the game's, repeats and all,
// as before). Releases always go through. Unticked: as before (plain key-down and letter only, while the walk is ours).
//
// Pure: Windows' messages as an enum; the caller says whether the walk is ours now. Test: cleanroom/tests/wasd_guard_test.cpp.
#pragma once

#include <cstdint>

namespace wasdguard {

enum class Msg : uint8_t { KeyDown, SysKeyDown, KeyUp, SysKeyUp, Char, SysChar, Other };

// W A S D's index (0 - 3), -1 another key. A letter (WM_CHAR) is upper-cased first ('w' and 'W' alike); a virtual key is not (0x77, a
// lower-case 'w', is F8's key code).
inline int Index(unsigned code, bool letter) {
    if (letter && code >= 'a' && code <= 'z') code -= 'a' - 'A';
    switch (code) {
        case 'W': return 0;
        case 'A': return 1;
        case 'S': return 2;
        case 'D': return 3;
        default: return -1;
    }
}

struct In {
    Msg msg = Msg::Other;
    unsigned code = 0;     // the virtual key (key messages) or the character (letters)
    bool repeat = false;   // a key-down's bit 30: the key was already down
    bool ours = false;     // the walk is ours now (ShooterActive() || VrKeyWalk())
    bool chat = false;     // the chat line is open: the keys are letters typed
};

// The old rule ([input] wasd_guard=0): a plain key-down or letter of W A S D while the walk is ours and the chat line shut.
inline bool IsLetter(Msg m) { return m == Msg::Char || m == Msg::SysChar; }
inline int IndexOf(const In& in) { return Index(in.code, IsLetter(in.msg)); }
inline bool OldDrop(const In& in) {
    return (in.msg == Msg::KeyDown || in.msg == Msg::Char) && in.ours && !in.chat && IndexOf(in) >= 0;
}

class Guard {
public:
    // true: the message is dropped - the game never sees it.
    bool Drop(const In& in) {
        const int i = IndexOf(in);
        if (i < 0) return false;
        const uint8_t bit = uint8_t(1u << i);
        const bool now = in.ours && !in.chat;
        switch (in.msg) {
            case Msg::KeyUp:
            case Msg::SysKeyUp:
                held_ &= uint8_t(~bit);   // let go: the next press is judged afresh
                return false;
            case Msg::KeyDown:
            case Msg::SysKeyDown:
                if (now) { held_ |= bit; return true; }   // ours: dropped, and kept ours until it is let go
                if (in.repeat && (held_ & bit)) return true;   // still held from a press that was ours
                if (!in.repeat) held_ &= uint8_t(~bit);   // a fresh press while the walk is not ours: the game's (repeats and all)
                return false;
            case Msg::Char:
            case Msg::SysChar:
                return now || (held_ & bit) != 0;
            default:
                return false;
        }
    }
    bool Held(int index) const { return index >= 0 && index < 4 && (held_ >> index) & 1; }
    void Reset() { held_ = 0; }

private:
    uint8_t held_ = 0;   // W A S D whose press was dropped and that are not let go yet
};

}  // namespace wasdguard
