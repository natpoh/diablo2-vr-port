// replay_pause.h - when the replay (the right eye drawn again from the left pass's lists) may run: only in a loaded area that
// has settled for 240 pairs. The game frees and makes resources while an area loads and for a while after, and its frame
// fences pass before our replay on the queue - a replay then reads what was freed and the GPU hangs (2026-10-09, an area
// change; 2026-10-18, a portal into act2_palace_cells that loaded inside one 421 ms frame with the world flags never off).
//
// The settle starts again at: no world (a menu, a loading screen), the game setting another biome (an area loads), or a game
// frame of over 150 ms between two pairs (a load the other two did not show). The same biome set again is not one (BiomeIsNew):
// the game does that every few seconds in one area (act2_town, act2_sewer: a Quest 2 player, 2026-10-26), and the settle never
// held - the right eye was a pass of the game's own 915 s of a 1514 s session, and under heavy action its particles and spells,
// drawn again, were not the left eye's ("two different views ... like the frames were from different points in time"). A load
// in the same biome (the sewer's next level) still has its loading screen or its long frame. Pure: vrcam's replay::Wanted
// drives it once a pair, cleanroom/tests/replay_pause_test.cpp proves it.
//
// [stereo] replay_menu_hitch (default 0 = as before): a long frame while a menu of the game's is open (the first
// inventory of a session took 197 ms, 2026-12-12) is the panel being made, not a load - in the world, no other biome, no resize: the
// settle goes on and the replay stays on (before: two passes for 240 pairs, ~4 s at half the eyes' rate, the headset juddering under
// the BodyWalk Bridge). Such frames counted in menuHitches for the log.
#pragma once

#include <cstdint>
#include <cstring>

namespace replaypause {

// kResize: [render] resize_drain - the game resized its swap chain, released a DLSS feature or applied its video options
// (vr/resize_drain.h): it makes its targets anew over the next frames, as at an area change.
enum class Why { kNone, kNoWorld, kArea, kLongFrame, kResize };

// The game's biome set: a new area only when the name is another than the one before (bare names, as vrcam keeps them)
inline bool BiomeIsNew(const char* before, const char* now) { return !before || !now || strcmp(before, now) != 0; }

struct Settle {
    static constexpr int kPairs = 240;           // pairs in a settled area before the replay runs
    static constexpr double kLongFrameMs = 150;  // a gap between two pairs longer than this is a load

    uint32_t seenArea = 0;
    uint32_t seenResize = 0;
    double lastUs = 0.0;
    int pairs = 0;
    uint32_t menuHitches = 0;    // long frames let through by [stereo] replay_menu_hitch (for the log), till TakeMenuHitches
    uint32_t restarts[5] = {};   // the settle started again, by Why (for the log: what kept the replay off), till TakeRestarts

    // Once a pair, at its start. areaChanges: the game's biome sets so far; nowUs: a steady clock; inWorld: the world flags;
    // resizes: [render] resize_drain's count of resizes / DLSS releases / Applies so far (0 always with the tick off: as before).
    // menuHitchOk: [stereo] replay_menu_hitch on and a menu of the game's open - a long frame is then no load.
    // True: the replay may run this pair. *stopped: why a running (settled) replay stops now, else kNone.
    bool Step(uint32_t areaChanges, double nowUs, bool inWorld, Why* stopped, uint32_t resizes = 0, bool menuHitchOk = false) {
        *stopped = Why::kNone;
        const double gapMs = lastUs > 0.0 ? (nowUs - lastUs) / 1000.0 : 0.0;
        lastUs = nowUs;
        const bool newArea = areaChanges != seenArea;
        seenArea = areaChanges;
        const bool resized = resizes != seenResize;
        seenResize = resizes;
        Why why = Why::kNone;
        if (!inWorld) why = Why::kNoWorld;
        else if (resized) why = Why::kResize;
        else if (newArea) why = Why::kArea;
        else if (gapMs > kLongFrameMs) {
            if (menuHitchOk) ++menuHitches;
            else why = Why::kLongFrame;
        }
        if (why != Why::kNone) {
            if (pairs >= kPairs) *stopped = why;
            ++restarts[(int)why];
            pairs = 0;
            return false;
        }
        if (pairs < kPairs) ++pairs;
        return pairs >= kPairs;
    }
    bool Settled() const { return pairs >= kPairs; }
    uint32_t TakeMenuHitches() { const uint32_t n = menuHitches; menuHitches = 0; return n; }
    // the restarts since the last call (no world, another biome, a long frame), counted again from 0
    void TakeRestarts(uint32_t* noWorld, uint32_t* area, uint32_t* longFrame) {
        *noWorld = restarts[(int)Why::kNoWorld];
        *area = restarts[(int)Why::kArea];
        *longFrame = restarts[(int)Why::kLongFrame];
        for (uint32_t& r : restarts) r = 0;
    }
    void TakeRestarts(uint32_t* noWorld, uint32_t* area, uint32_t* longFrame, uint32_t* resize) {
        *resize = restarts[(int)Why::kResize];
        TakeRestarts(noWorld, area, longFrame);
    }
};

}  // namespace replaypause
