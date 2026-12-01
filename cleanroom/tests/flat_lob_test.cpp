// flat_lob_test - [input] flat_potion_arc, the pure part (vr/flat_lob.h): a throwing potion in flat F2 / F3 aimed with VR's arc and circle - the lob along
// the look (F3), the ground under the crosshair held to the cap (F2), a hostile monster on the way or under the crosshair, the game's point.
#include <cmath>
#include <cstdio>

#include "../../vr/flat_lob.h"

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

using namespace flatlob;

bool Near(float a, float b, float tol) { return std::fabs(a - b) <= tol; }

constexpr float kUpm = 3.2f;        // world units a metre
constexpr float kEyeM = 1.7f;
constexpr float kHeroX = 100.0f, kHeroZ = 200.0f;   // the hero's cell, on base ground: drawn at (200, 0, 400)

// F3: the eye over the hero, looking along the heading `yawDeg` (0 = +x), `pitchDeg` up.
In F3(float pitchDeg, float yawDeg = 0.0f) {
    In in;
    in.feet[0] = kHeroX * 2.0f; in.feet[1] = 0.0f; in.feet[2] = kHeroZ * 2.0f;
    in.o[0] = in.feet[0]; in.o[1] = kEyeM * kUpm; in.o[2] = in.feet[2];
    const float p = pitchDeg * 0.0174532925f, y = yawDeg * 0.0174532925f;
    in.d[0] = std::cos(p) * std::cos(y); in.d[1] = std::sin(p); in.d[2] = std::cos(p) * std::sin(y);
    in.upm = kUpm;
    return in;
}

flatbody::Cap Monster(float cellX, float cellZ, uint32_t id) {
    flatbody::Cap c;
    c.x = cellX * 2.0f; c.z = cellZ * 2.0f; c.floorY = 0.0f; c.height = 7.0f; c.radius = 2.0f; c.body = true; c.id = id;
    return c;
}

void TestReach() {
    const float h = 1.45f * kUpm;
    const float k = ReachFor(50.0f, h);
    EXPECT(Near(LandDistance(std::tan(kCapAtDeg * 0.0174532925f), k, h), 50.0f, 0.01f), "the reach lands 30 degrees up at 50 units (K %.2f)", k);
    EXPECT(LandDistance(0.0f, k, h) > 0.0f && LandDistance(0.0f, k, 0.0f) == 0.0f, "level from a height lands out; level from the ground at the feet");
    EXPECT(LandDistance(0.3f, -1.0f, h) == 0.0f && LandDistance(NAN, k, h) == 0.0f, "no reach or no slope: nothing");
}

