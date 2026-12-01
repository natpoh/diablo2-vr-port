// flat_lob_cells.h - [input] flat_potion_walls: the game's own collision cells under a thrown potion's arc (vr/flat_lob.h), so that a wall, a closed door
// or a solid object on the way stops it. Pure part: what a cell's bits mean, the cells kept, the cells to ask for; the game's side is vr/flat_lob_cells.cpp,
// the test cleanroom/tests/flat_lob_test.cpp.
//
// The cells: the server's collision mask of each cell (about 46 cm, 2 world units square), read with the game's own calls on its thread - the same three
// that vr/unleashed_wall_cells.cpp calls (the hero's server room, the room of a cell, the cell's mask). The bits a missile stops at are a wall (0x4) and a
// closed door (0x800); an object's footprint (0x400) with them is a solid object (a barrel, a chest, a statue): it stops only what passes low over it. A cell
// with no room loaded (or off the map) counts as a wall, as for arrows. Only where the game's server runs (single player, the host); a joined player has no
// cells and the arc passes walls (it still stops at monsters).
#pragma once

#include <algorithm>
#include <cstdint>

namespace lobcells {

constexpr uint16_t kBarrierBits = 0x804;   // a wall (0x4) or a closed door (0x800)
constexpr uint16_t kObjectBit = 0x400;     // ... an object's footprint
enum Kind : uint8_t { kUnknown = 0, kOpen = 1, kWall = 2, kLow = 3 };
inline const char* KindName(Kind k) { return k == kOpen ? "open" : k == kWall ? "a wall" : k == kLow ? "a solid object" : "not known"; }

inline Kind Classify(bool offMap, bool roomKnown, uint16_t bits) {
    if (offMap || !roomKnown) return kWall;
    if (!(bits & kBarrierBits)) return kOpen;
    return (bits & kObjectBit) ? kLow : kWall;
}

constexpr uint64_t kUseMs = 4000;     // an answer older than this is not used (an area left, a door opened)
constexpr uint64_t kAgainMs = 1500;   // ... older than this is asked for again
constexpr int kMaxAsk = 256;          // cells asked for at once (a 48-cell throw's path is ~100)

// The cells answered, by place: open addressing over kSlots, a few probes, the oldest of them replaced.
class Cache {
public:
    static constexpr int kSlots = 8192, kProbes = 8;
    void Clear() {
        for (Slot& s : slot_) s = Slot{};
    }
    void Put(int x, int z, Kind k, uint64_t now) {
        const uint32_t h = Hash(x, z);
        int oldest = -1;
        for (int i = 0; i < kProbes; ++i) {
            Slot& s = slot_[(h + (uint32_t)i) & (kSlots - 1)];
            if (s.at == 0 || (s.x == x && s.z == z)) { s = {x, z, k, now}; return; }
            if (oldest < 0 || s.at < slot_[(h + (uint32_t)oldest) & (kSlots - 1)].at) oldest = i;
        }
        slot_[(h + (uint32_t)oldest) & (kSlots - 1)] = {x, z, k, now};
    }
    // kUnknown when not answered or too old; *again: ask for it (again).
    Kind Get(int x, int z, uint64_t now, bool* again) const {
        const uint32_t h = Hash(x, z);
        for (int i = 0; i < kProbes; ++i) {
            const Slot& s = slot_[(h + (uint32_t)i) & (kSlots - 1)];
            if (s.at == 0) break;
            if (s.x != x || s.z != z) continue;
            const uint64_t age = now >= s.at ? now - s.at : 0;
            if (again) *again = age > kAgainMs;
            return age > kUseMs ? kUnknown : s.kind;
        }
        if (again) *again = true;
        return kUnknown;
    }

private:
    struct Slot {
        int32_t x = 0, z = 0;
        Kind kind = kUnknown;
        uint64_t at = 0;
    };
    static uint32_t Hash(int x, int z) { return ((uint32_t)x * 73856093u) ^ ((uint32_t)z * 19349663u); }
    Slot slot_[kSlots];
};

// The cells to ask for, each once.
struct Ask {
    int n = 0;
    int32_t x[kMaxAsk] = {}, z[kMaxAsk] = {};
    bool Add(int cx, int cz) {
        for (int i = n - 1; i >= 0 && i >= n - 8; --i)   // (a path's cells come in a row: its last few are where a repeat is)
            if (x[i] == cx && z[i] == cz) return true;
        if (n >= kMaxAsk) return false;
        x[n] = cx;
        z[n] = cz;
        ++n;
        return true;
    }
};

}  // namespace lobcells

// The game's side (vr/flat_lob_cells.cpp).
namespace D2RL {
struct PluginContext;
}
namespace lobcells {

void Init(const D2RL::PluginContext* ctx);
// [input] flat_potion_walls (live): off - nothing is asked, every cell is kUnknown (the arc passes walls).
void Configure(bool on);
bool On();
// The flat hero's client unit id (the server's game is learned by it, and his server unit found by it).
void SetHero(uint32_t id);
// Any thread: a cell as last answered.
Kind At(int x, int z, uint64_t now, bool* again);
// Any thread: these cells are wanted - sampled on the game's thread (one batch in flight at a time).
void Want(const Ask& a, uint64_t now);
// 0 not asked yet, 1 answering, 2 the game's functions not found, 3 no server here (a joined game), 4 a fault (off for the session).
int State();

}  // namespace lobcells
