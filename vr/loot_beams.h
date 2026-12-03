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
    uint32_t kinds = 0;  // Kind bits of the class (with kKindRead when read from the game's tables); 0 = not read, by the code alone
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

// ---- by item type ([hud] loot_beams_by_type) --------------------------------------------------------------------------------------------
// A player (urzhya, Discord 2026-12-03): "more options to filter the loot - a checkbox for every item type". With loot_beams_by_type 1 the
// choice above (loot_beams_which) gives way to one tick box per group: an item gets a beam when ANY of its groups is ticked - its quality's
// (a unique charm by Unique or by Charms), its type's, its sockets', its being ethereal. 0 keeps loot_beams_which as it was.
//
// The type groups come from the game's own ItemTypes table: an item class's type (its Items row) and that type's parents (ItemTypes Equiv1 /
// Equiv2, all the way up) - a perfect ruby is gem4 / gemr under "gem", a grand charm lcha under "char", a data mod's new rune under "rune".
// Which of the game's type codes stands for which group is the table below; the items in a group are the game's.
enum Kind : uint32_t {   // what an item class is, from its type and its parents (gamestate.cpp: per class, once)
    kKindRune = 1u << 0, kKindGem = 1u << 1, kKindCharm = 1u << 2, kKindJewel = 1u << 3, kKindQuest = 1u << 4, kKindGold = 1u << 5,
    kKindPotion = 1u << 6, kKindScroll = 1u << 7, kKindWeapon = 1u << 8, kKindArmour = 1u << 9,
    kKindRead = 1u << 15,   // the class's type was read from the game (else Kinds() goes by the code alone)
};
constexpr uint32_t kKindTypeGroups = kKindRune | kKindGem | kKindCharm | kKindJewel | kKindQuest | kKindGold | kKindPotion | kKindScroll;
struct TypeKind { const char* code; uint32_t kind; };
// The game's ItemTypes codes (and every type under them) and the group each is.
constexpr TypeKind kTypeKinds[] = {
    {"rune", kKindRune}, {"gem", kKindGem}, {"char", kKindCharm}, {"jewl", kKindJewel}, {"ques", kKindQuest}, {"gold", kKindGold},
    {"poti", kKindPotion}, {"tpot", kKindPotion}, {"elix", kKindPotion},                                            // drunk or thrown potions
    {"scro", kKindScroll}, {"book", kKindScroll}, {"key", kKindScroll}, {"bowq", kKindScroll}, {"xboq", kKindScroll},   // scrolls, tomes, keys, arrows, bolts
    {"weap", kKindWeapon}, {"armo", kKindArmour},
};
inline uint32_t KindOfTypeCode(uint32_t typeCode) {
    uint32_t k = 0;
    for (const TypeKind& t : kTypeKinds) if (typeCode == Four(t.code)) k |= t.kind;
    return k;
}
// The kinds of ItemTypes row `type`: its own code's and every parent's. codeOf(i) is row i's code, parentsOf(i, out) writes up to two parent
// rows (Equiv1, Equiv2) and returns how many; rows >= count are no row. A loop in the table (a data mod's mistake) ends at kTypeDepth steps.
constexpr int kTypeDepth = 12;
template <class CodeOf, class ParentsOf>
uint32_t KindsOfType(uint32_t type, uint32_t count, CodeOf codeOf, ParentsOf parentsOf) {
    uint32_t todo[2 * kTypeDepth + 2], seen[2 * kTypeDepth + 2];
    int nTodo = 0, nSeen = 0;
    uint32_t k = 0;
    if (type < count) todo[nTodo++] = type;
    while (nTodo > 0 && nSeen < 2 * kTypeDepth) {
        const uint32_t t = todo[--nTodo];
        bool again = false;
        for (int i = 0; i < nSeen && !again; ++i) again = seen[i] == t;
        if (again) continue;
        seen[nSeen++] = t;
        k |= KindOfTypeCode(codeOf(t));
        uint32_t p[2] = {};
        const int np = parentsOf(t, p);
        for (int i = 0; i < np && i < 2; ++i)
            if (p[i] < count && p[i] != t && nTodo < (int)(sizeof todo / sizeof todo[0])) todo[nTodo++] = p[i];
    }
    return k;
}
// A class's kinds: its type's, plus kKindQuest when the Items row's quest field is set. questKnown false (that field's place was not found):
// the quest's items by their codes (QuestItem) instead.
inline uint32_t ClassKinds(uint32_t typeKinds, bool questKnown, uint8_t quest, uint32_t code) {
    uint32_t k = typeKinds | kKindRead;
    if (questKnown ? quest != 0 : (code && QuestItem(code))) k |= kKindQuest;
    return k;
}
// The kinds of an item whose class's type was not read: by its code alone (runes, the consumables, quest items, charms, jewels, perfect
// gems); a tier means a weapon or armour.
inline uint32_t KindsFromCode(uint32_t code, int tier) {
    uint32_t k = tier > kTierNone ? kKindWeapon : 0;
    if (!code) return k;
    if (RuneNumber(code)) return kKindRune;
    if (QuestItem(code)) k |= kKindQuest;
    if (code == Four("gld")) return kKindGold;
    static const char* const potions[] = {"hp1", "hp2", "hp3", "hp4", "hp5", "mp1", "mp2", "mp3", "mp4", "mp5", "rvs", "rvl", "vps", "yps", "wms",
                                          "gps", "ops", "gpm", "opm", "gpl", "opl"};
    if (CodeIn(code, potions, sizeof potions / sizeof potions[0])) return kKindPotion;
    if (Consumable(code)) return kKindScroll;   // the rest of the consumables: scrolls, tomes, arrows, bolts, the key
    static const char* const charms[] = {"cm1", "cm2", "cm3"};
    if (CodeIn(code, charms, 3)) k |= kKindCharm;
    if (code == Four("jew")) k |= kKindJewel;
    static const char* const gems[] = {"gpv", "gpw", "gpg", "gpr", "gpb", "gpy", "skz"};
    if (CodeIn(code, gems, sizeof gems / sizeof gems[0])) k |= kKindGem;
    return k;
}

