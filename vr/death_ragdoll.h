// death_ragdoll.h - [weight] death_ragdoll: a humanoid monster the game kills falls as our ragdoll in place of the game's own death animation - as drawn
// (docs/notes/knock_down.md). Pure (cleanroom/tests/death_ragdoll_test.cpp).
//
// Serg, 2026-11-01: on a kill the monster falls as a ragdoll instead of the game's death animation; only the drawing. The game says a unit died by its mode
// (0 dying, 12 dead - the touch's scan lists them apart from the living: melee_touch.cpp ScanUnits). vr/knock_down.cpp hands the body to the knock-down
// library (vr/fall_lib.h) with the joints the game drew it in a tick before (its last pose alive - read the same way as for a knock-down) and the push of the
// blow that killed it: the hand's weapon's last strike on it if there was one a moment ago (the swing and the steel and arm behind it, as vr/knock_trigger.h
// judges them), else a small push away from the hero (a spell, an arrow, a hireling's blow). It falls, and once the library has it lying still its pose
// is kept as it lies (Corpses: the joints in the model's own frame) and drawn so for as long as the game keeps the corpse - it never gets up, never walks home,
// and never goes back to the game's own lying pose (the drawn corpse lies where it fell, a step or so from the game's: a jump back would show). A corpse out
// of the bodies' reach (6 m, the nearest 16 skeletons) is drawn as the game has it, eased over the pose's 300 ms; back in reach ours eases in again.
//
// Left to the game (LeftToGame): a unit whose MonStats row does not read as its own; a boss or a prime evil (their deaths are the game's scripted ones -
// Andariel, Duriel, Mephisto, Diablo, Baal, the quest bosses); one that bursts when it dies (MonStats deathDmg: the suicide minions - no body falls); a town
// NPC. Not a humanoid read alive a moment before (an animal, a demon; one that died out of sight and is a corpse already when first seen) is left too.
// A unit the game leaves no corpse for after all (shattered by cold, a summon that crumbles) goes from the hash, its skeleton with it: our drawing goes as the
// game's would. The unit's mode, its place, its loot and the corpse are the game's: nothing is sent, nothing of the game's is written.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "d2r_vr_fall.h"

