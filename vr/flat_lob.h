// flat_lob.h - [input] flat_potion_arc: a throwing potion in the flat 3D views (F2 / F3, our camera, mouse look) is aimed with VR's arc and circle
// ([gameplay] teleport_circle, vr/point_cast.h) instead of the bow's rule. Pure: no game, no Windows; the game's side is vr/input/flat_click.cpp
// (FlatLobTick, the map click), the drawing vr/render/effects/effects.cpp (PaOn), the test cleanroom/tests/flat_lob_test.cpp.
//
// Why. The six throwing potions are a thrown weapon in this mod (gamestate.cpp: like a javelin), so the flat click took them as a bow's shot: the point
// went flatarrow::kFarCells (40) out along the crosshair's heading, wherever the crosshair was - about 25 m, far past the edge of the picture - and the
// potion, which explodes AT its point, went there every time (Serg, 2026-12-01: "they fly off the edge of the screen, it cannot be aimed"). The ground the
// crosshair's ray meets would not do either in first person: 15 degrees down it is ~10 cells, 5 degrees ~30, 2 degrees past the game's 50-cell check.
//
// What it does instead, while a throwing potion is in the weapon hand:
//   - F3 (first person): a LOB. The potion leaves a little below the eye along the camera's look, as a thrown thing would fly (VR's arc: the hand raised
//     throws farther, lowered nearer): the reach is set so that a look kCapAtDeg up lands at the cap ([input] flat_potion_max_cells), level is about 40 %
//     of the cap, down nearer, into the sky as far as the cap. The circle stands where it comes down on the hero's ground, held to [kMinCells, cap].
//   - F2 (third person): the camera looks down at the ground - the circle is the ground under the crosshair (flat_aim_ground's floor), held to the cap
//     along its heading (the sky: the cap along the look), and the arc is drawn from the hero's chest up and down to it.
//   - A hostile monster ON THE WAY stops it (Serg: "if the potion runs into a monster on its way, it must fall there - not everyone aims at the ground"):
//     the arc is cut at the first hostile body (flat_body_pick's capsules) it passes through, and the potion goes to that monster's cell.
//   - The crosshair ON a hostile monster's body within the cap ([input] flat_potion_aim_enemy): the arc goes to that body - to the point the crosshair
//     met - and the potion to its cell (a monster in front of it still stops it first).
//   - A wall, a closed door or a solid object on the way stops it too ([input] flat_potion_walls; Serg: "desirably it takes walls and objects on the way into
//     account"): the game's own collision cells under the arc (vr/flat_lob_cells.h) - a wall or a door at any height, a solid object (a barrel, a chest) only
//     what passes lower than kLowM over it; the potion goes to the last open cell before it.
// Hostile: a monster's body with no owner, not an NPC (flat_body.h Cap: FlatBodyScan already leaves out the dying and the dead); a hireling, a summon, an
// NPC, an object - it flies past.
// The game's point is the circle's cell; everything else is the game's: the Throw, its animation, the missile (straight, 25 cells a second, exploding at
// its point), the damage, the stack, the checks. The point is the click's own, so it works for a joined player too.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "flat_body.h"
#include "flat_ground.h"
#include "flat_lob_cells.h"
#include "point_cast.h"
#include "throw_land.h"