// The tick boxes, one ini key each under [hud] (load_settings.cpp), as bits.
enum Group : uint32_t {
    kGroupUnique = 1u << 0, kGroupSet = 1u << 1, kGroupRare = 1u << 2, kGroupCrafted = 1u << 3, kGroupMagic = 1u << 4,
    kGroupRunes = 1u << 5, kGroupGems = 1u << 6, kGroupCharms = 1u << 7, kGroupJewels = 1u << 8, kGroupQuest = 1u << 9,
    kGroupGold = 1u << 10, kGroupPotions = 1u << 11, kGroupScrolls = 1u << 12, kGroupSocketed = 1u << 13, kGroupEthereal = 1u << 14,
    kGroupBasesElite = 1u << 15, kGroupBasesNormal = 1u << 16, kGroupLow = 1u << 17, kGroupOther = 1u << 18,
};
struct GroupKey { const char* key; uint32_t group; bool on; };   // the ini key (loot_beams_<key>) and its default
constexpr GroupKey kGroupKeys[] = {
    {"unique", kGroupUnique, true},       {"set", kGroupSet, true},         {"rare", kGroupRare, true},        {"crafted", kGroupCrafted, true},
    {"magic", kGroupMagic, false},        {"runes", kGroupRunes, true},     {"gems", kGroupGems, true},        {"charms", kGroupCharms, true},
    {"jewels", kGroupJewels, true},       {"quest", kGroupQuest, true},     {"gold", kGroupGold, false},       {"potions", kGroupPotions, false},
    {"scrolls", kGroupScrolls, false},    {"socketed", kGroupSocketed, true}, {"ethereal", kGroupEthereal, true},
    {"bases_elite", kGroupBasesElite, true}, {"bases_normal", kGroupBasesNormal, false}, {"low", kGroupLow, false}, {"other", kGroupOther, true},
};
constexpr int kGroupCount = int(sizeof kGroupKeys / sizeof kGroupKeys[0]);
constexpr uint32_t DefaultGroups() {
    uint32_t g = 0;
    for (const GroupKey& k : kGroupKeys) if (k.on) g |= k.group;
    return g;
}
inline uint32_t Kinds(const Facts& f) { return (f.kinds & kKindRead) ? f.kinds : KindsFromCode(f.code, f.tier); }

