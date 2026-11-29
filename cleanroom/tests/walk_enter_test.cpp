// [input] walk_enter (vr/walk_enter.h): the target walked into - kinds, reach, heading; the hero's walking direction; the press machine - delay,
// one press held kHoldMs, no bounce back through what one came out of, nothing while not wanted; the room walk on a fake game memory.
#include "walk_enter.h"

#include <cstdio>
#include <cstring>
#include <map>

static int g_fail = 0;
static void Check(bool ok, const char* what) {
    if (!ok) { std::printf("FAIL: %s\n", what); ++g_fail; }
}

using namespace walkenter;

struct Memory {
    std::map<uintptr_t, uint8_t> bytes;
    template <class T> void Put(uintptr_t at, const T& v) {
        uint8_t b[sizeof(T)];
        std::memcpy(b, &v, sizeof v);
        for (size_t i = 0; i < sizeof v; ++i) bytes[at + i] = b[i];
    }
    template <class T> bool Get(uintptr_t at, T& v) const {
        uint8_t b[sizeof(T)];
        for (size_t i = 0; i < sizeof v; ++i) {
            const auto it = bytes.find(at + i);
            if (it == bytes.end()) return false;
            b[i] = it->second;
        }
        std::memcpy(&v, b, sizeof v);
        return true;
    }
};

static Candidate Cand(Kind k, float x, float y, uintptr_t unit) {
    Candidate c;
    c.kind = k;
    c.x = x;
    c.y = y;
    c.unit = unit;
    c.type = k == Kind::WarpTile ? kTileType : kObjectType;
    return c;
}

