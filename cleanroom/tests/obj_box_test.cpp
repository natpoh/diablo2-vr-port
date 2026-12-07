// [input] portal_aim_box (vr/obj_box.h): the point the game's hover finds a portal, a waypoint or stairs at - the middle of its own selection
// box (vr/obj_box.inc, from the game's Objects.txt), turned into cells; the feet stay for what has no box or is no such object.
#include "obj_box.h"

#include <cmath>
#include <cstdio>

static int g_fail = 0;
static void Check(bool ok, const char* what) {
    if (!ok) { std::printf("FAIL: %s\n", what); ++g_fail; }
}
static bool Near(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) <= eps; }

using namespace objbox;

// The pixel of a point handed to the game (the feet + the offset) - lies in both boxes?
static bool AimInBoth(uint32_t cls, int kind) {
    float dx = 0.0f, dy = 0.0f, px = 0.0f, py = 0.0f;
    if (!AimFromFeet(cls, kind, &dx, &dy)) return false;
    CellsToPixel(dx + 0.5f, dy + 0.5f, &px, &py);
    const Box& b = *Of(cls);
    return InPlain(b, px, py) && InMoved(b, px, py);
}

int main() {
    // the table is the game's: the rows the report is about
    Check(kBoxN > 566, "the table runs past the last level entrance (566)");
    {
        const Box& tp = *Of(59);
        Check(tp.left == -40 && tp.top == -100 && tp.width == 80 && tp.height == 110 && !tp.xoff && !tp.yoff, "the town portal's box");
        const Box& arc = *Of(298);
        Check(arc.left == -30 && arc.top == -80 && arc.width == 60 && arc.height == 80, "the Arcane Sanctuary portal's box");
        const Box& dur = *Of(100);
        Check(dur.left == -40 && dur.top == -80 && dur.width == 80 && dur.height == 80 && dur.xoff == -14 && dur.yoff == -38, "Duriel's Lair's box");
        Check(Of(100000) == nullptr, "an id past the table: none");
    }

    // why the feet worked for a town portal and not for the others: the feet (the cell's middle, 8 pixels below the place) in the box?
    {
        float px = 0.0f, py = 0.0f;
        CellsToPixel(0.5f, 0.5f, &px, &py);
        Check(Near(px, 0.0f) && Near(py, 8.0f), "the cell's middle: 8 pixels below the place");
        Check(InPlain(*Of(59), px, py), "a town portal's box holds its feet");
        Check(!InPlain(*Of(298), px, py), "the Arcane portal's box does not");
        Check(!InMoved(*Of(100), px, py) && !InPlain(*Of(100), px, py), "Duriel's Lair's box does not, either way");
        Check(!InPlain(*Of(342), px, py), "the Hellgate's box does not");
    }

    // pixels and cells: the game's view from above
    {
        float dx = 0.0f, dy = 0.0f, px = 0.0f, py = 0.0f;
        PixelToCells(0.0f, -16.0f, &dx, &dy);
        Check(Near(dx, -1.0f) && Near(dy, -1.0f), "16 pixels up = a cell back on both axes");
        PixelToCells(32.0f, 0.0f, &dx, &dy);
        Check(Near(dx, 1.0f) && Near(dy, -1.0f), "32 pixels right = x + 1, y - 1");
        for (const float p : {-37.0f, 0.0f, 12.5f})
            for (const float q : {-90.0f, -3.0f, 20.0f}) {
                PixelToCells(p, q, &dx, &dy);
                CellsToPixel(dx, dy, &px, &py);
                Check(Near(px, p) && Near(py, q), "pixels -> cells -> pixels round trip");
            }
    }

    // the aim pixel: the middle of the common part, else of the moved box
    {
        float px = 0.0f, py = 0.0f;
        Check(AimPixel(*Of(298), &px, &py) && Near(px, 0.0f) && Near(py, -40.0f), "Arcane: the box's middle (no offset)");
        Check(AimPixel(*Of(100), &px, &py) && Near(px, -7.0f) && Near(py, -59.0f), "Duriel: the middle of what both boxes share");
        Box apart;
        apart.left = -10; apart.top = -20; apart.width = 20; apart.height = 20; apart.xoff = 0; apart.yoff = -40;   // nothing in common
        Check(AimPixel(apart, &px, &py) && Near(px, 0.0f) && Near(py, -50.0f), "boxes apart: the moved one's middle");
        Box none;
        Check(!AimPixel(none, &px, &py), "no box: nothing");
    }

    // the point handed to the game lies in the box, for every portal, waypoint and stairs object that has one
    Check(AimInBoth(59, 4), "town portal: aimed inside its box");
    Check(AimInBoth(60, 4), "permanent (red) portal: aimed inside its box");
    Check(AimInBoth(298, 4), "Arcane portal: aimed inside its box");
    Check(AimInBoth(100, 4), "Duriel's Lair: aimed inside both its boxes");
    Check(AimInBoth(342, 4), "Hellgate: aimed inside its box");
    Check(AimInBoth(192, 6), "Arcane teleport pad: aimed inside its box");
    Check(AimInBoth(547, 6), "the Ancients' gateway: aimed inside both its boxes");
    {
        int boxed = 0;
        for (uint32_t c = 0; c < (uint32_t)kBoxN; ++c) {
            float px = 0.0f, py = 0.0f;
            if (!AimPixel(kBox[c], &px, &py)) continue;
            ++boxed;
            float dx = 0.0f, dy = 0.0f;
            Check(AimFromFeet(c, 4, &dx, &dy) && std::isfinite(dx + dy), "every boxed row gives a finite point");
            CellsToPixel(dx + 0.5f, dy + 0.5f, &px, &py);
            Check(InMoved(kBox[c], px, py), "every boxed row: the point in its moved box");
        }
        Check(boxed > 20 && boxed < 100, "a few dozen objects have a box of their own");
    }

    // what keeps its feet
    {
        float dx = 9.0f, dy = 9.0f;
        Check(!AimFromFeet(119, 5, &dx, &dy) && dx == 9.0f && dy == 9.0f, "a waypoint without a box of its own: the feet, untouched");
        Check(!AimFromFeet(298, 1, &dx, &dy), "a door / chest / shrine kind: not this key's");
        Check(!AimFromFeet(298, 0, &dx, &dy), "no kind: nothing");
        Check(!AimFromFeet(100000, 4, &dx, &dy), "an id past the table: nothing");
        Check(AimFromFeet(298, 4, &dx, &dy) && Near(dx, -3.0f) && Near(dy, -3.0f), "Arcane: 2.5 cells back on both axes from the place = -3 from the feet");
    }

    if (g_fail) { std::printf("obj_box_test: %d FAILED\n", g_fail); return 1; }
    std::printf("obj_box_test: all passed\n");
    return 0;
}