// The groups an item is in. A rune below runeMin is in none (the least rune counts here too). Quality groups: unique, set, rare, crafted
// (and tempered), magic, low quality; a white (normal or superior) one only as a weapon or armour - elite and exceptional bases, or normal
// ones - so a potion or a gem is not a "white base". Other: what is in no type group, not a weapon or armour, and not coloured (an ear, an
// essence a data mod types as nothing we know).
inline uint32_t Groups(const Facts& f, int runeMin = 1) {
    const uint32_t k = Kinds(f);
    uint32_t g = 0;
    switch (f.quality) {
        case kUnique: g |= kGroupUnique; break;
        case kSet: g |= kGroupSet; break;
        case kRare: g |= kGroupRare; break;
        case kCrafted: case kTempered: g |= kGroupCrafted; break;
        case kMagic: g |= kGroupMagic; break;
        case kLow: g |= kGroupLow; break;
        case kNormal: case kSuperior:
            if (k & (kKindWeapon | kKindArmour)) g |= f.tier >= kTierExceptional ? kGroupBasesElite : kGroupBasesNormal;
            break;
        default: break;
    }
    if (k & kKindRune) {
        const int rune = RuneNumber(f.code);
        if (!rune || rune >= runeMin) g |= kGroupRunes;   // a rune the code does not number (a data mod's): always
    }
    if (k & kKindGem) g |= kGroupGems;
    if (k & kKindCharm) g |= kGroupCharms;
    if (k & kKindJewel) g |= kGroupJewels;
    if (k & kKindQuest) g |= kGroupQuest;
    if (k & kKindGold) g |= kGroupGold;
    if (k & kKindPotion) g |= kGroupPotions;
    if (k & kKindScroll) g |= kGroupScrolls;
    if (f.flags & kFlagSocketed) g |= kGroupSocketed;
    if (f.flags & kFlagEthereal) g |= kGroupEthereal;
    const bool coloured = f.quality >= kMagic && f.quality <= kTempered;
    if (!(k & (kKindTypeGroups | kKindWeapon | kKindArmour)) && !coloured && f.quality != kLow) g |= kGroupOther;
    return g;
}
// The beam's priority with the tick boxes: 0 when none of the item's groups is ticked; else the priority Priority gives it (with All), at
// least 1 - gold or a potion ticked gets the lowest - and a quest item 4, a charm or jewel 3 by their game types too.
inline int PriorityByType(const Facts& f, uint32_t ticked, int runeMin = 1) {
    if (!(Groups(f, runeMin) & ticked)) return 0;
    const uint32_t k = Kinds(f);
    int p = Priority(f, kAll, 1);
    if (k & kKindQuest) p = std::max(p, 4);
    if (k & kKindRune) p = std::max(p, 4);
    if (k & (kKindCharm | kKindJewel)) p = std::max(p, 3);
    return std::max(p, 1);
}

// ---- reading the game's tables (gamestate.cpp, the UI thread) ----------------------------------------------------------------------------
// The SDK does not name the fields, so their places are found from rows whose values are known, as the item type's own (CalibrateTypes).
// The u16 field at the same offset in every probe row equal to its want; skip = an offset not to take (one found already). -1 none.
inline int FindU16(const uint8_t* const* rows, const uint32_t* sizes, const uint16_t* want, int n, int skip = -1) {
    if (n <= 0) return -1;
    uint32_t size = sizes[0];
    for (int i = 1; i < n; ++i) size = std::min(size, sizes[i]);
    for (uint32_t o = 0; o + 2 <= size; o += 2) {
        if ((int)o == skip) continue;
        bool all = true;
        for (int i = 0; i < n && all; ++i) all = uint16_t(rows[i][o] | rows[i][o + 1] << 8) == want[i];
        if (all) return (int)o;
    }
    return -1;
}
// The Items row's quest byte: the one byte not 0 in every quest item's row and 0 in every other's. -1 unless exactly one byte does it
// (more than one: which is the quest's is not known, and the quest items go by their codes).
inline int FindQuestByte(const uint8_t* const* quest, const uint32_t* questSizes, int nQuest, const uint8_t* const* other,
                         const uint32_t* otherSizes, int nOther) {
    if (nQuest < 3 || nOther < 3) return -1;
    uint32_t size = UINT32_MAX;
    for (int i = 0; i < nQuest; ++i) size = std::min(size, questSizes[i]);
    for (int i = 0; i < nOther; ++i) size = std::min(size, otherSizes[i]);
    int found = -1, count = 0;
    for (uint32_t o = 0; o < size; ++o) {
        bool all = true;
        for (int i = 0; i < nQuest && all; ++i) all = quest[i][o] != 0;
        for (int i = 0; i < nOther && all; ++i) all = other[i][o] == 0;
        if (all) { found = (int)o; ++count; }
    }
    return count == 1 ? found : -1;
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