void TestLob() {
    const float pitches[] = {-80.0f, -30.0f, -10.0f, 0.0f, 10.0f, 20.0f, 30.0f};
    float last = -1.0f;
    for (const float p : pitches) {
        const Aim a = Make(F3(p));
        EXPECT(a.ok && a.how == How::Lob, "pitch %.0f: a lob", p);
        EXPECT(a.cells >= last - 1e-3f, "pitch %.0f: %.2f cells, not nearer than the lower look's %.2f", p, a.cells, last);
        EXPECT(a.cells >= kMinCells - 1e-3f && a.cells <= kDefaultMaxCells + 1e-3f, "pitch %.0f: %.2f cells within [2, 25]", p, a.cells);
        EXPECT(Near(a.cellZ, kHeroZ, 1e-3f) && a.cellX > kHeroX, "pitch %.0f: straight ahead along +x (%.2f, %.2f)", p, a.cellX, a.cellZ);
        last = a.cells;
    }
    const Aim level = Make(F3(0.0f)), down = Make(F3(-30.0f)), up = Make(F3(30.0f)), steep = Make(F3(-80.0f));
    std::printf("  lob, cap 25: -80 deg %.1f, -30 deg %.1f, level %.1f, 30 deg %.1f cells\n", steep.cells, down.cells, level.cells, up.cells);
    EXPECT(level.cells > 8.0f && level.cells < 13.0f, "level is about 40 %% of the cap: %.2f", level.cells);
    EXPECT(down.cells > 2.0f && down.cells < 5.0f, "30 degrees down lands near: %.2f", down.cells);
    EXPECT(Near(up.cells, kDefaultMaxCells, 0.05f), "30 degrees up lands at the cap: %.2f", up.cells);
    EXPECT(Near(steep.cells, kMinCells, 1e-3f), "straight down: the nearest, %.2f", steep.cells);
    const Aim sky = Make(F3(45.0f)), zenith = Make(F3(89.0f));
    EXPECT(sky.ok && Near(sky.cells, kDefaultMaxCells, 1e-3f) && sky.arc.capped, "45 degrees up: the cap holds it (%.2f)", sky.cells);
    EXPECT(zenith.ok && zenith.cells >= kMinCells - 1e-3f && zenith.cells <= kDefaultMaxCells + 1e-3f, "straight up keeps a heading: %.2f", zenith.cells);
    // the arc: from below the eye, down on the circle, which is the game's cell drawn on the hero's ground
    EXPECT(Near(level.arc.pts[0].y, (kEyeM - kBelowEyeM) * kUpm, 1e-3f) && Near(level.arc.pts[0].x, 200.0f, 1e-3f), "it leaves below the eye");
    const pointcast::V3 e = level.arc.pts[pointcast::kArcPoints - 1];
    EXPECT(Near(e.y, 0.0f, 1e-3f) && Near(e.x, level.cellX * 2.0f, 1e-2f) && Near(level.ring[0], e.x, 1e-3f), "it ends on the circle at the cell");
    EXPECT(Near(level.arc.land.x, e.x - 200.0f, 1e-3f) && Near(level.arc.land.z, 0.0f, 1e-3f), "the circle against the hero");
    float top = -1e9f;
    for (int i = 0; i < level.arc.n; ++i) top = std::max(top, level.arc.pts[i].y);
    EXPECT(Near(top, level.arc.pts[0].y, 1e-3f), "level: it only falls");
    const Aim cap48 = [] { In in = F3(30.0f); in.maxCells = 99.0f; return Make(in); }();
    EXPECT(Near(cap48.cells, kHardMaxCells, 0.05f), "an ini cap past 48 is 48: %.2f", cap48.cells);
}

void TestSquare() {
    // the game refuses a point 50 cells off on either axis: every heading, every look, the hard cap
    int bad = 0;
    for (int yaw = 0; yaw < 360; yaw += 7)
        for (int p = -85; p <= 85; p += 5) {
            In in = F3((float)p, (float)yaw);
            in.maxCells = kHardMaxCells;
            const Aim a = Make(in);
            if (!a.ok || std::fabs(a.cellX - kHeroX) > 49.0f || std::fabs(a.cellZ - kHeroZ) > 49.0f) ++bad;
        }
    EXPECT(bad == 0, "%d points outside the game's square", bad);
}

