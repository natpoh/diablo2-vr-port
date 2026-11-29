// walk_enter.h - [input] walk_enter (VR F4): walking the hero into a portal, a level's stairs or cave mouth enters it - the game's own interact.
//
// Players (Discord, 2026-11-28): the red portal to the Arcane Sanctuary in the Act 2 palace is very hard to enter in first person (rivas_10),
// and "body collision should be enough to enter passages - stairs, cave openings - and portals" (sdfsdfsdfdscvx). In F4 a portal or a warp is
// entered by the pad's A on the game's controller target (InteractTarget 0x18D960 / the Interact skill's 357 lookup), and the game finds that
// target through what the camera sees of the unit's selection box: low, wide or tilted ones (the Arcane portal, the Kurast sewer stairs:
// vr/sewer_interaction.h) are found only when the eyes are low and turned to them.
//
// What this does: the hero WALKING (his animation a walk or a run, or his place moving) within `radius` cells of a portal (an object of kind 4
// in flat_pick_obj.inc), an object warp (kind 6: trap doors, stairs that are objects), a level warp (a tile unit, type 5: stairs, a cave mouth,
// a dungeon door) - or, ticked apart, a waypoint (kind 5: it opens the waypoint menu) - and heading at it (his walk's direction, else the head's,
// within 60 degrees; any heading when standing on it) for `delayMs`: the pad's A is pressed once, with the game's interact target answered with
// that unit while the press lasts (the item grab's and the sewer stairs' way). The game's own reach and line test (0x348650) must accept the unit
// first. Never a level change of ours: the game's interact does it, as for a press of A on a highlighted portal - a joined client sends what it
// always sends.
//
// No bounce: after a new area (or a jump of the hero's place) nothing is entered until the area settled (1.5 s) and the hero walked
// radius + 1 cells away from every portal and warp - he comes out next to the portal or the stairs he took. After a press the same (a press that
// did not take - a locked quest door - is not repeated by itself: walk away and back).
//
// Flat F2 / F3 with mouse look and W A S D ([input] flat_walk_enter, in place of [input] portal_auto): the same target, rules and guard, the
// hero "walking" = a move key held; the press is the game's own left click on the target (Click below).
//
// Pure: no game call, no clock - Gather's `read` and `classify` are the caller's, so it runs on fakes (cleanroom/tests/walk_enter_test.cpp).
// Cells: the game's sub-tile grid, the hero's path 16.16.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace walkenter {

enum class Kind : uint8_t { None = 0, Portal, WarpObject, WarpTile, Waypoint };
constexpr uint32_t kObjectType = 2, kTileType = 5;

constexpr float kUnderCells = 0.75f;     // standing on it: any heading
constexpr float kFacingCos = 0.5f;       // heading within 60 degrees of it
constexpr float kTileExtraCells = 1.5f;  // a level warp's point is one corner of the doorway it stands for: its reach that much farther
constexpr float kRearmCells = 1.0f;      // after an arrival or a press: armed again once this much beyond the radius from every target
constexpr float kCarriedCells = 15.0f;   // the hero's place jumping this far between two frames: carried (a load, a Teleport), not walked
constexpr uint64_t kSettleMs = 1500, kHoldMs = 250, kCoolMs = 1500;

// flat_pick_obj.inc's object kinds (1 door, 2 shrine, 3 chest, 4 portal, 5 waypoint, 6 stairs / trap door / level entrance, 7 fixture).
inline Kind OfObjectKind(int objKind) {
    switch (objKind) {
        case 4: return Kind::Portal;
        case 5: return Kind::Waypoint;
        case 6: return Kind::WarpObject;
        default: return Kind::None;
    }
}
inline const char* KindName(Kind k) {
    switch (k) {
        case Kind::Portal: return "portal";
        case Kind::WarpObject: return "stairs / trap door (object)";
        case Kind::WarpTile: return "level warp (stairs, cave, door)";
        case Kind::Waypoint: return "waypoint";
        default: return "nothing";
    }
}