namespace flatlob {

constexpr float kDefaultMaxCells = 25.0f;   // [input] flat_potion_max_cells: the circle's farthest from the hero
constexpr float kMinMaxCells = 5.0f;
constexpr float kHardMaxCells = 48.0f;      // the game refuses a point 50 cells off the hero on an axis (aimpoint::kLongMaxCells: 2 for his step)
constexpr float kMinCells = 2.0f;           // ... its nearest (not on the hero's own feet)
constexpr float kCapAtDeg = 30.0f;          // F3: a look this far up lands at the cap; farther up to ~60 degrees too (the cap holds it), then nearer again
constexpr float kBelowEyeM = 0.25f;         // F3: it leaves this far below the eye (flatarrow::kBelowEyeM)
constexpr float kChestM = 1.3f;             // F2: ... this high over the hero's feet (flatarrow::kChestM)
constexpr float kLiftShare = 0.18f;         // F2 and an aim at a body: the arc rises this share of its length above the straight line (drawn, and met)
constexpr float kMaxElevDeg = 80.0f;        // a look steeper than this up or down counts as this (it keeps a heading on the ground)
constexpr int kTestSegments = 32;           // the arc is met with the bodies in this many pieces
constexpr float kCellStep = 0.5f;           // ... and walked over the cells in steps of this many world units across the ground (a quarter cell)
constexpr float kWallM = 6.0f;              // a wall cell stands this high over the hero's floor (unleashedwalls::kWallHeightM)
constexpr float kLowM = 1.2f;               // a solid object's cell this high
constexpr float kBackOff = 0.75f;           // a potion stopped by a wall comes down this many world units short of where its arc met it
constexpr float kShear = flatground::kShear;
constexpr float kPerCell = flatground::kRenderPerCell;

inline float ClampMaxCells(float cells) { return std::isfinite(cells) ? std::clamp(cells, kMinMaxCells, kHardMaxCells) : kDefaultMaxCells; }

// A capsule a thrown potion stops at: a monster's body, no NPC, nobody's hireling or summon.
inline bool Hostile(const flatbody::Cap& c) { return c.body && !c.npc && !c.owned; }

// The potion's element by its item code (gamestate::HandCode: four characters, the first in the low byte): the gas potions (gps, gpm, gpl) poison, the
// oil ones (ops, opm, opl) fire - the arc's colour (pointcast::ElementRgb).
inline pointcast::Element ElementOfCode(uint32_t code) {
    const char c = (char)(code & 0xFF);
    return c == 'g' ? pointcast::Element::Poison : c == 'o' ? pointcast::Element::Fire : pointcast::Element::None;
}

// ---- the lob's distance ---------------------------------------------------------------------------------------------------------------------------
// A thing thrown from h over the ground along the slope tanT with the reach K (v^2 / g, world units) comes down this far away (horizontally) - the formula
// of pointcast::MakeArc: o.y + s tan - s^2 (1 + tan^2) / (2K) = 0.
inline float LandDistance(float tanT, float reach, float h) {
    if (!std::isfinite(tanT + reach + h) || !(reach > 0.0f)) return 0.0f;
    h = std::max(0.0f, h);
    const float qa = (1.0f + tanT * tanT) / (2.0f * reach);
    return (tanT + std::sqrt(tanT * tanT + 4.0f * qa * h)) / (2.0f * qa);
}

// The reach that lands a throw from h at `deg` degrees up exactly `units` away (it grows with the reach: halved until it fits).
inline float ReachFor(float units, float h, float deg = kCapAtDeg) {
    if (!(units > 0.0f) || !std::isfinite(units + h + deg)) return 1.0f;
    const float t = std::tan(deg * 0.017453292519943295f);
    float lo = 1e-3f, hi = std::max(1.0f, units * 4.0f);
    while (LandDistance(t, hi, h) < units && hi < 1e7f) hi *= 2.0f;
    for (int i = 0; i < 60; ++i) {
        const float mid = 0.5f * (lo + hi);
        (LandDistance(t, mid, h) < units ? lo : hi) = mid;
    }
    return 0.5f * (lo + hi);
}

// ---- a curve in an upright plane ------------------------------------------------------------------------------------------------------------------
// From o along the heading (hx, hz) on the ground (a unit vector), `len` across the ground: y(d) = o.y + a d + b d^2; straight = a line from o to `end`.
struct Curve {
    bool ok = false, straight = false;
    pointcast::V3 o, end;
    float hx = 1.0f, hz = 0.0f, len = 0.0f, a = 0.0f, b = 0.0f;
};
inline pointcast::V3 At(const Curve& c, float d) {
    if (c.straight) {
        const float t = c.len > 1e-6f ? std::clamp(d / c.len, 0.0f, 1.0f) : 1.0f;
        return {c.o.x + (c.end.x - c.o.x) * t, c.o.y + (c.end.y - c.o.y) * t, c.o.z + (c.end.z - c.o.z) * t};
    }
    return {c.o.x + c.hx * d, c.o.y + c.a * d + c.b * d * d, c.o.z + c.hz * d};
}

// From o to `to` leaving along the slope tanT (the throw's own parabola when `to` is where it lands; refit through `to` when it was held), or a line when
// pointed so far down that the line meets the ground before `to` (pointcast::MakeArc's rule with heightScale 1).
inline Curve ThrowTo(pointcast::V3 o, pointcast::V3 to, float tanT) {
    Curve c;
    c.o = o;
    c.end = to;
    const float sx = to.x - o.x, sz = to.z - o.z, sd = std::hypot(sx, sz);
    if (!std::isfinite(sd + tanT + o.y + to.y)) return c;
    c.len = sd;
    if (sd < 1e-3f) { c.straight = true; c.ok = true; return c; }
    c.hx = sx / sd;
    c.hz = sz / sd;
    const float rise = o.y + sd * tanT - to.y;   // b = -rise / sd^2
    if (!(rise > 1e-4f)) { c.straight = true; c.ok = true; return c; }
    c.a = tanT;
    c.b = -rise / (sd * sd);
    c.ok = true;
    return c;
}

// From o to `to`, rising `lift` share of its length above the straight line between them (the drawn arc of F2 and of an aim at a body).
inline Curve ArcTo(pointcast::V3 o, pointcast::V3 to, float lift = kLiftShare) {
    Curve c;
    c.o = o;
    c.end = to;
    const float sx = to.x - o.x, sz = to.z - o.z, sd = std::hypot(sx, sz);
    if (!std::isfinite(sd + o.y + to.y)) return c;
    c.len = sd;
    if (sd < 1e-3f) { c.straight = true; c.ok = true; return c; }
    c.hx = sx / sd;
    c.hz = sz / sd;
    const float H = std::max(0.0f, lift) * sd;   // y = o.y + m d + 4 H d / sd - 4 H d^2 / sd^2
    c.a = (to.y - o.y) / sd + 4.0f * H / sd;
    c.b = -4.0f * H / (sd * sd);
    c.ok = true;
    return c;
}

// The first hostile capsule the curve passes through (in kTestSegments pieces): its index and the distance across the ground where it meets it.
inline bool FirstBody(const Curve& c, const flatbody::Cap* caps, int n, int* index, float* atD) {
    if (!c.ok || !caps || n <= 0 || !(c.len > 1e-3f)) return false;
    for (int s = 0; s < kTestSegments; ++s) {
        const float d0 = c.len * float(s) / kTestSegments, d1 = c.len * float(s + 1) / kTestSegments;
        const pointcast::V3 p = At(c, d0), q = At(c, d1);
        float dir[3] = {q.x - p.x, q.y - p.y, q.z - p.z};
        const float l = std::sqrt(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
        if (!(l > 1e-5f)) continue;
        for (float& v : dir) v /= l;
        const float o[3] = {p.x, p.y, p.z};
        int best = -1;
        float bestT = l;
        for (int i = 0; i < n; ++i) {
            float t;
            if (Hostile(caps[i]) && flatbody::RayCapsule(o, dir, caps[i], &t) && t <= bestT) { bestT = t; best = i; }
        }
        if (best >= 0) {
            *index = best;
            *atD = d0 + (d1 - d0) * (bestT / l);
            return true;
        }
    }
    return false;
}

// The curve up to `upTo` across the ground as the drawn arc (pointcast::kArcPoints points, world units).
inline void Sample(const Curve& c, float upTo, pointcast::Arc* a) {
    a->n = pointcast::kArcPoints;
    const float d = std::clamp(upTo, 0.0f, c.len);
    for (int i = 0; i < pointcast::kArcPoints; ++i) {
        const pointcast::V3 p = At(c, d * float(i) / float(pointcast::kArcPoints - 1));
        a->pts[i] = p;
    }
}

// ---- the aim --------------------------------------------------------------------------------------------------------------------------------------
enum class How : uint8_t { None, Lob, Ground, Sky, Enemy, OnTheWay, Wall, Object };
inline const char* HowName(How h) {
    switch (h) {
        case How::Lob: return "a lob along the look";
        case How::Ground: return "the ground under the crosshair";
        case How::Sky: return "the sky: the cap along the look";
        case How::Enemy: return "the monster under the crosshair";
        case How::OnTheWay: return "a monster on the way";
        case How::Wall: return "a wall or a closed door on the way";
        case How::Object: return "a solid object on the way";
        default: return "none";
    }
}

struct In {
    bool third = false;               // F2 (third person); false: F3
    float o[3] = {}, d[3] = {};       // the crosshair's ray (world units; d a unit vector): the camera's eye and look
    bool floor = false;               // F2: the ray met the game's floor (world 0) at floorAt
    float floorAt[3] = {};
    float feet[3] = {};               // the hero as drawn (the look-at): his ground is feet[1]
    float upm = 1.0f;                 // world units a metre
    float maxCells = kDefaultMaxCells;
    bool aimEnemy = true;             // [input] flat_potion_aim_enemy
    const flatbody::Cap* caps = nullptr;   // the bodies and objects round the hero (FlatBodyScan)
    int n = 0;
    // [input] flat_potion_walls: the game's collision cell (x, z) as known (lobcells::Kind; kUnknown passes - the caller asks for it); null: no walls
    lobcells::Kind (*cell)(void* ctx, int x, int z) = nullptr;
    void* cellCtx = nullptr;
};

struct Aim {
    bool ok = false;
    How how = How::None;
    pointcast::Arc arc;               // the arc as drawn (world units); arc.land: the circle against the hero (feet x, z); arc.capped: the cap held it
    float ring[3] = {};               // the circle's middle (world units, on the ground)
    float cellX = 0.0f, cellZ = 0.0f; // the game's point (cells)
    float cells = 0.0f;               // ... from the hero's cell
    uint32_t monster = 0;             // Enemy / OnTheWay: its unit id
    Curve curve;                      // the flight: the curve ...
    float upTo = 0.0f;                // ... up to this far across the ground (where it lands, or meets what stops it)
    int wallX = 0, wallZ = 0;         // Wall / Object: the cell that stopped it
    float heroX = 0.0f, heroZ = 0.0f; // the hero's cell (the game's missile leaves from it)
};

// The first cell under the curve (up to `upTo` across the ground) that stops it: a wall at any height under kWallM, a solid object under kLowM over the floor.
// *atD: where the curve entered it; *openX / *openZ: the last open cell before it (the hero's when none); *kind its kind.
inline bool FirstWall(const Curve& c, float upTo, float floorY, float upm, lobcells::Kind (*cell)(void*, int, int), void* ctx, float* atD, int* openX,
                      int* openZ, int* hitX, int* hitZ, lobcells::Kind* kind) {
    if (!c.ok || !cell) return false;
    const float wallTop = floorY + kWallM * upm, lowTop = floorY + kLowM * upm;
    int px = 0, pz = 0;
    bool have = false;
    const float end = std::clamp(upTo, 0.0f, c.len);
    for (float d = 0.0f;; d += kCellStep) {
        const float dd = std::min(d, end);
        const pointcast::V3 p = At(c, dd);
        const int cx = (int)std::floor((p.x - floorY * kShear) / kPerCell), cz = (int)std::floor((p.z - floorY * kShear) / kPerCell);
        if (!have || cx != px || cz != pz) {
            const lobcells::Kind k = cell(ctx, cx, cz);
            const bool stop = (k == lobcells::kWall && p.y < wallTop) || (k == lobcells::kLow && p.y < lowTop);
            if (stop && have) {   // (the first cell, under the release, is the hero's own: never a wall to him)
                *atD = dd;
                *openX = px;
                *openZ = pz;
                *hitX = cx;
                *hitZ = cz;
                *kind = k;
                return true;
            }
            px = cx;
            pz = cz;
            have = true;
        }
        if (dd >= end) return false;
    }
}

inline bool Finite3(const float p[3]) { return std::isfinite(p[0]) && std::isfinite(p[1]) && std::isfinite(p[2]); }

// A point on ground `y` at cell (gx, gz) as drawn.
inline pointcast::V3 DrawnAt(float gx, float gz, float y) { return {gx * kPerCell + y * kShear, y, gz * kPerCell + y * kShear}; }

inline Aim Make(const In& in) {
    Aim r;
    const float upm = in.upm > 1e-3f && std::isfinite(in.upm) ? in.upm : 1.0f;
    if (!Finite3(in.o) || !Finite3(in.d) || !Finite3(in.feet)) return r;
    const float cap = ClampMaxCells(in.maxCells), lo = std::min(kMinCells, cap);
    const float groundY = in.feet[1];
    float heroX, heroZ;   // the hero's cell
    flatground::Cell(in.feet, &heroX, &heroZ);
    r.heroX = heroX;
    r.heroZ = heroZ;
    // the look's heading on the ground and its slope (a look straight up or down counts as kMaxElevDeg: it keeps the heading it has)
    const float dh = std::hypot(in.d[0], in.d[2]);
    if (!(dh > 1e-6f)) return r;
    const float hx = in.d[0] / dh, hz = in.d[2] / dh;
    const float maxTan = std::tan(kMaxElevDeg * 0.017453292519943295f);
    const float tanT = std::clamp(in.d[1] / dh, -maxTan, maxTan);
    const pointcast::V3 start = in.third ? pointcast::V3{in.feet[0], in.feet[1] + kChestM * upm, in.feet[2]}
                                         : pointcast::V3{in.o[0], in.o[1] - kBelowEyeM * upm, in.o[2]};
    // a cell held to [lo, cap] from the hero along its own heading (the look's when it sits on him)
    auto hold = [&](float gx, float gz, float* ox, float* oz, bool* capped) {
        const float vx = gx - heroX, vz = gz - heroZ;
        const float l = std::hypot(vx, vz);
        if (!(l > 1e-4f) || !std::isfinite(l)) { *ox = heroX + hx * lo; *oz = heroZ + hz * lo; *capped = false; return; }
        const float to = std::clamp(l, lo, cap);
        *capped = l > cap + 1e-3f;
        *ox = heroX + vx / l * to;
        *oz = heroZ + vz / l * to;
    };
    Curve curve;
    pointcast::V3 end{};
    bool capped = false;
    // the crosshair on a hostile body within the cap: the arc to the point it met
    int enemy = -1;
    float enemyT = 0.0f;
    if (in.aimEnemy && in.caps && in.n > 0) {
        float tFloor = INFINITY;
        if (in.floor && Finite3(in.floorAt))
            tFloor = (in.floorAt[0] - in.o[0]) * in.d[0] + (in.floorAt[1] - in.o[1]) * in.d[1] + (in.floorAt[2] - in.o[2]) * in.d[2];
        for (int i = 0; i < in.n; ++i) {
            float t;
            if (!Hostile(in.caps[i]) || !flatbody::RayCapsule(in.o, in.d, in.caps[i], &t) || !(t < tFloor)) continue;
            if (enemy >= 0 && t >= enemyT) continue;
            const float cx = in.caps[i].x / kPerCell - heroX, cz = in.caps[i].z / kPerCell - heroZ;
            if (std::hypot(cx, cz) > cap) continue;
            enemy = i;
            enemyT = t;
        }
    }
    if (enemy >= 0) {
        end = {in.o[0] + in.d[0] * enemyT, in.o[1] + in.d[1] * enemyT, in.o[2] + in.d[2] * enemyT};
        curve = ArcTo(start, end);
        r.how = How::Enemy;
    } else if (!in.third) {   // F3: the lob
        const float h = std::max(0.0f, start.y - groundY);
        const float reach = ReachFor(cap * kPerCell, h);
        const float s = LandDistance(tanT, reach, h);
        const float landed[3] = {start.x + hx * s, groundY, start.z + hz * s};
        flatground::Cell(landed, &r.cellX, &r.cellZ);
        hold(r.cellX, r.cellZ, &r.cellX, &r.cellZ, &capped);
        end = DrawnAt(r.cellX, r.cellZ, groundY);
        curve = ThrowTo(start, end, tanT);
        r.how = How::Lob;
    } else if (in.floor && Finite3(in.floorAt)) {   // F2: the ground under the crosshair, held to the cap
        float gx, gz;
        flatground::Cell(in.floorAt, &gx, &gz);
        hold(gx, gz, &r.cellX, &r.cellZ, &capped);
        end = capped ? DrawnAt(r.cellX, r.cellZ, groundY) : pointcast::V3{in.floorAt[0], in.floorAt[1], in.floorAt[2]};
        if (!capped && std::hypot(gx - r.cellX, gz - r.cellZ) > 1e-3f) end = DrawnAt(r.cellX, r.cellZ, in.floorAt[1]);   // (held to the nearest)
        curve = ArcTo(start, end);
        r.how = How::Ground;
    } else {   // F2, the sky: the cap along the look
        r.cellX = heroX + hx * cap;
        r.cellZ = heroZ + hz * cap;
        capped = true;
        end = DrawnAt(r.cellX, r.cellZ, groundY);
        curve = ArcTo(start, end);
        r.how = How::Sky;
    }
    if (!curve.ok) return Aim{};
    // a hostile body on the way stops it (the monster under the crosshair too, met by its own capsule: its cell either way)
    int met = -1;
    float atD = curve.len;
    if (in.caps && in.n > 0 && FirstBody(curve, in.caps, in.n, &met, &atD)) {
        if (met != enemy) r.how = How::OnTheWay;
        enemy = met;
    } else if (enemy >= 0) {
        atD = curve.len;   // (the body was met by the crosshair, not by the arc's pieces: still its cell)
    }
    // ... and a wall, a closed door or a solid object before that
    float wallD = 0.0f;
    int openX = 0, openZ = 0, hitX = 0, hitZ = 0;
    lobcells::Kind wallKind = lobcells::kUnknown;
    if (in.cell && FirstWall(curve, atD, groundY, upm, in.cell, in.cellCtx, &wallD, &openX, &openZ, &hitX, &hitZ, &wallKind)) {
        const float stopD = std::max(0.0f, wallD - kBackOff);
        const pointcast::V3 s = At(curve, stopD);
        Sample(curve, wallD, &r.arc);
        r.how = wallKind == lobcells::kLow ? How::Object : How::Wall;
        r.cellX = (float)openX;
        r.cellZ = (float)openZ;
        r.wallX = hitX;
        r.wallZ = hitZ;
        r.ring[0] = s.x;
        r.ring[1] = groundY;
        r.ring[2] = s.z;
        r.curve = curve;
        r.upTo = wallD;
        r.arc.ok = true;
        r.arc.skill = -1;
        r.arc.source = in.third ? 2 : 4;
        r.arc.land = {r.ring[0] - in.feet[0], r.ring[2] - in.feet[2]};
        r.arc.capped = false;
        r.cells = std::hypot(r.cellX - heroX, r.cellZ - heroZ);
        r.ok = true;
        return r;
    }
    Sample(curve, atD, &r.arc);
    r.curve = curve;
    r.upTo = atD;
    if (enemy >= 0) {
        const flatbody::Cap& c = in.caps[enemy];
        r.cellX = c.x / kPerCell;
        r.cellZ = c.z / kPerCell;
        r.monster = c.id;
        float base[3];
        flatbody::Base(c, base);
        for (int i = 0; i < 3; ++i) r.ring[i] = base[i];
        capped = false;
    } else {
        r.ring[0] = end.x;
        r.ring[1] = end.y;
        r.ring[2] = end.z;
    }
    r.arc.ok = true;
    r.arc.skill = -1;
    r.arc.source = in.third ? 2 : 4;
    r.arc.land = {r.ring[0] - in.feet[0], r.ring[2] - in.feet[2]};
    r.arc.capped = capped;
    r.cells = std::hypot(r.cellX - heroX, r.cellZ - heroZ);
    r.ok = std::isfinite(r.cellX) && std::isfinite(r.cellZ);
    return r;
}

// ---- the bottle ([input] flat_potion_bottle) ------------------------------------------------------------------------------------------------------
// The game's own potion is a particle effect drawn where its missile is - on the game's straight line, not on ours (arrow_flight found that the game's effects
// do not follow a moved matrix) - so it is hidden (vr/potion_hide.h, the game's own switch for the effect) and a glass bottle of the effect's capsules flies the
// arc instead: from the moment the game's missile is made (the throw's action frame) for as long as that missile lives - its octagonal distance at one cell a
// frame (throwland::GameFlightS) - so it comes down as the game's explosion goes off.
constexpr float kBodyRadiusM = 0.06f, kBodyHalfM = 0.035f;   // the bottle's round body
constexpr float kNeckRadiusM = 0.022f, kNeckFromM = 0.06f, kNeckToM = 0.13f;
constexpr float kSpinTurnsPerS = 2.2f;                        // end over end
constexpr double kMinFlightS = 0.12;                          // a throw at the feet still shows a moment of flight

// How long the game's missile flies to (tx, tz) from the hero's cell (hx, hz): its life, one cell a frame, 25 frames a second.
inline double GameFlightS(float hx, float hz, float tx, float tz) {
    const double s = throwland::GameFlightS((double)tx - (double)hx, (double)tz - (double)hz);
    return std::max(kMinFlightS, std::isfinite(s) ? s : kMinFlightS);
}

// Where the bottle is `t` seconds into a flight of `durationS` along the curve up to `upTo` (an even pace across the ground), and the way it goes. False before
// the start, after the end, or with no curve.
inline bool FlightAt(const Curve& c, float upTo, double t, double durationS, pointcast::V3* pos, pointcast::V3* dir) {
    if (!c.ok || !(durationS > 0.0) || !(t >= 0.0) || t > durationS) return false;
    const float d = upTo * (float)(t / durationS), e = std::max(0.05f, upTo * 0.01f);
    *pos = At(c, d);
    const pointcast::V3 a = At(c, std::max(0.0f, d - e)), b = At(c, std::min(std::max(upTo, 0.0f), d + e));
    float v[3] = {b.x - a.x, b.y - a.y, b.z - a.z};
    float l = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (!(l > 1e-6f)) { v[0] = c.hx; v[1] = 0.0f; v[2] = c.hz; l = 1.0f; }
    *dir = {v[0] / l, v[1] / l, v[2] / l};
    return std::isfinite(pos->x + pos->y + pos->z);
}

// The bottle at `pos` flying along `dir`, turned end over end by its age `t`: two capsules (world units) - its body (a[0] .. b[0], radius r[0]) and its neck
// (a[1] .. b[1], r[1]).
inline void Bottle(pointcast::V3 pos, pointcast::V3 dir, double t, float upm, pointcast::V3 a[2], pointcast::V3 b[2], float r[2]) {
    // across the flight, level: the axis it turns about
    float sx = dir.z, sz = -dir.x;
    float sl = std::hypot(sx, sz);
    if (!(sl > 1e-6f)) { sx = 1.0f; sz = 0.0f; sl = 1.0f; }
    sx /= sl; sz /= sl;
    // up across the flight: side x dir (a unit vector: the two are across each other)
    const pointcast::V3 up{-sz * dir.y, sz * dir.x - sx * dir.z, sx * dir.y};
    const float ang = (float)std::fmod(t * kSpinTurnsPerS, 1.0) * 6.2831853f, ca = std::cos(ang), sa = std::sin(ang);
    float ax[3] = {dir.x * ca + up.x * sa, dir.y * ca + up.y * sa, dir.z * ca + up.z * sa};
    const float al = std::sqrt(ax[0] * ax[0] + ax[1] * ax[1] + ax[2] * ax[2]);
    if (al > 1e-6f) for (float& v : ax) v /= al;
    auto at = [&](float m) { return pointcast::V3{pos.x + ax[0] * m * upm, pos.y + ax[1] * m * upm, pos.z + ax[2] * m * upm}; };
    a[0] = at(-kBodyHalfM);
    b[0] = at(kBodyHalfM);
    r[0] = kBodyRadiusM * upm;
    a[1] = at(kNeckFromM);
    b[1] = at(kNeckToM);
    r[1] = kNeckRadiusM * upm;
}

}  // namespace flatlob