void TestOnTheWay() {
    flatbody::Cap caps[1] = {Monster(106.0f, 200.0f, 77)};
    In in = F3(0.0f);
    in.caps = caps;
    in.n = 1;
    in.aimEnemy = false;   // (a level look's crosshair is on these bodies: TestEnemy has that)
    const Aim free = Make(F3(0.0f));
    const Aim a = Make(in);
    EXPECT(a.ok && a.how == How::OnTheWay && a.monster == 77, "a monster 6 cells ahead stops a level lob (how %s)", HowName(a.how));
    EXPECT(Near(a.cellX, 106.0f, 1e-3f) && Near(a.cellZ, 200.0f, 1e-3f), "the game's point is its cell (%.2f, %.2f)", a.cellX, a.cellZ);
    EXPECT(Near(a.ring[0], 212.0f, 1e-3f) && Near(a.ring[1], 0.0f, 1e-3f), "the circle under it");
    const pointcast::V3 e = a.arc.pts[a.arc.n - 1];
    EXPECT(e.x < 212.0f && e.x > 207.0f && e.y > 0.0f, "the arc ends on its body, in the air (%.2f, %.2f)", e.x, e.y);
    EXPECT(free.cells > 8.0f, "without it the lob goes on (%.2f)", free.cells);
    caps[0].owned = true;
    EXPECT(Make(in).how == How::Lob, "a hireling or a summon: it flies past");
    caps[0].owned = false;
    caps[0].npc = true;
    EXPECT(Make(in).how == How::Lob, "an NPC: it flies past");
    caps[0].npc = false;
    caps[0].body = false;
    EXPECT(Make(in).how == How::Lob, "an object: it flies past");
    caps[0] = Monster(100.0f, 206.0f, 78);
    EXPECT(Make(in).how == How::Lob, "a monster beside the line: nothing");
    caps[0] = Monster(116.0f, 200.0f, 79);
    EXPECT(Make(in).how == How::Lob, "a monster past the landing: nothing");
    // two on the line: the nearer
    flatbody::Cap two[2] = {Monster(108.0f, 200.0f, 1), Monster(104.0f, 200.0f, 2)};
    in.caps = two;
    in.n = 2;
    EXPECT(Make(in).monster == 2, "two on the way: the nearer stops it");
}

void TestEnemy() {
    flatbody::Cap caps[1] = {Monster(115.0f, 200.0f, 5)};
    // the crosshair on its chest: from the eye to (230, 3, 400)
    In in = F3(0.0f);
    const float dx = 30.0f, dy = 3.0f - in.o[1], l = std::hypot(dx, dy);
    in.d[0] = dx / l; in.d[1] = dy / l; in.d[2] = 0.0f;
    in.caps = caps;
    in.n = 1;
    const Aim a = Make(in);
    EXPECT(a.ok && a.how == How::Enemy && a.monster == 5, "the crosshair on a monster 15 cells out: at it (how %s)", HowName(a.how));
    EXPECT(Near(a.cellX, 115.0f, 1e-3f) && Near(a.cellZ, 200.0f, 1e-3f), "its cell (%.2f, %.2f)", a.cellX, a.cellZ);
    const pointcast::V3 e = a.arc.pts[a.arc.n - 1];
    EXPECT(e.x > 225.0f && e.x < 231.0f && e.y > 1.0f, "the arc ends on its body (%.2f, %.2f)", e.x, e.y);
    float top = -1e9f;
    for (int i = 0; i < a.arc.n; ++i) top = std::max(top, a.arc.pts[i].y);
    EXPECT(top > a.arc.pts[0].y + 1.0f, "it rises on the way (top %.2f)", top);
    in.aimEnemy = false;
    EXPECT(Make(in).how == How::Lob, "flat_potion_aim_enemy off: the lob");
    in.aimEnemy = true;
    caps[0].owned = true;
    EXPECT(Make(in).how == How::Lob, "a hireling under the crosshair: the lob");
    caps[0] = Monster(130.0f, 200.0f, 6);   // 30 cells: past the cap
    {
        In far = F3(0.0f);
        const float fx = 60.0f, fy = 3.0f - far.o[1], fl = std::hypot(fx, fy);
        far.d[0] = fx / fl; far.d[1] = fy / fl; far.d[2] = 0.0f;
        far.caps = caps;
        far.n = 1;
        EXPECT(Make(far).how == How::Lob, "a monster past the cap under the crosshair: the lob");
    }
    // a monster in front of the aimed one stops it first
    flatbody::Cap two[2] = {Monster(115.0f, 200.0f, 5), Monster(107.0f, 200.0f, 9)};
    in.caps = two;
    in.n = 2;
    two[1].height = 9.0f;
    const Aim b = Make(in);
    EXPECT(b.monster == 9 || b.monster == 5, "two in line: one of them (%u)", b.monster);
}

