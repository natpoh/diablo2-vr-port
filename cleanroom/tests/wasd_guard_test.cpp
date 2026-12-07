// [input] wasd_guard (vr/wasd_guard.h): W A S D's presses never the game's while they walk - Alt's system keys, a held key's repeats after
// the walk stopped being ours for a moment; releases always through; a press the game got stays the game's; the old rule unchanged.
#include "wasd_guard.h"

#include <cstdio>

static int g_fail = 0;
static void Check(bool ok, const char* what) {
    if (!ok) { std::printf("FAIL: %s\n", what); ++g_fail; }
}

using namespace wasdguard;

static In M(Msg m, unsigned code, bool repeat, bool ours, bool chat = false) {
    In in;
    in.msg = m;
    in.code = code;
    in.repeat = repeat;
    in.ours = ours;
    in.chat = chat;
    return in;
}

int main() {
    // the keys
    Check(Index('W', false) == 0 && Index('A', false) == 1 && Index('S', false) == 2 && Index('D', false) == 3, "W A S D's key codes");
    Check(Index('w', true) == 0 && Index('d', true) == 3 && Index('S', true) == 2, "W A S D's letters, either case");
    Check(Index(0x77, false) < 0 && Index(0x61, false) < 0, "a key code is not upper-cased: 0x77 is F8, 0x61 the number pad's 1");
    Check(Index('E', false) < 0 && Index('1', false) < 0 && Index(0x1B, false) < 0, "other keys are not ours");
    {
        Guard g;
        Check(!g.Drop(M(Msg::KeyDown, 0x77, false, true)), "F8 (0x77) while walking: not W, through");
        Check(!OldDrop(M(Msg::KeyDown, 0x77, false, true)), "old: F8 not W either");
    }

    // the old rule, as it was
    Check(OldDrop(M(Msg::KeyDown, 'W', false, true)), "old: W's press while walking dropped");
    Check(OldDrop(M(Msg::Char, 'w', false, true)), "old: its letter dropped");
    Check(!OldDrop(M(Msg::SysKeyDown, 'W', false, true)), "old: with Alt held it went through (the bug)");
    Check(!OldDrop(M(Msg::KeyDown, 'W', true, false)), "old: a repeat after the walk stopped went through (the bug)");
    Check(!OldDrop(M(Msg::KeyDown, 'W', false, true, true)), "old: chat open: a letter");
    Check(!OldDrop(M(Msg::KeyUp, 'W', false, true)), "old: a release always through");

    // 1. Alt held while walking
    {
        Guard g;
        Check(g.Drop(M(Msg::SysKeyDown, 'W', false, true)), "Alt + W while walking: dropped");
        Check(g.Drop(M(Msg::SysChar, 'w', false, true)), "... its system letter too");
        Check(g.Drop(M(Msg::SysKeyDown, 'W', true, true)), "... its repeats");
        Check(!g.Drop(M(Msg::SysKeyUp, 'W', false, true)), "... its release goes through");
        Check(!g.Held(0), "let go: not held");
    }

    // 2. a held press that was ours, the walk taken away for a moment (a panel, a load, F9, a view key)
    {
        Guard g;
        Check(g.Drop(M(Msg::KeyDown, 'W', false, true)), "W pressed while walking: dropped");
        Check(g.Held(0), "... held as ours");
        Check(g.Drop(M(Msg::KeyDown, 'W', true, true)), "a repeat while walking: dropped");
        Check(g.Drop(M(Msg::KeyDown, 'W', true, false)), "a repeat while the walk is NOT ours: still dropped (the game never saw the press)");
        Check(g.Drop(M(Msg::Char, 'w', true, false)), "... and its letter");
        Check(g.Drop(M(Msg::KeyDown, 'W', true, false, true)), "... even with the chat line opened meanwhile");
        Check(!g.Drop(M(Msg::KeyUp, 'W', false, false)), "the release goes through");
        Check(!g.Held(0), "let go: not held");
        Check(!g.Drop(M(Msg::KeyDown, 'W', false, false)), "a fresh press with the walk not ours: the game's (W swaps weapons in a menu, as before)");
        Check(!g.Drop(M(Msg::KeyDown, 'W', true, false)), "... its repeats too");
    }

    // a press the game got stays the game's while the walk comes back - but a press made while walking is ours
    {
        Guard g;
        Check(!g.Drop(M(Msg::KeyDown, 'D', false, false)), "D pressed with a menu open: the game's");
        Check(g.Drop(M(Msg::KeyDown, 'D', true, true)), "the menu closed, D still held: its repeats are dropped (as before: the walk is ours)");
        Check(!g.Drop(M(Msg::KeyUp, 'D', false, true)), "its release through");
    }

    // the keys are apart
    {
        Guard g;
        g.Drop(M(Msg::KeyDown, 'W', false, true));
        Check(!g.Drop(M(Msg::KeyDown, 'A', true, false)), "A's repeat with A never pressed while walking: the game's");
        Check(g.Drop(M(Msg::KeyDown, 'W', true, false)), "W's still ours");
        Check(!g.Drop(M(Msg::KeyDown, 'E', false, true)), "another key: never");
    }

    // a lost release (the window lost the keyboard): the next press is judged afresh (bit 30 clear)
    {
        Guard g;
        g.Drop(M(Msg::KeyDown, 'S', false, true));
        Check(!g.Drop(M(Msg::KeyDown, 'S', false, false)), "a new press after a lost release, walk not ours: the game's");
        Check(!g.Held(2), "... not held as ours any more");
    }

    // chat open: letters typed, as before
    {
        Guard g;
        Check(!g.Drop(M(Msg::KeyDown, 'W', false, true, true)), "chat open: W's press is a letter");
        Check(!g.Drop(M(Msg::Char, 'w', false, true, true)), "... and the letter types");
        Check(!g.Drop(M(Msg::KeyDown, 'W', true, true, true)), "... its repeats type");
    }

    if (g_fail) { std::printf("wasd_guard_test: %d FAILED\n", g_fail); return 1; }
    std::printf("wasd_guard_test: all passed\n");
    return 0;
}
