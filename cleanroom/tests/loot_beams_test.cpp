// loot_beams_test - [hud] loot_beams, the pure part (vr/loot_beams.h): which item on the floor gets a pillar of light and how urgent it is, its
// colour, which beams are kept when there are too many, the fade in and out, when Show items counts as held, the box a beam can light.
#include <cmath>
#include <cstdio>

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

}  // namespace

int main() {
    Codes();
    Valuable();
    Colours();
    Selecting();
    Fading();
    ShowItems();
    Boxes();
    std::printf("loot_beams_test: %d checks, %d failed\n", g_checks, g_fails);
    return g_fails ? 1 : 0;
}