struct Options {
    float radiusCells = 2.0f;   // [input] walk_enter_radius
    bool warps = true;          // [input] walk_enter_warps: stairs, cave mouths, dungeon doors, trap doors too (portals always)
    bool waypoints = false;     // [input] walk_enter_waypoints
};
inline bool Allowed(Kind k, const Options& o) {
    return k == Kind::Portal || ((k == Kind::WarpObject || k == Kind::WarpTile) && o.warps) || (k == Kind::Waypoint && o.waypoints);
}
inline float Extra(Kind k) { return k == Kind::WarpTile ? kTileExtraCells : 0.0f; }

struct Candidate {
    uintptr_t unit = 0;
    uint32_t type = 0, cls = 0, id = 0;
    Kind kind = Kind::None;
    float x = 0.0f, y = 0.0f;   // cells
};

struct Pick {
    int index = -1;              // the candidate walked into, -1 none
    float dist = 0.0f;
    float nearestAny = INFINITY; // the nearest allowed target's distance less its extra reach (the re-arm's measure)
    int inReach = 0;               // allowed targets within reach, whatever the heading (the log)
    int nearIndex = -1;             // the nearest of those (the log: why it was not taken) ...
    float nearDist = 0.0f, nearCos = -2.0f;   // ... its distance and the heading's cosine to it (-2: no heading)
    bool kept = false;              // index is the level warp kept (Choose's keep), not one headed at now
};

// The target the hero walks into: the nearest allowed one within its reach that he heads at (or stands on). dir: his heading on the grid
// (any length; haveDir false: none known - only standing on one counts).
// keep: the target whose delay is already running (Machine::nearUnit). A LEVEL WARP among them stays the one while it is within its reach,
// whatever the heading: its point is one end of the doorway, so the hero who walked at it goes past it into the opening and pushes there with
// the point beside or behind him (Serg's test 2026-11-30, the act 1 cave's exit: four walks at it, each ending 1.2 cells from the point,
// 120 degrees off it, pushing into the opening for half a second - and no press). A portal is not kept: its point is its middle, and
// keeping it would take one walked past.
inline Pick Choose(const Candidate* c, int n, float hx, float hy, float dirX, float dirY, bool haveDir, const Options& o, uintptr_t keep = 0) {
    Pick p;
    const float len = std::hypot(dirX, dirY);
    if (haveDir && (!std::isfinite(len) || len < 1e-4f)) haveDir = false;
    if (haveDir) { dirX /= len; dirY /= len; }
    float best = INFINITY;
    int keptAt = -1;
    for (int i = 0; i < n; ++i) {
        if (!Allowed(c[i].kind, o) || !std::isfinite(c[i].x + c[i].y)) continue;
        const float dx = c[i].x - hx, dy = c[i].y - hy, d = std::hypot(dx, dy), extra = Extra(c[i].kind);
        p.nearestAny = std::min(p.nearestAny, d - extra);
        if (d > o.radiusCells + extra) continue;
        ++p.inReach;
        const float cosTo = haveDir && d > 1e-4f ? (dx * dirX + dy * dirY) / d : -2.0f;
        if (p.nearIndex < 0 || d < p.nearDist) { p.nearIndex = i; p.nearDist = d; p.nearCos = cosTo; }
        if (keep && c[i].unit == keep && c[i].kind == Kind::WarpTile) { keptAt = i; continue; }
        const bool heads = d <= kUnderCells || cosTo >= kFacingCos;
        if (heads && d < best) { best = d; p.index = i; p.dist = d; }
    }
    if (keptAt >= 0) {   // the level warp being walked into stays it
        p.index = keptAt;
        p.dist = std::hypot(c[keptAt].x - hx, c[keptAt].y - hy);
        p.kept = true;
    }
    return p;
}

