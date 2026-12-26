// flat_shot_test - [input] flat_shot_at_crosshair and flat_spell_at_crosshair, the pure part (vr/flat_shot.h): which flat clicks lose the game's hovered unit and go to the crosshair.
#include <cmath>
#include <cstdio>
#include <cstring>

#include "../../vr/aim_point.h"
#include "../../vr/client_verdict.h"
#include "../../vr/flat_arrow.h"
#include "../../vr/flat_shot.h"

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

using namespace flatshot;

// A bow in hand, flat mouse look, a left click, a wild monster hovered in the Blood Moor.
ClickIn Shot() {
    ClickIn in;
    in.on = true;
    in.flat = true;
    in.shooter = true;
    in.mouseType = true;
    in.ranged = true;
    in.hover = true;
    in.hoverRead = true;
    in.type = kTypeMonster;
    in.mode = 1;
    in.owner = kNoOwner;
    in.heroLevel = 2;
    return in;
}

void TestBare() {
    std::printf("a hostile monster hovered: the click goes to the crosshair\n");
    const ClickOut o = DecideClick(Shot());
    EXPECT(o.click == Click::Bare, "%s", o.why);
    const uint32_t modes[] = {1u, 2u, 7u, 8u};   // standing, walking, attacking
    for (uint32_t mode : modes) {
        ClickIn in = Shot();
        in.mode = mode;
        EXPECT(DecideClick(in).click == Click::Bare, "mode %u", mode);
    }
}

void TestGame() {
    std::printf("everything else stays the game's own click\n");
    struct Case { const char* what; void (*set)(ClickIn&); };
    const Case cases[] = {
        {"the key off", [](ClickIn& in) { in.on = false; }},
        {"VR", [](ClickIn& in) { in.flat = false; }},
        {"no mouse look", [](ClickIn& in) { in.shooter = false; }},
        {"a menu open", [](ClickIn& in) { in.menu = true; }},
        {"a portal click", [](ClickIn& in) { in.portal = true; }},
        {"not a mouse button", [](ClickIn& in) { in.mouseType = false; }},
        {"a sword in hand", [](ClickIn& in) { in.ranged = false; }},
        {"nothing hovered", [](ClickIn& in) { in.hover = false; }},
        {"not read", [](ClickIn& in) { in.hoverRead = false; }},
        {"an item", [](ClickIn& in) { in.type = 4; }},
        {"an object (a chest, a door, a portal)", [](ClickIn& in) { in.type = 2; }},
        {"another player", [](ClickIn& in) { in.type = 0; }},
        {"dying", [](ClickIn& in) { in.mode = kModeDying; }},
        {"dead", [](ClickIn& in) { in.mode = kModeDead; }},
        {"a hireling (the hero owns it)", [](ClickIn& in) { in.owner = 1; }},
        {"the area not known", [](ClickIn& in) { in.heroLevel = 0; }},
        {"Rogue Encampment", [](ClickIn& in) { in.heroLevel = 1; }},
        {"Lut Gholein", [](ClickIn& in) { in.heroLevel = 40; }},
        {"Kurast Docks", [](ClickIn& in) { in.heroLevel = 75; }},
        {"Pandemonium Fortress", [](ClickIn& in) { in.heroLevel = 103; }},
        {"Harrogath", [](ClickIn& in) { in.heroLevel = 109; }},
    };
    for (const Case& c : cases) {
        ClickIn in = Shot();
        c.set(in);
        const ClickOut o = DecideClick(in);
        EXPECT(o.click == Click::Game && o.why && *o.why, "%s: %s", c.what, o.why);
    }
}

void TestSameAsTouch() {
    std::printf("the same towns and owner as hit by touch's client verdict\n");
    for (int level = 0; level < 140; ++level) EXPECT(IsTown(level) == clientverdict::IsTown(level), "level %d", level);
}
static_assert(kNoOwner == clientverdict::kNoOwner, "the owner nobody has");

// -- [input] flat_spell_at_crosshair ----------------------------------------------------------------------------------------------------------------------------

