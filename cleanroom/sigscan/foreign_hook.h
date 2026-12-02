#pragma once
// A function's entry that someone else hooked before us, and how often a hook of ours may be
// asked for before it is given up. Pure: tested by cleanroom/tests/foreign_hook_test.cpp.
//
// D2RLoader 1.4.0-beta (2026-12-02) hooks the game's UI message dispatch (RVA 0x843D90) itself
// after the plugins are loaded: its entry became a jump out of the image (E9 to a relay below
// the image, FF 25 on into D2RCore.dll), the bytes after the jump are the function's own. Our
// check of the 16 entry bytes failed, the laser's hooks never went in, the game took its mouse
// layout in every menu - and the loader's check logged an error twice a second (urzhya,
// 2026-12-02: 249 lines). Such an entry is the function we expect, behind another's hook: ours
// is asked for on top of it, with the bytes that are there (the jump goes into our trampoline).
// Where the loader refuses that, the caller is told the hook was given up and goes on without it.

#include <cstdint>
#include <cstring>

namespace d2rsig {
namespace foreign {

enum class Entry : uint8_t {
	Expected,   // the expected bytes (the masked ones not compared)
	JumpsOut,   // a jump out of the image where the entry was, the expected bytes after it
	Other,      // other code: not the function we were written for
};

// The bytes after a jump at the entry must be at least this many, so a jump alone (a 5-byte
// expectation) is never taken for the function.
constexpr uint32_t kMinAfterJump = 5;

// live / expected: `size` bytes at the entry `at`; mask: nullptr or `size` bytes, nonzero = that byte
// is not compared (it moves with the code). [imageLo, imageHi): the game's image.
// absTarget: for an FF 25 00 00 00 00 jump, the 8 bytes after it are its target - read from `live`.
inline Entry Classify(const uint8_t* live, const uint8_t* expected, const uint8_t* mask, uint32_t size, uint64_t at, uint64_t imageLo,
                      uint64_t imageHi) {
	auto sameFrom = [&](uint32_t from) {
		for (uint32_t k = from; k < size; ++k) {
			if (mask != nullptr && mask[k]) continue;
			if (live[k] != expected[k]) return false;
		}
		return true;
	};
	if (sameFrom(0)) return Entry::Expected;
	auto outside = [&](uint64_t t) { return t < imageLo || t >= imageHi; };
	// jmp rel32: 5 bytes
	if (live[0] == 0xE9 && size >= 5 + kMinAfterJump) {
		int32_t rel = 0;
		std::memcpy(&rel, live + 1, 4);
		const uint64_t target = at + 5 + static_cast<int64_t>(rel);
		if (outside(target) && sameFrom(5)) return Entry::JumpsOut;
	}
	// jmp [rip+0] with the target after it: 14 bytes
	if (live[0] == 0xFF && live[1] == 0x25 && live[2] == 0 && live[3] == 0 && live[4] == 0 && live[5] == 0 && size >= 14 + kMinAfterJump) {
		uint64_t target = 0;
		std::memcpy(&target, live + 6, 8);
		if (outside(target) && sameFrom(14)) return Entry::JumpsOut;
	}
	return Entry::Other;
}

// A hook the loader refused: asked for again a few times (the bytes may still settle), then given
// up - one line in the log, never one per tick.
constexpr int kHookTries = 3;
// On top of another's hook: D2RLoader 1.4's own (on the UI dispatch) comes from the hook engine the plugins share, which refuses a
// second hook there every time (MH_ERROR_ALREADY_CREATED, 2026-12-02) - asked once, one error line in the loader's log.
constexpr int kHookTriesOverForeign = 1;

struct Tries {
	int  failed = 0;
	bool givenUp = false;
};

inline bool MayTry(const Tries& t) { return !t.givenUp; }

// One more refusal. True when it is the one that gives the hook up (the caller logs it, once).
inline bool Failed(Tries& t, int max = kHookTries) {
	if (t.givenUp) return false;
	if (++t.failed < max) return false;
	t.givenUp = true;
	return true;
}

}   // namespace foreign
}   // namespace d2rsig