// The hero's own walking direction, from his place: the way he went over the last ~0.15 s once that was at least 0.15 cells; kept 0.6 s
// (blocked against a wall, the walk stick's / the head's heading takes over). (0.3 s before 2026-11-30: running 7 cells a second the hero
// crossed a warp's reach in half a second, and the direction came a window late.)
class Heading {
public:
    void Step(uint64_t now, bool ok, float x, float y) {
        if (!ok || !std::isfinite(x + y)) { have_ = false; return; }
        if (!have_ || std::hypot(x - ax_, y - ay_) > kCarriedCells) { have_ = true; ax_ = x; ay_ = y; at_ = now; dirAt_ = 0; return; }
        if (now - at_ < 150) return;
        const float dx = x - ax_, dy = y - ay_;
        if (std::hypot(dx, dy) >= 0.15f) { dx_ = dx; dy_ = dy; dirAt_ = now ? now : 1; }
        ax_ = x; ay_ = y; at_ = now;
    }
    bool Dir(uint64_t now, float* x, float* y) const {
        if (!dirAt_ || now - dirAt_ > 600) return false;
        *x = dx_; *y = dy_;
        return true;
    }
    bool Moving(uint64_t now) const { return dirAt_ && now - dirAt_ <= 600; }

private:
    bool have_ = false;
    float ax_ = 0.0f, ay_ = 0.0f, dx_ = 0.0f, dy_ = 0.0f;
    uint64_t at_ = 0, dirAt_ = 0;
};

struct In {
    uint64_t now = 0;
    bool wanted = false;      // VR F4, in the world, no menu, the tick on
    bool moving = false;      // the hero walks (his walk / run animation, his place moving, or the walk stick held - pushing into a doorway)
    uint32_t areaGen = 0;     // bumps with every area the game sets
    bool heroOk = false;
    float heroX = 0.0f, heroY = 0.0f;   // cells
    uintptr_t unit = 0;       // the target walked into (Choose), 0 none
    bool accepted = false;    // ... and the game's own reach and line test takes it
    float nearestAny = INFINITY;
    float radius = 2.0f;
    int delayMs = 150;
};
struct Out {
    uintptr_t press = 0;      // hold the pad's A with the interact target answered with this unit now (0: nothing)
    bool started = false, ended = false;
};

class Machine {
public:
    enum class Stage { Idle, Press };
    Stage stage() const { return stage_; }
    bool armed() const { return armed_; }
    // The target whose delay is running now (Choose's keep), 0 none.
    uintptr_t nearUnit() const { return stage_ == Stage::Idle && nearSince_ ? nearUnit_ : 0; }