int main() {
    // ---- kinds ----
    Check(OfObjectKind(4) == Kind::Portal && OfObjectKind(5) == Kind::Waypoint && OfObjectKind(6) == Kind::WarpObject, "flat_pick_obj kinds 4 5 6");
    Check(OfObjectKind(1) == Kind::None && OfObjectKind(3) == Kind::None && OfObjectKind(0) == Kind::None, "a door, a chest, scenery: no target");
    {
        Options o;
        Check(Allowed(Kind::Portal, o) && Allowed(Kind::WarpTile, o) && Allowed(Kind::WarpObject, o) && !Allowed(Kind::Waypoint, o), "default: portals and warps, no waypoint");
        o.warps = false;
        Check(Allowed(Kind::Portal, o) && !Allowed(Kind::WarpTile, o) && !Allowed(Kind::WarpObject, o), "warps off: portals only");
        o.waypoints = true;
        Check(Allowed(Kind::Waypoint, o), "waypoints ticked");
    }

    // ---- Choose ----
    {
        Options o;   // radius 2
        const Candidate portal[1] = {Cand(Kind::Portal, 101.5f, 100.0f, 0xA)};
        Pick p = Choose(portal, 1, 100.0f, 100.0f, 1.0f, 0.0f, true, o);
        Check(p.index == 0 && std::fabs(p.dist - 1.5f) < 1e-4f, "a portal 1.5 cells ahead, walking at it: taken");
        Check(Choose(portal, 1, 100.0f, 100.0f, 1.0f, 0.9f, true, o).index == 0, "42 degrees off: taken");
        Check(Choose(portal, 1, 100.0f, 100.0f, 0.0f, 1.0f, true, o).index == -1, "walking past it (90 degrees): not taken");
        p = Choose(portal, 1, 100.0f, 100.0f, -1.0f, 0.0f, true, o);
        Check(p.index == -1 && p.inReach == 1, "walking away: not taken, but near");
        Check(Choose(portal, 1, 100.0f, 100.0f, 0.0f, 0.0f, false, o).index == -1, "no heading known: not taken");
        Check(Choose(portal, 1, 101.0f, 100.2f, 0.0f, 0.0f, false, o).index == 0, "standing on it: any heading");
        Check(Choose(portal, 1, 97.0f, 100.0f, 1.0f, 0.0f, true, o).index == -1, "4.5 cells away: not taken");
        p = Choose(portal, 1, 97.0f, 100.0f, 1.0f, 0.0f, true, o);
        Check(std::fabs(p.nearestAny - 4.5f) < 1e-4f && p.inReach == 0, "nearestAny: the distance");
        const Candidate tile[1] = {Cand(Kind::WarpTile, 103.0f, 100.0f, 0xB)};
        Check(Choose(tile, 1, 100.0f, 100.0f, 1.0f, 0.0f, true, o).index == 0, "a level warp 3 cells ahead: in its wider reach");
        Check(std::fabs(Choose(tile, 1, 100.0f, 100.0f, 1.0f, 0.0f, true, o).nearestAny - 1.5f) < 1e-4f, "a warp's nearestAny less its extra");
        o.warps = false;
        Check(Choose(tile, 1, 100.0f, 100.0f, 1.0f, 0.0f, true, o).index == -1, "warps off: the level warp not taken");
        Check(std::isinf(Choose(tile, 1, 100.0f, 100.0f, 1.0f, 0.0f, true, o).nearestAny), "warps off: it does not hold the re-arm either");
        o.warps = true;
        const Candidate wp[1] = {Cand(Kind::Waypoint, 101.0f, 100.0f, 0xC)};
        Check(Choose(wp, 1, 100.0f, 100.0f, 1.0f, 0.0f, true, o).index == -1, "a waypoint: not by default");
        o.waypoints = true;
        Check(Choose(wp, 1, 100.0f, 100.0f, 1.0f, 0.0f, true, o).index == 0, "a waypoint ticked: taken");
        o.waypoints = false;
        const Candidate two[2] = {Cand(Kind::Portal, 101.8f, 100.0f, 0xA), Cand(Kind::Portal, 101.0f, 100.3f, 0xD)};
        Check(Choose(two, 2, 100.0f, 100.0f, 1.0f, 0.0f, true, o).index == 1, "two ahead: the nearer");
        const Candidate bad[1] = {Cand(Kind::Portal, NAN, 100.0f, 0xA)};
        Check(Choose(bad, 1, 100.0f, 100.0f, 1.0f, 0.0f, true, o).index == -1, "a place not finite: skipped");
    }

    // ---- Heading ----
    {
        Heading h;
        float x = 0, y = 0;
        uint64_t t = 1000;
        h.Step(t, true, 50.0f, 50.0f);
        Check(!h.Dir(t, &x, &y), "one place: no direction yet");
        for (int i = 1; i <= 30; ++i) h.Step(t += 16, true, 50.0f + i * 0.05f, 50.0f);   // 3 cells / s along +x
        Check(h.Dir(t, &x, &y) && x > 0.0f && std::fabs(y) < 1e-4f && h.Moving(t), "walking +x: that way");
        for (int i = 0; i < 60; ++i) h.Step(t += 16, true, 51.5f, 50.0f);   // blocked
        Check(!h.Dir(t, &x, &y) && !h.Moving(t), "standing ~1 s: the direction gone");
        h.Step(t += 16, true, 51.5f, 50.0f);
        h.Step(t += 16, true, 900.0f, 50.0f);   // carried
        h.Step(t += 320, true, 900.0f, 50.0f);
        Check(!h.Dir(t, &x, &y), "a jump is no walk");
        h.Step(t += 16, false, 0.0f, 0.0f);
        Check(!h.Dir(t, &x, &y), "no place: nothing");
    }

    // ---- the machine ----
    {
        Machine m;
        In in;
        in.wanted = true; in.moving = true; in.areaGen = 1; in.heroOk = true; in.radius = 2.0f; in.delayMs = 150;
        in.heroX = 100.0f; in.heroY = 100.0f;
        uint64_t t = 1000;
        Out o;
        // at the start next to the portal (as after arriving through it): nothing until walked away
        in.unit = 0xA; in.accepted = true; in.nearestAny = 1.0f;
        for (int i = 0; i < 200; ++i) { in.now = t += 16; o = m.Step(in); Check(!o.press, "next to a portal at the start: nothing (no bounce)"); }
        Check(!m.armed(), "not armed while next to it");
        in.unit = 0; in.nearestAny = 3.5f;   // radius 2 + 1 re-arm = 3: beyond
        in.now = t += 16; m.Step(in);
        Check(m.armed(), "walked away: armed");
        // walking in: 150 ms, then the press
        in.unit = 0xA; in.nearestAny = 1.5f;
        in.now = t += 16; o = m.Step(in);
        Check(!o.press, "just near: not yet");
        in.now = t += 100; o = m.Step(in);
        Check(!o.press, "100 ms: not yet");
        in.now = t += 60; o = m.Step(in);
        Check(o.press == 0xA && o.started, "near 160 ms: A pressed on the portal");
        in.unit = 0;   // the hero walked on: the press still the portal's
        in.now = t += 100; o = m.Step(in);
        Check(o.press == 0xA && !o.started, "the press held");
        in.now = t += 200; o = m.Step(in);
        Check(!o.press && o.ended && !m.armed(), "after 250 ms let go, disarmed");
        in.unit = 0xA; in.nearestAny = 1.5f;
        for (int i = 0; i < 200; ++i) { in.now = t += 16; o = m.Step(in); Check(!o.press, "still next to it after the press: nothing again"); }
        // a new area: the press let go, nothing until settled and away
        in.unit = 0; in.nearestAny = 10.0f;
        in.now = t += 16; m.Step(in);
        Check(m.armed(), "away again: armed");
        in.unit = 0xA; in.nearestAny = 1.0f;
        in.now = t += 16; m.Step(in);
        in.now = t += 200; o = m.Step(in);
        Check(o.press == 0xA, "pressed again");
        in.areaGen = 2;
        in.heroX = 5000.0f; in.heroY = 9000.0f;
        in.now = t += 16; o = m.Step(in);
        Check(!o.press && o.ended && !m.armed(), "the area changed mid-press: let go, disarmed");
        in.unit = 0; in.nearestAny = 10.0f;
        in.now = t += 16; m.Step(in);
        Check(!m.armed(), "the new area not settled: not armed even away from everything");
        in.now = t += 1600; m.Step(in);
        Check(m.armed(), "settled and away: armed");
        // a jump of the place (Teleport) disarms too
        in.heroX = 5100.0f;
        in.now = t += 16; m.Step(in);
        Check(!m.armed(), "carried 100 cells: disarmed");
        in.now = t += 1600; m.Step(in);
        Check(m.armed(), "settled: armed");
        // not moving, not accepted, not wanted: nothing
        in.unit = 0xA; in.nearestAny = 1.0f; in.moving = false;
        for (int i = 0; i < 30; ++i) { in.now = t += 16; o = m.Step(in); Check(!o.press, "standing by a portal: nothing"); }
        in.moving = true; in.accepted = false;
        for (int i = 0; i < 30; ++i) { in.now = t += 16; o = m.Step(in); Check(!o.press, "the game's reach test says no: nothing"); }
        in.accepted = true; in.wanted = false;
        for (int i = 0; i < 30; ++i) { in.now = t += 16; o = m.Step(in); Check(!o.press, "not wanted (a menu, not F4): nothing"); }
        in.wanted = true;
        in.now = t += 16; m.Step(in);
        in.now = t += 200; o = m.Step(in);
        Check(o.press == 0xA, "all there again: pressed");
        in.wanted = false;
        in.now = t += 16; o = m.Step(in);
        Check(!o.press && o.ended, "wanted lost mid-press: let go at once");
        // the delay restarts on another target
        Machine m2;
        In b = in;
        b.wanted = true; b.unit = 0; b.nearestAny = 10.0f; b.areaGen = 1;
        t = 100000;
        b.now = t; m2.Step(b);
        b.now = t += 2000; m2.Step(b);
        Check(m2.armed(), "m2 armed");
        b.unit = 0xA; b.nearestAny = 1.0f;
        b.now = t += 16; m2.Step(b);
        b.now = t += 100; m2.Step(b);
        b.unit = 0xD;
        b.now = t += 100; o = m2.Step(b);
        Check(!o.press, "another target: its own delay");
        b.now = t += 160; o = m2.Step(b);
        Check(o.press == 0xD, "then the new one pressed");
    }

    // ---- Gather on a fake room ----
    // ---- Serg's cave exit (2026-11-30 log, 00:17:09 - 00:17:11): running at the exit warp's point, past it, pushing into the opening ----
    {
        // the hero's places every 250 ms relative to the warp's point (cells, from the log), then pushing with the stick held, not moving
        const float path[][2] = {{-0.7f, 8.6f}, {-1.6f, 10.4f}, {-0.8f, 7.3f}, {0.3f, 4.6f}, {0.6f, 2.9f}, {0.6f, 2.8f}, {0.4f, 1.9f}, {0.4f, 1.9f},
                                 {1.1f, -0.6f}, {1.0f, -0.7f}, {1.1f, -0.5f}};
        auto run = [&](bool keepOn) {
            const Candidate tile[1] = {Cand(Kind::WarpTile, 7642.0f, 5150.0f, 0xE)};
            Options o;
            Machine m;
            Heading h;
            In in;
            in.wanted = true; in.areaGen = 1; in.heroOk = true; in.accepted = true; in.radius = 2.0f; in.delayMs = 150;
            uint64_t t = 50000;
            // armed: far away first
            in.heroX = 7642.0f; in.heroY = 5170.0f; in.nearestAny = 18.5f; in.moving = true;
            in.now = t; m.Step(in);
            in.now = t += 2000; m.Step(in);
            bool pressed = false;
            float px = 7642.0f + path[0][0], py = 5150.0f + path[0][1];
            for (size_t k = 0; k + 1 < sizeof path / sizeof path[0]; ++k) {
                const float nx = 7642.0f + path[k + 1][0], ny = 5150.0f + path[k + 1][1];
                for (int f = 0; f < 16; ++f) {   // 250 ms in 16 ms frames, the place in between
                    const float a = (f + 1) / 16.0f, x = px + (nx - px) * a, y = py + (ny - py) * a;
                    t += 16;
                    h.Step(t, true, x, y);
                    float dx = 0, dy = 0;
                    bool have = h.Dir(t, &dx, &dy);
                    if (!have) { dx = 0.0f; dy = -1.0f; have = true; }   // pushing: the stick / head forward (down the grid's y, as he ran)
                    const Pick p = Choose(tile, 1, x, y, dx, dy, have, o, keepOn ? m.nearUnit() : 0);
                    in.now = t; in.heroX = x; in.heroY = y; in.moving = true;   // the stick held all along
                    in.unit = p.index >= 0 ? tile[p.index].unit : 0;
                    in.nearestAny = p.nearestAny;
                    pressed |= m.Step(in).press == 0xE;
                }
                px = nx; py = ny;
            }
            return pressed;
        };
        Check(run(true), "the cave exit walked past into its opening: the warp kept, pressed");
        // heading at it only 100 ms (under the 150 ms delay), then pushing past its point: pressed only by the keep
        auto brief = [&](bool keepOn) {
            const Candidate tile[1] = {Cand(Kind::WarpTile, 100.0f, 100.0f, 0xE)};
            Options o;
            Machine m;
            In in;
            in.wanted = true; in.areaGen = 1; in.heroOk = true; in.accepted = true; in.moving = true; in.radius = 2.0f; in.delayMs = 150;
            uint64_t t = 1000;
            in.heroX = 100.0f; in.heroY = 112.0f; in.nearestAny = 10.5f;   // (under a carried jump from the first place below)
            in.now = t; m.Step(in);
            in.now = t += 2000; m.Step(in);
            bool pressed = false;
            for (int f = 0; f < 60; ++f) {
                t += 16;
                const bool at = f < 6;   // 96 ms at it (2 cells ahead), then 1.2 cells past it, pushing on
                const float x = at ? 100.4f : 101.0f, y = at ? 101.9f : 99.4f;
                const Pick p = Choose(tile, 1, x, y, 0.0f, -1.0f, true, o, keepOn ? m.nearUnit() : 0);
                in.now = t; in.heroX = x; in.heroY = y;
                in.unit = p.index >= 0 ? tile[p.index].unit : 0;
                in.nearestAny = p.nearestAny;
                pressed |= m.Step(in).press == 0xE;
            }
            return pressed;
        };
        Check(brief(true), "100 ms at it, then pushing past its point: pressed (kept)");
        Check(!brief(false), "the same without the keep: missed (the 2026-11-30 cave exit)");
        // a portal is not kept: walked past at 1.5 cells, no press
        const Candidate portal[1] = {Cand(Kind::Portal, 100.0f, 100.0f, 0xA)};
        Options o;
        Pick p = Choose(portal, 1, 100.8f, 101.4f, 0.0f, -1.0f, true, o, 0xA);
        Check(p.index == 0 && !p.kept, "a portal ahead: taken, not by the keep");
        p = Choose(portal, 1, 101.5f, 99.6f, 0.0f, -1.0f, true, o, 0xA);
        Check(p.index == -1 && p.nearIndex == 0 && p.nearCos < 0.5f, "a portal beside / behind: not kept (no walk-by)");
        const Candidate tile[1] = {Cand(Kind::WarpTile, 100.0f, 100.0f, 0xE)};
        p = Choose(tile, 1, 101.0f, 99.4f, 0.0f, -1.0f, true, o, 0xE);
        Check(p.index == 0 && p.kept, "a level warp behind, its delay running: kept");
        Check(Choose(tile, 1, 101.0f, 99.4f, 0.0f, -1.0f, true, o, 0).index == -1, "... not without the keep");
        Check(Choose(tile, 1, 104.0f, 99.4f, 0.0f, -1.0f, true, o, 0xE).index == -1, "kept only within its reach");
    }

    // ---- the flat click ----
    {
        Click k;
        uint64_t t = 5000;
        ClickOut o = k.Step(t, true, 1, false, false);
        Check(!o.force && !o.down && !k.unit(), "idle: nothing");
        k.Start(t, 0xB, 110.0f, 100.0f, 1);
        Check(k.unit() == 0xB && k.stage() == Click::Stage::Aim, "started: aiming, its unit answered");
        o = k.Step(t += 16, true, 1, false, false);
        Check(o.force && o.x == 110.0f && o.y == 100.0f && !o.down, "aim: the point on the target, no click without hover");
        o = k.Step(t += 16, true, 1, true, false);
        Check(o.down && o.clicked && o.force && k.stage() == Click::Stage::Down, "the game's hover on it: down");
        k.Start(t, 0xC, 1.0f, 1.0f, 1);
        Check(k.unit() == 0xB, "a start while down: ignored");
        o = k.Step(t += 30, true, 1, true, false);
        Check(!o.up && o.force, "held 30 ms");
        o = k.Step(t += 40, true, 1, true, false);
        Check(o.up && !o.force && k.stage() == Click::Stage::Idle && !k.unit(), "60 ms: up, done");
        // the lookup hooked: no hover needed, a couple of frames for the point
        k.Start(t, 0xB, 110.0f, 100.0f, 1);
        o = k.Step(t += 16, true, 1, false, true);
        Check(!o.down, "answered, 16 ms: the point first");
        o = k.Step(t += 30, true, 1, false, true);
        Check(o.down, "answered, 46 ms: down");
        o = k.Step(t += 16, false, 1, false, true);
        Check(o.up && !o.force && k.stage() == Click::Stage::Idle, "not wanted mid-press: up at once");
        // no hover in time: given up
        k.Start(t, 0xB, 110.0f, 100.0f, 1);
        bool gaveUp = false, anyDown = false;
        for (int i = 0; i < 40; ++i) { o = k.Step(t += 16, true, 1, false, false); anyDown |= o.down; }
        Check(!gaveUp && k.stage() == Click::Stage::Aim, "640 ms without hover: still aiming");
        for (int i = 0; i < 10; ++i) { o = k.Step(t += 16, true, 1, false, false); gaveUp |= o.gaveUp; anyDown |= o.down || o.up; }
        Check(gaveUp && !anyDown && k.stage() == Click::Stage::Idle, "no hover in 700 ms: no click");
        // a new area while aiming / pressed
        k.Start(t, 0xB, 110.0f, 100.0f, 1);
        o = k.Step(t += 16, true, 2, true, false);
        Check(!o.down && !o.force && k.stage() == Click::Stage::Idle, "a new area while aiming: cancelled");
        k.Start(t, 0xB, 110.0f, 100.0f, 2);
        k.Step(t += 16, true, 2, true, false);
        o = k.Step(t += 16, true, 3, true, false);
        Check(o.up && k.stage() == Click::Stage::Idle, "a new area while down: up");
        k.Start(t, 0, 1.0f, 1.0f, 3);
        Check(k.stage() == Click::Stage::Idle, "no unit: no start");
    }

    {
        constexpr uintptr_t kPlayer = 0x100000, kPath = 0x110000, kRoom = 0x120000, kRoom2 = 0x125000, kNear = 0x130000;
        constexpr uintptr_t kPortal = 0x140000, kChest = 0x141000, kTile = 0x142000, kMon = 0x143000, kForeign = 0x144000, kPortal2 = 0x145000;
        Memory m;
        const uint32_t hero[4] = {0, 1, 7, 2};
        m.Put(kPlayer, hero);
        m.Put(kPlayer + 0x38, kPath);
        const uint32_t xy[2] = {(100u << 16) | 0x8000, 100u << 16};   // 100.5, 100
        m.Put(kPath, xy);
        m.Put(kPath + 0x20, kRoom);
        m.Put(kRoom, kNear);
        m.Put(kRoom + 0x40, uint32_t(2));
        m.Put(kNear, kRoom2);
        m.Put(kNear + 8, kRoom);   // itself among its neighbours: walked once
        auto unit = [&](uintptr_t at, uint32_t type, uint32_t cls, uint32_t id, uintptr_t next, uintptr_t owner, uint32_t x, uint32_t y) {
            const uint32_t h[3] = {type, cls, id};
            m.Put(at, h);
            m.Put(at + 0x160, next);
            m.Put(at + 0x38, at + 0x800);
            m.Put(at + 0x800, owner);
            const uint32_t p[2] = {x, y};
            m.Put(at + 0x800 + 0x10, p);
        };
        m.Put(kRoom + 0xA8, kMon);
        unit(kMon, 1, 5, 1, kChest, kRoom, 101, 100);         // a monster: skipped
        unit(kChest, 2, 5, 2, kPortal, kRoom, 102, 100);      // an object of no kind: skipped
        unit(kPortal, 2, 298, 3, kForeign, kRoom, 103, 101);  // the Arcane portal
        unit(kForeign, 2, 59, 4, uintptr_t(0), kRoom2, 90, 90);   // in this room's list but owned by the other: skipped here
        m.Put(kRoom2 + 0xA8, kTile);
        unit(kTile, 5, 57, 5, kPortal2, kRoom2, 110, 100);   // a level warp
        unit(kPortal2, 2, 59, 6, kPortal2, kRoom2, 104, 104);   // a self-linked last unit: the walk stops
        auto classify = [](uint32_t type, uint32_t cls) {
            if (type == kTileType) return Kind::WarpTile;
            return cls == 298 || cls == 59 ? Kind::Portal : Kind::None;
        };
        Candidate c[8];
        float hx = 0, hy = 0;
        const int n = Gather(kPlayer, [&](uintptr_t at, auto& v) { return m.Get(at, v); }, classify, c, 8, &hx, &hy);
        Check(std::fabs(hx - 100.5f) < 1e-4f && hy == 100.0f, "the hero's place 16.16");
        Check(n == 3, "three targets: the portal, the warp, the other portal");
        Check(n >= 1 && c[0].unit == kPortal && c[0].kind == Kind::Portal && c[0].cls == 298 && c[0].x == 103.5f && c[0].y == 101.5f, "the Arcane portal, its cell's middle");
        Check(n >= 2 && c[1].unit == kTile && c[1].kind == Kind::WarpTile && c[1].x == 110.0f && c[1].y == 100.0f, "the level warp on its point");
        Check(n >= 3 && c[2].unit == kPortal2, "the last one");
        Check(Gather(kPlayer, [&](uintptr_t at, auto& v) { return m.Get(at, v); }, classify, c, 1, &hx, &hy) == 1, "the cap holds");
        Memory empty;
        Check(Gather(kPlayer, [&](uintptr_t at, auto& v) { return empty.Get(at, v); }, classify, c, 8, &hx, &hy) == 0, "nothing readable: none");
        Memory mon = m;
        const uint32_t notHero[4] = {1, 1, 7, 2};
        mon.Put(kPlayer, notHero);
        Check(Gather(kPlayer, [&](uintptr_t at, auto& v) { return mon.Get(at, v); }, classify, c, 8, &hx, &hy) == 0, "not a player unit: none");
    }

    if (g_fail) { std::printf("walk_enter_test: %d FAILED\n", g_fail); return 1; }
    std::printf("walk_enter_test: all passed\n");
    return 0;
}
