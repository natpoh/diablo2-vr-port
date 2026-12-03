// loot_beams_test - [hud] loot_beams, the pure part (vr/loot_beams.h): which item on the floor gets a pillar of light and how urgent it is, its
// colour, which beams are kept when there are too many, the fade in and out, when Show items counts as held, the box a beam can light; and
// [hud] loot_beams_by_type: the tick boxes' groups, the game's item types walked up, the tables' fields found.
#include <cmath>
#include <cstdio>
#include <cstring>

#include "../../vr/loot_beams.h"

namespace {

int g_fails = 0, g_checks = 0;
#define EXPECT(c, ...)                                           \
    do {                                                         \
        ++g_checks;                                              \
        if (!(c)) {                                              \
            ++g_fails;                                           \
            std::printf("  FAIL line %d: %s - ", __LINE__, #c);  \
            std::printf(__VA_ARGS__);                            \
            std::printf("\n");                                   \
        }                                                        \
    } while (0)

using namespace lootbeams;

Facts F(uint32_t quality, const char* code = nullptr, uint32_t flags = 0, int tier = kTierNone) {
    Facts f;
    f.quality = quality;
    f.code = code ? Four(code) : 0;
    f.flags = flags;
    f.tier = tier;
    return f;
}

void Codes() {
    EXPECT(Four("cap") == (uint32_t('c') | uint32_t('a') << 8 | uint32_t('p') << 16 | uint32_t(' ') << 24), "three letters space padded");
    EXPECT(Four("r01 ") == Four("r01"), "a trailing space given or not");
    EXPECT(RuneNumber(Four("r01")) == 1 && RuneNumber(Four("r33")) == 33, "El and Zod");
    EXPECT(RuneNumber(Four("r34")) == 0 && RuneNumber(Four("r00")) == 0 && RuneNumber(Four("rin")) == 0, "not runes");
}

void Valuable() {
    // coloured and valuable
    EXPECT(Priority(F(kUnique, "uap"), kValuable) == 4, "unique");
    EXPECT(Priority(F(kSet, "amu"), kValuable) == 4, "set");
    EXPECT(Priority(F(kRare, "rin"), kValuable) == 3, "rare");
    EXPECT(Priority(F(kCrafted, "amu"), kValuable) == 3, "crafted");
    EXPECT(Priority(F(kTempered, "amu"), kValuable) == 3, "tempered");
    // coloured, not valuable: a plain magic item
    EXPECT(Priority(F(kMagic, "lsd", 0, kTierNormal), kValuable) == 0, "a blue long sword: none");
    EXPECT(Priority(F(kMagic, "lsd", 0, kTierNormal), kAll) == 1, "... but with All");
    // valuable, not coloured
    EXPECT(Priority(F(kNormal, "uap", 0, kTierElite), kValuable) == 2, "a white elite armour: Larzuk's sockets, a runeword's base");
    EXPECT(Priority(F(kSuperior, "xap", 0, kTierExceptional), kValuable) == 2, "a superior exceptional one");
    EXPECT(Priority(F(kNormal, "cap", 0, kTierNormal), kValuable) == 0, "a white normal-tier cap: none");
    EXPECT(Priority(F(kNormal, "cap", kFlagSocketed, kTierNormal), kValuable) == 3, "anything with sockets");
    EXPECT(Priority(F(kMagic, "lsd", kFlagSocketed, kTierNormal), kValuable) == 3, "a blue one with sockets too");
    EXPECT(Priority(F(kNormal, "lsd", kFlagEthereal, kTierNormal), kValuable) == 2, "ethereal (grey)");
    EXPECT(Priority(F(kMagic, "cm3"), kValuable) == 3, "a grand charm (blue)");
    EXPECT(Priority(F(kMagic, "jew"), kValuable) == 3, "a jewel");
    EXPECT(Priority(F(kNormal, "pk1"), kValuable) == 3, "a Pandemonium key");
    EXPECT(Priority(F(kNormal, "gpr"), kValuable) == 3, "a perfect ruby");
    EXPECT(Priority(F(kNormal, "gfr"), kValuable) == 0 && Priority(F(kNormal, "gfr"), kAll) == 1, "a flawless ruby: only with All");
    EXPECT(Priority(F(kNormal, "box"), kValuable) == 4, "the Horadric Cube (a quest item)");
    EXPECT(Priority(F(kNormal, "leg"), kValuable) == 4, "Wirt's leg");
    // runes
    EXPECT(Priority(F(kNormal, "r01"), kValuable) == 4, "El, every rune by default");
    EXPECT(Priority(F(kNormal, "r10", 0), kValuable, 20) == 0, "a rune below the least rune");
    EXPECT(Priority(F(kNormal, "r10", 0), kAll, 20) == 1, "... shown with All");
    EXPECT(Priority(F(kNormal, "r26", 0), kValuable, 20) == 4, "Vex over Lem");
    // never
    EXPECT(Priority(F(kNormal, "gld"), kAll) == 0, "gold");
    EXPECT(Priority(F(kNormal, "hp5"), kAll) == 0, "a potion");
    EXPECT(Priority(F(kNormal, "tsc"), kAll) == 0, "a scroll");
    EXPECT(Priority(F(kNormal, "aqv"), kAll) == 0, "arrows");
    EXPECT(Priority(F(kNormal, "gpl"), kAll) == 0, "a throwing potion");
    // the code not read yet: by quality and flags
    EXPECT(Priority(F(kUnique), kValuable) == 4 && Priority(F(kNormal), kValuable) == 0 && Priority(F(kNormal, nullptr, kFlagSocketed), kValuable) == 3,
           "no code");
    EXPECT(Priority(F(kLow, "cap", 0, kTierNormal), kAll) == 1 && Priority(F(kLow, "uap", 0, kTierElite), kValuable) == 0, "low quality");
}

bool Same(Rgb a, float r, float g, float b) { return std::fabs(a.r - r) < 1e-4f && std::fabs(a.g - g) < 1e-4f && std::fabs(a.b - b) < 1e-4f; }

void Colours() {
    EXPECT(Same(Colour(F(kUnique, "uap")), 0.9f, 0.75f, 0.45f), "unique gold");
    EXPECT(Same(Colour(F(kSet, "amu")), 0.1f, 1.0f, 0.1f), "set green");
    EXPECT(Same(Colour(F(kRare, "rin")), 1.0f, 1.0f, 0.39f), "rare yellow");
    EXPECT(Same(Colour(F(kMagic, "cm3")), 0.41f, 0.41f, 1.0f), "magic blue");
    EXPECT(Same(Colour(F(kCrafted, "amu")), 1.0f, 0.6f, 0.1f), "crafted orange");
    EXPECT(Same(Colour(F(kNormal, "r30")), 1.0f, 0.66f, 0.0f), "a rune orange");
    EXPECT(Same(Colour(F(kNormal, "uap", kFlagSocketed)), 0.6f, 0.6f, 0.6f), "socketed white: grey");
    EXPECT(Same(Colour(F(kNormal, "uap", kFlagEthereal)), 0.6f, 0.6f, 0.6f), "ethereal white: grey");
    EXPECT(Same(Colour(F(kNormal, "uap")), 1.0f, 1.0f, 1.0f), "white");
    EXPECT(Same(Colour(F(kMagic, "lsd", kFlagSocketed)), 0.41f, 0.41f, 1.0f), "a blue one with sockets stays blue");
}

Lying L(uint32_t id, int priority, float cells) {
    Lying l;
    l.id = id;
    l.priority = priority;
    l.cells = cells;
    l.at[0] = cells;
    return l;
}

void Selecting() {
    Lying in[24], out[kMaxBeams];
    int n = 0;
    in[n++] = L(1, 1, 2.0f);    // a near magic item
    in[n++] = L(2, 4, 30.0f);   // a far unique
    in[n++] = L(3, 0, 1.0f);    // junk
    in[n++] = L(4, 3, 10.0f);
    in[n++] = L(5, 4, 5.0f);
    in[n++] = L(6, 4, 45.0f);   // out of range
    int k = Select(in, n, 3, out);
    EXPECT(k == 3, "three kept (%d)", k);
    EXPECT(out[0].id == 5 && out[1].id == 2 && out[2].id == 4, "uniques first, nearer first; the near magic one pushed out (%u %u %u)", out[0].id,
           out[1].id, out[2].id);
    k = Select(in, n, kMaxBeams, out);
    EXPECT(k == 4, "junk and out of range never (%d)", k);
    for (int i = 0; i < 20; ++i) in[i] = L(100 + i, 2, float(i));
    k = Select(in, 20, 99, out);
    EXPECT(k == kMaxBeams && out[0].id == 100 && out[kMaxBeams - 1].id == 100 + kMaxBeams - 1, "at most kMaxBeams, the nearest");
    EXPECT(Select(in, 20, 0, out) == 0, "none wanted");
}

void Fading() {
    Fader f;
    Drawn d[kMaxBeams];
    Lying a[2] = {L(7, 4, 3.0f), L(8, 3, 4.0f)};
    int k = f.Step(1000, a, 2, d);
    EXPECT(k == 2 && d[0].strength == 0.0f, "born dark (%d, %.2f)", k, d[0].strength);
    k = f.Step(1000 + kFadeInMs / 2, a, 2, d);
    EXPECT(k == 2 && std::fabs(d[0].strength - 0.5f) < 0.01f, "half way in (%.2f)", d[0].strength);
    k = f.Step(1000 + kFadeInMs, a, 2, d);
    EXPECT(k == 2 && d[0].strength == 1.0f && d[1].strength == 1.0f, "full");
    // 7 picked up: fades out where it was, listed after the staying one
    const uint64_t gone = 2000;
    k = f.Step(gone, a + 1, 1, d);
    EXPECT(k == 2 && d[0].id == 8 && d[1].id == 7 && d[1].strength == 1.0f && d[1].at[0] == 3.0f, "on its way out, still where it was");
    k = f.Step(gone + kFadeOutMs / 2, a + 1, 1, d);
    EXPECT(k == 2 && std::fabs(d[1].strength - 0.5f) < 0.01f, "half way out (%.2f)", d[1].strength);
    // back again (dropped again where it was): on from half, not from nothing
    k = f.Step(gone + kFadeOutMs / 2 + 1, a, 2, d);
    bool found = false;
    for (int i = 0; i < k; ++i) if (d[i].id == 7) { found = true; EXPECT(d[i].strength > 0.45f && d[i].strength < 0.55f, "back from half (%.2f)", d[i].strength); }
    EXPECT(found, "7 back");
    k = f.Step(5000, nullptr, 0, d);
    EXPECT(k == 2, "both on their way out");
    k = f.Step(5000 + kFadeOutMs, nullptr, 0, d);
    EXPECT(k == 0, "gone");
    // never more than kMaxBeams drawn, however many fade out at once
    Lying many[kMaxBeams];
    for (int i = 0; i < kMaxBeams; ++i) many[i] = L(200 + i, 3, float(i));
    f.Step(6000, many, kMaxBeams, d);
    for (int i = 0; i < kMaxBeams; ++i) many[i] = L(300 + i, 3, float(i));
    k = f.Step(6500, many, kMaxBeams, d);
    EXPECT(k == kMaxBeams && d[0].id >= 300, "the new ones first, the fading ones cut (%d, %u)", k, d[0].id);
}

void ShowItems() {
    NamesSeen s;
    EXPECT(!s.Many(1000), "nothing seen");
    s.Note(11, 1000);
    s.Note(11, 1010);
    EXPECT(!s.Many(1010), "one name (the item under the pointer)");
    s.Note(12, 1020);
    EXPECT(s.Many(1020), "two names: Show items");
    EXPECT(!s.Many(1020 + kNamesMs + 20), "and gone a moment after the names stop");
    EXPECT(ShowItemsHeld(true, false, false) && ShowItemsHeld(false, true, false) && ShowItemsHeld(false, false, true) && !ShowItemsHeld(false, false, false),
           "Alt, the command, or the names");
    EXPECT(Visible(kShowAlways, false) && Visible(kShowAlt, true) && !Visible(kShowAlt, false), "show modes");
}

void Boxes() {
    const float pos[3] = {10.0f, 0.0f, -5.0f}, shape[4] = {0.5f, 30.0f, 2.0f, 1.0f};
    float lo[3], hi[3];
    Box(pos, shape, 0.7f, lo, hi);
    const float r = std::max(kCoreCut * 0.5f, kGlowCut * 2.0f);
    EXPECT(lo[0] == 10.0f - r && hi[0] == 10.0f + r && lo[2] == -5.0f - r && hi[2] == -5.0f + r, "round the axis by the larger reach");
    EXPECT(lo[1] == -0.7f && hi[1] == 30.0f, "from under the floor's tolerance to the top");
}

// ---- [hud] loot_beams_by_type: the tick boxes ----
Facts K(uint32_t quality, uint32_t kinds, const char* code = nullptr, uint32_t flags = 0, int tier = kTierNone) {
    Facts f = F(quality, code, flags, tier);
    f.kinds = kinds | kKindRead;
    return f;
}

void GroupKeys() {
    EXPECT(kGroupCount == 19, "nineteen boxes (%d)", kGroupCount);
    uint32_t all = 0;
    bool unique = true;
    for (int i = 0; i < kGroupCount; ++i) {
        EXPECT((all & kGroupKeys[i].group) == 0, "group bit of %s used once", kGroupKeys[i].key);
        all |= kGroupKeys[i].group;
        for (int j = 0; j < i; ++j) unique = unique && std::strcmp(kGroupKeys[i].key, kGroupKeys[j].key) != 0;
    }
    EXPECT(unique, "every key its own");
    EXPECT(all == (1u << kGroupCount) - 1, "the bits 0 .. 18, none left out (0x%X)", all);
    const uint32_t d = DefaultGroups();
    EXPECT((d & kGroupUnique) && (d & kGroupSet) && (d & kGroupRare) && (d & kGroupRunes) && (d & kGroupSocketed) && (d & kGroupBasesElite),
           "on by default: what loot_beams_which's valuable ones had");
    EXPECT(!(d & kGroupMagic) && !(d & kGroupGold) && !(d & kGroupPotions) && !(d & kGroupScrolls) && !(d & kGroupBasesNormal) && !(d & kGroupLow),
           "off by default: what it never or only with All had");
}

void ByTypeRead() {
    const uint32_t d = DefaultGroups();
    // a gem is a gem, not a white base
    EXPECT(Groups(K(kNormal, kKindGem, "gpr")) == kGroupGems, "a perfect ruby: Gems alone (0x%X)", Groups(K(kNormal, kKindGem, "gpr")));
    EXPECT(Groups(K(kNormal, kKindGem, "gcr")) == kGroupGems, "a chipped ruby too, by the game's gem type");
    EXPECT(PriorityByType(K(kNormal, kKindGem, "gcr"), kGroupGems) >= 1 && PriorityByType(K(kNormal, kKindGem, "gcr"), d & ~kGroupGems) == 0,
           "the Gems box decides");
    // a unique charm: either box
    const Facts anni = K(kUnique, kKindCharm, "cm1");
    EXPECT(Groups(anni) == (kGroupUnique | kGroupCharms), "a unique charm: Unique and Charms");
    EXPECT(PriorityByType(anni, kGroupUnique) == 4 && PriorityByType(anni, kGroupCharms) == 4 && PriorityByType(anni, kGroupMagic) == 0, "any of its boxes");
    EXPECT(PriorityByType(K(kMagic, kKindCharm, "cm3"), kGroupCharms) == 3, "a blue grand charm by Charms: priority 3");
    EXPECT(PriorityByType(K(kMagic, kKindCharm, "cm3"), d) == 3, "... and by default");
    EXPECT(PriorityByType(K(kMagic, kKindJewel, "jew"), kGroupMagic) == 3, "a blue jewel by Magic");
    // gold, potions, scrolls: the consumables, only by their boxes
    EXPECT(Groups(K(kNormal, kKindGold, "gld")) == kGroupGold && PriorityByType(K(kNormal, kKindGold, "gld"), d) == 0 &&
               PriorityByType(K(kNormal, kKindGold, "gld"), kGroupGold) == 1, "gold: off by default, priority 1 when ticked");
    EXPECT(Groups(K(kNormal, kKindPotion, "hp5")) == kGroupPotions, "a potion is no white base");
    EXPECT(PriorityByType(K(kNormal, kKindPotion, "gpl"), kGroupPotions) == 1, "a throwing potion by Potions");
    EXPECT(Groups(K(kNormal, kKindScroll, "aqv")) == kGroupScrolls && Groups(K(kNormal, kKindScroll, "tbk")) == kGroupScrolls, "arrows, tomes");
    // weapons and armour by quality and tier
    EXPECT(Groups(K(kNormal, kKindArmour, "uap", 0, kTierElite)) == kGroupBasesElite, "a white elite armour");
    EXPECT(Groups(K(kSuperior, kKindWeapon, "9ha", 0, kTierExceptional)) == kGroupBasesElite, "a superior exceptional axe");
    EXPECT(Groups(K(kNormal, kKindArmour, "cap", 0, kTierNormal)) == kGroupBasesNormal, "a white cap");
    EXPECT(Groups(K(kNormal, kKindArmour, "ci0")) == kGroupBasesNormal, "a white armour with no tier: a normal base");
    EXPECT(Groups(K(kNormal, kKindArmour, "cap", kFlagSocketed, kTierNormal)) == (kGroupBasesNormal | kGroupSocketed), "a socketed white cap");
    EXPECT(PriorityByType(K(kNormal, kKindArmour, "cap", kFlagSocketed, kTierNormal), d) == 3, "... by default, by its sockets");
    EXPECT(PriorityByType(K(kNormal, kKindArmour, "cap", 0, kTierNormal), d) == 0, "a plain white cap: none by default");
    EXPECT(Groups(K(kNormal, kKindWeapon, "lsd", kFlagEthereal, kTierNormal)) == (kGroupBasesNormal | kGroupEthereal), "ethereal");
    EXPECT(Groups(K(kLow, kKindWeapon, "lsd", 0, kTierNormal)) == kGroupLow, "low quality");
    EXPECT(Groups(K(kMagic, kKindWeapon, "lsd", 0, kTierNormal)) == kGroupMagic && PriorityByType(K(kMagic, kKindWeapon, "lsd"), d) == 0,
           "a blue sword: Magic, off by default");
    EXPECT(Groups(K(kCrafted, 0, "amu")) == kGroupCrafted && Groups(K(kTempered, 0, "amu")) == kGroupCrafted, "crafted, tempered");
    EXPECT(Groups(K(kMagic, 0, "rin")) == kGroupMagic, "a blue ring: Magic, not Other");
    // runes from the least rune
    EXPECT(Groups(K(kNormal, kKindRune, "r10"), 20) == 0 && PriorityByType(K(kNormal, kKindRune, "r10"), d, 20) == 0, "a rune below the least rune: none");
    EXPECT(PriorityByType(K(kNormal, kKindRune, "r26"), kGroupRunes, 20) == 4, "Vex: Runes, priority 4");
    EXPECT(Groups(K(kNormal, kKindRune, "x01"), 33) == kGroupRunes, "a data mod's rune with its own code: always");
    // quest items: by the game's quest field, whatever their type
    EXPECT(Groups(K(kNormal, kKindWeapon | kKindQuest, "leg", 0, kTierNone)) == (kGroupBasesNormal | kGroupQuest), "Wirt's leg: a club and a quest item");
    EXPECT(PriorityByType(K(kNormal, kKindWeapon | kKindQuest, "leg"), kGroupQuest) == 4, "priority 4");
    // other
    EXPECT(Groups(K(kNormal, 0, "tes")) == kGroupOther, "an essence typed as nothing we know: Other");
    EXPECT(PriorityByType(K(kNormal, 0, "tes"), d) == 3, "... on by default, priority 3 (the small valuables)");
    EXPECT(PriorityByType(K(kNormal, 0, "tes"), d & ~kGroupOther) == 0, "Other unticked");
    EXPECT(PriorityByType(K(kUnique, kKindArmour, "uap", 0, kTierElite), 0) == 0, "nothing ticked: nothing");
}

void ByTypeFromCode() {   // the class's type not read: by the code alone
    EXPECT(Groups(F(kNormal, "gld")) == kGroupGold, "gold");
    EXPECT(Groups(F(kNormal, "hp1")) == kGroupPotions && Groups(F(kNormal, "opl")) == kGroupPotions, "potions");
    EXPECT(Groups(F(kNormal, "tsc")) == kGroupScrolls && Groups(F(kNormal, "key")) == kGroupScrolls, "a scroll, the key");
    EXPECT(Groups(F(kMagic, "cm3")) == (kGroupMagic | kGroupCharms), "a grand charm");
    EXPECT(Groups(F(kRare, "jew")) == (kGroupRare | kGroupJewels), "a rare jewel");
    EXPECT(Groups(F(kNormal, "gpr")) == kGroupGems, "a perfect gem");
    EXPECT(Groups(F(kNormal, "r05"), 1) == kGroupRunes && Groups(F(kNormal, "r05"), 6) == 0, "a rune and the least rune");
    EXPECT(Groups(F(kNormal, "box")) & kGroupQuest, "the Cube");
    EXPECT(Groups(F(kNormal, "uap", 0, kTierElite)) == kGroupBasesElite, "a white elite armour by its tier");
}

void TypeTables() {
    // a little ItemTypes: 0 none, 1 misc, 2 sock < misc, 3 gem < sock, 4 gemr < gem, 5 gem4 < gem, 6 a type under both gemr and gem4,
    // 7 / 8 a loop with rune in it, 9 weap, 10 miss < weap, 11 bow < miss, 12 amaz, 13 abow < bow, amaz; 14 a parent past the table
    struct Row { const char* code; uint32_t p1, p2; };
    const uint32_t none = 0xFFFF;
    const Row rows[] = {{"", none, none},     {"misc", none, none}, {"sock", 1, none},  {"gem", 2, none},   {"gemr", 3, none},
                        {"gem4", 3, none},    {"xxxx", 4, 5},       {"aaaa", 8, none},  {"rune", 7, none},  {"weap", none, none},
                        {"miss", 9, none},    {"bow", 10, none},    {"amaz", none, none}, {"abow", 11, 12}, {"bad", 999, 14}};
    const uint32_t n = sizeof rows / sizeof rows[0];
    auto codeOf = [&](uint32_t i) { return Four(rows[i].code); };
    auto parentsOf = [&](uint32_t i, uint32_t* out) { out[0] = rows[i].p1; out[1] = rows[i].p2; return 2; };
    EXPECT(KindsOfType(6, n, codeOf, parentsOf) == kKindGem, "through two parents to gem");
    EXPECT(KindsOfType(7, n, codeOf, parentsOf) == kKindRune, "a loop ends, its rune found");
    EXPECT(KindsOfType(13, n, codeOf, parentsOf) == kKindWeapon, "abow: bow < miss < weap");
    EXPECT(KindsOfType(14, n, codeOf, parentsOf) == 0, "a parent past the table and itself: nothing, no crash");
    EXPECT(KindsOfType(99, n, codeOf, parentsOf) == 0, "a type past the table");
    EXPECT(KindOfTypeCode(Four("char")) == kKindCharm && KindOfTypeCode(Four("tpot")) == kKindPotion && KindOfTypeCode(Four("bowq")) == kKindScroll,
           "the game's codes");
    // the quest field from the game, or the codes when its place is not known
    EXPECT(!(ClassKinds(0, true, 0, Four("box")) & kKindQuest), "the game says not a quest item: not one");
    EXPECT(ClassKinds(0, true, 3, Four("zzz")) & kKindQuest, "the game says a quest item");
    EXPECT(ClassKinds(0, false, 0, Four("box")) & kKindQuest, "the field not found: by the code");
    EXPECT(ClassKinds(kKindGem, true, 0, 0) == (kKindGem | kKindRead), "read");
}

void FieldsFound() {
    // FindU16: three rows, the parent index at +6 in each, a decoy at +2 matching two of them
    uint8_t a[16] = {}, b[16] = {}, c[16] = {};
    a[6] = 5; b[6] = 5; c[6] = 9; a[2] = 5; b[2] = 5; c[2] = 1;
    const uint8_t* rows[3] = {a, b, c};
    const uint32_t sizes[3] = {16, 16, 16};
    const uint16_t want[3] = {5, 5, 9};
    EXPECT(FindU16(rows, sizes, want, 3) == 6, "the one offset all three agree on (%d)", FindU16(rows, sizes, want, 3));
    EXPECT(FindU16(rows, sizes, want, 3, 6) == -1, "skipped: none");
    const uint16_t big[3] = {0x0105, 5, 9};
    a[7] = 1;
    EXPECT(FindU16(rows, sizes, big, 3) == 6, "a u16, low byte first");
    // FindQuestByte: exactly one byte set in the quest rows and clear in the others
    uint8_t q[3][8] = {}, o[3][8] = {};
    for (int i = 0; i < 3; ++i) { q[i][4] = uint8_t(i + 1); q[i][1] = 7; o[i][1] = 7; }
    const uint8_t* qr[3] = {q[0], q[1], q[2]};
    const uint8_t* orr[3] = {o[0], o[1], o[2]};
    const uint32_t s8[3] = {8, 8, 8};
    EXPECT(FindQuestByte(qr, s8, 3, orr, s8, 3) == 4, "the quest byte (%d)", FindQuestByte(qr, s8, 3, orr, s8, 3));
    for (int i = 0; i < 3; ++i) q[i][6] = 1;
    EXPECT(FindQuestByte(qr, s8, 3, orr, s8, 3) == -1, "two bytes fit: not known");
    EXPECT(FindQuestByte(qr, s8, 2, orr, s8, 3) == -1, "too few quest rows");
}

}  // namespace

int main() {
    Codes();
    Valuable();
    Colours();
    Selecting();
    Fading();
    ShowItems();
    Boxes();
    GroupKeys();
    ByTypeRead();
    ByTypeFromCode();
    TypeTables();
    FieldsFound();
    std::printf("loot_beams_test: %d checks, %d failed\n", g_checks, g_fails);
    return g_fails ? 1 : 0;
}