    Out Step(const In& in) {
        Out o;
        const bool jumped = haveLast_ && in.heroOk && std::hypot(in.heroX - lastX_, in.heroY - lastY_) > kCarriedCells;
        if (!started_ || in.areaGen != lastGen_ || jumped) {
            if (started_) { Cancel(&o); armed_ = false; settleUntil_ = in.now + kSettleMs; }
            started_ = true;
            lastGen_ = in.areaGen;
        }
        haveLast_ = in.heroOk;
        if (in.heroOk) { lastX_ = in.heroX; lastY_ = in.heroY; }
        if (!in.wanted || !in.heroOk) { Cancel(&o); return o; }
        if (!armed_) {   // after an arrival or a press: once the area settled and the hero is away from every target
            if (in.now >= settleUntil_ && in.nearestAny > in.radius + kRearmCells) armed_ = true;
            return o;
        }
        switch (stage_) {
            case Stage::Idle: {
                const bool go = in.unit && in.accepted && in.moving && in.now >= coolUntil_;
                if (!go) { nearSince_ = 0; return o; }
                if (in.unit != nearUnit_) { nearUnit_ = in.unit; nearSince_ = 0; }
                if (!nearSince_) nearSince_ = in.now ? in.now : 1;
                if (in.now - nearSince_ < (uint64_t)std::max(0, in.delayMs)) return o;
                stage_ = Stage::Press;
                pressUnit_ = in.unit;
                pressAt_ = in.now;
                o.press = pressUnit_;
                o.started = true;
                return o;
            }
            case Stage::Press:
                if (in.now - pressAt_ < kHoldMs) { o.press = pressUnit_; return o; }
                Cancel(&o);
                armed_ = false;
                coolUntil_ = in.now + kCoolMs;
                return o;
        }
        return o;
    }

private:
    void Cancel(Out* o) {
        if (stage_ == Stage::Press) o->ended = true;   // the press let go (its time over, a new area, the option off)
        stage_ = Stage::Idle;
        nearSince_ = 0;
        nearUnit_ = 0;
        pressUnit_ = 0;
    }
    Stage stage_ = Stage::Idle;
    bool started_ = false, armed_ = false, haveLast_ = false;
    uint32_t lastGen_ = 0;
    float lastX_ = 0.0f, lastY_ = 0.0f;
    uintptr_t nearUnit_ = 0, pressUnit_ = 0;
    uint64_t nearSince_ = 0, pressAt_ = 0, coolUntil_ = 0, settleUntil_ = 0;
};

// Flat F2 / F3 ([input] flat_walk_enter): the machine's press is a click of the mouse, as [input] portal_auto's (vr/portal_auto.h) - the
// game's mouse point is put on the target's place (Aim); once the game's own hover reports that very unit - or, with the map click's target
// lookup hooked, a couple of frames later, the click's lookup then answered with the unit - the left button goes down, kDownMs later up.
// Hover not there within kAimMs: no click. A button that went down always comes up; a new area or the option lost cancels at once.
constexpr uint64_t kAimFrameMs = 40, kAimMs = 700, kDownMs = 60;

struct ClickOut {
    bool force = false;            // the game's mouse point to (x, y), cells
    float x = 0.0f, y = 0.0f;
    bool down = false, up = false; // press / release the left button now
    bool clicked = false;          // the button went down this step (the log)
    bool gaveUp = false;           // no hover in time: no click
};

class Click {
public:
    enum class Stage { Idle, Aim, Down };
    Stage stage() const { return stage_; }
    // The unit being clicked while aimed at or pressed (the click's target lookup is answered with it), 0 none.
    uintptr_t unit() const { return stage_ == Stage::Idle ? 0 : unit_; }

    void Start(uint64_t now, uintptr_t unit, float x, float y, uint32_t areaGen) {
        if (stage_ == Stage::Down || !unit) return;   // (a press under way finishes first)
        stage_ = Stage::Aim;
        unit_ = unit;
        x_ = x;
        y_ = y;
        gen_ = areaGen;
        at_ = now;
    }
    // ok: still wanted (flat F2 / F3, the world, no menu); hover: the game's own hover is this unit; answered: the map click's target lookup
    // can be answered with it (the hook is in).
    ClickOut Step(uint64_t now, bool ok, uint32_t areaGen, bool hover, bool answered) {
        ClickOut o;
        if (stage_ == Stage::Idle) return o;
        if (!ok || areaGen != gen_) { Cancel(&o); return o; }
        o.force = true;
        o.x = x_;
        o.y = y_;
        if (stage_ == Stage::Aim) {
            if (hover || (answered && now - at_ >= kAimFrameMs)) {
                o.down = o.clicked = true;
                stage_ = Stage::Down;
                at_ = now;
            } else if (now - at_ > kAimMs) {
                o.gaveUp = true;
                Cancel(&o);
            }
            return o;
        }
        if (now - at_ >= kDownMs) Cancel(&o);   // Down: still on the target while the button is down, then up
        return o;
    }

private:
    void Cancel(ClickOut* o) {
        if (stage_ == Stage::Down) o->up = true;
        o->force = false;
        stage_ = Stage::Idle;
        unit_ = 0;
    }
    Stage stage_ = Stage::Idle;
    uintptr_t unit_ = 0;
    float x_ = 0.0f, y_ = 0.0f;
    uint32_t gen_ = 0;
    uint64_t at_ = 0;
};