void TestThird() {
    In in;
    in.third = true;
    in.feet[0] = 200.0f; in.feet[1] = 0.0f; in.feet[2] = 400.0f;
    in.o[0] = 180.0f; in.o[1] = 20.0f; in.o[2] = 400.0f;   // the camera behind and above
    in.upm = kUpm;
    in.floor = true;
    in.floorAt[0] = 220.0f; in.floorAt[1] = 0.0f; in.floorAt[2] = 410.0f;   // cell (110, 205)
    for (int i = 0; i < 3; ++i) in.d[i] = in.floorAt[i] - in.o[i];
    const float l = std::sqrt(in.d[0] * in.d[0] + in.d[1] * in.d[1] + in.d[2] * in.d[2]);
    for (float& v : in.d) v /= l;
    Aim a = Make(in);
    EXPECT(a.ok && a.how == How::Ground && Near(a.cellX, 110.0f, 1e-3f) && Near(a.cellZ, 205.0f, 1e-3f), "F2: the ground under the crosshair (%.2f, %.2f)",
           a.cellX, a.cellZ);
    EXPECT(Near(a.arc.pts[0].y, kChestM * kUpm, 1e-3f), "F2: it leaves from the chest");
    // raised ground 3.1 up, drawn sheared: still its cell
    in.floorAt[0] = 220.0f + 3.1f * kShear; in.floorAt[1] = 3.1f; in.floorAt[2] = 400.0f + 3.1f * kShear;
    a = Make(in);
    EXPECT(Near(a.cellX, 110.0f, 1e-3f) && Near(a.cellZ, 200.0f, 1e-3f) && Near(a.ring[1], 3.1f, 1e-3f), "F2: a raised floor's cell (%.2f, %.2f)", a.cellX, a.cellZ);
    // far: held to the cap along its heading
    in.floorAt[0] = 320.0f; in.floorAt[1] = 0.0f; in.floorAt[2] = 400.0f;   // 60 cells
    a = Make(in);
    EXPECT(a.how == How::Ground && Near(a.cells, kDefaultMaxCells, 1e-3f) && a.arc.capped && Near(a.cellZ, 200.0f, 1e-3f), "F2: 60 cells held to 25 (%.2f)", a.cells);
    // the sky
    in.floor = false;
    in.d[0] = 0.9f; in.d[1] = 0.4359f; in.d[2] = 0.0f;
    a = Make(in);
    EXPECT(a.how == How::Sky && Near(a.cells, kDefaultMaxCells, 1e-3f), "F2, the sky: the cap along the look (%.2f)", a.cells);
    // a monster on the way to the ground point
    in.floor = true;
    in.floorAt[0] = 230.0f; in.floorAt[1] = 0.0f; in.floorAt[2] = 400.0f;   // 15 cells ahead
    in.d[0] = 50.0f; in.d[1] = -20.0f; in.d[2] = 0.0f;
    const float dl = std::hypot(in.d[0], in.d[1]);
    in.d[0] /= dl; in.d[1] /= dl;
    flatbody::Cap caps[1] = {Monster(108.0f, 200.0f, 3)};
    caps[0].height = 14.0f;   // tall: the arc's rise passes through it
    in.caps = caps;
    in.n = 1;
    in.aimEnemy = false;
    a = Make(in);
    EXPECT(a.how == How::OnTheWay && a.monster == 3 && Near(a.cellX, 108.0f, 1e-3f), "F2: a tall monster on the way stops it (how %s)", HowName(a.how));
}

void TestElement() {
    auto four = [](const char* s) { return (uint32_t)(uint8_t)s[0] | (uint32_t)(uint8_t)s[1] << 8 | (uint32_t)(uint8_t)s[2] << 16 | (uint32_t)(uint8_t)s[3] << 24; };
    EXPECT(ElementOfCode(four("gps ")) == pointcast::Element::Poison && ElementOfCode(four("gpl ")) == pointcast::Element::Poison, "gas: poison");
    EXPECT(ElementOfCode(four("ops ")) == pointcast::Element::Fire && ElementOfCode(four("opm ")) == pointcast::Element::Fire, "oil: fire");
    EXPECT(ElementOfCode(0) == pointcast::Element::None, "nothing: none");
    EXPECT(ClampMaxCells(1.0f) == kMinMaxCells && ClampMaxCells(100.0f) == kHardMaxCells && ClampMaxCells(NAN) == kDefaultMaxCells, "the cap's range");
}