void TestHand() {
    std::printf("which hand's skill a click casts (the map click's jump table 0xFEB78)\n");
    const Hand want[18] = {Hand::Left, Hand::Left, Hand::Left, Hand::Right, Hand::Right, Hand::Right, Hand::None, Hand::None, Hand::None, Hand::None,
                           Hand::None, Hand::None, Hand::None, Hand::None, Hand::Left, Hand::Left, Hand::Right, Hand::Right};
    for (int t = 0; t < 18; ++t) {
        EXPECT(ClickHand(t) == want[t], "type %d", t);
        EXPECT(QuickKey(t) == (t >= 14), "type %d", t);
        EXPECT(Release(t) == (t == 2 || t == 5), "type %d", t);
    }
    EXPECT(ClickHand(-1) == Hand::None && ClickHand(18) == Hand::None && !QuickKey(18), "past the table");
}

void TestSpellClick() {
    std::printf("a flying spell's click; a ranged weapon's is its own box's\n");
    EXPECT(SpellClick(true, false, true), "Bone Spear with a wand");
    EXPECT(!SpellClick(false, false, true), "the box off");
    EXPECT(!SpellClick(true, false, false), "a curse, Teleport, a summon");
    EXPECT(!SpellClick(true, true, true), "an arrow of a bow");
}

// A necromancer with a wand, Bone Spear on the right button, the pointer on something in the Arcane Sanctuary (74).
ClickIn Spell() {
    ClickIn in = Shot();
    in.ranged = false;
    in.spell = true;
    in.onlyPoint = true;
    in.heroLevel = 74;
    return in;
}

void TestSpellHover() {
    std::printf("a spell with something under the pointer\n");
    struct Case { const char* what; void (*set)(ClickIn&); bool bare; };
    const Case cases[] = {
        {"a hostile monster", [](ClickIn&) {}, true},
        {"a waypoint or a chest, the right button", [](ClickIn& in) { in.type = kTypeObject; }, true},
        {"an item on the floor, the right button", [](ClickIn& in) { in.type = kTypeItem; }, true},
        {"a chest, the left button (it opens)", [](ClickIn& in) { in.type = kTypeObject; in.onlyPoint = false; }, false},
        {"an item, the left button (it is picked up)", [](ClickIn& in) { in.type = kTypeItem; in.onlyPoint = false; }, false},
        {"a hostile monster, the left button", [](ClickIn& in) { in.onlyPoint = false; }, true},
        {"another player", [](ClickIn& in) { in.type = 0; }, false},
        {"a hireling", [](ClickIn& in) { in.owner = 1; }, false},
        {"an NPC in Lut Gholein", [](ClickIn& in) { in.heroLevel = 40; }, false},
        {"Bone Spirit on a monster keeps it", [](ClickIn& in) { in.seeks = true; }, false},
        {"Bone Spirit on a chest does not go to its feet", [](ClickIn& in) { in.seeks = true; in.type = kTypeObject; }, true},
        {"a dead body", [](ClickIn& in) { in.mode = kModeDead; }, false},
        {"nothing hovered", [](ClickIn& in) { in.hover = false; }, false},
        {"not read", [](ClickIn& in) { in.hoverRead = false; }, false},
        {"a menu open", [](ClickIn& in) { in.menu = true; }, false},
        {"VR", [](ClickIn& in) { in.flat = false; }, false},
        {"an ordinary click with no spell on it: an object stays the game's", [](ClickIn& in) { in.spell = false; in.ranged = true; in.type = kTypeObject; }, false},
        {"no spell that flies, no ranged weapon", [](ClickIn& in) { in.spell = false; }, false},
    };
    for (const Case& c : cases) {
        ClickIn in = Spell();
        c.set(in);
        const ClickOut o = DecideClick(in);
        EXPECT((o.click == Click::Bare) == c.bare && o.why && *o.why, "%s: %s", c.what, o.why);
    }
}