// The portals, warps and waypoints in the hero's room and its neighbours (the walk of vr/sewer_interaction.h, any class): read(at, value) a
// guarded read; classify(type, cls) -> Kind (objects by flat_pick_obj.inc, tiles all warps). The unit layout of 3.3.93787: +0x00 type, +0x04
// class, +0x08 id, +0x38 path; the player's path +0x00 x, +0x04 y (16.16) and +0x20 its room; a room +0x00 its neighbours, +0x40 their count,
// +0xA8 its first unit; a unit +0x160 the next in the room; a static path (objects, tiles) +0x00 its room, +0x10 x, +0x14 y (cells). An object
// stands on its cell's middle (+0.5, as flat's portal scan), a tile warp on its point. Returns how many went to out; *hx / *hy the hero's place.
template <class Read, class Classify>
int Gather(uintptr_t player, Read read, Classify classify, Candidate* out, int cap, float* hx, float* hy) {
    uint32_t header[4]{}, xy[2]{};
    uintptr_t path = 0, room = 0;
    if (!out || cap <= 0 || !read(player, header) || header[0] != 0 || !read(player + 0x38, path) || path < 0x10000 || !read(path, xy) ||
        !read(path + 0x20, room) || room < 0x10000)
        return 0;
    const float x = xy[0] / 65536.0f, y = xy[1] / 65536.0f;
    if (x <= 0 || y <= 0) return 0;
    *hx = x;
    *hy = y;
    std::array<uintptr_t, 65> rooms{};
    unsigned count = 1;
    rooms[0] = room;
    uintptr_t nearby = 0;
    uint32_t nearCount = 0;
    if (!read(room, nearby) || !read(room + 0x40, nearCount) || nearCount > 64 || (!nearby && nearCount)) return 0;
    for (unsigned i = 0; i < nearCount; ++i) {
        uintptr_t next = 0;
        if (!read(nearby + i * 8, next)) return 0;
        if (next >= 0x10000 && std::find(rooms.begin(), rooms.begin() + count, next) == rooms.begin() + count) rooms[count++] = next;
    }
    int n = 0;
    unsigned visited = 0;
    for (unsigned r = 0; r < count && n < cap; ++r) {
        uintptr_t unit = 0;
        if (!read(rooms[r] + 0xA8, unit)) continue;
        for (unsigned chain = 0; unit && chain < 256 && visited < 2048 && n < cap; ++chain) {
            ++visited;
            uintptr_t next = 0;
            uint32_t h[3]{};
            if (!read(unit + 0x160, next) || !read(unit, h)) break;
            if (h[0] == kObjectType || h[0] == kTileType) {
                const Kind k = classify(h[0], h[1]);
                uintptr_t staticPath = 0, ownerRoom = 0;
                uint32_t position[2]{};
                if (k != Kind::None && read(unit + 0x38, staticPath) && staticPath >= 0x10000 && read(staticPath, ownerRoom) && ownerRoom == rooms[r] &&
                    read(staticPath + 0x10, position) && position[0] > 0 && position[1] > 0 && position[0] <= 65535 && position[1] <= 65535) {
                    Candidate& c = out[n++];
                    c.unit = unit;
                    c.type = h[0];
                    c.cls = h[1];
                    c.id = h[2];
                    c.kind = k;
                    const float half = h[0] == kObjectType ? 0.5f : 0.0f;
                    c.x = float(position[0]) + half;
                    c.y = float(position[1]) + half;
                }
            }
            if (next == unit) break;
            unit = next;
        }
    }
    return n;
}

}  // namespace walkenter
