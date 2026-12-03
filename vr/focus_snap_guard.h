#pragma once
// The game's focus code and its pad cursor (vr/panel_input.cpp HookCursorSnap). Pure: tested by cleanroom/tests/focus_snap_guard_test.cpp.
//
// The focus update (RVA 0x8676E0, every UI frame from 0x14FC20) asks CursorSnap (0x14F1D0) at 0x867BD0. When that says yes it snaps the
// cursor to the nearest control and then reads the snap radius of the pad's cursor: [[[UiSystem] + 0xC8] + 0x178] + 0xDC, with no check.
// On Serg's PC (0.228.0, D2RLoader 1.4.0-beta, VR F3, 2026-12-03 22:15:49) that cursor was null while the snap flag was set: the game read
// 0xDC and crashed (D2RLoader.exe+0x867C97, our HookFocus / HookCursorSnap passing straight through - the laser was not the mouse in F3).
// At that one call site, with no pad cursor to snap, the snap query answers "no": the game skips the block it would crash in and goes on
// as without a snap. Everywhere else, and with a cursor there, the game's own answer.

#include <cstdint>

namespace focussnap {

constexpr uintptr_t kRootAt = 0xC8;     // UiSystem -> its root panel (the getter at 0x846070 returns it)
constexpr uintptr_t kCursorAt = 0x178;  // the root panel -> the pad's cursor (its snap radius at +0xDC)

enum class Verdict : uint8_t {
    Ask,       // the game's own snap answer
    NoCursor,  // the focus code would read a null pad cursor: "no snap"
};

// atFocusSite: the query comes from the focus code's call (its return address); uiGlobal: the address of the UiSystem global (0: not found -
// the game's own answer, as before). read: a safe read of one pointer, false where the memory does not read.
template <typename Read>
Verdict Judge(bool atFocusSite, uintptr_t uiGlobal, Read read) {
    if (!atFocusSite || !uiGlobal) return Verdict::Ask;
    uintptr_t ui = 0, root = 0, cursor = 0;
    if (!read(uiGlobal, &ui) || !ui) return Verdict::NoCursor;   // (the game's own getter would stop on its assert there)
    if (!read(ui + kRootAt, &root) || !root) return Verdict::NoCursor;
    if (!read(root + kCursorAt, &cursor) || !cursor) return Verdict::NoCursor;
    return Verdict::Ask;
}

}  // namespace focussnap