void TestSky() {
    std::printf("the sky's point is only the spell's: every other click is as it was without it\n");
    for (int t = 0; t < 18; ++t)
        for (int key = 0; key < 2; ++key) {
            EXPECT(DecideSky(false, false, t, key != 0) == SkyClick::Go, "the ground under the crosshair, type %d", t);
            EXPECT(DecideSky(true, true, t, key != 0) == SkyClick::Go, "the spell itself, type %d", t);
        }
    for (const int t : {0, 1, 3, 4}) EXPECT(DecideSky(true, false, t, false) == SkyClick::Drop, "a mouse button's other skill: no click, type %d", t);
    for (const int t : {14, 15, 16, 17}) EXPECT(DecideSky(true, false, t, true) == SkyClick::NoPoint, "a skill key's other skill: the point 0, 0, type %d", t);
    for (const int t : {2, 5}) {
        EXPECT(DecideSky(true, false, t, false) == SkyClick::Drop, "a mouse button let go, type %d", t);
        EXPECT(DecideSky(true, false, t, true) == SkyClick::NoPoint, "a skill key let go, type %d", t);
    }
    for (const int t : {11, 12, 13}) EXPECT(DecideSky(true, false, t, false) == SkyClick::NoPoint, "Force Move: no walk into the sky, type %d", t);
    for (const int t : {6, 7, 8, 9, 10}) EXPECT(DecideSky(true, false, t, false) == SkyClick::Go, "the pad's, type %d", t);
}

void TestCells() {
    std::printf("how far out the point goes\n");
    const float far = flatarrow::kFarCells;
    EXPECT(SpellCells(false, true, 5.0f, far) == far && SpellCells(false, false, 0.0f, far) == far, "a single missile: far out");
    EXPECT(SpellCells(true, true, 9.5f, far) == 9.5f, "Teeth, Tornado: as far as the crosshair met");
    EXPECT(SpellCells(true, true, 0.4f, far) == kMinCells && SpellCells(true, true, 90.0f, far) == far, "held to 3 .. 40");
    EXPECT(SpellCells(true, false, 0.0f, far) == kKeepSkyCells && SpellCells(true, true, NAN, far) == kKeepSkyCells, "nothing met");
}

// The player's report: the hero, a crosshair's heading, and something the game hovers off to its side. With the rule the point given to the game lies on the
// crosshair's heading to about a degree, at every heading, whatever was hovered.
void TestHeading() {
    std::printf("the point lies on the crosshair's heading\n");
    const float hx = 25020.0f, hz = 5140.0f;
    float worst = 0.0f, worstNear = 0.0f;
    for (int deg = -180; deg < 180; ++deg) {
        const float th = deg * 0.01745329252f;
        for (const bool keeps : {false, true}) {
            const float cells = SpellCells(keeps, true, 12.0f, flatarrow::kFarCells);
            float px, pz;
            const bool ok = aimpoint::Point(hx, hz, std::cos(th), std::sin(th), cells, &px, &pz);
            EXPECT(ok, "heading %d", deg);
            const float x = std::round(px), z = std::round(pz);
            EXPECT(std::fabs(x - hx) <= aimpoint::kRefuseBeyondCells && std::fabs(z - hz) <= aimpoint::kRefuseBeyondCells, "the server's limit, heading %d", deg);
            const float off = std::atan2(z - hz, x - hx) - th;
            float& w = keeps ? worstNear : worst;
            w = std::max(w, std::fabs(std::atan2(std::sin(off), std::cos(off))) * 57.2957795f);
        }
    }
    std::printf("  worst: %.2f deg far out, %.2f deg at 12 cells\n", worst, worstNear);
    EXPECT(worst < 1.1f, "%.2f", worst);
    EXPECT(worstNear < 3.5f, "%.2f", worstNear);
}

}  // namespace

int main() {
    TestBare();
    TestGame();
    TestSameAsTouch();
    TestHand();
    TestSpellClick();
    TestSpellHover();
    TestSky();
    TestCells();
    TestHeading();
    std::printf("\nflat_shot_test: %d checks, %d failed\n", g_checks, g_fails);
    return g_fails ? 1 : 0;
}