namespace deathragdoll {

// The MonStats row's flags (row + 0x3C; vr/mob_bars.h has the same layout: enabled 25, killable 15). The row is the one the unit's own monster data points
// at (UnitRowFlags) - NOT the row the touch's getter (melee_touch.cpp RowNow, RVA 0x975B0) hands: that one holds the footprint and the pixel height, a
// MonStats2 row, and its 0x3C had bit 7 set for every monster (0.195.1, Serg's log: zombie1, fallen1, quillrat1 all "a prime evil", nothing fell).
constexpr uint32_t kRowBoss = 1u << 6, kRowPrimeEvil = 1u << 7, kRowNpc = 1u << 8, kRowInTown = 1u << 10, kRowDeathDmg = 1u << 20;
constexpr int kModeDying = 0, kModeDead = 12;
inline bool Dead(int mode) { return mode == kModeDying || mode == kModeDead; }

constexpr uint64_t kAliveFreshMs = 300;   // its last read alive no older than this: the pose it died in (a scan is 30 ms; one older died out of sight)
constexpr double kBlowS = 0.6;            // the hand's last strike on it no older than this killed it (the game's hit comes a few frames after the touch)
constexpr float kMinMs = 0.8f;            // the speed the killing push gives the body: at least this (it falls, never just sags) ...
constexpr float kMaxMs = 2.5f;            // ... at most this (it lands a step or so from where the game keeps its corpse, never across the room)
constexpr float kAwayMs = 1.0f;           // a death by no blow of the hand: pushed this fast away from the hero
constexpr float kLieS = 30.0f;            // how long the library is told it lies (the most it takes): it is taken off the library long before
constexpr uint64_t kGoneMs = 1000;        // a dead unit not in the scan this long: gone (the game took its corpse away)
// The dead are looked for this far round the hero (game grid units, twice a cell): everywhere the game keeps units near - a corpse is held as it lies for as
// long as its unit is the game's at all. 0.197.4 (Serg: «через 2 секунды труп прыгает туда, где игра его положила»): the living's 24 units (about 7 m) were the
// reach, our ragdoll lands a few metres from the game's corpse, the hero walked up to ours - the game's corpse fell out of the scan, was taken for gone and
// let go of, and the game's own corpse drawn at its place.
constexpr float kDeadReachUnits = 120.0f;
constexpr int kMaxDeadListed = 64;        // the dead listed at once (the nearest)
// The body's own motion handed to the fall: its walk only - a pelvis read twice from two rigs (two monsters close together, a model made again) gave up to
// 8 m/s and threw corpses 6 - 11 m (0.197.4's log)
constexpr float kDeathVelMs = 1.5f;
inline void DeathVel(const float vel[3], float out[3]) {
    out[0] = out[1] = out[2] = 0.0f;
    if (!vel || !std::isfinite(vel[0] + vel[2])) return;
    const float l = std::sqrt(vel[0] * vel[0] + vel[2] * vel[2]);
    const float k = l > kDeathVelMs ? kDeathVelMs / l : 1.0f;
    out[0] = vel[0] * k;
    out[2] = vel[2] * k;
}
constexpr uint64_t kEaseMs = 300;         // a kept corpse back in reach eases in over this (vr/melee_touch.cpp kPoseEaseMs eases it out)
constexpr float kSameRootM = 2.0f;        // its skeleton is the one it died in: the same instance, standing within this of where it was last read (metres; the
                                          // game eases a dead unit's model to its cell - 0.5 m lost the corpse there and it was drawn as the game's, 0.196.1)

// A monster unit's MonStats flags, read the way the game's own plate code does (vr/mob_bars.h HidesPlate, confirmed in the image): unit + 0x00 its type (1),
// + 0x04 its class, + 0x10 its monster data; data + 0x00 its MonStats row; the row's id (u16 at + 0x00) must be the class, its flags at + 0x3C. False: a
// read failed or the chain is not as expected (the death stays the game's). read(address, value) fills a uint16_t / uint32_t / uintptr_t.
template <class Read>
bool UnitRowFlags(uintptr_t unit, Read read, uint32_t* flags) {
    constexpr uintptr_t kMinPointer = 0x10000;
    uint32_t type = 0, cls = 0, f = 0;
    uintptr_t data = 0, row = 0;
    uint16_t rowId = 0;
    if (!flags || unit < kMinPointer || !read(unit + 0x00, type) || type != 1u) return false;
    if (!read(unit + 0x04, cls) || cls > 0xFFFFu) return false;
    if (!read(unit + 0x10, data) || data < kMinPointer) return false;
    if (!read(data + 0x00, row) || row < kMinPointer) return false;
    if (!read(row + 0x00, rowId) || rowId != cls) return false;
    if (!read(row + 0x3C, f)) return false;
    *flags = f;
    return true;
}

// Why the game keeps this death as its own (the log's word), null: ours. rowOk: the row read and is the unit's own (its id the unit's class).
inline const char* LeftToGame(bool rowOk, uint32_t flags) {
    if (!rowOk) return "its MonStats row did not read";
    if (flags & kRowPrimeEvil) return "a prime evil (its death is the game's own)";
    if (flags & kRowBoss) return "a boss (its death is the game's own)";
    if (flags & kRowDeathDmg) return "it bursts when it dies";
    if (flags & (kRowNpc | kRowInTown)) return "a town NPC";
    return nullptr;
}

// A death the scan reports: do we draw it falling? aliveRead: the unit was read as a humanoid, alive, at aliveAgeMs ago (its joints known); hostile: the
// server called it so. why (may be null): the reason when not.
enum class Start { Ours, LeftToGame, NotHostile, NotSeenAlive };
inline Start Decide(bool rowOk, uint32_t flags, bool aliveRead, uint64_t aliveAgeMs, bool hostile, const char** why) {
    const char* w = nullptr;
    Start s = Start::Ours;
    if ((w = LeftToGame(rowOk, flags)) != nullptr) s = Start::LeftToGame;
    else if (!aliveRead || aliveAgeMs > kAliveFreshMs) { s = Start::NotSeenAlive; w = "not read alive as a humanoid a moment before"; }
    else if (!hostile) { s = Start::NotHostile; w = "not a hostile monster"; }
    if (why) *why = w;
    return s;
}

// The hand's weapon's strikes on the bodies (the weight model's pushes, vr/knock_down.cpp NotePush): the last of each, for the push that killed it.
struct Blow {
    uint32_t id = 0;
    double t = -1e9;
    float impulse[3] = {}, point[3] = {};   // N s, render metres: its way; where it met the body
    float swingMs = 0.0f, heftKg = 0.0f;    // the weapon's own speed into the body, the steel and the arm behind it
};
class Blows {
public:
    static constexpr int kMax = 16;
    void Note(uint32_t id, const float impulse[3], const float point[3], float swingMs, float heftKg, double t) {
        if (!id || !impulse || !point || !std::isfinite(impulse[0] + impulse[1] + impulse[2] + point[0] + point[1] + point[2] + t)) return;
        int slot = -1;
        for (int i = 0; i < kMax && slot < 0; ++i)
            if (b_[i].id == id) slot = i;
        if (slot < 0) {   // a new body: the slot struck longest ago
            slot = 0;
            for (int i = 1; i < kMax; ++i)
                if (b_[i].t < b_[slot].t) slot = i;
        }
        Blow& b = b_[slot];
        const bool strike = b.id != id || t - b.t > 0.12;   // (a strike's steps: its first carries the swing - later ones press on, slower)
        b.id = id;
        b.t = t;
        if (strike || swingMs * heftKg > b.swingMs * b.heftKg) {
            std::memcpy(b.impulse, impulse, sizeof b.impulse);
            std::memcpy(b.point, point, sizeof b.point);
            b.swingMs = std::isfinite(swingMs) ? std::max(0.0f, swingMs) : 0.0f;
            b.heftKg = std::isfinite(heftKg) ? std::max(0.0f, heftKg) : 0.0f;
        }
    }
    // The last strike on body id if it is no older than kBlowS at t, else null.
    const Blow* Last(uint32_t id, double t) const {
        for (const Blow& b : b_)
            if (id && b.id == id && t - b.t <= kBlowS && t >= b.t - 1e-6) return &b;
        return nullptr;
    }
    void Reset() { *this = Blows{}; }

private:
    Blow b_[kMax];
};

// The push the body falls by (render metres, N s): the killing blow's way and its heft x swing over the body's mass, held between kMinMs and kMaxMs, at the
// point it met the body; no blow: kAwayMs across the ground away from the hero (hero null or under it: straight back from its chest - the library takes
// a push of no way as backward), at its chest.
struct Push {
    float impulse[3] = {}, point[3] = {};
    float gaveMs = 0.0f;   // the speed it gives the body
    bool byBlow = false;
    float swingMs = 0.0f;
};
inline Push KillingPush(const Blow* blow, const float chest[3], float massKg, const float hero[3]) {
    Push p;
    const float kg = std::isfinite(massKg) ? std::clamp(massKg, 5.0f, 2000.0f) : 50.0f;
    float dir[3] = {};
    if (blow) {
        const float j = std::sqrt(blow->impulse[0] * blow->impulse[0] + blow->impulse[1] * blow->impulse[1] + blow->impulse[2] * blow->impulse[2]);
        if (j > 1e-6f) {
            for (int k = 0; k < 3; ++k) dir[k] = blow->impulse[k] / j;
            p.byBlow = true;
            p.swingMs = blow->swingMs;
            p.gaveMs = std::clamp(blow->heftKg * blow->swingMs / kg, kMinMs, kMaxMs);
            std::memcpy(p.point, blow->point, sizeof p.point);
        }
    }
    if (!p.byBlow) {
        p.gaveMs = kAwayMs;
        if (chest) std::memcpy(p.point, chest, sizeof p.point);
        if (chest && hero && std::isfinite(hero[0] + hero[2])) {
            const float dx = chest[0] - hero[0], dz = chest[2] - hero[2], l = std::sqrt(dx * dx + dz * dz);
            if (l > 1e-3f) { dir[0] = dx / l; dir[2] = dz / l; }
        }
    }
    for (int k = 0; k < 3; ++k) p.impulse[k] = dir[k] * p.gaveMs * kg;
    return p;
}

// [weight] death_ragdoll_flat (Serg: «режим 2д падение монстров при смерти по дуге оружия»): in the views with no hands of ours (VR F1-F3, the flat game) the
// blow is the game's own attack animation - the hero's weapon as the game swings it. The pose hook keeps where his two weapon bones are drawn, frame by frame
// (skel::WeaponTrail: the world, and where his model stands); the push a kill falls by is the fastest step of either weapon within kArcWindowS before the kill
// was seen - the arc's way there (the swing's tangent), less the hero's own walk (his model's step), its speed times kFlatHeftKg (the steel and the arm) over
// the body's mass, held between kMinMs and kMaxMs, at its chest. No weapon moving that fast (a spell, an arrow, a hireling's blow, standing still): away from
// the hero, as KillingPush (a missile flies from him to it).
struct ArcSample {
    double t = 0.0;              // s (one clock for all samples and the kill)
    float root[3] = {};          // where his model stands, render metres
    float p[2][3] = {};          // each weapon bone (0 right, 1 left), render metres
    bool ok[2] = {false, false};
};
struct Arc {
    bool ok = false;
    float vel[3] = {};           // m/s: the arc's way and speed at its fastest
    float speed = 0.0f;
    int hand = -1;
};
constexpr double kArcWindowS = 0.45;   // the game's hit lands after the weapon's fastest frames, the death is seen up to a scan (30 ms) after it
constexpr double kArcLateS = 0.05;     // ... and a sample a little after the kill is seen still the same swing
constexpr float kArcMinMs = 1.5f;      // slower: no swing (a spell, a bow, a stand)
constexpr float kArcMaxMs = 40.0f;     // faster: a jump (a teleport, a model made again) - no step of a swing
constexpr float kFlatHeftKg = 6.0f;    // the steel and the arm behind the game's blow
// a step between two samples this long counts: closer, no speed (the hero is posed more than once a frame - two poses 3 ms apart gave 25 - 40 m/s, 0.197.4);
// longer, a gap
constexpr double kArcMinStepS = 0.008, kArcMaxStepS = 0.1;
// The swing at the kill (s: n samples, oldest first; tKill: when the death was seen).
inline Arc ArcAt(const ArcSample* s, int n, double tKill) {
    Arc a;
    if (!s || n < 2 || !std::isfinite(tKill)) return a;
    for (int i = 1; i < n; ++i) {
        const ArcSample& b = s[i];
        const ArcSample& w = s[i - 1];
        const double dt = b.t - w.t;
        if (!(dt >= kArcMinStepS && dt <= kArcMaxStepS) || b.t < tKill - kArcWindowS || b.t > tKill + kArcLateS) continue;
        for (int h = 0; h < 2; ++h) {
            if (!b.ok[h] || !w.ok[h]) continue;
            float v[3];
            for (int k = 0; k < 3; ++k) v[k] = static_cast<float>(((b.p[h][k] - w.p[h][k]) - (b.root[k] - w.root[k])) / dt);
            const float sp = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
            if (!std::isfinite(sp) || sp > kArcMaxMs || sp <= a.speed) continue;
            a.speed = sp;
            a.hand = h;
            std::memcpy(a.vel, v, sizeof a.vel);
        }
    }
    a.ok = a.speed >= kArcMinMs;
    if (!a.ok) { a = Arc{}; }
    return a;
}
// The push of the game's blow (ArcAt) - else away from the hero.
inline Push ArcPush(const Arc& arc, const float chest[3], float massKg, const float hero[3]) {
    if (!arc.ok || !(arc.speed > 1e-4f) || !chest) return KillingPush(nullptr, chest, massKg, hero);
    Push p;
    const float kg = std::isfinite(massKg) ? std::clamp(massKg, 5.0f, 2000.0f) : 50.0f;
    p.byBlow = true;
    p.swingMs = arc.speed;
    p.gaveMs = std::clamp(kFlatHeftKg * arc.speed / kg, kMinMs, kMaxMs);
    std::memcpy(p.point, chest, sizeof p.point);
    for (int k = 0; k < 3; ++k) p.impulse[k] = arc.vel[k] / arc.speed * p.gaveMs * kg;
    return p;
}

// What a death's body in the library does next, by its phase: wait while it falls (or a hand holds it); kept once it lies (the library has it still on the
// ground: LYING - or a step into the get-up it may have begun within one step); fell anew if it died on its feet (staggering, walking home, back).
enum class Next { Wait, Keep, Fell };
inline Next OnPhase(int phase) {
    switch (phase) {
        case D2RF_LYING:
        case D2RF_GETTING_UP: return Next::Keep;
        case D2RF_STAGGERING:
        case D2RF_WALKING:
        case D2RF_BACK: return Next::Fell;
        default: return Next::Wait;
    }
}

// How much of a kept corpse is ours at nowMs: all of it, but eased in over kEaseMs since it came back into reach (backMs; 0 never away).
inline float Weight(uint64_t nowMs, uint64_t backMs) {
    if (!backMs) return 1.0f;
    if (nowMs <= backMs) return 0.0f;
    const float w = static_cast<float>(nowMs - backMs) / static_cast<float>(kEaseMs);
    return std::clamp(w, 0.0f, 1.0f);
}

// The corpses kept as they lie: each a dead unit's skeleton (its instance and where its model was last read, world units), its bone count, and its joints in
// the world (vr/knock_down.cpp keeps its bones as they came to rest, in the world too, and draws it from them: still, wherever the game's model goes). Up to kMax; a new one when full takes the place of the one seen longest ago.
constexpr int kMaxCorpses = 24;
struct Corpse {
    uint32_t id = 0;
    uintptr_t self = 0;
    float root[3] = {};
    int bones = 0;
    float at[D2RF_JOINTS][3] = {};   // its joints as it lies, the render world (metres) - not the model's frame: the game moving its model moves nothing of ours
    uint64_t seenMs = 0;     // last in the scan's dead
    uint64_t drawnMs = 0;    // last drawn (its skeleton read)
    uint64_t backMs = 0;     // came back into reach (eased in from here); 0 never away
    float offM = 0.0f;       // its pelvis drawn this far from the game's (the log)
};
class Corpses {
public:
    // Keeps (or replaces) id's pose. Returns the corpse that made room (its id), 0 none.
    uint32_t Keep(const Corpse& c) {
        for (Corpse& k : c_)
            if (k.id == c.id) { k = c; return 0; }
        for (Corpse& k : c_)
            if (!k.id) { k = c; ++n_; return 0; }
        Corpse* old = &c_[0];
        for (Corpse& k : c_)
            if (k.seenMs < old->seenMs) old = &k;
        const uint32_t was = old->id;
        *old = c;
        return was;
    }
    Corpse* Of(uint32_t id) {
        for (Corpse& k : c_)
            if (id && k.id == id) return &k;
        return nullptr;
    }
    // Every corpse not in the scan's dead for kGoneMs (dead[]: the ids in it now) dropped; the ids that are seen get seenMs. How many dropped (their ids into
    // ids[], up to maxIds: the log's).
    int Forget(const uint32_t* dead, int nDead, uint64_t nowMs, uint32_t* ids = nullptr, int maxIds = 0) {
        int dropped = 0;
        for (Corpse& k : c_) {
            if (!k.id) continue;
            bool there = false;
            for (int i = 0; i < nDead && !there; ++i) there = dead[i] == k.id;
            if (there) k.seenMs = nowMs;
            else if (nowMs - k.seenMs > kGoneMs) {
                if (ids && dropped < maxIds) ids[dropped] = k.id;
                k = Corpse{};
                --n_;
                ++dropped;
            }
        }
        return dropped;
    }
    int Count() const { return n_; }
    Corpse* At(int i) { return i >= 0 && i < kMaxCorpses && c_[i].id ? &c_[i] : nullptr; }
    void Reset() { *this = Corpses{}; }

private:
    Corpse c_[kMaxCorpses];
    int n_ = 0;
};

// The deaths already decided (taken or left to the game): each id once - until it is out of the scan's dead for kGoneMs (an id the game gives anew).
class Told {
public:
    static constexpr int kMax = 64;
    bool Has(uint32_t id) const {
        for (const E& e : e_)
            if (id && e.id == id) return true;
        return false;
    }
    void Add(uint32_t id, uint64_t nowMs) {
        E* slot = &e_[0];
        for (E& e : e_) {
            if (e.id == id) { e.seenMs = nowMs; return; }
            if (e.seenMs < slot->seenMs) slot = &e;
        }
        *slot = {id, nowMs};
    }
    void Seen(const uint32_t* dead, int nDead, uint64_t nowMs) {
        for (E& e : e_) {
            if (!e.id) continue;
            bool there = false;
            for (int i = 0; i < nDead && !there; ++i) there = dead[i] == e.id;
            if (there) e.seenMs = nowMs;
            else if (nowMs - e.seenMs > kGoneMs) e = E{};
        }
    }
    void Reset() { *this = Told{}; }

private:
    struct E { uint32_t id = 0; uint64_t seenMs = 0; };
    E e_[kMax];
};

// Is the skeleton read now (self, root world units, its bones; upm world units a metre) the one a body died in (wasSelf, wasRoot, wasBones)? The same
// instance with as many bones, standing where it stood - an instance the game freed and made again for another unit stands elsewhere.
inline bool SameSkeleton(uintptr_t wasSelf, const float wasRoot[3], int wasBones, uintptr_t self, const float root[3], int bones, float upm) {
    if (!self || self != wasSelf || bones != wasBones || !root || !wasRoot || !(upm > 1e-3f)) return false;
    const float dx = root[0] - wasRoot[0], dy = root[1] - wasRoot[1], dz = root[2] - wasRoot[2];
    return std::sqrt(dx * dx + dy * dy + dz * dz) <= kSameRootM * upm;
}

// A kept corpse drawn at nowMs: one not drawn for kBackGapMs was out of reach (its pose went stale - the skinning eased it back to the game's), so it eases
// in from now.
constexpr uint64_t kBackGapMs = 150;   // (vr/melee_touch.cpp kPoseFreshMs)
inline void Drawn(Corpse& c, uint64_t nowMs) {
    if (c.drawnMs && nowMs - c.drawnMs > kBackGapMs) c.backMs = nowMs;
    c.drawnMs = nowMs;
}

// What hangs on a dead body's bones - a zombie's arm pieces, a weapon (0.195.3, Serg: the torso lay on the ground, an arm and a hand floated where they had
// stood). Such a part is no skinned mesh: it is its own entity hung on a bone, and its world matrix is the game's world-matrix function's (vr/knock_down.cpp
// OnXform carries it to the bone as drawn each time the game makes it). The game makes it only while the body animates: once its death animation is over it
// stops - our fall goes on, and the part stayed where the last carry put it. So each part met on a dead body is kept with its world matrix as the game last
// made it and its bone then (the model's frame); once a frame (the same hook) it is put on its bone as drawn now (knockpose::Carry), while its body is dead
// and drawn by us; when the body is not drawn by us (out of reach this moment) the game's matrix is put back, and the part kept for when it is drawn again; when
// the body is gone (the corpse taken, the key off) it is put back and forgotten.
// 0.196.1 (Serg: a zombie killed while held - its arm pieces still in the air): the write went through the props' transform storage alone and failed for the
// zombie's part (506 times in 5 s), and the part was forgotten the first tick its corpse was not drawn (5 s later "0 parts known") - left where the live
// carry had last put it while the hand held the body. Now a part is kept while its body is a known dead one (drawn or not); a write the storage refuses goes
// to the part's own transform component, as the hook handed it, if that still holds this part (SameComponent: its parent and its local matrix as noted); and
// a part hung on another part (Hang::onEntity - a forearm piece on the upper arm's) goes with it: its local matrix times its parent's world (the game's own
// rule, docs/doll_binding.md "local x parentWorld").
// 0.226.3 (crash group H, rows 379 / 435: the game's walk of its entity tree read freed memory seconds after a town portal, with such parts about): the
// component kept from the hook is no longer written through - the storage moves and frees its component arrays, and freed memory still holds the old
// bytes, so SameComponent passed on it (435: every write of the last 5 s went that way, the storage not found in flat F3). Now each write finds the part's
// component in the game's transform storage first, every time (vr/sparse_lookup.h, knockprops::TransformComponentNow), and checks SameComponent on that;
// a part the storage no longer knows is not written. And each part keeps the place it was met in (HangPlace: the area the game set, the game's hero) - in
// another area or game every part is forgotten at once, nothing written back (Hangs::ForgetElsewhere).
struct HangPlace {
    uint32_t area = 0;           // vrc::g_areaNewGen: bumped when the game sets another biome
    uint64_t game = 0;           // gamestate::LocalPlayer(): changes with the game and the hero (0: none)
};
inline bool SamePlace(const HangPlace& a, const HangPlace& b) { return a.area == b.area && a.game == b.game; }
struct Hang {
    uint32_t entity = 0;
    uintptr_t self = 0;          // the SkeletonInstance its body is drawn from
    int bone = -1;               // the bone it hangs on (-1: on another part, onEntity)
    uint32_t onEntity = 0;       // ... that part's entity
    float game[16] = {};         // its world matrix as the game last made it
    float boneGame[16] = {};     // ... from its bone as the game had it then (the model's frame)
    float local[16] = {};        // its transform's local matrix (+0x00) and parent (+0xC0) as noted: its component is still its own while they hold
    uint32_t parentField = 0;
    HangPlace place;             // where it was met (another area or game: forgotten, nothing written)
    bool ours = false;           // our matrix is in it now: the game's is owed back
    uint32_t pass = 0;           // (the pass that last put our matrix in it, and that matrix: the parts on it go from there)
    float now[16] = {};
};
enum class HangDo { Nothing, Carry, PutBack };
struct HangStep { HangDo act = HangDo::Nothing; bool drop = false; };
// known: its body is a dead one we have (falling or kept); poseNow: that body is drawn by us this frame (its pose there to lay the part on).
inline HangStep HangNext(bool known, bool poseNow, bool ours) {
    HangStep s;
    if (known && poseNow) s.act = HangDo::Carry;
    else if (ours) s.act = HangDo::PutBack;
    s.drop = !known;
    return s;
}
// Is the component read now (its local matrix, its parent field) still the part noted (h)? Within a hair (the local matrix of a rigid part does not change).
// (0.226.3: asked only of the component the storage holds for the part's entity now - a check of its bytes cannot tell freed memory from a live part.)
inline bool SameComponent(const Hang& h, const float local[16], uint32_t parentField) {
    if (!local || parentField != h.parentField) return false;
    for (int i = 0; i < 16; ++i)
        if (!(std::fabs(local[i] - h.local[i]) <= 1e-4f + 1e-5f * std::fabs(h.local[i]))) return false;
    return true;
}
// A part's world from its parent's (row vectors, the game's: local x parentWorld).
inline void ChildWorld(const float local[16], const float parent[16], float out[16]) {
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c) {
            float v = 0.0f;
            for (int k = 0; k < 4; ++k) v += local[r * 4 + k] * parent[k * 4 + c];
            out[r * 4 + c] = v;
        }
}
// Two entity ids are the same entity's slot (the parent field holds its low 20 bits).
inline bool SameSlot(uint32_t a, uint32_t b) { return (a & 0xFFFFFu) == (b & 0xFFFFFu) && (a & 0xFFFFFu) != 0xFFFFFu; }
class Hangs {
public:
    static constexpr int kMax = 64;
    // The game made part `entity`'s world matrix (game), hung on bone `bone` of self (boneGame) - or, bone < 0, on part onEntity; local / parentField:
    // its transform as the hook handed it; place: where (the area, the game). A new one when full: the slot of a part not ours now, else none. Returns the
    // slot, null when not kept.
    Hang* Note(uint32_t entity, uintptr_t self, int bone, uint32_t onEntity, const float game[16], const float boneGame[16], const float local[16],
               uint32_t parentField, const HangPlace& place) {
        if (!entity || !self || (bone < 0 && !onEntity) || !game || !boneGame || !local) return nullptr;
        Hang* slot = Of(entity);
        if (!slot)
            for (Hang& h : h_)
                if (!h.entity) { slot = &h; break; }
        if (!slot)
            for (Hang& h : h_)
                if (!h.ours) { slot = &h; break; }
        if (!slot) return nullptr;
        slot->entity = entity;
        slot->self = self;
        slot->bone = bone < 0 ? -1 : bone;
        slot->onEntity = bone < 0 ? onEntity : 0;
        std::memcpy(slot->game, game, sizeof slot->game);
        std::memcpy(slot->boneGame, boneGame, sizeof slot->boneGame);
        std::memcpy(slot->local, local, sizeof slot->local);
        slot->parentField = parentField;
        slot->place = place;
        slot->ours = false;   // (the game just made it: its own matrix is in it)
        return slot;
    }
    Hang* Of(uint32_t entity) {
        for (Hang& h : h_)
            if (entity && h.entity == entity) return &h;
        return nullptr;
    }
    // The part whose slot the parent field names (a part hung on it), null none.
    Hang* OfSlot(uint32_t parentField) {
        for (Hang& h : h_)
            if (h.entity && SameSlot(h.entity, parentField)) return &h;
        return nullptr;
    }
    Hang* At(int i) { return i >= 0 && i < kMax && h_[i].entity ? &h_[i] : nullptr; }
    void Drop(Hang& h) { h = Hang{}; }
    // Every part met anywhere but `here` (another area, another game, none) forgotten - nothing written back: the old area's entities are the game's to
    // free, and a write there is what crash group H looked like. How many.
    int ForgetElsewhere(const HangPlace& here) {
        int n = 0;
        for (Hang& h : h_)
            if (h.entity && !SamePlace(h.place, here)) { h = Hang{}; ++n; }
        return n;
    }
    int Count() const {
        int n = 0;
        for (const Hang& h : h_) n += h.entity ? 1 : 0;
        return n;
    }

private:
    Hang h_[kMax];
};

}  // namespace deathragdoll