// [input] flat_potion_walls: a grid of the game's collision cells as the wire would answer it - one column x of a kind, the rest open; the cells asked for
// that were not known are counted
struct Grid {
    int column = -1000;
    lobcells::Kind kind = lobcells::kOpen;
    bool unknownElsewhere = false;
    int asked = 0;
    int heroWallX = -1000;   // the hero's own cell said to be a wall (it must not stop anything)
    static lobcells::Kind Of(void* c, int x, int z) {
        Grid* g = static_cast<Grid*>(c);
        (void)z;
        if (x == g->heroWallX) return lobcells::kWall;
        if (x == g->column) return g->kind;
        if (g->unknownElsewhere) { ++g->asked; return lobcells::kUnknown; }
        return lobcells::kOpen;
    }
};

void TestWalls() {
    Grid g;
    In in = F3(0.0f);
    in.cell = &Grid::Of;
    in.cellCtx = &g;
    g.column = 106;
    g.kind = lobcells::kWall;
    Aim a = Make(in);
    EXPECT(a.ok && a.how == How::Wall && a.wallX == 106, "a wall 6 cells ahead stops a level lob (how %s, wall %d)", HowName(a.how), a.wallX);
    EXPECT(Near(a.cellX, 105.0f, 1e-3f) && Near(a.cellZ, 200.0f, 1e-3f), "the game's point: the last open cell before it (%.2f, %.2f)", a.cellX, a.cellZ);
    EXPECT(a.ring[0] < 212.0f && a.ring[0] > 209.0f && Near(a.ring[1], 0.0f, 1e-3f), "the circle just short of the wall's face (%.2f)", a.ring[0]);
    const pointcast::V3 e = a.arc.pts[a.arc.n - 1];
    EXPECT(e.x >= 212.0f && e.x < 213.0f && e.y > 0.0f, "the arc ends on the wall, in the air (%.2f, %.2f)", e.x, e.y);
    EXPECT(Near(a.upTo, e.x - 200.0f, 1e-3f), "the flight ends there too (%.2f)", a.upTo);
    // a solid object: only what passes lower than kLowM over it
    g.kind = lobcells::kLow;
    a = Make(in);
    EXPECT(a.how == How::Object && Near(a.cellX, 105.0f, 1e-3f), "a solid object where the lob is low (~1 m) stops it (how %s)", HowName(a.how));
    g.column = 103;
    a = Make(in);
    EXPECT(a.how == How::Lob, "a solid object where the lob is still high (~1.3 m) does not (how %s)", HowName(a.how));
    g.kind = lobcells::kWall;
    a = Make(in);
    EXPECT(a.how == How::Wall && Near(a.cellX, 102.0f, 1e-3f), "a wall stops it at any height (how %s, %.0f)", HowName(a.how), a.cellX);
    // the hero's own cell is never a wall to him
    g.column = -1000;
    g.heroWallX = 100;
    EXPECT(Make(in).how == How::Lob, "the hero's own cell said to be a wall: nothing");
    g.heroWallX = -1000;
    // cells not known: no stop, asked for
    g.unknownElsewhere = true;
    a = Make(in);
    EXPECT(a.how == How::Lob && g.asked > 5, "cells not known yet pass, and are asked for (%d)", g.asked);
    g.unknownElsewhere = false;
    // a wall behind a monster: the monster; a monster behind a wall: the wall
    flatbody::Cap caps[1] = {Monster(104.0f, 200.0f, 7)};
    in.caps = caps;
    in.n = 1;
    in.aimEnemy = false;
    g.column = 107;
    a = Make(in);
    EXPECT(a.how == How::OnTheWay && a.monster == 7, "a monster before the wall stops it first (how %s)", HowName(a.how));
    caps[0] = Monster(108.0f, 200.0f, 8);
    g.column = 105;
    a = Make(in);
    EXPECT(a.how == How::Wall && Near(a.cellX, 104.0f, 1e-3f), "a wall before the monster stops it first (how %s)", HowName(a.how));
    // the crosshair on a monster behind a wall: the wall
    in.aimEnemy = true;
    caps[0] = Monster(115.0f, 200.0f, 9);
    const float dx = 30.0f, dy = 3.0f - in.o[1], l = std::hypot(dx, dy);
    in.d[0] = dx / l; in.d[1] = dy / l; in.d[2] = 0.0f;
    g.column = 108;
    a = Make(in);
    EXPECT(a.how == How::Wall && Near(a.cellX, 107.0f, 1e-3f), "aimed at a monster behind a wall: the wall (how %s)", HowName(a.how));
    // F2: the ground under the crosshair behind a wall
    In t;
    t.third = true;
    t.feet[0] = 200.0f; t.feet[1] = 0.0f; t.feet[2] = 400.0f;
    t.o[0] = 180.0f; t.o[1] = 20.0f; t.o[2] = 400.0f;
    t.upm = kUpm;
    t.floor = true;
    t.floorAt[0] = 230.0f; t.floorAt[1] = 0.0f; t.floorAt[2] = 400.0f;
    for (int i = 0; i < 3; ++i) t.d[i] = t.floorAt[i] - t.o[i];
    const float tl = std::sqrt(t.d[0] * t.d[0] + t.d[1] * t.d[1] + t.d[2] * t.d[2]);
    for (float& v : t.d) v /= tl;
    t.cell = &Grid::Of;
    t.cellCtx = &g;
    g.column = 109;
    a = Make(t);
    EXPECT(a.how == How::Wall && Near(a.cellX, 108.0f, 1e-3f), "F2: the ground behind a wall - the wall (how %s)", HowName(a.how));
}

