// [hud] map_top_down / map_rotate / map_compass (vr/map_turn.h): the map in the hand seen from above and turned with the look - the way one
// looks comes out up, the map's tile edges come out square, the hero stays in the middle, the circle stays in the box - and the compass's window.
#include "map_turn.h"

#include <cmath>
#include <cstdio>

namespace {
int g_fails = 0;
void Check(bool ok, const char* what) {
    if (!ok) { ++g_fails; std::printf("FAIL: %s\n", what); }
}
bool Near(float a, float b, float tol = 1e-3f) { return std::fabs(a - b) <= tol; }
float Deg(float r) { return r * 180.0f / mapturn::kPi; }

// A uv step of the share back to the map's own pixels (the stretch narrowed back): x right, y down.
void ToMapPx(const mapturn::Map& m, float qx, float qy, float w, float h, float stretch, float* x, float* y) {
    float u, v;
    mapturn::Apply(m, qx, qy, &u, &v);
    *x = (u - m.hero[0]) * w / stretch;
    *y = (v - m.hero[1]) * h;
}
}   // namespace

int main() {
    using namespace mapturn;
    const float W = 639.0f, H = 452.0f;   // the author's corner map box (2048 layer, 80 %)
    {   // off: nothing to do
        const Turn t = For(false, false, true, 1.0f);
        Check(!t.Any(), "both keys off: no turn");
        Check(!MapFor(t, W, H, 1.0f).ok, "both keys off: no map");
    }
    {   // rotate needs a heading; without one it is the view from above, the game's up up
        const Turn t = For(false, true, false, 1.0f);
        Check(t.topDown && !t.turning, "rotate with no heading: from above, not turning");
        const Turn u = For(false, true, true, 1.0f);
        Check(u.topDown && u.turning && Near(u.heading, 1.0f - kTopDownTurn), "rotate: from above, turning, the heading 45 off the bearing");
    }
    {   // from above, not turning (map_rotate 0): the game's own way up - the map's up is the picture's up, its right the picture's right
        // (Serg 2026-12-03: unticked, the map as the game has it; it was 45 degrees off, rooms upright and the map's up at the picture's up-left)
        const Turn t = For(true, false, true, 0.0f);
        const Map m = MapFor(t, W, H, 1.0f);
        Check(m.ok, "top-down: a map");
        Check(Near(m.hero[0], 0.5f) && Near(m.hero[1], 0.5f - mapdir::kMarkerUp), "the hero's marker in the middle of the picture");
        float ux, uy, rx, ry;
        ToMapPx(m, 0.0f, -1.0f, W, H, 1.0f, &ux, &uy);   // the picture's up
        ToMapPx(m, 1.0f, 0.0f, W, H, 1.0f, &rx, &ry);    // its right
        Check(Near(ux, 0.0f, 1e-2f) && uy < 0.0f, "top-down, not turning: the picture's up is the map's up (the game's way)");
        Check(Near(ry, 0.0f, 1e-2f) && rx > 0.0f, "top-down, not turning: the picture's right is the map's right");
        // the tile edges (1, 1/2) and (-1, 1/2) on the map come from the picture's diagonals, as long as each other (rooms square, a diamond)
        float ax, ay, bx, by;
        ToMapPx(m, 0.70710678f, -0.70710678f, W, H, 1.0f, &ax, &ay);
        ToMapPx(m, 0.70710678f, 0.70710678f, W, H, 1.0f, &bx, &by);
        Check(Near(ay / ax, -0.5f) && Near(by / bx, 0.5f), "top-down, not turning: the picture's diagonals are the map's tile edges");
        Check(Near((ax * ax + ay * ay) / (bx * bx + by * by), 1.0f), "top-down, not turning: both edges as long (rooms square)");
        // the same as a turning map whose bearing is the map's up; and a map_rotate with no heading yet shows it so too
        const Map b = MapFor(For(false, true, true, 0.0f), W, H, 1.0f), n = MapFor(For(false, true, false, 1.3f), W, H, 1.0f);
        bool same = true;
        for (int i = 0; i < 4; ++i) same = same && Near(m.m[i], b.m[i]) && Near(m.m[i], n.m[i]);
        Check(same, "not turning = turning to the map's up = no heading yet");
    }
    {   // turning: the way one looks comes out up, for every bearing, wider maps too
        const float stretches[] = {1.0f, 1.3f, 0.8f};
        int bad = 0;
        for (float st : stretches) {
            for (int deg = -180; deg < 180; deg += 15) {
                const float b = (float)deg * kPi / 180.0f;
                const float gx = std::sin(b), gy = std::cos(b);   // the way on the ground (x right, y up of the game screen)
                Check(Near(Bearing(gx, gy), b, 1e-3f) || Near(std::fabs(b), kPi, 1e-3f), "Bearing: clockwise from the map's up");
                const Map m = MapFor(For(false, true, true, Bearing(gx, gy)), W * st, H, st);
                const mapdir::Dir want = mapdir::ToMap(mapdir::Dir{gx, gy, true});   // the look on the map's pixels (y down)
                float x, y;
                ToMapPx(m, 0.0f, -1.0f, W * st, H, st, &x, &y);   // the picture's up
                const float l = std::sqrt(x * x + y * y);
                if (!(l > 0.0f) || !Near(x / l, want.x, 2e-3f) || !Near(y / l, want.y, 2e-3f)) {
                    if (++bad <= 4) std::printf("  bearing %d deg, stretch %.1f: up shows %.3f,%.3f on the map, the look is %.3f,%.3f\n", deg, st, x / l, y / l, want.x, want.y);
                }
            }
        }
        Check(bad == 0, "turning: the picture's up is the way one looks on the map");
    }
    {   // nothing the box shows about the hero is lost: its inscribed ellipse (the box's width and height from the hero) is inside the circle at
        // every turn - the corner map 639 x 452 and the author's square 639 x 639 (2026-10-27 co-op: an ally up the map must stay) - and the
        // circle is no bigger than it must be (the ellipse touches it)
        const float boxes[2][2] = {{W, H}, {639.0f, 639.0f}};
        for (const auto& bx : boxes) {
            float most = 0.0f;
            bool inside = true;
            for (int deg = 0; deg < 360; deg += 5) {
                const Map m = MapFor(For(false, true, true, (float)deg * kPi / 180.0f), bx[0], bx[1], 1.0f);
                const float det = m.m[0] * m.m[3] - m.m[1] * m.m[2];
                for (int a = 0; a < 360; a += 3) {   // a point of the ellipse, uv off the hero, back to the picture's q
                    const float du = 0.5f * std::cos((float)a * kPi / 180.0f), dv = (0.5f - mapdir::kMarkerUp) * std::sin((float)a * kPi / 180.0f);
                    const float qx = (m.m[3] * du - m.m[1] * dv) / det, qy = (-m.m[2] * du + m.m[0] * dv) / det;
                    const float r = std::sqrt(qx * qx + qy * qy);
                    if (r > 1.0005f) inside = false;
                    most = std::fmax(most, r);
                }
            }
            Check(inside, "the box's ellipse about the hero stays inside the circle at every turn");
            Check(most > 0.98f, "the circle just holds it (not shrunk past it)");
        }
        const Map z = MapFor(For(true, false, true, 0.0f), W, H, 1.0f, 2.0f), o = MapFor(For(true, false, true, 0.0f), W, H, 1.0f, 1.0f);
        Check(Near(z.m[0] * 2.0f, o.m[0]) && Near(z.m[3] * 2.0f, o.m[3]), "the orb's zoom 2: half as far");
    }
    {   // the big map: about the hero at the canvas middle of a 2496 x 2688 layer, its rows above the toolbar (2100): the look up, the
        // ellipse to the nearer edges inside the circle, nothing below the toolbar's top reached by the ellipse
        const float w = 2496.0f, h = 2688.0f, rows = 2100.0f, hu = 0.5f, hv = 0.5f;
        const float halfW = std::fmin(hu, 1.0f - hu) * w, halfH = std::fmin(hv * h, rows - hv * h);
        for (int deg = -180; deg < 180; deg += 30) {
            const float b = (float)deg * kPi / 180.0f;
            const Map m = MapAround(For(false, true, true, b), w, h, 1.04f, hu, hv, halfW, halfH);
            Check(m.ok && Near(m.hero[0], hu) && Near(m.hero[1], hv), "the big map: about the hero");
            float u, v;
            Apply(m, 0.0f, -1.0f, &u, &v);
            const mapdir::Dir want = mapdir::ToMap(mapdir::Dir{std::sin(b), std::cos(b), true});
            const float x = (u - hu) * w / 1.04f, y = (v - hv) * h, l = std::sqrt(x * x + y * y);
            Check(Near(x / l, want.x, 2e-3f) && Near(y / l, want.y, 2e-3f), "the big map: the look is up");
        }
        const Map m = MapAround(For(true, false, true, 0.0f), w, h, 1.04f, hu, hv, halfW, halfH);
        const float det = m.m[0] * m.m[3] - m.m[1] * m.m[2];
        bool inside = true;
        for (int a = 0; a < 360; a += 3) {
            const float du = halfW / w * std::cos((float)a * kPi / 180.0f), dv = halfH / h * std::sin((float)a * kPi / 180.0f);
            const float qx = (m.m[3] * du - m.m[1] * dv) / det, qy = (-m.m[2] * du + m.m[0] * dv) / det;
            if (std::sqrt(qx * qx + qy * qy) > 1.0005f) inside = false;
        }
        Check(inside, "the big map: the ellipse to the nearer edges inside the circle");
        Check(!MapAround(For(true, false, true, 0.0f), w, h, 1.0f, hu, hv, 0.0f, halfH).ok, "no room about the hero: no map");
        {   // map_rotate 0: the big map from above, not turning, at the game's own angle - its up up, its right right (Serg 2026-12-03)
            float u, v;
            Apply(m, 0.0f, -1.0f, &u, &v);
            const float ux = (u - hu) * w / 1.04f, uy = (v - hv) * h;
            Apply(m, 1.0f, 0.0f, &u, &v);
            const float rx = (u - hu) * w / 1.04f, ry = (v - hv) * h;
            Check(std::fabs(ux) < 1e-2f * std::fabs(uy) && uy < 0.0f, "the big map, not turning: the picture's up is the map's up");
            Check(std::fabs(ry) < 1e-2f * std::fabs(rx) && rx > 0.0f, "the big map, not turning: the picture's right is the map's right");
        }
    }
    {   // [hud] map_rotate_flat: the corner map on the screen, round about the hero - the camera's way up, the circle on the hero's marker, round
        // in screen pixels (a 1920 x 1080 screen, the 640 x 400 box at 1.3 times its size), the map's own scale, all of it inside the box
        const float sw = 1920.0f, sh = 1080.0f, w = 640.0f, h = 400.0f, z = 1.3f;
        const float box[4] = {40.0f / sw, 50.0f / sh, (40.0f + w * z) / sw, (50.0f + h * z) / sh};
        Check(!RoundOnScreen(For(false, false, true, 0.0f), box, w, h).ok, "flat round: no turn, nothing");
        const float noBox[4] = {0.2f, 0.2f, 0.2f, 0.5f};
        Check(!RoundOnScreen(For(false, true, true, 0.0f), noBox, w, h).ok, "flat round: a box with no width, nothing");
        Check(!RoundOnScreen(For(false, true, true, 0.0f), box, 0.0f, h).ok, "flat round: no share, nothing");
        const Round n = RoundOnScreen(For(false, true, false, 0.0f), box, w, h);
        Check(n.ok && !For(false, true, false, 0.0f).turning, "flat round, no heading yet: from above, the game's up up");
        int badUp = 0, badIn = 0, badRound = 0;
        for (int deg = -180; deg < 180; deg += 15) {
            const float b = (float)deg * kPi / 180.0f;
            const Round r = RoundOnScreen(For(false, true, true, b), box, w, h);
            if (!r.ok) { ++badUp; continue; }
            const float hx = box[0] + 0.5f * (box[2] - box[0]), hy = box[1] + (0.5f - mapdir::kMarkerUp) * (box[3] - box[1]);
            if (!Near(r.centre[0], hx, 1e-5f) || !Near(r.centre[1], hy, 1e-5f)) ++badUp;
            if (!Near(r.radius[0] * sw, r.radius[1] * sh, 0.01f)) ++badRound;   // round in pixels
            float u, v;
            if (!RoundAt(r, r.centre[0], r.centre[1] - 0.5f * r.radius[1], &u, &v)) { ++badUp; continue; }   // halfway up the screen's circle
            const mapdir::Dir want = mapdir::ToMap(mapdir::Dir{std::sin(b), std::cos(b), true});
            const float x = (u - r.map.hero[0]) * w, y = (v - r.map.hero[1]) * h, l = std::sqrt(x * x + y * y);
            if (!(l > 0.0f) || !Near(x / l, want.x, 2e-3f) || !Near(y / l, want.y, 2e-3f)) ++badUp;
            for (int a = 0; a < 360; a += 5) {   // the circle's edge: inside the share
                const float ca = std::cos((float)a * kPi / 180.0f), sa = std::sin((float)a * kPi / 180.0f);
                if (!RoundAt(r, r.centre[0] + 0.999f * r.radius[0] * ca, r.centre[1] + 0.999f * r.radius[1] * sa, &u, &v) ||
                    u < 0.0f || u > 1.0f || v < 0.0f || v > 1.0f) ++badIn;
            }
            float u2, v2;
            if (RoundAt(r, r.centre[0] + 1.01f * r.radius[0], r.centre[1], &u2, &v2)) ++badIn;   // past the edge: nothing
        }
        Check(badUp == 0, "flat round: the camera's way is up on the screen, about the hero's marker");
        Check(badIn == 0, "flat round: the circle reads only the share, nothing past its edge");
        Check(badRound == 0, "flat round: round in screen pixels");
        // the map's own scale: a tile's area on the screen as on the game's map (the view from above keeps the iso's area, det = 1)
        const Round r = RoundOnScreen(For(false, true, true, 0.7f), box, w, h);
        const float det = (r.map.m[0] * w) * (r.map.m[3] * h) - (r.map.m[1] * w) * (r.map.m[2] * h);   // share px per q, squared
        const float qPx = r.radius[0] * sw / z;                                                             // share px per q on the screen
        Check(Near(std::fabs(det), qPx * qPx, 0.5f), "flat round: the map at its own scale");
    }
    {   // [hud] map_rotate_flat's gate: flat F2 / F3 and VR F2 / F3 with the map in the picture; F4 named as F4 whatever the camera (Serg's
        // 0.199.7 logs: VR F4 all session, the start's "our camera off" read as the reason)
        Check(FlatGate(true, true, 0, 2, true, true) == FlatWhy::On && FlatGate(true, true, 0, 3, true, true) == FlatWhy::On, "gate: flat F2, F3 on");
        Check(FlatGate(true, true, 1, 2, true, true) == FlatWhy::On, "gate: VR F2 with the map in the picture on");
        Check(FlatGate(true, true, 1, 2, true, false) == FlatWhy::MapOutOfPicture, "gate: VR F2 with the map hung in the room");
        Check(FlatGate(true, true, 1, 4, false, true) == FlatWhy::F4 && FlatGate(true, false, 1, 4, true, false) == FlatWhy::F4, "gate: VR F4 is F4");
        Check(FlatGate(true, true, 0, 1, false, true) == FlatWhy::F1 && FlatGate(true, true, 1, 1, true, true) == FlatWhy::F1, "gate: F1 never");
        Check(FlatGate(true, true, 1, 3, true, true) == FlatWhy::OnFloor && FlatTurns(FlatWhy::OnFloor), "gate: VR F3, the floor: turned by the head");
        Check(FlatGate(true, true, 1, 3, true, false) == FlatWhy::MapOutOfPicture, "gate: VR F3 with the map hung in the room");
        Check(!FlatTurns(FlatWhy::F1) && !FlatTurns(FlatWhy::F4) && FlatTurns(FlatWhy::On), "gate: F1, F4 never turn");
        Check(FlatGate(true, true, 0, 2, false, true) == FlatWhy::CameraOff && FlatGate(true, false, 0, 2, true, true) == FlatWhy::NotInGame, "gate: camera off, menus");
        Check(FlatGate(false, true, 0, 2, true, true) == FlatWhy::KeyOff, "gate: the key off");
        for (int w = 0; w <= (int)FlatWhy::MapOutOfPicture; ++w) Check(FlatWhyText((FlatWhy)w)[0] != '?', "gate: every reason has its text");
    }
    {   // a bad box or stretch: no map, or a clamped one
        Check(!MapFor(For(true, false, true, 0.0f), 0.0f, H, 1.0f).ok, "no width: no map");
        Check(MapFor(For(true, false, true, 0.0f), W, H, NAN).ok, "a stretch that is not a number: taken as 1");
    }
    {   // [hud] map_compass_flat: the strip over the round map on the screen - as wide as the circle, its window's shape in screen pixels, over
        // the circle with a gap, under it when the circle is near the screen's top (the game's corner map), its window from the bearing
        const float sw = 1920.0f, sh = 1080.0f, w = 640.0f, h = 400.0f;
        const float low[4] = {1240.0f / sw, 400.0f / sh, 1880.0f / sw, 800.0f / sh}, top[4] = {1240.0f / sw, 10.0f / sh, 1880.0f / sw, 410.0f / sh};
        const Round r = RoundOnScreen(For(false, true, true, 1.0f), low, w, h);
        const CompassPlace c = CompassOnScreen(r, 1.0f);
        Check(c.ok && !c.below, "compass: room above: over the circle");
        Check(Near(c.box[0], r.centre[0] - r.radius[0], 1e-5f) && Near(c.box[2], r.centre[0] + r.radius[0], 1e-5f), "compass: as wide as the circle");
        const float pw = (c.box[2] - c.box[0]) * sw, ph = (c.box[3] - c.box[1]) * sh;
        Check(Near(ph / pw, (float)kStripH / (float)kWindow, 2e-3f), "compass: the window's shape in screen pixels");
        Check(c.box[3] < r.centre[1] - r.radius[1] && c.box[1] >= 0.0f, "compass: above the circle, a gap between, on the screen");
        Check(Near(c.crop, (float)Crop(1.0f) / (float)kAtlasW, 1e-6f) && c.crop + (float)kWindow / (float)kAtlasW <= 1.0f, "compass: the window from the bearing, inside the picture");
        const Round rt = RoundOnScreen(For(false, true, true, 0.0f), top, w, h);
        const CompassPlace ct = CompassOnScreen(rt, 0.0f);
        Check(ct.ok && ct.below && ct.box[1] > rt.centre[1] + rt.radius[1] && ct.box[3] <= 1.0f, "compass: the corner map at the top: under the circle");
        Check(!CompassOnScreen(Round{}, 0.0f).ok, "compass: no circle, no strip");
        // its looks (CompassStyle): none, the strip, thin (the letters' rows only), a ring of letters inside the circle's rim
        Check(!CompassOnScreen(r, 1.0f, CompassStyle::None).ok, "compass: none - nothing");
        Check(c.style == (int)CompassStyle::Strip && Near(c.bearing, 1.0f, 1e-6f), "compass: the strip by default, its bearing kept");
        const CompassPlace thin = CompassOnScreen(r, 1.0f, CompassStyle::Thin);
        const float tw = (thin.box[2] - thin.box[0]) * sw, th = (thin.box[3] - thin.box[1]) * sh;
        Check(thin.ok && Near(th / tw, (float)kThinRows / (float)kWindow, 2e-3f) && th < 0.75f * ph, "compass: thin - the letters' rows at the same scale, under 3/4 as tall");
        Check(thin.box[3] < r.centre[1] - r.radius[1] && Near(thin.box[0], c.box[0], 1e-6f), "compass: thin - over the circle, as wide");
        const CompassPlace ring = CompassOnScreen(r, 1.0f, CompassStyle::Ring);
        Check(ring.ok && Near(ring.box[1], r.centre[1] - r.radius[1], 1e-6f) && Near(ring.box[3], r.centre[1] + r.radius[1], 1e-6f), "compass: ring - the circle's square");
        Check(kThinTop <= 20 && kThinTop + kThinRows >= 85 && kThinTop + kThinRows <= kStripH, "compass: thin's rows hold the letters and ticks, inside the strip");
        Check(StyleOf(0) == CompassStyle::None && StyleOf(3) == CompassStyle::Ring && StyleOf(9) == CompassStyle::None, "compass: the ini's number as a look");
        float qx = 0.0f, qy = 0.0f;
        RingLabel(0, 0.0f, &qx, &qy);
        Check(Near(qx, 0.0f, 1e-5f) && Near(qy, -kRingAt, 1e-5f), "ring: looking north, N at the top");
        RingLabel(2, kTau / 4.0f, &qx, &qy);
        Check(Near(qx, 0.0f, 1e-5f) && Near(qy, -kRingAt, 1e-5f), "ring: looking east, E at the top");
        RingLabel(0, kTau / 4.0f, &qx, &qy);
        Check(Near(qx, -kRingAt, 1e-5f) && Near(qy, 0.0f, 1e-5f), "ring: looking east, N on the left");
    }
    {   // the head's turn held while it looks down at the hand
        HeadHold k;
        Check(!k.Update(0.0f, -0.1f), "nothing known while looking straight down from the start");
        Check(k.Update(-1.0f, 0.0f) && Near(Deg(k.roomYaw), 90.0f), "level, looking along -x: 90 degrees");
        Check(k.Update(0.0f, -0.15f) && Near(Deg(k.roomYaw), 90.0f), "then straight down: the last turn held");
        Check(k.Update(0.0f, -0.5f) && Near(Deg(k.roomYaw), 0.0f), "level again along -z: 0");
    }
    {   // the compass: the window's middle is the bearing's label
        Check(Crop(0.0f) == 0, "north: the window from the strip's start");
        Check(StepAt(Crop(0.0f) + kWindow / 2) % 32 == 0, "north: N in the window's middle");
        Check(StepAt(Crop(kPi / 2) + kWindow / 2) % 32 == 8, "east: E (step 8) in the middle");
        Check(StepAt(Crop(-kPi / 2) + kWindow / 2) % 32 == 24, "west (as -90): W (step 24) in the middle");
        Check(StepAt(Crop(kPi) + kWindow / 2) % 32 == 16, "south: S in the middle");
        Check(Crop(kTau + 0.1f) == Crop(0.1f) && Crop(-kTau + 0.1f) == Crop(0.1f), "a turn more or less: the same window");
        Check(Crop(NAN) == 0, "not a number: north");
        for (int deg = -720; deg <= 720; deg += 7) {
            const int c = Crop((float)deg * kPi / 180.0f);
            if (c < 0 || c + kWindow > kAtlasW) { Check(false, "the window inside the strip"); break; }
        }
    }
    std::printf(g_fails ? "map_turn_test: %d failed\n" : "map_turn_test: all passed\n", g_fails);
    return g_fails ? 1 : 0;
}
