// [render] portal_ring_on_oval / [input] flat_portal_ring_on_oval (vr/portal_ring.h): when the town portal's correction runs, how near a view
// of ours is; and that the correction it lets into F2 / F3 (bearstonem's, vr/portal_billboard.h) puts every ring centre on the oval's anchor
// whatever camera the ring was born for.
#include "portal_ring.h"
#include "portal_billboard.h"

#include <cmath>
#include <cstdio>
#include <limits>

static int g_fail = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); ++g_fail; } } while (0)

int main() {
    using portalring::Wants;
    // first person (VR F4, flat F3): as before the key, whatever the key says
    CHECK(Wants(true, true, false, false, false, 4, false));
    CHECK(Wants(true, true, false, false, false, 4, true));
    CHECK(Wants(true, true, false, false, false, 3, false));   // flat F3
    // F2 (third person) and VR F3 (third person + overhead): only with the key
    CHECK(!Wants(true, true, false, true, false, 2, false));
    CHECK(Wants(true, true, false, true, false, 2, true));
    CHECK(!Wants(true, true, false, true, true, 3, false));
    CHECK(Wants(true, true, false, true, true, 3, true));
    // F1 - the game's own angle from above, through our camera or not - and F5: never by the key
    CHECK(!Wants(true, true, false, true, true, 1, true));
    CHECK(!Wants(true, true, false, true, false, 1, true));
    CHECK(!Wants(true, true, false, true, false, 5, true));
    // no camera of ours, the menus, a menu over the world: never
    CHECK(!Wants(false, true, false, false, false, 4, true));
    CHECK(!Wants(true, false, false, true, false, 2, true));
    CHECK(!Wants(true, true, true, true, false, 2, true));
    CHECK(!Wants(true, true, true, false, false, 4, true));

    using portalring::ReachSq;
    // bearstonem's 2 units for an eyes' gap up to 2 units (F4's 0.27, F2's)
    CHECK(ReachSq(0.0f) == 4.0f);
    CHECK(ReachSq(0.135f) == 4.0f);
    CHECK(ReachSq(1.0f) == 4.0f);
    // a wide gap (F3's diorama): a unit beyond the eye, never less than 2
    CHECK(std::fabs(ReachSq(1.5f) - 6.25f) < 1e-4f);
    CHECK(std::fabs(ReachSq(3.0f) - 16.0f) < 1e-4f);
    CHECK(ReachSq(1000.0f) <= 51.0f * 51.0f + 1e-3f);   // capped: a broken gap never takes in a far view
    CHECK(ReachSq(std::numeric_limits<float>::quiet_NaN()) == 4.0f);
    CHECK(ReachSq(std::numeric_limits<float>::infinity()) == 4.0f);
    CHECK(ReachSq(-5.0f) == 4.0f);

    // The ring's centres, born 3 units from the anchor (0, 4, 0) toward any camera - behind the hero (F2, pitched down), on the floor (F3,
    // steeply down), or the game's own - all land on the anchor, where the oval stands; points not on that shell are left as they are.
    using billboards::portal::Vec;
    using billboards::portal::CenterOffset;
    const float kPi = 3.14159265f;
    for (float yawDeg = 0.0f; yawDeg < 360.0f; yawDeg += 15.0f)
        for (float pitchDeg : {-80.0f, -60.0f, -45.0f, -30.0f, -10.0f, 0.0f, 20.0f}) {
            const float y = yawDeg * kPi / 180.0f, p = pitchDeg * kPi / 180.0f;
            const Vec born{3.0f * std::cos(p) * std::sin(y), 4.0f + 3.0f * std::sin(p), 3.0f * std::cos(p) * std::cos(y)};
            Vec at{};
            CHECK(CenterOffset(born, at));
            CHECK(at.x == 0.0f && at.y == 4.0f && at.z == 0.0f);
        }
    Vec at{};
    CHECK(!CenterOffset({0.0f, 4.0f, 0.0f}, at));    // the anchor itself (the oval): untouched
    CHECK(!CenterOffset({1.5f, 4.0f, 0.0f}, at));    // other particles of the effect
    CHECK(!CenterOffset({0.0f, 0.0f, 3.0f}, at));    // the ground glow
    CHECK(!CenterOffset({3.1f, 4.0f, 0.0f}, at));    // off the shell

    if (g_fail) { std::printf("portal_ring_test: %d FAILED\n", g_fail); return 1; }
    std::printf("portal_ring_test: all passed\n");
    return 0;
}
