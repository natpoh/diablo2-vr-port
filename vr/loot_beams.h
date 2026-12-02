#pragma once
// loot_beams.h - [hud] loot_beams: a pillar of light over the items lying on the floor, in the colour the game writes the item's name in, so
// loot dropped in a fight is found again from inside (F4) - the idea is The Division's, and bearstonem/d2r-pcvr (D2R VR Unleashed) has loot beams
// too (its steamvr/loot_beams.h, reshade/D2R_Targeting.fxh); this is our own code. Ours comes from the CLIENT's units (each player sees the beams
// of the game he is in, joined or hosted - Serg 2026-12-02: "лучше делать от клиента, чтобы каждый видел в сетевой игре"), and "valuable" is not
// "coloured": Serg - "не всё цветное ценное, не всё ценное цветное" - an item with sockets, or a white elite armour Larzuk can socket, gets one;
// a blue sword does not.
//
// This header is the pure part a test holds (cleanroom/tests/loot_beams_test.cpp): which item gets a beam and at what priority, its colour,
// which beams are drawn when there are more than the effect has room for, their fade in and out, when "Show items" counts as held, and the
// box each beam can light (vr/phantom_rect.h). The scan is vr/loot_beams_wire.cpp, the drawing reshade/D2R_DepthFog.fx (Beams).

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace lootbeams {

// ---- settings ----------------------------------------------------------------------------------------------------------------------
enum Show : int { kShowAlways = 0, kShowAlt = 1 };          // [hud] loot_beams_show: always, or while the game shows the items' names (Alt)
enum Which : int { kValuable = 0, kAll = 1 };                // [hud] loot_beams_which: the valuable ones, or every item but the consumables

constexpr int kMaxBeams = 16;          // D2R_DepthFog.fx BeamPos[16] / BeamCol[16]
constexpr float kRangeCells = 40.0f;   // no beam farther than this from the hero (the client knows its units round the hero; 40 as the loot pick)
constexpr int kScanMs = 150;           // the floor read at most this often (it rides gamestate's 200 ms read of the hands: five times a second)

// The look, in metres (times the world's units a metre when sent): the core's radius at the foot (it narrows to 30 % at the top), the height, the
// glow on the floor round the foot. The beam lights nothing past kCoreCut radii of the core and the floor glow nothing past kGlowCut of its radius
// (the shader's hard edges - vr/phantom_rect.h draws the pass only in the boxes they make).
constexpr float kCoreM = 0.22f, kHeightM = 14.0f, kGlowM = 1.0f;
constexpr float kCoreCut = 6.0f, kGlowCut = 2.0f;
constexpr float kFloorTolM = 0.35f;    // the floor glow only on ground this close to the item's height
constexpr int kFadeInMs = 300, kFadeOutMs = 250;

// ---- the item ----------------------------------------------------------------------------------------------------------------------
// An item code as the game keeps it: four characters, space padded, the first in the low byte.
constexpr uint32_t Four(const char* s) {
    uint32_t c = 0;
    for (int i = 0; i < 4; ++i) {
        const char ch = s[i] ? s[i] : ' ';
        c |= uint32_t(uint8_t(ch)) << (8 * i);
        if (!s[i]) { for (int k = i + 1; k < 4; ++k) c |= uint32_t(uint8_t(' ')) << (8 * k); break; }
    }
    return c;
}

// The game's item quality (item data +0x00) and the flags we read (item data +0x18).
constexpr uint32_t kLow = 1, kNormal = 2, kSuperior = 3, kMagic = 4, kSet = 5, kRare = 6, kUnique = 7, kCrafted = 8, kTempered = 9;
constexpr uint32_t kFlagSocketed = 0x800, kFlagEthereal = 0x400000;
// The base's tier (the Items table: the code is its row's normcode, ubercode or ultracode); 0 = not a weapon or armour, or not known.
enum Tier : int { kTierNone = 0, kTierNormal = 1, kTierExceptional = 2, kTierElite = 3 };

struct Facts {
    uint32_t quality = 0, flags = 0;
    uint32_t code = 0;   // 0 = not known (the class's code not read yet)
    int tier = kTierNone;
};

// Runes r01 (El) .. r33 (Zod): the rune's number, 0 for any other code.
constexpr int RuneNumber(uint32_t code) {
    const char c0 = char(code & 0xFF), c1 = char((code >> 8) & 0xFF), c2 = char((code >> 16) & 0xFF), c3 = char((code >> 24) & 0xFF);
    if (c0 != 'r' || c1 < '0' || c1 > '9' || c2 < '0' || c2 > '9' || (c3 != ' ' && c3 != 0)) return 0;
    const int n = (c1 - '0') * 10 + (c2 - '0');
    return n >= 1 && n <= 33 ? n : 0;
}

inline bool CodeIn(uint32_t code, const char* const* list, size_t n) {
    for (size_t i = 0; i < n; ++i) if (code == Four(list[i])) return true;
    return false;
}
// Never a beam, whatever the choice: gold, potions, scrolls and tomes, arrows and bolts, the plain key, the throwing potions.
inline bool Consumable(uint32_t code) {
    static const char* const k[] = {"gld", "hp1", "hp2", "hp3", "hp4", "hp5", "mp1", "mp2", "mp3", "mp4", "mp5", "rvs", "rvl", "vps", "yps", "wms",
                                    "tsc", "isc", "tbk", "ibk", "aqv", "cqv", "key", "gps", "ops", "gpm", "opm", "gpl", "opl"};
    return CodeIn(code, k, sizeof k / sizeof k[0]);
}
// The quest's items: every one matters, and losing one in a fight costs a walk back.
inline bool QuestItem(uint32_t code) {
    static const char* const k[] = {"leg", "bks", "bkd", "hdm", "bbb", "box", "tr1", "msf", "vip", "hst", "ass", "xyz", "j34", "g34", "g33",
                                    "qf1", "qf2", "qey", "qhr", "qbr", "mss", "hfh", "ice", "tr2"};
    return CodeIn(code, k, sizeof k / sizeof k[0]);
}
// Small things worth a lot whatever their colour: charms, jewels, the perfect gems and skull, the Pandemonium keys, essences, the token, the
// Uber organs, the Standard of Heroes.
inline bool SmallValuable(uint32_t code) {
    static const char* const k[] = {"cm1", "cm2", "cm3", "jew", "gpv", "gpw", "gpg", "gpr", "gpb", "gpy", "skz", "pk1", "pk2", "pk3",
                                    "tes", "ceh", "bet", "fed", "toa", "dhn", "bey", "mbr", "std"};
    return CodeIn(code, k, sizeof k / sizeof k[0]);
}

// The item's beam priority: 0 no beam; higher ones are kept first when there are more than kMaxBeams.
//   4  unique, set, a rune at or above runeMin, a quest item
//   3  rare, crafted, tempered, anything with sockets, the small valuables (charms, jewels, keys, essences...)
//   2  ethereal; a white (normal or superior) exceptional or elite weapon or armour - a runeword's base, or Larzuk's sockets
//   1  only with kAll: everything else that is not a consumable (magic, white normal-tier, low quality, lesser gems and runes)
// With the code not known (0): judged by the quality and flags alone.
inline int Priority(const Facts& f, Which which, int runeMin = 1) {
    if (f.code && Consumable(f.code)) return 0;
    const int rune = RuneNumber(f.code);
    if (rune) return rune >= runeMin ? 4 : which == kAll ? 1 : 0;
    if (f.code && QuestItem(f.code)) return 4;
    if (f.quality == kUnique || f.quality == kSet) return 4;
    if (f.quality == kRare || f.quality == kCrafted || f.quality == kTempered) return 3;
    if (f.flags & kFlagSocketed) return 3;
    if (f.code && SmallValuable(f.code)) return 3;
    if (f.flags & kFlagEthereal) return 2;
    if ((f.quality == kNormal || f.quality == kSuperior) && f.tier >= kTierExceptional) return 2;
    return which == kAll ? 1 : 0;
}

// The colour the game writes the name in: unique gold, set green, rare yellow, magic blue, crafted and tempered orange, runes orange, a white
// item with sockets or ethereal grey, quest items gold, anything else white.
struct Rgb { float r = 1, g = 1, b = 1; };
inline Rgb Colour(const Facts& f) {
    if (RuneNumber(f.code)) return {1.0f, 0.66f, 0.0f};
    if (f.code && QuestItem(f.code)) return {0.9f, 0.75f, 0.45f};
    switch (f.quality) {
        case kMagic: return {0.41f, 0.41f, 1.0f};
        case kSet: return {0.1f, 1.0f, 0.1f};
        case kRare: return {1.0f, 1.0f, 0.39f};
        case kUnique: return {0.9f, 0.75f, 0.45f};
        case kCrafted: case kTempered: return {1.0f, 0.6f, 0.1f};
        default: break;
    }
    if (f.flags & (kFlagSocketed | kFlagEthereal)) return {0.6f, 0.6f, 0.6f};
    return {1.0f, 1.0f, 1.0f};
}

// ---- which beams ---------------------------------------------------------------------------------------------------------------------
struct Lying {
    uint32_t id = 0;
    float at[3] = {};      // the item's spot on the floor, world units
    float cells = 0.0f;    // its distance from the hero across the ground, cells
    int priority = 0;
    Rgb rgb;
};
// The beams to draw: priority > 0 and within kRangeCells, the highest priority first, then the nearest; at most `most` (<= kMaxBeams).
// Returns how many went into out[].
inline int Select(const Lying* items, int n, int most, Lying* out) {
    most = std::clamp(most, 0, kMaxBeams);
    int k = 0;
    for (int i = 0; i < n; ++i) {
        const Lying& it = items[i];
        if (it.priority <= 0 || !(it.cells <= kRangeCells)) continue;
        int at = k;
        while (at > 0 && (out[at - 1].priority < it.priority || (out[at - 1].priority == it.priority && out[at - 1].cells > it.cells))) --at;
        if (at >= most) continue;
        for (int j = std::min(k, most - 1); j > at; --j) out[j] = out[j - 1];
        out[at] = it;
        if (k < most) ++k;
    }
    return k;
}

// ---- fade in and out -------------------------------------------------------------------------------------------------------------------
// Each beam fades in over kFadeInMs when its item first shows and out over kFadeOutMs where it was when it is gone (picked up, out of range,
// pushed out by better ones, Alt let go). A beam on its way out stays where it was. At most kMaxBeams drawn: those fading out go last.
struct Drawn { uint32_t id = 0; float at[3] = {}; Rgb rgb; float strength = 0.0f; };
class Fader {
public:
    // `shown`: this read's beams (Select's out). Returns how many went into out[] (<= kMaxBeams).
    int Step(uint64_t now, const Lying* shown, int n, Drawn* out) {
        // the slots of beams no longer shown start their way out
        for (Slot& s : slots_)
            if (s.id && s.goneAt == 0) {
                bool still = false;
                for (int i = 0; i < n && !still; ++i) still = shown[i].id == s.id;
                if (!still) s.goneAt = now;
            }
        for (int i = 0; i < n; ++i) {
            Slot* s = Find(shown[i].id);
            if (!s) s = Free(now);
            if (!s) continue;
            if (s->id != shown[i].id) { *s = Slot{}; s->id = shown[i].id; s->bornAt = now; }
            if (s->goneAt) {   // back again while fading out: on from where it was, no new fade in from nothing
                const float left = Strength(*s, now);
                s->goneAt = 0;
                s->bornAt = now - (uint64_t)(left * kFadeInMs);
            }
            std::copy(shown[i].at, shown[i].at + 3, s->at);
            s->rgb = shown[i].rgb;
        }
        int k = 0;
        for (int pass = 0; pass < 2; ++pass)   // those staying first, then those on their way out
            for (Slot& s : slots_) {
                if (!s.id || (pass == 0) != (s.goneAt == 0)) continue;
                const float st = Strength(s, now);
                if (s.goneAt && st <= 0.0f) { s = Slot{}; continue; }
                if (k < kMaxBeams) { Drawn& d = out[k++]; d.id = s.id; std::copy(s.at, s.at + 3, d.at); d.rgb = s.rgb; d.strength = st; }
            }
        return k;
    }
    void Clear() { for (Slot& s : slots_) s = Slot{}; }

private:
    struct Slot { uint32_t id = 0; float at[3] = {}; Rgb rgb; uint64_t bornAt = 0, goneAt = 0; };
    static float Strength(const Slot& s, uint64_t now) {
        const float in = std::clamp(float(now - s.bornAt) / float(kFadeInMs), 0.0f, 1.0f);
        if (!s.goneAt) return in;
        const float out = 1.0f - std::clamp(float(now - s.goneAt) / float(kFadeOutMs), 0.0f, 1.0f);
        return std::min(in, out);
    }
    Slot* Find(uint32_t id) { for (Slot& s : slots_) if (s.id == id) return &s; return nullptr; }
    // an empty slot, else the one fading out that is dimmest
    Slot* Free(uint64_t now) {
        Slot* best = nullptr;
        for (Slot& s : slots_) if (!s.id) return &s;
        for (Slot& s : slots_)
            if (s.goneAt && (!best || Strength(s, now) < Strength(*best, now))) best = &s;
        return best;
    }
    Slot slots_[kMaxBeams * 2];
};

// ---- "Show items" held -----------------------------------------------------------------------------------------------------------------
// The game shows the items' names while its Show items command is held (Alt, or a controller button bound to it) - or, with its own option
// set to toggle, until it is pressed again. Counted as held: the Alt key down, the command down in the game (gamecmd::Pressed), or the game
// laying out the names of at least two items within the last kNamesMs (one name alone is an item under the pointer, not Show items).
constexpr int kNamesMs = 250;
struct NamesSeen {
    uint64_t at[2] = {};   // when the last two different items' names were laid out
    uint32_t id[2] = {};
    void Note(uint32_t unit, uint64_t now) {
        if (id[0] == unit) { at[0] = now; return; }
        id[1] = id[0]; at[1] = at[0];
        id[0] = unit; at[0] = now;
    }
    bool Many(uint64_t now) const { return id[1] && id[1] != id[0] && now - at[1] <= (uint64_t)kNamesMs && now - at[0] <= (uint64_t)kNamesMs; }
};
inline bool ShowItemsHeld(bool altKey, bool commandDown, bool manyNames) { return altKey || commandDown || manyNames; }
// Whether beams show now, by [hud] loot_beams_show.
inline bool Visible(Show show, bool held) { return show == kShowAlways || held; }

// ---- the box a beam can light (vr/phantom_rect.h) ---------------------------------------------------------------------------------------
// BeamPos's xyz is the foot (world units, relative to where the hands hang), BeamShape x the core's radius, y the height, z the floor glow's
// radius, BeamMore z the floor tolerance (world units). Nothing is lit outside this box.
inline void Box(const float pos[3], const float shape[4], float floorTol, float lo[3], float hi[3]) {
    const float r = std::max(kCoreCut * shape[0], kGlowCut * shape[2]);
    lo[0] = pos[0] - r; lo[1] = pos[1] - floorTol; lo[2] = pos[2] - r;
    hi[0] = pos[0] + r; hi[1] = pos[1] + std::max(shape[1], floorTol); hi[2] = pos[2] + r;
}

}  // namespace lootbeams
