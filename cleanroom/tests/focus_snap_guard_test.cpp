// vr/focus_snap_guard.h: the focus code's snap with no pad cursor (the 0.228.0 crash at D2RLoader.exe+0x867C97), on a made-up memory.
//
//   focus_snap_guard_test

#include "../../vr/focus_snap_guard.h"

#include <cstdio>
#include <map>

namespace {

int g_fails = 0, g_checks = 0;
#define EXPECT(c)                                              \
    do {                                                       \
        ++g_checks;                                            \
        if (!(c)) {                                            \
            ++g_fails;                                         \
            std::printf("  FAIL line %d: %s\n", __LINE__, #c); \
        }                                                      \
    } while (0)

using focussnap::Judge;
using focussnap::Verdict;

std::map<uintptr_t, uintptr_t> g_mem;   // address -> pointer stored there; missing = does not read

bool Read(uintptr_t at, uintptr_t* out) {
    const auto it = g_mem.find(at);
    if (it == g_mem.end()) return false;
    *out = it->second;
    return true;
}

constexpr uintptr_t kGlobal = 0x143440170, kUi = 0x200000000, kRoot = 0x300000000, kCursor = 0x400000000;

void World(uintptr_t ui, uintptr_t root, uintptr_t cursor) {
    g_mem.clear();
    g_mem[kGlobal] = ui;
    if (ui) g_mem[ui + focussnap::kRootAt] = root;
    if (root) g_mem[root + focussnap::kCursorAt] = cursor;
}

}  // namespace

int main() {
    // the game as it should be: a pad cursor - its own answer
    World(kUi, kRoot, kCursor);
    EXPECT(Judge(true, kGlobal, Read) == Verdict::Ask);
    // the crash: the root panel there, its pad cursor null - "no snap"
    World(kUi, kRoot, 0);
    EXPECT(Judge(true, kGlobal, Read) == Verdict::NoCursor);
    // ... but only at the focus code's call: any other caller gets the game's answer
    EXPECT(Judge(false, kGlobal, Read) == Verdict::Ask);
    // UiSystem not found in this build: the game's answer, as before the guard
    EXPECT(Judge(true, 0, Read) == Verdict::Ask);
    // no UI system yet, or no root panel: nothing to snap either (the game's getter would stop on its assert)
    World(0, 0, 0);
    EXPECT(Judge(true, kGlobal, Read) == Verdict::NoCursor);
    World(kUi, 0, 0);
    EXPECT(Judge(true, kGlobal, Read) == Verdict::NoCursor);
    // memory that does not read: no snap (the game would fault on it)
    g_mem.clear();
    EXPECT(Judge(true, kGlobal, Read) == Verdict::NoCursor);
    World(kUi, kRoot, kCursor);
    g_mem.erase(kRoot + focussnap::kCursorAt);
    EXPECT(Judge(true, kGlobal, Read) == Verdict::NoCursor);
    // the offsets the game reads (0x846070: [UiSystem]+0xC8; 0x867C8B: +0x178)
    EXPECT(focussnap::kRootAt == 0xC8 && focussnap::kCursorAt == 0x178);
    std::printf(g_fails ? "focus_snap_guard_test: %d of %d FAILED\n" : "focus_snap_guard_test: all %d checks passed\n", g_fails ? g_fails : g_checks,
                g_checks);
    return g_fails ? 1 : 0;
}