void TestCells() {
    EXPECT(lobcells::Classify(false, true, 0) == lobcells::kOpen && lobcells::Classify(false, true, 0x1) == lobcells::kOpen, "no barrier bits: open");
    EXPECT(lobcells::Classify(false, true, 0x4) == lobcells::kWall && lobcells::Classify(false, true, 0x800) == lobcells::kWall, "a wall, a closed door");
    EXPECT(lobcells::Classify(false, true, 0x404) == lobcells::kLow, "a solid object (a barrier with a footprint)");
    EXPECT(lobcells::Classify(false, true, 0x400) == lobcells::kOpen, "a footprint alone: missiles pass it");
    EXPECT(lobcells::Classify(true, true, 0) == lobcells::kWall && lobcells::Classify(false, false, 0) == lobcells::kWall, "off the map, no room: a wall");
    static lobcells::Cache cache;
    cache.Clear();
    bool again = false;
    EXPECT(cache.Get(5, 6, 1000, &again) == lobcells::kUnknown && again, "nothing kept: not known, ask");
    cache.Put(5, 6, lobcells::kWall, 1000);
    EXPECT(cache.Get(5, 6, 1500, &again) == lobcells::kWall && !again, "kept and fresh");
    EXPECT(cache.Get(5, 6, 1000 + lobcells::kAgainMs + 1, &again) == lobcells::kWall && again, "kept, ask again");
    EXPECT(cache.Get(5, 6, 1000 + lobcells::kUseMs + 1, &again) == lobcells::kUnknown && again, "too old: not used");
    cache.Put(5, 6, lobcells::kOpen, 2000);
    EXPECT(cache.Get(5, 6, 2000, &again) == lobcells::kOpen, "answered again: the new answer");
    for (int i = 0; i < 20000; ++i) cache.Put(i, -i, lobcells::kLow, 3000 + (uint64_t)i);
    EXPECT(cache.Get(19999, -19999, 23000, &again) == lobcells::kLow, "full: the newest kept");
    lobcells::Ask ask;
    ask.Add(1, 1); ask.Add(1, 1); ask.Add(2, 1);
    EXPECT(ask.n == 2, "a cell asked for once (%d)", ask.n);
    for (int i = 0; i < 400; ++i) ask.Add(i + 10, 0);
    EXPECT(ask.n == lobcells::kMaxAsk, "at most kMaxAsk (%d)", ask.n);
}

void TestFlight() {
    const Aim a = Make(F3(0.0f));
    EXPECT(Near((float)GameFlightS(100.0f, 200.0f, 110.0f, 200.0f), 0.4f, 1e-4f), "10 cells: 10 frames, 0.4 s");
    EXPECT(Near((float)GameFlightS(100.0f, 200.0f, 110.0f, 210.0f), 0.6f, 1e-4f), "10 by 10: the octagon's 15 frames");
    EXPECT(GameFlightS(100.0f, 200.0f, 100.0f, 200.0f) >= kMinFlightS, "at the feet: a moment of flight");
    pointcast::V3 p, d;
    EXPECT(FlightAt(a.curve, a.upTo, 0.0, 0.5, &p, &d) && Near(p.x, a.arc.pts[0].x, 1e-3f) && Near(p.y, a.arc.pts[0].y, 1e-3f), "it starts where the arc does");
    EXPECT(FlightAt(a.curve, a.upTo, 0.5, 0.5, &p, &d) && Near(p.x, a.ring[0], 1e-2f) && Near(p.y, 0.0f, 1e-2f), "it ends on the circle");
    EXPECT(FlightAt(a.curve, a.upTo, 0.25, 0.5, &p, &d) && d.x > 0.5f && d.y < 0.0f, "half way it goes ahead and down (%.2f, %.2f)", d.x, d.y);
    EXPECT(!FlightAt(a.curve, a.upTo, 0.51, 0.5, &p, &d) && !FlightAt(a.curve, a.upTo, -0.01, 0.5, &p, &d), "before and after: none");
    pointcast::V3 ba[2], bb[2];
    float r[2];
    for (double t : {0.0, 0.11, 0.3}) {
        Bottle(p, pointcast::V3{1.0f, 0.0f, 0.0f}, t, kUpm, ba, bb, r);
        const float body = std::sqrt((bb[0].x - ba[0].x) * (bb[0].x - ba[0].x) + (bb[0].y - ba[0].y) * (bb[0].y - ba[0].y) + (bb[0].z - ba[0].z) * (bb[0].z - ba[0].z));
        const float neck = std::sqrt((bb[1].x - ba[1].x) * (bb[1].x - ba[1].x) + (bb[1].y - ba[1].y) * (bb[1].y - ba[1].y) + (bb[1].z - ba[1].z) * (bb[1].z - ba[1].z));
        EXPECT(Near(body, 2.0f * kBodyHalfM * kUpm, 1e-3f) && Near(neck, (kNeckToM - kNeckFromM) * kUpm, 1e-3f), "t %.2f: the body and the neck keep their lengths", t);
        EXPECT(Near(r[0], kBodyRadiusM * kUpm, 1e-5f) && Near(r[1], kNeckRadiusM * kUpm, 1e-5f), "t %.2f: their radii", t);
        EXPECT(Near(ba[0].z, p.z, 1e-3f) && Near(bb[1].z, p.z, 1e-3f), "t %.2f: it turns end over end in the flight's upright plane", t);
    }
}

void TestBad() {
    In in = F3(0.0f);
    in.d[0] = 0.0f; in.d[1] = 1.0f; in.d[2] = 0.0f;
    EXPECT(!Make(in).ok, "a look exactly straight up: no heading, nothing");
    in = F3(0.0f);
    in.o[0] = NAN;
    EXPECT(!Make(in).ok, "not numbers: nothing");
}

}  // namespace

int main() {
    TestReach();
    TestLob();
    TestSquare();
    TestOnTheWay();
    TestEnemy();
    TestThird();
    TestElement();
    TestWalls();
    TestCells();
    TestFlight();
    TestBad();
    std::printf("flat_lob_test: %d checks, %d failed\n", g_checks, g_fails);
    return g_fails ? 1 : 0;
}
