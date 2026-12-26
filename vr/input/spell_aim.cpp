// vr/input/spell_aim.cpp - cut from vr/vrcam.cpp (docs/plan_modules.md M10); what it gives: vr/input/input.h. It sees vrcam.cpp's headers.
#include "../vrcam_headers.h"

using namespace D2RL;
using namespace vrc;   // as in vrcam.cpp

namespace vrc {

// spell_aim (above HookAttackPoint): the resolver, its two target lookups, and the skill the
// controller casts - 0x1440D0(handler, client index) reads it as the resolver itself does.
constexpr uint64_t RVA_SPELL_TARGET_RET = 0x19057F, RVA_SPELL_HOVER_RET = 0x190588, RVA_SPELL_POINT_RET = 0x1906E7;
// A press casts by the map click (0x14B1A9 and 0x14C21C: the resolver, then MapClick(unit, 7..10, x, y, flags) with
// its point) - and the click asks the controller's target once more, 0x18DD60(handler, index) (at 0xFE4C4), which
// jumps on to the same two lookups: they return into the click at 0xFE4C9. A monster there and the cast went to it
// (2026-10-13: near monsters the bolts flew at them).
constexpr uint64_t RVA_CLICK_TARGET = 0x18DD60, RVA_CLICK_TARGET_RET = 0xFE4C9;
// ... and so does the function that makes the cast's flags, 0x1454A0(handler, index, word*), called by the controller's press (0x1450BF) and its hold (0x14C3CA)
// just before the cast: in controller mode it sets the flags' Stand Still byte to 1 for an ordinary skill, then asks the controller's target the same way
// (0x18DD60, returning at 0x145534) and, with one that the skill's table row and the reach test (0x190D40) accept, clears the byte - a cast AT that target, which
// the click may walk the hero up to. docs/shot_run_recon.md.
constexpr uint64_t RVA_DISPATCH_TARGET_RET = 0x145534;
// mov [rsp+8], rbx; mov [rsp+10h], rsi; push rdi; sub rsp, 20h
const uint8_t kSigClickTarget[15] = {0x48,0x89,0x5C,0x24,0x08,0x48,0x89,0x74,0x24,0x10,0x57,0x48,0x83,0xEC,0x20};
// mov rax, rsp; mov [rax+18h], r8b; mov [rax+10h], rdx; push rbp/rbx/rsi/rdi
const uint8_t kSigSpellResolve[15] = {0x48,0x8B,0xC4,0x44,0x88,0x40,0x18,0x48,0x89,0x50,0x10,0x55,0x53,0x56,0x57};
// mov rax, rsp; mov [rax+10h], edx; push rbp/rbx/rsi/rdi; lea rbp, [rax-48h]
const uint8_t kSigSpellTarget[14] = {0x48,0x8B,0xC4,0x89,0x50,0x10,0x55,0x53,0x56,0x57,0x48,0x8D,0x68,0xB8};
// push rbx; sub rsp, 20h; mov rax, gs:[58h] (a static's guard)
const uint8_t kSigCtrlHandler[15] = {0x40,0x53,0x48,0x83,0xEC,0x20,0x65,0x48,0x8B,0x04,0x25,0x58,0x00,0x00,0x00};
// push rbx; sub rsp, 20h; mov eax, edx; mov rbx, rcx; mov [rsp+30h], rax
const uint8_t kSigCtrlSkill[16] = {0x40,0x53,0x48,0x83,0xEC,0x20,0x8B,0xC2,0x48,0x8B,0xD9,0x48,0x89,0x44,0x24,0x30};
using SpellResolveFn = void (*)(void* mgr, void* unit, bool assist, float* x, float* y);
using SpellTargetFn = void* (*)(void* mgr, int skill);
using CtrlHandlerFn = void* (*)();
using CtrlSkillFn = int (*)(void* handler, int index);
SpellResolveFn OrigSpellResolve = nullptr;
SpellTargetFn OrigSpellTarget = nullptr;
HoverUnitFn OrigSpellHover = nullptr;
uintptr_t g_spellTargetRet = 0, g_spellHoverRet = 0, g_clickTargetRet = 0, g_dispatchTargetRet = 0;
// A directed resolution's cast, waiting for its click's one ask of the target (this thread, 100 ms at most).
struct SpellClick { bool directed = false; ULONGLONG at = 0; };
thread_local SpellClick g_spellClick;
std::atomic<int> g_spellAimHook{0};   // 0 not in yet, 1 in, 2 not possible

// The skill the controller casts for this hero, the game's own answer; -1 none.
int SpellSkill(void* unit) {
    const int idx = ((ClientIndexFn)d2rsig::Addr(RVA_CLIENT_INDEX))(unit);
    if (idx < 0 || idx >= 8) return -1;
    void* handler = ((CtrlHandlerFn)d2rsig::Addr(RVA_CTRL_HANDLER))();
    return handler ? ((CtrlSkillFn)d2rsig::Addr(RVA_CTRL_SKILL))(handler, idx) : -1;
}

// [hands] bow_aim: with a bow or a crossbow in hand, its basic attack (Attack 0) and its arrow skills go along the
// hand the same way - the Skills table does not call a basic attack one that flies (the arrow is the weapon's), so
// spell_aim left the bow's shot to the game's target and aim assist (the user, 2026-10-13). [hands] throw_aim: the
// same for javelins and throwing weapons (Throw 2), a tick box of its own - in VR a throw is hard to put on a target,
// the game's auto-target may be wanted there (the user); with one of those in hand it alone decides, spell_aim too.
// The fork (d2r-pcvr) rewrites the target in the server's Shoot (0x4333F0) instead; here the game's own attack keeps
// its animation, rate and ammo - the game's rules are not to be broken (the user) - only its target lookups are off.
bool BowInHand() { const uint32_t w = gamestate::WeaponClass(); return w == D2RVR_WEAPON_BOW || w == D2RVR_WEAPON_CROSSBOW; }
bool ThrownInHand() { const uint32_t t = gamestate::WeaponType(); return t == D2RVR_TYPE_JAVELIN || t == D2RVR_TYPE_THROWING; }
// The boxes that make a cast of the pad's skills go along the hand at all (the resolver's and the cast flags' look at the target both ask).
bool SpellAimWanted(bool drawn) {
    return g_set.spellAim.load() || g_set.bowAim.load() || g_set.throwAim.load() || g_set.throwGesture.load() || drawn;
}
// [hands] spell_aim_by 1: where the head looks, as a unit vector on the game's grid - the gaze's heading on the ground (a fresh view's, as leap_by_gaze takes it).
// False: no fresh view, or the gaze straight up or down (no heading).
bool ViewGridDir(float* gx, float* gy) {
    if (GetTickCount64() - g_gazeAt.load() >= 500) return false;
    const float fx = g_gazeFwd[0].load(), fz = g_gazeFwd[2].load();
    if (!std::isfinite(fx) || !std::isfinite(fz) || fx * fx + fz * fz < 1e-4f) return false;
    AcquireSRWLockShared(&g_calLock); const Calib c = g_cal; ReleaseSRWLockShared(&g_calLock);
    aimpoint::GridDir(atan2f(fz, fx), xr::Running(), c.ok, c.mirror != 0, c.angle, gx, gy);
    return std::isfinite(*gx) && std::isfinite(*gy);
}

// A cast of `skill` by the hero: does it go along the hand (directed: the game's target and aim assist off), and is its point ours too (point)?
SpellCast SpellCastFor(int skill, bool drawn) {
    SpellCast cast;
    const bool flies = gamestate::SkillAimed(skill);
    // a released draw's own shot - the attack or a bow skill - goes along the draw line, the game's target and aim assist off
    // ([autotarget] does not keep them: the line is the player's aim); any other skill pressed then is as the other boxes say
    const bool shot = drawn && bowdraw::DrawsWith(skill);
    bool along;
    if (ThrownInHand()) along = cast.point = (g_set.throwAim.load() || GestureAimLive()) && (skill == 0 || skill == 2 || skill == 140 || flies);   // (140: Double Throw, from the quiver)
    else if (BowInHand()) along = cast.point = shot || (g_set.bowAim.load() && (skill == 0 || flies)) || (g_set.spellAim.load() && flies);
    else along = g_set.spellAim.load() && flies;   // a spell: the old aim, only no monster
    if (along && !shot && skill < 1024 && ((g_set.autoKeep[skill >> 6].load() >> (skill & 63)) & 1)) along = false;   // [autotarget]: the game's
    // [hands] spell_aim_by 1: a spell (no bow, crossbow or thrown weapon in hand) goes where the head looks; its cast and target lookups are the same directed ones
    if (along && !shot && !cast.point && g_set.spellAimBy.load() == 1) {
        if (ViewGridDir(&cast.gx, &cast.gy)) cast.directed = cast.view = true;
    } else if (along && HandGridDir(&cast.gx, &cast.gy)) cast.directed = true;
    return cast;
}

// ---- [gameplay] leap_by_gaze (vr/leap_gaze.h) -------------------------------------------------------------------------------------------------
// The Barbarian's Leap and Leap Attack go where the head looks, VR F4. The cast is the game's own - its key or slot, its range, cooldown, mana and arc;
// ours is only the answer to the game's own questions about it: its target lookups (the cast flags' look, the resolver's two, the map click's) and the
// point its resolver asks of AttackPoint. One decision a cast, made at its first question and kept for the others (300 ms at most, until the click has
// asked): the gaze from the eyes - its heading on the grid, how far out it meets the hero's ground - and, for Leap Attack, the hostile monster whose body
// the gaze goes through (the monsters the throw's auto-aim reads, with the server's own hostility and wall verdicts). A monster: the lookups answer it,
// and the game's Leap Attack leaps AT it as a click on it would. None, or Leap: the lookups answer none, the aim assist is off, and the resolver's point
// is the gaze's - held to the skill's range (the distance the game's own pad cast asks of its point); a gaze that meets no ground within it is the full
// range along its heading. No server call. Unticked, F1, F2, F3, the flat game, a skill pressed by a touch or the shield: the game's aim, as before.
// [gameplay] charge_by_gaze: the Paladin's Charge gets the same answers - the hostile monster the gaze goes through (the lookups answer it: the game's Charge
// charges it, as a click on it would), else none and the gaze's point on the ground, held to the skill's range as a leap's. A Charge armed for a touch
// ([melee_armed]: TargetPending) or cast by the shield keeps the game's (touched) target, as a leap does. GazeSkill says which skills.
// [gameplay] teleport_circle (vr/point_cast_wire.h) shares them for the skills cast onto a point (Teleport, Fire Wall, Meteor ... the ini's list): their cast is
// the same game's own cast with the same answers, the point the gaze's (a tap, or a cast made any other way) or the arc's circle (a hold let go a moment
// ago: pointwire::CastPoint); with [gameplay] leap_arc, Leap and Leap Attack too (Leap Attack: the monster under the circle).
struct LeapAim {
    bool ok = false, done = false;
    bool fixed = false;               // [gameplay] teleport_circle: the point is `cells` out along the heading (the arc's circle), not the gaze's ground
    float cells = 0.0f;
    int skill = -1;
    ULONGLONG at = 0;
    float gx = 0.0f, gy = 0.0f;       // the gaze's heading on the grid
    float eyeH = 0.0f, down = 0.0f;   // the eyes over the hero's ground (cells), the gaze's drop a cell across (+ down)
    uint32_t monster = 0;             // Leap Attack, Charge: the monster the gaze is on (0: none)
    float monsterCells = 0.0f;
    size_t seen = 0;                  // ... the hostile monsters read round the hero
    bool polled = false;
};
SRWLOCK g_leapLock = SRWLOCK_INIT;
LeapAim g_leapAim;   // the cast's decision (the game's thread asks; the lock for the log's reads)
std::atomic<float> g_leapRange[4] = {};   // the skill's range as the game's last pad cast of it asked its point (cells; 0: not seen yet) - Leap, Leap Attack, Teleport, Charge
int RangeIndex(int skill) { return skill == leapgaze::kLeap ? 0 : skill == leapgaze::kLeapAttack ? 1 : skill == leapgaze::kCharge ? 3 : 2; }

bool LeapGazeOn() {
    return (g_set.leapByGaze.load() || g_set.chargeByGaze.load() || g_set.teleportCircle.load()) && viewgate::F4() && g_enabled.load() && !gamestate::MenuOpen() &&
           !shieldsmite::Casting() && !meleetouch::TargetPending();
}
// A skill whose cast goes where the head looks: Leap and Leap Attack ([gameplay] leap_by_gaze), Charge ([gameplay] charge_by_gaze), the point skills
// ([gameplay] teleport_circle's list).
bool GazeSkill(int skill) {
    return (leapgaze::IsLeap(skill) && g_set.leapByGaze.load()) || (leapgaze::IsCharge(skill) && g_set.chargeByGaze.load()) || pointwire::IsPoint(skill);
}
// How far the point of a skill may go from the hero (cells): Leap's, Leap Attack's and Charge's own range (the distance the game's last pad cast of it asked its point
// at, else 40 cells - the game's own skill holds it); every other point skill [gameplay] point_max_cells (Skills.txt gives them no cast distance of their own; at most 48).
float PointCapCells(int skill) {
    if (leapgaze::IsMover(skill)) {
        const float seen = g_leapRange[RangeIndex(skill)].load();
        return seen > 0.0f ? leapgaze::RangeCells(seen) : leapgaze::kMaxCells;
    }
    return pointcast::CapCells(g_set.pointMaxCells.load());
}

LeapAim LeapAimNow(int skill) {
    const ULONGLONG now = GetTickCount64();
    AcquireSRWLockShared(&g_leapLock);
    const LeapAim last = g_leapAim;
    ReleaseSRWLockShared(&g_leapLock);
    if (last.ok && !last.done && last.skill == skill && now - last.at < 300) return last;   // this cast's, asked again
    LeapAim a;
    a.skill = skill;
    a.at = now;
    const float fx = g_gazeFwd[0].load(), fy = g_gazeFwd[1].load(), fz = g_gazeFwd[2].load();
    float down = 0.0f;
    pointcast::Offset circle;
    // [gameplay] leap_air_aim: a leap's circle let go in the air is a point of the world - seen from where the hero landed (the look-at, as the arc's circle
    // stood against it), held to the leap's range
    const float heroXZ[2] = {g_gazeLook[0].load(), g_gazeLook[2].load()};
    bool air = false;
    if (pointwire::CastPoint(skill, now, &circle, 800, now - g_gazeAt.load() < 500 ? heroXZ : nullptr, pointcast::kMinUnits,
                             PointCapCells(skill) * pointcast::kUnitsPerCell, &air)) {   // [gameplay] teleport_circle: a hold let go - the arc's circle
        AcquireSRWLockShared(&g_calLock); const Calib c = g_cal; ReleaseSRWLockShared(&g_calLock);
        aimpoint::GridDir(atan2f(circle.z, circle.x), xr::Running(), c.ok, c.mirror != 0, c.angle, &a.gx, &a.gy);
        a.fixed = true;
        a.cells = pointcast::Length(circle) / leapgaze::kUnitsPerCell;
        a.ok = std::isfinite(a.cells) && a.cells > 0.0f;
        if (air) LogF("leap air aim: skill %d cast to the point kept in the air, %.1f cells from where the hero landed", skill, a.cells);
    } else if (now - g_gazeAt.load() < 500 && leapgaze::DownPerAcross(fx, fy, fz, &down)) {   // (a gaze straight down has no heading: the game's aim)
        AcquireSRWLockShared(&g_calLock); const Calib c = g_cal; ReleaseSRWLockShared(&g_calLock);
        aimpoint::GridDir(atan2f(fz, fx), xr::Running(), c.ok, c.mirror != 0, c.angle, &a.gx, &a.gy);
        a.eyeH = g_gazeEyeH.load() / leapgaze::kUnitsPerCell;
        a.down = down;
        a.ok = std::isfinite(a.eyeH) && a.eyeH > 0.0f;
    }
    if (a.ok && leapgaze::PicksMonster(skill)) {   // Leap Attack, Charge: the hostile monster the gaze (or the arc's circle) is on
        meleetouch::ThrowMonster mons[48];
        leapgaze::Monster lm[48];
        a.seen = meleetouch::ThrowTargets(mons, 48, &a.polled);
        float hx, hz;
        if (a.seen && meleetouch::UnitPlace((uintptr_t)g_heroUnit.load(), &hx, &hz)) {
            for (size_t i = 0; i < a.seen; ++i) lm[i] = {mons[i].id, (mons[i].x - hx) / leapgaze::kUnitsPerCell, (mons[i].z - hz) / leapgaze::kUnitsPerCell};
            const float cellsPerM = std::max(1.0f, ViewHeight()) / UserEyeHeightM() / leapgaze::kUnitsPerCell;
            const leapgaze::Body body{0.6f * cellsPerM, 1.9f * cellsPerM};   // a man-sized body, a little wide: the head's aim is rough
            if (a.fixed) {   // [gameplay] leap_arc: the hostile monster nearest the circle, within a body and a half of it
                const leapgaze::Pick p = leapgaze::PickNear(a.gx * a.cells, a.gy * a.cells, 1.5f * body.radiusCells + 0.5f, lm, (int)a.seen);
                if (p.found) { a.monster = p.id; a.monsterCells = p.along; }
            } else {
                const leapgaze::Pick p = leapgaze::PickMonster(a.gx, a.gy, a.eyeH, a.down, PointCapCells(skill), lm, (int)a.seen, body);
                if (p.found) { a.monster = p.id; a.monsterCells = p.along; }
            }
        }
    }
    AcquireSRWLockExclusive(&g_leapLock);
    g_leapAim = a;
    ReleaseSRWLockExclusive(&g_leapLock);
    if (a.ok && leapgaze::PicksMonster(skill)) {
        const char* name = skill == leapgaze::kCharge ? "Charge" : "Leap Attack";
        const char* by = skill == leapgaze::kCharge ? "charge by gaze" : "leap by gaze";
        if (a.monster) LogF("%s: %s at monster %u, %.1f cells out %s (%u hostile read) - the game's lookups answer it", by, name, a.monster, a.monsterCells,
                            a.fixed ? "by the arc's circle" : "under the gaze", (unsigned)a.seen);
        else if (!a.polled) LogF("%s: %s - no monster poll lately (not a %s in F4?): the gaze's point on the ground", by, name,
                                 skill == leapgaze::kCharge ? "Paladin" : "Barbarian");
    }
    return a;
}

// One of the game's target lookups (the cast flags' 0x145534, the resolver's two, the map click's): true when it is a leap's by the gaze - *unit its answer,
// the monster the gaze is on or none. skill: the controller's skill where the hook has it (-1: asked of the controller).
bool LeapLookup(uintptr_t ret, int skill, void** unit) {
    const int which = ret == g_dispatchTargetRet ? 0 : ret == g_spellTargetRet || ret == g_spellHoverRet ? 1 : ret == g_clickTargetRet ? 2 : -1;
    if (which < 0 || !LeapGazeOn() || !g_heroUnit.load()) return false;
    if (skill < 0) skill = SpellSkill(g_heroUnit.load());
    if (!GazeSkill(skill)) return false;
    const LeapAim a = LeapAimNow(skill);
    if (!a.ok) return false;
    *unit = a.monster ? (void*)meleetouch::MonsterUnit(a.monster) : nullptr;   // (a monster gone since: none - the gaze's point instead)
    if (which == 2) {   // the click has asked: the cast is on its way
        AcquireSRWLockExclusive(&g_leapLock);
        if (g_leapAim.at == a.at) g_leapAim.done = true;
        ReleaseSRWLockExclusive(&g_leapLock);
        g_spellClick = {};
        if (pointwire::IsPoint(skill)) pointwire::CastDone();   // [gameplay] teleport_circle: the release's point is spent
    }
    return true;
}

// ---- [gameplay] whirlwind_stick_steer (vr/unleashed_whirl_steer.h, MPL 2.0 from D2R VR Unleashed 09c3093 by Berk) --------------------------------
// The Barbarian's Whirlwind steered by the walk stick, VR F4. A whirl cannot turn once it has begun (the game's server holds the hero to its spot and
// refuses every command until it ends; a held button's repeat then starts the next whirl at once), so the stick steers between whirls: while it is
// pushed past the game's own walk dead zone, each Whirlwind cast - a press, or a repeat of the held button - goes whirlsteer::AheadCells (10) cells
// where that push would walk (our view's right and ahead on the ground, as ViewStickToGame turns the walk; [hands] left_handed's swap is made before
// the pad's report). Only the answers to the game's own questions about the cast are ours, as leap_by_gaze's: its four target lookups answer none (no
// monster: the stick wins over the one near the aim) and the resolver's AttackPoint is the stick's spot. Nothing is pressed or held; the cast, its mana,
// its hits and its path are the game's. At rest, unticked, F1 - F3, the flat game, a menu, a Whirlwind armed for a touch ([melee_armed]) or the shield:
// the game's aim, as before. One decision a cast, made at its first question and kept for the others (200 ms at most, until the click has asked).
std::atomic<int32_t> g_whirlStick{0};      // the pad's left stick (x low word, y high word), as TurnStick last read it from the pad the game uses
std::atomic<ULONGLONG> g_whirlStickAt{0};  // ... when (0: never)
void WhirlStickNote(int16_t lx, int16_t ly) {
    g_whirlStick.store((int32_t)(((uint32_t)(uint16_t)ly << 16) | (uint16_t)lx), std::memory_order_relaxed);
    g_whirlStickAt.store(GetTickCount64(), std::memory_order_relaxed);
}
struct WhirlAim { bool ok = false, done = false; ULONGLONG at = 0; float gx = 0.0f, gy = 0.0f, sx = 0.0f, sy = 0.0f; };
SRWLOCK g_whirlLock = SRWLOCK_INIT;
WhirlAim g_whirlAim;

bool WhirlSteerOn() {
    return g_set.whirlStickSteer.load() && viewgate::F4() && g_enabled.load() && g_inWorld.load() && !gamestate::MenuOpen() && !shieldsmite::Casting() &&
           !meleetouch::TargetPending();
}
// This cast's decision: the stick's way on the grid, or not ok (the stick at rest or stale, no view): the game's aim.
WhirlAim WhirlAimNow() {
    namespace ws = unleashed::whirlsteer;
    const ULONGLONG now = GetTickCount64();
    AcquireSRWLockShared(&g_whirlLock);
    const WhirlAim last = g_whirlAim;
    ReleaseSRWLockShared(&g_whirlLock);
    if (!last.done && last.at && now - last.at < 200) return last;   // this cast's, asked again (at rest too: the cast's lookups agree)
    WhirlAim a;
    a.at = now;
    const int32_t packed = g_whirlStick.load(std::memory_order_relaxed);
    a.sx = (float)(int16_t)(packed & 0xFFFF) / 32767.0f;
    a.sy = (float)(int16_t)((uint32_t)packed >> 16) / 32767.0f;
    float wx = 0.0f, wz = 0.0f;
    if (ws::Fresh(g_whirlStickAt.load(std::memory_order_relaxed), now, 250)) {
        AcquireSRWLockShared(&g_stickLock); const StickFrame f = g_stickFrame; ReleaseSRWLockShared(&g_stickLock);
        if (f.valid && ws::GroundWay(a.sx, a.sy, f.camR, f.camF, &wx, &wz)) {
            AcquireSRWLockShared(&g_calLock); const Calib c = g_cal; ReleaseSRWLockShared(&g_calLock);
            aimpoint::GridDir(atan2f(wz, wx), xr::Running(), c.ok, c.mirror != 0, c.angle, &a.gx, &a.gy);   // the world's way onto the grid, as the hand's and the gaze's
            a.ok = std::isfinite(a.gx) && std::isfinite(a.gy);
        }
    }
    AcquireSRWLockExclusive(&g_whirlLock);
    g_whirlAim = a;
    ReleaseSRWLockExclusive(&g_whirlLock);
    return a;
}
// One of the game's target lookups (as LeapLookup): true when it is a steered Whirlwind's - its answer none. skill: the controller's skill where the hook has it.
bool WhirlLookup(uintptr_t ret, int skill, void** unit) {
    const int which = ret == g_dispatchTargetRet ? 0 : ret == g_spellTargetRet || ret == g_spellHoverRet ? 1 : ret == g_clickTargetRet ? 2 : -1;
    if (which < 0 || !WhirlSteerOn() || !g_heroUnit.load()) return false;
    if (skill < 0) skill = SpellSkill(g_heroUnit.load());
    if (skill != unleashed::whirlsteer::kWhirlwind) return false;
    const WhirlAim a = WhirlAimNow();
    if (which == 2) {   // the click has asked: the cast is on its way, the next (a repeat) decides anew
        AcquireSRWLockExclusive(&g_whirlLock);
        if (g_whirlAim.at == a.at) g_whirlAim.done = true;
        ReleaseSRWLockExclusive(&g_whirlLock);
        if (a.ok) g_spellClick = {};
    }
    if (!a.ok) return false;   // at rest: the game's own answers
    *unit = nullptr;
    return true;
}
// The resolver's AttackPoint for a steered Whirlwind: AheadCells out from `from` along the stick's way. False: the game's own point stays (the map's edge).
bool WhirlPointFor(const float from[2], const float game[2], float gx, float gy, float* px, float* py) {
    namespace ws = unleashed::whirlsteer;
    const bool ok = aimpoint::Point(from[0], from[1], gx, gy, ws::AheadCells, px, py);
    static ULONGLONG lastLog = 0;
    if (GetTickCount64() - lastLog > 500) {
        lastLog = GetTickCount64();
        AcquireSRWLockShared(&g_whirlLock); const WhirlAim a = g_whirlAim; ReleaseSRWLockShared(&g_whirlLock);
        LogF("whirlwind stick steer: Whirlwind aimed %.0f cells where the walk stick points (stick %.2f %.2f in the view, grid way %.2f %.2f) -> the point (%.1f, %.1f)%s; "
             "the game's own point was %.1f cells out ([gameplay] whirlwind_stick_steer)", ws::AheadCells, a.sx, a.sy, gx, gy, ok ? *px : game[0], ok ? *py : game[1],
             ok ? "" : " - REFUSED (the map's edge): the game's own point stays", std::hypot(game[0] - from[0], game[1] - from[1]));
    }
    return ok;
}

// "skill 54" for the log (a static buffer: the game's thread only)
const char* SkillWord(int skill) {
    static char b[24];
    snprintf(b, sizeof b, "skill %d", skill);
    return b;
}

// The resolver's AttackPoint for a leap by the gaze: `game` is the game's own point (from + its aim * the skill's distance) - its distance is the range the point
// is held to. False: the game's own point stays.
bool LeapPointFor(const float from[2], const float game[2], float* px, float* py) {
    AcquireSRWLockShared(&g_leapLock);
    const LeapAim a = g_leapAim;
    ReleaseSRWLockShared(&g_leapLock);
    if (!a.ok || !GazeSkill(a.skill)) return false;
    const float gameCells = std::hypot(game[0] - from[0], game[1] - from[1]);
    if (std::isfinite(gameCells) && gameCells > 0.0f) g_leapRange[RangeIndex(a.skill)].store(gameCells);
    const bool leap = leapgaze::IsMover(a.skill);   // Leap, Leap Attack, Charge ([gameplay] charge_by_gaze): the game's own point's distance is the range
    const float range = leap ? leapgaze::RangeCells(gameCells) : PointCapCells(a.skill);   // (a point skill: its cap - the game's own pad point is no range of its)
    leapgaze::Ground g = leapgaze::GroundCells(a.eyeH, a.down, range, leap ? leapgaze::kMaxCells : pointcast::kHardCapCells);
    if (a.fixed) g = {true, std::min(a.cells, range)};   // [gameplay] teleport_circle: the circle's distance, held to the range
    const bool ok = leapgaze::Point(from[0], from[1], a.gx, a.gy, g.cells, range, px, py, leap ? leapgaze::kMaxCells : pointcast::kHardCapCells);
    static ULONGLONG told = 0;
    if (told != a.at) {   // once a cast
        told = a.at;
        if (a.fixed)
            LogF("leap by gaze: %s - the arc's circle (teleport_circle) -> %.1f cells out along it (%.2f %.2f), the point (%.1f, %.1f)%s; the game's own point was %.1f cells out (%s)",
                 a.skill == leapgaze::kLeap ? "Leap" : a.skill == leapgaze::kLeapAttack ? (a.monster ? "Leap Attack at the monster by the circle" : "Leap Attack, no monster at the circle") : SkillWord(a.skill),
                 g.cells, a.gx, a.gy, ok ? *px : game[0], ok ? *py : game[1], ok ? "" : " - REFUSED (the map's edge): the game's own point stays", gameCells,
                 !leap ? "a point skill: held to [gameplay] point_max_cells" : range == gameCells ? "the range" : "not a leap's range: held to 40 cells, the game's leap holds it to its own");
        else LogF("leap by gaze: %s - %s -> %.1f cells out along it (%.2f %.2f), the point (%.1f, %.1f)%s; the game's own point was %.1f cells out (%s), eyes %.1f cells up, the gaze %.0f deg down",
             a.skill == leapgaze::kLeap ? "Leap" : a.skill == leapgaze::kLeapAttack ? "Leap Attack, no monster at the point" :
             a.skill == leapgaze::kCharge ? "Charge ([gameplay] charge_by_gaze), no monster under the gaze" : SkillWord(a.skill),
             a.fixed ? "the arc's circle (teleport_circle)" : g.met ? "the gaze meets the ground" : "the gaze meets no ground within the range", g.cells, a.gx, a.gy, ok ? *px : game[0], ok ? *py : game[1],
             ok ? "" : " - REFUSED (the map's edge): the game's own point stays", gameCells,
             !leap ? "a point skill: held to [gameplay] point_max_cells" : range == gameCells ? "the range" : "not a leap's range: held to 40 cells, the game's leap holds it to its own",
             a.eyeH, atanf(a.down) * 57.2957795f);
    }
    return ok;
}

void HookSpellResolve(void* mgr, void* unit, bool assist, float* x, float* y) {
    SpellCast cast;
    int skill = -1;
    const bool drawn = bowdrawwire::AimLive() && BowInHand();   // [hands] bow_draw: the 0.4 s after a released draw
    // [hands] throw_gesture / throw_by_grip: the 0.5 s after a released throw. Its cast is the controller's own and the unit is the hero the
    // aim function last worked on (g_heroUnit) even where IsHeroUnit's look-at test says no - the camera's look-at lags a hero who runs.
    const bool thrownLive = GestureAimLive() && ThrownInHand();
    // [hands] spell_aim_walking: the caster is the hero when it is the unit the aim function works on (g_heroUnit), as a throw's press already was - IsHeroUnit's
    // look-at test alone fails while the camera's look-at trails a walking hero, and then a spell went with the game's target (a player's Bone Spear, 0.212:
    // "always into the monster") while the cast flags' look (DispatchTargetOff, which never asks IsHeroUnit) had already taken it for a directed cast. Off: as before.
    const bool heroByAim = unit && unit == g_heroUnit.load() && (thrownLive || g_set.spellAimWalking.load());
    // F4 only: in F1, F2, F3 and the flat modes the game's own auto-target and aim assist stay as they are (the user, 2026-10-15)
    if (unit && x && y && LeapGazeOn() && (IsHeroUnit(unit) || unit == g_heroUnit.load()) && GazeSkill(skill = SpellSkill(unit))) {
        // [gameplay] leap_by_gaze, teleport_circle: the game's lookups answer the gaze's monster or none (LeapLookup), the aim assist is off, the point is the gaze's (or the circle's)
        const LeapAim a = LeapAimNow(skill);
        if (a.ok) { cast.directed = cast.leap = true; cast.gx = a.gx; cast.gy = a.gy; }
    } else if (WhirlAim w; unit && x && y && WhirlSteerOn() && (IsHeroUnit(unit) || unit == g_heroUnit.load()) &&
               (skill = SpellSkill(unit)) == unleashed::whirlsteer::kWhirlwind && (w = WhirlAimNow()).ok) {
        // [gameplay] whirlwind_stick_steer: the walk stick pushed - the lookups answer none (WhirlLookup), the aim assist is off, the point is the stick's
        // (WhirlPointFor, by HookAttackPoint). At rest: the branches below, as before.
        cast.directed = cast.whirl = true; cast.gx = w.gx; cast.gy = w.gy;
    } else if (viewgate::F4() && SpellAimWanted(drawn) && unit && x && y && AimByVector() &&
        !gamestate::MenuOpen() && (heroByAim || IsHeroUnit(unit)) && (skill = SpellSkill(unit)) >= 0)
        cast = SpellCastFor(skill, drawn);
    if (g_ptActive.load(std::memory_order_relaxed) && unit && IsHeroUnit(unit)) PressTraceCast(skill >= 0 ? skill : SpellSkill(unit), cast.directed);   // [debug] melee_press_trace
    const SpellCast outer = g_spellCast;   // a resolution inside this one is its own; this one's comes back after
    g_spellCast = cast;
    OrigSpellResolve(mgr, unit, cast.directed ? false : assist, x, y);
    g_spellCast = outer;
    if (shieldsmite::Casting() && x && y && unit && IsHeroUnit(unit) && SpellSkill(unit) == shieldsmite::kSmiteSkill) shieldsmite::Aim(x, y);   // [gameplay] shield_smite: aimed at the monster
    g_spellClick = {cast.directed, GetTickCount64()};   // whichever caller: the ones that click do it right after
    if (x && y)
        shottrace::Note("cast resolver (from 0x%llX): skill %d, %s, the point (%.1f, %.1f)", (unsigned long long)((uintptr_t)_ReturnAddress() - g_base), skill,
                        cast.directed ? (cast.point ? "directed, the point far out along the hand" : "directed, the game's aim") : "NOT directed - the game's own aim", *x, *y);
    if (thrownLive && !cast.directed) {   // a throw gesture's press, and the cast was not aimed along it: say why
        const bool hero = unit && (IsHeroUnit(unit) || unit == g_heroUnit.load());
        const char* why = !unit || !x || !y ? "no unit or point" :
                          !AimByVector() ? "[bow] mode is not 4" :
                          gamestate::MenuOpen() ? "a menu is open" :
                          !hero ? "the unit is not recognised as the hero (the camera's look-at lags a walking hero)" :
                          skill < 0 ? "the controller has no skill for this cast" :
                          skill != 0 && skill != 2 && !gamestate::SkillAimed(skill) ? "the skill is not the throw (0 / 2) nor one that flies" :
                          skill < 1024 && ((g_set.autoKeep[skill >> 6].load() >> (skill & 63)) & 1) ? "[autotarget] keeps the game's auto-target for this skill" :
                          "no heading on the ground";
        LogF("throw gesture: the cast (skill %d) was NOT aimed along the throw - %s", skill, why);
    } else if (!cast.directed && unit && x && y && g_set.spellAim.load() && viewgate::F4() && unit == g_heroUnit.load()) {
        // [hands] spell_aim: the hero's cast of a spell that flies went with the game's target - say why, every 2 s at most (a player's Bone Spear, 0.212, left no trace)
        const int s = skill >= 0 ? skill : SpellSkill(unit);
        const bool kept = s >= 0 && s < 1024 && ((g_set.autoKeep[s >> 6].load() >> (s & 63)) & 1);
        static ULONGLONG told = 0;
        if (s >= 0 && gamestate::SkillAimed(s) && !GazeSkill(s) && GetTickCount64() - told > 2000) {
            told = GetTickCount64();
            const char* why = !AimByVector() ? (g_set.bowMode.load() != 4 ? "[bow] mode is not 4" :
                                                "no skill button (A B X Y RB, the right trigger) was down as the game read the cast")
                            : gamestate::MenuOpen() ? "a menu is open"
                            : !IsHeroUnit(unit) && !g_set.spellAimWalking.load() ? "the caster was not recognised as the hero (the camera's look-at trails a walking hero; [hands] spell_aim_walking is off)"
                            : kept ? "[autotarget] keeps the game's auto-target for this skill"
                            : g_set.spellAimBy.load() == 1 ? "no heading of the view on the ground ([hands] spell_aim_by 1: no fresh view, or the head looks straight down)"
                            : "no heading of the hand on the ground";
            LogF("spell aim: skill %d went with the game's target, NOT along the hand - %s", s, why);
        }
    }
    if (cast.directed) {
        static ULONGLONG told = 0;
        if (thrownLive || GetTickCount64() - told > 2000) {
            told = GetTickCount64();
            LogF("spell aim: skill %d from 0x%llX, the %s %.2f %.2f -> %.1f %.1f (%s; the game's target and aim assist off for this cast)",
                 skill, (unsigned long long)((uintptr_t)_ReturnAddress() - g_base), cast.view ? "view" : "hand", cast.gx, cast.gy, *x, *y,
                 cast.view ? "the point out where the head looks, [hands] spell_aim_by 1" : cast.point ? "the point far out along the hand" : "the game's aim turned to the hand");
        }
    }
}

// The tap's click asking for its target, just after a directed resolution: none, once.
bool ClickTargetOff(uintptr_t ret) {
    if (ret != g_clickTargetRet) return false;
    const ULONGLONG age = GetTickCount64() - g_spellClick.at;
    const bool off = g_spellClick.directed && age < 100;
    shottrace::Note("the click's second target lookup: %s (%llu ms after the resolver)", off ? "answered none (a directed cast)" : "the game's own answer", (unsigned long long)age);
    static ULONGLONG told = 0;
    if ((off || g_spellAimHook.load() == 1) && GetTickCount64() - told > 2000) {
        told = GetTickCount64();
        LogF("spell aim: the map click asks its target - %s", off ? "none (a directed cast)" :
             g_spellClick.directed ? "the game's (the directed cast too long ago)" : "the game's (not a directed cast)");
    }
    g_spellClick = {};
    return off;
}

// [gameplay] melee_touch: the press the touch made (melee_touch.cpp) asks the game's target lookups - the resolver's two
// and the map click's - for the monster the blade touched, for 350 ms; the game's own attack then goes to it (the resolver
// aims at the unit's place, the click attacks the unit). Looked up by its id then and there, on the game's UI thread.
void* TouchedTarget(uintptr_t ret) {
    if ((ret != g_spellTargetRet && ret != g_spellHoverRet && ret != g_clickTargetRet) || !meleetouch::TargetPending()) return nullptr;
    return (void*)meleetouch::TargetUnit(ret == g_clickTargetRet ? 2 : 1);
}

// [gameplay] aim_no_chase: the cast flags' own look at the controller's target (0x145534, inside 0x1454A0) for a cast that goes along the hand. The resolver's and the
// click's looks are none for it already; this one is the game's first, made before them, and with a unit found (a monster near the aim) it clears the flags' Stand Still
// byte - a cast AT that unit - so the click, which has no target left and no Stand Still, is a plain click on the ground: the hero RUNS to the point (the pad's cast of
// the log of 2026-10-14 18:05, 3 ms after A went down; and, with the monster in front of the aim, "he runs up to it instead of shooting"). None here, the flags keep
// their Stand Still and the cast is the same cast in place as one with no monster near. `skill`: the controller's skill where the hook has it (-1: asked of the controller).
bool DispatchTargetOff(int skill) {
    if (!g_set.aimNoChase.load() || g_spellAimHook.load() != 1 || !viewgate::F4()) return false;   // F4 only, like the guards of the shot
    if (shieldsmite::Casting() || meleetouch::TargetPending()) return false;   // casts made to go AT a target keep the game's own
    void* unit = g_heroUnit.load();
    const bool drawn = bowdrawwire::AimLive() && BowInHand();
    if (!unit || !SpellAimWanted(drawn) || !AimByVector() || gamestate::MenuOpen()) return false;
    if (skill < 0 && (skill = SpellSkill(unit)) < 0) return false;
    return SpellCastFor(skill, drawn).directed;
}
// What the cast flags' look gets back: the game's `answer`, or none when `off`. [debug] shot_trace tells which, and what the game found when it was let ask.
void* DispatchAnswer(void* answer, bool off, void* peeked = nullptr) {
    if (shottrace::Active()) {
        char u[220];
        shottrace::UnitText(off ? peeked : answer, g_heroUnit.load(), u, sizeof u);
        shottrace::Note("the cast flags' own look at the controller's target (0x1454A0 clears Stand Still when it finds one): %s%s",
                        off ? "answered none (a directed cast, [gameplay] aim_no_chase); the game would have answered: " : "the game's answer: ", u);
    }
    if (off) {
        static ULONGLONG told = 0;
        if (GetTickCount64() - told > 5000) {
            told = GetTickCount64();
            Log("spell aim: the cast flags' own look at the controller's target answered none (a directed cast) - the game keeps Stand Still for it, so a monster near the aim does not send the hero after it ([gameplay] aim_no_chase)");
        }
    }
    return off ? nullptr : answer;
}

// ---- the Kurast sewer stairs (vr/sewer_interaction.h) ----------------------------------------------------------------------------
// The game's Interact query (the controller's target for skill 357, this same lookup) feeds both its "(A) Interact" prompt and the
// A press. When it finds nothing in Kurast Bazaar or Upper Kurast, VR F4, the sewer warp the head faces nearby is offered - if the
// game's own reach and line-of-sight test (0x348650) accepts it. Any target the game found keeps priority. From bearstonem/d2r-pcvr
// (MIT, v0.3.20: vr/vrcam.cpp NearbySewerInteraction), with its audit of the layout it reads.
constexpr int kInteractSkill = 357;

bool SewerLayoutReady() {
    static std::atomic<bool> ready{false};
    if (ready.load()) return true;
    static thread_local ULONGLONG tried = 0;
    const ULONGLONG now = GetTickCount64();
    if (now - tried < 1000) return false;
    tried = now;
    // The room's first unit and the next one (+0x160), its neighbours, the dynamic path's room, a tile's static x/y, and the reach and
    // line test inside 0x348650 - untouched instructions inside each, as 3.3.93787 has them.
    static const uint8_t first[] = {0x48,0x8B,0x81,0xA8,0,0,0,0xC3};
    static const uint8_t next[] = {0x48,0x8B,0x81,0x60,0x01,0,0};
    static const uint8_t neighbors[] = {0x8B,0x41,0x40,0x41,0x89,0,0x48,0x8B,0x01,0x48,0x89,0x02,0xC3};
    static const uint8_t dynamic[] = {0x48,0x8B,0x41,0x20,0xC3};
    static const uint8_t sy[] = {0x48,0x8B,0x46,0x38,0x8B,0x58,0x14};
    static const uint8_t sx[] = {0x48,0x8B,0x46,0x38,0x8B,0x40,0x10};
    static const uint8_t range[] = {0x4D,0x8B,0xF1,0x45,0x8B,0xF8,0x48,0x8B,0xF2,0x48,0x8B,0xF9};
    static const uint8_t line[] = {0x41,0xB8,0x04,0x08,0,0,0x48,0x8B,0xD6,0x48,0x8B,0xCF,0xE8,0x5B,0x7B,0,0};
    const bool found = Matches(0x2EFD90, first, sizeof first) && Matches(0x34B4CE, next, sizeof next) && Matches(0x2EFDE0, neighbors, sizeof neighbors) &&
                       Matches(0x341C30, dynamic, sizeof dynamic) && Matches(0x18A88D, sy, sizeof sy) && Matches(0x18A8B8, sx, sizeof sx) &&
                       Matches(0x348668, range, sizeof range) && Matches(0x348734, line, sizeof line);
    static std::atomic<bool> told{false};
    if (found) { ready.store(true); Log("vrcam: Kurast sewer stairs - the game's room lists and its reach/line test verified: A takes the stairs standing"); }
    else if (!told.exchange(true)) Log("vrcam: Kurast sewer stairs - the game's layout is not 3.3.93787's (another build?): the game's own selection only");
    return found;
}

// The client's local hero (the game's LocalIndex and ClientPlayer) and its area, by D2RLoader's own accessor. 0 when not there.
uintptr_t SewerHero() noexcept {
    const uintptr_t indexFn = d2rsig::Addr(RVA_SEWER_LOCAL_INDEX), playerFn = d2rsig::Addr(RVA_SEWER_CLIENT_PLAYER);
    if (!indexFn || !playerFn) return 0;
    __try {
        const int index = reinterpret_cast<int (*)()>(indexFn)();
        if (index < 0 || index >= 8) return 0;
        const uintptr_t unit = reinterpret_cast<uintptr_t (*)(int)>(playerFn)(index);
        if (unit < 0x10000 || *reinterpret_cast<const volatile uint32_t*>(unit) != 0) return 0;
        return unit;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}
D2RL::Reimplementations::GetLevelIdFromUnitFn SewerGetLevel() noexcept {   // apart from SewerLevel: a static's guard and __try don't mix (C2712)
    static const auto getLevel = []() -> D2RL::Reimplementations::GetLevelIdFromUnitFn {
        const HMODULE core = GetModuleHandleW(L"D2RCore.dll");
        return core ? reinterpret_cast<D2RL::Reimplementations::GetLevelIdFromUnitFn>(
                          GetProcAddress(core, MAKEINTRESOURCEA(D2RL::Reimplementations::GetLevelIdFromUnitInfo.ordinal)))
                    : nullptr;
    }();
    return getLevel;
}
int SewerLevel(uintptr_t hero) noexcept {
    const auto getLevel = SewerGetLevel();
    if (!getLevel || !hero) return 0;
    __try { return getLevel(reinterpret_cast<const void*>(hero)); } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
}

// The head's heading on the game's grid (any length), false when the camera's axes are not known: the sewer stairs' and walk_enter's facing.
bool HeadGridDir(float* gx, float* gy) {
    float bx = 0.0f, bz = 0.0f;   // the camera's back axis: the head looks along its negative
    bool axes = false;
    AcquireSRWLockShared(&g_skyLock);
    const SkyView& view = g_skyView[g_eye.load() & 1];
    if (view.axes_ok) { bx = view.axes[6]; bz = view.axes[8]; axes = true; }
    ReleaseSRWLockShared(&g_skyLock);
    if (!axes || !std::isfinite(bx) || !std::isfinite(bz) || bx * bx + bz * bz < 1e-6f) return false;
    AcquireSRWLockShared(&g_calLock); const Calib c = g_cal; ReleaseSRWLockShared(&g_calLock);
    aimpoint::GridDir(atan2f(-bz, -bx), xr::Running(), c.ok, c.mirror != 0, c.angle, gx, gy);
    return std::isfinite(*gx + *gy);
}

// The walk stick's direction (x right, y forward of the view) on the game's grid, as HeadGridDir does the head's: the view's right and forward
// on the ground, the stick between them. False when the camera's axes are not known. [input] walk_enter: pushing into a doorway.
bool StickGridDir(float sx, float sy, float* gx, float* gy) {
    float r[2] = {}, b[2] = {};
    bool axes = false;
    AcquireSRWLockShared(&g_skyLock);
    const SkyView& view = g_skyView[g_eye.load() & 1];
    if (view.axes_ok) { r[0] = view.axes[0]; r[1] = view.axes[2]; b[0] = view.axes[6]; b[1] = view.axes[8]; axes = true; }
    ReleaseSRWLockShared(&g_skyLock);
    const float rl = std::hypot(r[0], r[1]), bl = std::hypot(b[0], b[1]);
    if (!axes || !std::isfinite(rl + bl) || rl < 1e-3f || bl < 1e-3f) return false;
    const float wx = sx * r[0] / rl - sy * b[0] / bl, wz = sx * r[1] / rl - sy * b[1] / bl;   // (the head looks along -back)
    if (wx * wx + wz * wz < 1e-6f) return false;
    AcquireSRWLockShared(&g_calLock); const Calib c = g_cal; ReleaseSRWLockShared(&g_calLock);
    aimpoint::GridDir(atan2f(wz, wx), xr::Running(), c.ok, c.mirror != 0, c.angle, gx, gy);
    return std::isfinite(*gx + *gy);
}

uintptr_t NearbySewerWarp() {
    if (!g_enabled.load() || !FullBody() || gamestate::MenuOpen()) return 0;
    const uintptr_t hero = SewerHero();
    const int level = SewerLevel(hero);
    if (!sewerinteraction::Area(level) || !SewerLayoutReady()) return 0;
    float gx = 0.0f, gy = 0.0f;
    if (!HeadGridDir(&gx, &gy)) return 0;
    const uintptr_t reach = d2rsig::Addr(RVA_SEWER_REACH);
    const sewerinteraction::Result r = sewerinteraction::Find(hero, level, gx, gy,
        [](uintptr_t at, auto& value) { return at >= 0x10000 && at <= UINTPTR_MAX - sizeof value && SafeRead(&value, reinterpret_cast<const void*>(at), sizeof value); },
        [reach](uintptr_t local, uintptr_t tile) {
            // the game's own reach AND line test: never through a wall, never farther than the game reaches
            if (!reach) return false;
            __try { return reinterpret_cast<int (*)(uintptr_t, uintptr_t, int, void*)>(reach)(local, tile, 0, nullptr) != 0; }
            __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
        });
    static thread_local ULONGLONG reported = 0;
    if (const ULONGLONG now = GetTickCount64(); (r.warps || r.unit) && now - reported >= 1000) {
        reported = now;
        LogF("vrcam: Kurast sewer stairs - area %d: %u near, %u faced, %s (id %u, %.2f cells; %u units, %u tiles looked at)", level, r.warps, r.facing,
             r.unit ? "offered to A" : "none in reach", r.id, r.distance, r.visited, r.tiles);
    }
    return r.unit;
}

// ---- [input] walk_enter (vr/walk_enter.h): VR F4, walking into a portal, stairs or a cave mouth enters it --------------------------------
// The frame's thread gathers the portals and warps round the hero (the sewer stairs' room walk, read only), picks the one he walks into and
// offers it; the game's thread, in the interact target's lookup, asks the game's own reach and line test (0x348650) about that one; the machine
// then presses the pad's A once (ApplyActions) with the interact lookups answered with the unit (HookInteractTarget, HookSpellTarget) - the
// game's own interact, as a press of A on a highlighted portal. Never a level change of ours.
std::atomic<uintptr_t> g_walkEnterAsk{0};        // the target offered (frame thread) ...
std::atomic<uintptr_t> g_walkEnterOk{0};         // ... the one the game's reach test took (game thread), 0: refused
std::atomic<ULONGLONG> g_walkEnterOkAt{0};
std::atomic<uintptr_t> g_walkEnterPress{0};      // the press's unit (frame thread), stamped every frame it lasts
std::atomic<ULONGLONG> g_walkEnterPressAt{0};

bool GameReachTest(uintptr_t reach, uintptr_t local, uintptr_t unit) noexcept {   // (apart: __try and objects don't mix, C2712)
    __try { return reinterpret_cast<int (*)(uintptr_t, uintptr_t, int, void*)>(reach)(local, unit, 0, nullptr) != 0; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

void WalkEnterGameTick() {
    const uintptr_t ask = g_walkEnterAsk.load(std::memory_order_acquire);
    if (!ask) return;
    const uintptr_t hero = SewerHero(), reach = d2rsig::Addr(RVA_SEWER_REACH);
    bool ok = false;
    if (hero && reach) ok = GameReachTest(reach, hero, ask);
    g_walkEnterOk.store(ok ? ask : 0);
    g_walkEnterOkAt.store(GetTickCount64(), std::memory_order_release);
}

uintptr_t WalkEnterPressTarget() {
    const ULONGLONG at = g_walkEnterPressAt.load(std::memory_order_acquire), now = GetTickCount64();
    if (!at || now < at || now - at > 200 || !viewgate::F4()) return 0;   // (the frames stopped: no press held for ever)
    return g_walkEnterPress.load();
}

// [input] flat_walk_enter (vr/walk_enter.h Click): flat F2 / F3, the click under way - its unit answers the map click's target lookup
// (HandAnswer) and the game's hover is compared with it (HookMouseGround). Stamped every frame it lasts.
std::atomic<uintptr_t> g_walkClickUnit{0};
std::atomic<ULONGLONG> g_walkClickAt{0};
uintptr_t FlatWalkClickUnit() {
    const ULONGLONG at = g_walkClickAt.load(std::memory_order_acquire), now = GetTickCount64();
    if (!at || now < at || now - at > 200 || !FlatRules()) return 0;   // (the frames stopped: nothing answered for ever)
    return g_walkClickUnit.load();
}
bool PortalClick(bool down);   // (vr/combat/combat_ticks.cpp: the left button through the window, as [input] portal_auto's click)

// Once a frame (VrFrame). One walk-in per mode: VR F4 ([input] walk_enter: the pad's A, the interact lookups answered) or flat F2 / F3 with
// mouse look and W A S D ([input] flat_walk_enter: the mouse's point on the target, the game's own left click - in place of portal_auto).
// The same target, rules and no-bounce guard for both (vr/walk_enter.h).
void WalkEnterFrame() {
    enum class Mode { None, Vr, Flat };
    static walkenter::Machine machine;
    static walkenter::Heading heading;
    static walkenter::Click click;
    static bool toldLayout = false, forcing = false;
    const ULONGLONG now = GetTickCount64();
    const bool live = g_enabled.load() && g_inWorld.load();
    const bool vrOn = g_set.walkEnter.load() && live && FullBody();
    bool flatOn = false;
    if (!vrOn && g_set.flatWalkEnter.load() && live && FlatRules()) {
        const int view = ArView() ? FlatRulesView() : ViewNow();   // (VR F5: flat F3's - its ViewNow() is 5)
        flatOn = (view == 2 || view == 3) && ShooterActive() && KeyMoveMode();
    }
    const Mode mode = vrOn ? Mode::Vr : flatOn ? Mode::Flat : Mode::None;
    const char* key = mode == Mode::Flat ? "flat_walk_enter" : "walk_enter";
    walkenter::In in;
    in.now = now;
    in.areaGen = g_areaSetGen.load();
    walkenter::Options opt;
    if (mode == Mode::Flat) {
        in.radius = g_set.flatWalkEnterRadius.load();
        opt.warps = g_set.flatWalkEnterWarps.load();
        opt.waypoints = g_set.flatWalkEnterWaypoints.load();
    } else {
        in.radius = g_set.walkEnterRadius.load();
        opt.warps = g_set.walkEnterWarps.load();
        opt.waypoints = g_set.walkEnterWaypoints.load();
    }
    in.delayMs = g_set.walkEnterDelay.load();
    opt.radiusCells = in.radius;
    const bool layout = mode != Mode::None && SewerLayoutReady();
    if (mode != Mode::None && !layout && !toldLayout) {
        toldLayout = true;
        LogF("vrcam: walk into portals and stairs - the game's room lists / reach test not as on 3.3.93787 (another build?): off ([input] %s)", key);
    }
    const uintptr_t hero = layout ? SewerHero() : 0;
    bool keys = false, forward = false;   // flat: a move key held (as portal_auto), W among them
    if (mode == Mode::Flat && GameFocused() && !ChatOpen()) {
        auto held = [](int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; };
        forward = held('W');
        keys = forward || held('A') || held('S') || held('D');
    }
    in.wanted = hero && !gamestate::MenuOpen() &&
                (mode == Mode::Flat || (g_interactHooked.load() && !itemgrabwire::Pressing() && !pointpickup::PressId()));
    walkenter::Candidate cands[48];
    int n = 0;
    float hx = 0.0f, hy = 0.0f;
    if (in.wanted)
        n = walkenter::Gather(hero,
            [](uintptr_t at, auto& value) { return at >= 0x10000 && at <= UINTPTR_MAX - sizeof value && SafeRead(&value, reinterpret_cast<const void*>(at), sizeof value); },
            [](uint32_t type, uint32_t cls) {
                return type == walkenter::kTileType ? walkenter::Kind::WarpTile : walkenter::OfObjectKind(ObjectKindOf(cls));
            },
            cands, 48, &hx, &hy);
    in.heroOk = in.wanted && hx > 0.0f && hy > 0.0f;
    in.heroX = hx;
    in.heroY = hy;
    heading.Step(now, in.heroOk, hx, hy);
    float sx = 0.0f, sy = 0.0f;
    const bool stick = mode == Mode::Vr && in.heroOk && WalkStickNow(&sx, &sy);   // VR: the walk stick held - pushing into a doorway walks too
    if (mode == Mode::Flat) {
        in.moving = keys;
    } else {
        uint32_t animMode = 0;
        const bool modeOk = in.heroOk && SafeRead(&animMode, reinterpret_cast<const void*>(hero + 0xC), sizeof animMode);
        in.moving = (modeOk && (animMode == 2 || animMode == 3 || animMode == 6)) || heading.Moving(now) || stick;   // walk, run, town walk
    }
    float dx = 0.0f, dy = 0.0f;
    bool haveDir = heading.Dir(now, &dx, &dy);
    const char* dirFrom = "his walk";
    // pressed against the doorway, his place still: where the stick pushes (VR), else where he looks (VR: the head; flat: the camera, while W
    // walks that way)
    if (!haveDir && stick) { haveDir = StickGridDir(sx, sy, &dx, &dy); dirFrom = "the stick"; }
    if (!haveDir && (mode == Mode::Flat ? forward : in.moving)) { haveDir = HeadGridDir(&dx, &dy); dirFrom = mode == Mode::Flat ? "the camera" : "the head"; }
    const walkenter::Pick pick = in.heroOk ? walkenter::Choose(cands, n, hx, hy, dx, dy, haveDir, opt, machine.nearUnit()) : walkenter::Pick{};
    const walkenter::Candidate* c = pick.index >= 0 ? &cands[pick.index] : nullptr;
    in.unit = c ? c->unit : 0;
    in.nearestAny = pick.nearestAny;
    g_walkEnterAsk.store(in.unit, std::memory_order_release);
    const bool fresh = now - g_walkEnterOkAt.load(std::memory_order_acquire) < 300;
    in.accepted = in.unit && fresh && g_walkEnterOk.load() == in.unit;
    const walkenter::Out o = machine.Step(in);
    // VR: the pad's A while the press lasts
    if (o.press && mode == Mode::Vr) {
        g_walkEnterPress.store(o.press);
        g_walkEnterPressAt.store(now, std::memory_order_release);
    } else {
        g_walkEnterPressAt.store(0, std::memory_order_release);
        g_walkEnterPress.store(0);
    }
    // flat: the mouse's click on it
    if (o.started && mode == Mode::Flat && c) {
        // [input] portal_aim_box: an object's point where the game's own hover finds it (its selection box's middle), not its feet
        float ax = c->x, ay = c->y, bx = 0.0f, by = 0.0f;
        if (c->type == walkenter::kObjectType && ObjectAimFromFeet(c->cls, &bx, &by)) { ax += bx; ay += by; }
        click.Start(now, c->unit, ax, ay, in.areaGen);
    }
    const uintptr_t aimed = click.unit();
    const walkenter::ClickOut k = click.Step(now, mode == Mode::Flat && in.wanted, in.areaGen, aimed && g_portalHover.load(std::memory_order_acquire),
                                             ClickLookupHooked());
    if (k.force) {
        g_walkClickUnit.store(aimed);
        g_walkClickAt.store(now, std::memory_order_release);
        g_portalForceX.store(2.0f * k.x);   // (world units: twice the cell)
        g_portalForceZ.store(2.0f * k.y);
        if (!g_portalForce.exchange(true, std::memory_order_release)) g_portalHover.store(false);   // a new aim: the hover found from now on
        forcing = true;
    } else if (forcing) {
        forcing = false;
        g_walkClickAt.store(0, std::memory_order_release);
        g_walkClickUnit.store(0);
        g_portalForce.store(false, std::memory_order_release);
        g_portalHover.store(false);
    }
    if (k.up) PortalClick(false);
    if (k.down) PortalClick(true);
    static unsigned told = 0;
    if (o.started && c && (++told <= 30 || told % 25 == 0))
        LogF("vrcam: walked into a %s (class %u, id %u, %.1f cells, heading by %s) - %s ([input] %s)", walkenter::KindName(c->kind), c->cls, c->id,
             pick.dist, dirFrom, mode == Mode::Flat ? "the game's mouse point on it, its own click next" : "the game's interact pressed on it", key);
    static unsigned toldClick = 0;
    if ((k.clicked || k.gaveUp) && ++toldClick <= 30)
        Log(k.gaveUp ? "vrcam: flat: walked in - the game's hover did not show it in 0.7 s: no click ([input] flat_walk_enter)"
            : aimed && g_portalHover.load(std::memory_order_acquire)
                ? "vrcam: flat: walked in - the left button clicked on it, the game's own hover on it (the game's own click; [input] flat_walk_enter)"
                : "vrcam: flat: walked in - the left button clicked on it, the click's target lookup answered with it, the game's own hover NOT on it "
                  "(the game's own click; [input] flat_walk_enter; portal_aim_box puts its point where the hover finds it)");
    static ULONGLONG missAt = 0;   // walking right by one and not taking it: why (the next test's log)
    if (!c && pick.nearIndex >= 0 && in.moving && now - missAt > 3000) {
        missAt = now;
        const walkenter::Candidate& m = cands[pick.nearIndex];
        LogF("vrcam: walking %.1f cells from a %s (class %u, id %u) - not taken: %s ([input] %s)", pick.nearDist, walkenter::KindName(m.kind), m.cls, m.id,
             !machine.armed() ? "not armed yet (came out of one, or pressed one: walk radius + 1 cells away from every portal and warp first)"
             : pick.nearCos <= -1.5f ? "no heading known"
             : pick.nearCos < walkenter::kFacingCos ? "heading past it, not at it" : "?", key);
    }
    if (c && pick.kept && o.started)
        LogF("vrcam: the level warp kept while pushing into its doorway (%.1f cells from its point) ([input] %s)", pick.dist, key);
    static ULONGLONG refusedAt = 0;
    if (c && in.moving && machine.armed() && fresh && !in.accepted && now - refusedAt > 5000) {
        refusedAt = now;
        LogF("vrcam: walking into a %s (class %u, %.1f cells) - the game's own reach / line test refused it: not entered ([input] %s)",
             walkenter::KindName(c->kind), c->cls, pick.dist, key);
    }
}

thread_local bool t_touchAnswer = false;   // [debug] melee_press_trace: the lookup was answered with the touched monster

// [input] vr_body_pick_hand (vr/vr_body_pick.h, F4): the resolver's two lookups and the map click's answer the unit the aiming hand points at - a hostile
// monster for an attack, an object or an NPC for interact (skill 357) - after everything above has had its say (leap, smite, touch, a directed cast's none).
// The cast flags' look (0x145534) only swaps the target the game found itself: none found, none - the cast stays in place, the hero never runs after what
// only the hand picked. None of ours: the game's answer.
void* HandAnswer(uintptr_t ret, int skill, void* game) {
    if (ret == g_clickTargetRet && FlatRules()) {   // [input] flat_body_target: flat, the map click's lookup - the crosshair's unit
        if (const uintptr_t walked = FlatWalkClickUnit()) return (void*)walked;   // [input] flat_walk_enter: the portal or warp walked into, its click under way
        // [input] flat_pickup_key_on / flat_item_hitbox: an item first - the pick-up key's while its press is under way, Alt's by its hitbox
        if (const uintptr_t item = FlatItemClickAnswer((uintptr_t)game)) return (void*)item;
        const uintptr_t flat = FlatClickTarget((uintptr_t)game);
        return flat ? (void*)flat : game;
    }
    if (!g_set.vrBodyPickHand.load() || !viewgate::F4()) return game;
    if (ret != g_spellTargetRet && ret != g_spellHoverRet && ret != g_clickTargetRet && !(ret == g_dispatchTargetRet && game)) return game;
    if (skill < 0 && g_heroUnit.load()) skill = SpellSkill(g_heroUnit.load());
    const uintptr_t hand = VrHandTarget(vrbody::AskOf(skill));
    return hand ? (void*)hand : game;
}
bool ClickLookupHooked() { return g_spellAimHook.load() == 1 && g_clickTargetRet != 0; }
int LookupOf(uintptr_t ret) {
    return ret == g_dispatchTargetRet ? presstrace::kDispatch : ret == g_spellTargetRet ? presstrace::kResolver : ret == g_spellHoverRet ? presstrace::kHover
         : ret == g_clickTargetRet ? presstrace::kClick : -1;
}

void* SpellTargetFor(void* mgr, int skill, uintptr_t ret) {
    if (void* leap = nullptr; LeapLookup(ret, skill, &leap)) return leap;   // [gameplay] leap_by_gaze: the gaze's monster, or none
    if (void* none = nullptr; WhirlLookup(ret, skill, &none)) return none;   // [gameplay] whirlwind_stick_steer: none, the stick's spot instead
    if (ret == g_dispatchTargetRet) {
        const bool off = DispatchTargetOff(skill);
        void* t = off && !shottrace::Active() ? nullptr : OrigSpellTarget(mgr, skill);   // asked anyway while a shot is traced: to say what the game found
        return DispatchAnswer(off ? nullptr : HandAnswer(ret, skill, t), off, t);
    }
    if (shieldsmite::Casting()) {   // [gameplay] shield_smite: the monster the shield touched is the cast's target
        if (const int where = ret == g_spellTargetRet ? 1 : ret == g_clickTargetRet ? 2 : 0)
            if (void* t = shieldsmite::Target(where, skill)) return t;
    }
    if (void* t = TouchedTarget(ret)) { t_touchAnswer = true; return t; }
    if ((g_spellCast.directed && ret == g_spellTargetRet) || ClickTargetOff(ret)) return nullptr;
    void* t = OrigSpellTarget(mgr, skill);
    if (!t && skill == kInteractSkill) t = reinterpret_cast<void*>(NearbySewerWarp());   // the Kurast sewer stairs, standing
    return HandAnswer(ret, skill, t);   // [input] vr_body_pick_hand
}
void* HookSpellTarget(void* mgr, int skill) {
    const uintptr_t ret = (uintptr_t)_ReturnAddress();
    t_touchAnswer = false;
    void* t = SpellTargetFor(mgr, skill, ret);
    // [input] point_pickup (F4): A on an item casts Interact, whose target is asked here too (the game's answer: the nearest item) - the pointed item
    // instead, as InteractTarget answers it, so the prompt and the press agree. An object or NPC the hand points at ([input] vr_body_pick_hand) comes first.
    if (skill == kInteractSkill && (pointpickup::PressId() || !VrHandTarget(vrbody::Ask::Interact)))
        t = reinterpret_cast<void*>(PointPickupAnswer(reinterpret_cast<uintptr_t>(t)));
    if (skill == kInteractSkill && !pointpickup::PressId() && !itemgrabwire::Pressing())   // [input] walk_enter: the portal or warp walked into, while its press lasts
        if (const uintptr_t walked = WalkEnterPressTarget()) t = reinterpret_cast<void*>(walked);
    if (g_ptActive.load(std::memory_order_relaxed))
        if (const int which = LookupOf(ret); which >= 0) PressTraceLookup(which, t, t_touchAnswer);   // [debug] melee_press_trace
    return t;
}

void* SpellHoverFor(int index, uintptr_t ret) {
    if (void* leap = nullptr; LeapLookup(ret, -1, &leap)) return leap;   // [gameplay] leap_by_gaze, as SpellTargetFor
    if (void* none = nullptr; WhirlLookup(ret, -1, &none)) return none;   // [gameplay] whirlwind_stick_steer, as SpellTargetFor
    if (ret == g_dispatchTargetRet) {
        const bool off = DispatchTargetOff(-1);
        void* t = off && !shottrace::Active() ? nullptr : OrigSpellHover(index);
        return DispatchAnswer(off ? nullptr : HandAnswer(ret, -1, t), off, t);
    }
    if (shieldsmite::Casting()) {   // [gameplay] shield_smite, as HookSpellTarget
        if (const int where = ret == g_spellHoverRet ? 1 : ret == g_clickTargetRet ? 2 : 0)
            if (void* t = shieldsmite::Target(where, -1)) return t;
    }
    if (void* t = TouchedTarget(ret)) { t_touchAnswer = true; return t; }
    if ((g_spellCast.directed && ret == g_spellHoverRet) || ClickTargetOff(ret)) return nullptr;
    return HandAnswer(ret, -1, OrigSpellHover(index));   // [input] vr_body_pick_hand
}
void* HookSpellHover(int index) {
    if (t_flatClickNoHover) return nullptr;   // [input] flat_shot_at_crosshair: the flat click under way is a shot at the crosshair (vr/input/flat_click.cpp)
    const uintptr_t ret = (uintptr_t)_ReturnAddress();
    t_touchAnswer = false;
    void* t = SpellHoverFor(index, ret);
    if (g_ptActive.load(std::memory_order_relaxed))
        if (const int which = LookupOf(ret); which >= 0) PressTraceLookup(which, t, t_touchAnswer);   // [debug] melee_press_trace
    return t;
}

// `fn` ends in a jump to `to` (an E9 rel32 in its first 0x80 bytes): a tail call.
bool TailJumpsTo(uint64_t fn, uint64_t to) {
    const uintptr_t f = d2rsig::Addr(fn), t = d2rsig::Addr(to);
    uint8_t b[0x80];
    if (!f || !t || !SafeRead(b, (const void*)f, sizeof b)) return false;
    for (size_t i = 0; i + 5 <= sizeof b; ++i) {
        int32_t rel;
        memcpy(&rel, b + i + 1, 4);
        if (b[i] == 0xE9 && f + i + 5 + rel == t) return true;
    }
    return false;
}

// The call that returns at `ret` goes to `fn` (an E8 rel32 just before it).
bool CallsTo(uint64_t ret, uint64_t fn) {
    const uintptr_t r = d2rsig::Addr(ret), f = d2rsig::Addr(fn);
    uint8_t op = 0;
    int32_t rel = 0;
    return r && f && SafeRead(&op, (const void*)(r - 5), 1) && op == 0xE8 && SafeRead(&rel, (const void*)(r - 4), 4) && r + rel == f;
}

// From the timer once spell_aim is on (and stays in after: off, the hooks pass everything on).
// The resolver's code is decrypted with the first cast: tried again until then.
// [hands] throw_auto_skill: a throw by gesture presses the pad's A, which the controller table binds to Attack (skill 0) - the skill skills.txt refuses for a
// throwing potion (etypea1 tpot) and gives a knife, axe or javelin only for an enemy at the point (TargetableOnly, SearchEnemyXY). With a throwing weapon in
// hand the game's own mouse path casts Throw (skill 2, a cast at a location) for the plain attack; the pad's path never does. The pad's press runs
// SelectSlot (0x14A5A0: the cast's skill = the slot's binding, read by SlotSkill 0x117D20 at 0x14A69E) and the game's hand-skill setter (0x118D50: the unit's
// left skill = the slot's binding, SlotSkill at 0x118DDD). While a throw is live these two reads answer Throw when the binding is Attack: the cast, the
// controller's state and the unit's left skill are then exactly those of a slot that holds Throw; the game's own checks (the skill is the hero's, the weapon
// is a throwing one, mana, range, the animation, the stack) all run as for a click. Any other caller of SlotSkill (the interface drawing the slots) and any
// other binding are answered as they are.
constexpr uint64_t RVA_SLOT_SKILL = 0x117D20, RVA_SLOT_SKILL_SELECT_RET = 0x14A6A3, RVA_SLOT_SKILL_SET_RET = 0x118DE2;
// push rbx (REX-prefixed); sub rsp, 20h; movsxd rbx, ecx; cmp ebx, 0Fh; jbe +14h; lea rcx, [rsp+30h]
const uint8_t kSigSlotSkill[19] = {0x40,0x53,0x48,0x83,0xEC,0x20,0x48,0x63,0xD9,0x83,0xFB,0x0F,0x76,0x14,0x48,0x8D,0x4C,0x24,0x30};
using SlotSkillFn = int (*)(int slot);
SlotSkillFn OrigSlotSkill = nullptr;
uintptr_t g_slotSelectRet = 0, g_slotSetRet = 0;
std::atomic<int> g_slotSkillHook{0};   // 0 not in yet, 1 in, 2 not possible

int SlotSkillFor(int slot, uintptr_t ret, int* boundOut) {
    int bound = OrigSlotSkill(slot);
    *boundOut = bound;   // (the press trace shows the game's own binding: -1 -> 0 when the fallback below answered)
    // [gameplay] melee_touch_empty_attack (vr/touch_empty_slot.h): the touch's press with nothing on the attack slot (the game left A empty after a skill point:
    // a player's touches cast nothing, no damage) - the cast's two reads answer the plain Attack, and everything below treats the slot as one that holds it
    // (the armed melee skill, a thrown weapon's Throw). Only while the touch's own press is young (F4); any other read, slot or press as the game has it.
    // [gameplay] melee_touch_interact_attack: the same for a command on A (Interact 357, Loot ...: a Warlock's touches ran Interact on the monster - 0 hit rolls).
    if (slot == 0 && (ret == g_slotSelectRet || ret == g_slotSetRet)) {
        const int was = bound;
        const bool touchOn = g_set.meleeTouch.load(), emptyOn = touchOn && g_set.touchEmptyAttack.load(), commandOn = touchOn && g_set.touchInteractAttack.load();
        const bool young = (bound < 0 ? emptyOn : (commandOn && touchemptyslot::IsCommand(bound))) && meleetouch::TargetPending();
        bound = touchemptyslot::AnswerTouch(bound, slot, true, emptyOn, commandOn, young);
        static touchemptyslot::Teller teller;   // (the game's thread only: the hook runs there)
        if (teller.Read(was, bound != was)) {
            if (was < 0)
                LogF("melee touch: the attack slot (A) holds no skill (%d) - the touch's press is read by the game as its plain Attack ([gameplay] melee_touch_empty_attack; "
                     "put a skill or Attack on A in the game's skill menu to choose another)", was);
            else
                LogF("melee touch: the attack slot (A) holds the command %d (%s), not an attack - the touch's press is read by the game as its plain Attack "
                     "([gameplay] melee_touch_interact_attack; the player's own A press stays the command; put a skill or Attack on A in the skill wheel to choose another)",
                     was, was == 357 ? "Interact" : was == 358 ? "Loot" : was == 370 ? "Cube Loot" : "a controller command");
        }
    }
    if (bound != 0) {   // (the common case first: any other binding is the game's)
        // a bow skill on the attack's slot with no bow or crossbow in hand: the old bow quiver (to 0.174) loaded its arrow skills there and the game
        // keeps that slot in the save - every attack, the touch's included, went to the game as that bow skill, which it refuses for a melee weapon
        // (the author, 2026-10-20: "the monster's capsule turns red but the strike is not pressed"). The quiver now only arms its skill (ShotSkill,
        // below) and gives that slot back as the plain attack (bowquiver::Cleanup); until it has, this reads it as the plain attack (or the armed
        // melee skill, when the weapon can use it).
        // [bow] draw_shoots_arrow: a released draw's press (the bow draw's aim is live: 0.4 s) reads the A slot. The draw's release is "the game's attack - a bow's
        // own arrow" (bow_draw_button 0), but the game casts what the A slot holds: a player's (0.178, a Warlock) held a spell there - the string drew, no arrow
        // ever flew, with every version and a reset ini alike (the slot is the save's). With the box: a skill there that is not a bow skill is read as the plain
        // Attack (the game's own, every hero has it - the bow's arrow); a bow skill there stays; an armed quiver skill comes first, as with Attack on the slot.
        if (bound > 0 && slot == 0 && g_set.bowDrawArrow.load() && BowInHand() && (ret == g_slotSelectRet || ret == g_slotSetRet) && bowdrawwire::AimLive()) {
            const int shot = bowquiverwire::ShotSkill();
            const int skill = bowquiver::DrawSlotAnswer(bound, shot);
            if (skill != bound) {
                static ULONGLONG told = 0;
                if (GetTickCount64() - told > 2000) {
                    told = GetTickCount64();
                    LogF("bow draw: the release's A slot holds skill %d (not a bow skill) - read as %s (%d), the bow's %s ([bow] draw_shoots_arrow)", bound,
                         shot > 0 && bowquiver::FindArrow(shot) ? bowquiver::FindArrow(shot)->name : "the plain Attack", skill, shot > 0 ? "armed skill" : "own arrow");
                }
            }
            return skill;
        }
        if (bound > 0 && bowquiver::FindArrow(bound) && !BowInHand()) {
            const uintptr_t at = ret;
            if (at == g_slotSelectRet || at == g_slotSetRet) {
                const uint32_t t = gamestate::WeaponType();
                const int armed = ThrownInHand() ? 0 : meleearm::PressSkill();
                const int skill = armed > 0 && meleearm::Fits(armed, t == D2RVR_TYPE_SPEAR || t == D2RVR_TYPE_JAVELIN, t == D2RVR_TYPE_DAGGER) ? armed : 0;
                if (skill > 0) meleearm::Used(skill);   // [gameplay] melee_skill_arm_once: the blow is the skill's - spent
                static ULONGLONG told = 0;
                if (GetTickCount64() - told > 2000) {
                    told = GetTickCount64();
                    LogF("bow quiver: the slot's bow skill (%d) was read as %s (%d) by the %s - no bow in hand", bound, meleearm::Name(skill), skill,
                         at == g_slotSelectRet ? "cast's slot selection" : "unit's hand-skill setter");
                }
                return skill;
            }
        }
        return bound;
    }
    const bool site = ret == g_slotSelectRet || ret == g_slotSetRet;
    int skill = throwcast::SwapSkill(bound, site, g_set.throwAutoSkill.load(), site && ThrownInHand(), site && GestureAimLive());
    int32_t chosen = quiver::kDefault;
    bool chosenRanged = true;
    const bool quivered = site && quiverwire::Chosen(&chosen, &chosenRanged);   // [hands] javelin_quiver: the plain attack is the skill chosen from the quiver
    if (quivered) skill = quiver::Answer(skill, bound, site, true, ThrownInHand(), chosen, chosenRanged, GestureAimLive());
    if (skill != bound) {
        static ULONGLONG told = 0;
        if (GetTickCount64() - told > 300) {
            told = GetTickCount64();
            LogF("throw gesture: the slot's skill (Attack, 0) was read as %s (%d) by the %s", quivered && skill == chosen ? "the quiver's skill" : "Throw", skill,
                 ret == g_slotSelectRet ? "cast's slot selection" : "unit's hand-skill setter");
        }
    } else if (const int shot = site && BowInHand() ? bowquiverwire::ShotSkill() : 0; shot > 0) {
        // [bow] quiver: a release of the string with a bow skill armed - read as that skill, decided at the release (vr/bow_quiver_wire.cpp OnRelease: the plain
        // arrow when the hero cannot pay it). With no bow or crossbow in hand the armed bow skill is never answered.
        skill = shot;
        static ULONGLONG told = 0;
        if (GetTickCount64() - told > 300) {
            told = GetTickCount64();
            LogF("bow quiver: the slot's skill (Attack, 0) was read as the armed %s (%d) by the %s", bowquiver::FindArrow(shot) ? bowquiver::FindArrow(shot)->name : "skill", shot,
                 ret == g_slotSelectRet ? "cast's slot selection" : "unit's hand-skill setter");
        }
    } else if (site && !ThrownInHand()) {   // [gameplay] melee_skill_armed: the touch's attack press is read as the armed melee skill - decided at the press (vr/melee_arm_game.cpp: the plain attack when the mana is short)
        const uint32_t type = gamestate::WeaponType();
        const int armed = meleearm::PressSkill();
        if (armed > 0 && !meleearm::Fits(armed, type == D2RVR_TYPE_SPEAR || type == D2RVR_TYPE_JAVELIN, type == D2RVR_TYPE_DAGGER)) {
            static ULONGLONG toldFit = 0;   // armed for another weapon (Jab, then a sword in hand): the plain attack, never a cast the game refuses
            if (GetTickCount64() - toldFit > 2000) {
                toldFit = GetTickCount64();
                LogF("melee armed: %s (%d) needs a %s - the weapon in hand (type %u) cannot: the plain attack", meleearm::Name(armed), armed,
                     meleearm::NeedOf(armed) == meleearm::Need::Spear ? "spear or javelin" : "dagger", type);
            }
        } else if (armed > 0) {
            skill = armed;
            meleearm::Used(armed);   // [gameplay] melee_skill_arm_once: the blow is the skill's - spent
            static ULONGLONG told = 0;
            if (GetTickCount64() - told > 300) {
                told = GetTickCount64();
                LogF("melee armed: the slot's skill (Attack, 0) was read as %s (%d) by the %s", meleearm::Name(armed), armed, ret == g_slotSelectRet ? "cast's slot selection" : "unit's hand-skill setter");
            }
        }
    }
    return skill;
}
// [gameplay] melee_touch_thrown_melee (vr/thrown_touch.h MeleeAnswer): the touch's own press with a javelin, throwing knife or axe in hand - a skill that would
// THROW the weapon (Throw or a ranged javelin skill on A, or answered by the javelin quiver) is read as the plain Attack, which the game's server strikes with
// as a one-handed blow (its Attack shoots only from a bow or a crossbow). A blow skill (Jab, Bash ...) and every other read stay as they are. After all the
// other answers, so it wins only for the touch's press: the throw by gesture, the player's own A press and the quiver's throws keep theirs.
int ThrownMeleeAnswer(int slot, uintptr_t ret, int skill) {
    if (!meleetouch::ThrownMelee()) return skill;   // (the common case first: off)
    meleetouch::MeleeAsk a;
    a.on = g_set.meleeTouch.load() && meleetouch::ThrownTouch();
    a.atCastSite = ret == g_slotSelectRet || ret == g_slotSetRet;
    a.attackSlot = slot == 0;
    a.touchPress = a.on && a.atCastSite && a.attackSlot && meleetouch::TargetPending();   // (young, F4: the touch's own press)
    a.thrownInHand = a.touchPress && ThrownInHand();
    a.throwLive = a.thrownInHand && GestureAimLive();
    const int answer = meleetouch::MeleeAnswer(skill, a);
    if (answer != skill) {
        static ULONGLONG told = 0;
        if (GetTickCount64() - told > 2000) {
            told = GetTickCount64();
            LogF("melee touch: a thrown weapon's touch - the attack slot's skill %d (a throw) was read as the plain Attack (0) by the %s: the game's one-handed blow "
                 "([gameplay] melee_touch_thrown_melee)", skill, ret == g_slotSelectRet ? "cast's slot selection" : "unit's hand-skill setter");
        }
    }
    return answer;
}
int HookSlotSkill(int slot) {
    const uintptr_t ret = (uintptr_t)_ReturnAddress();
    int bound = -1;
    const int skill = ThrownMeleeAnswer(slot, ret, SlotSkillFor(slot, ret, &bound));
    if (g_ptActive.load(std::memory_order_relaxed) && (ret == g_slotSelectRet || ret == g_slotSetRet))   // [debug] melee_press_trace: the game's reads of the pressed slot
        PressTraceSlot(ret == g_slotSelectRet ? presstrace::kSelect : presstrace::kSetter, slot, bound, skill);
    return skill;
}

bool ThrowAutoSkillReady() { return g_set.throwAutoSkill.load() && g_slotSkillHook.load() == 1; }

void InstallSlotSkillHook() {
    if (!g_ctx || g_slotSkillHook.load() != 0 || !((g_set.throwGesture.load() && g_set.throwAutoSkill.load()) || quiverwire::On() || bowquiverwire::WantsHook() || meleearm::On() ||
                                                    g_set.bowDrawArrow.load() || (g_set.meleeTouch.load() && (g_set.touchEmptyAttack.load() || g_set.touchInteractAttack.load() ||
                                                                                                               (meleetouch::ThrownTouch() && meleetouch::ThrownMelee()))))) return;
    if (!Matches(RVA_SLOT_SKILL, kSigSlotSkill, sizeof kSigSlotSkill)) return;   // the code is decrypted as it runs: tried again
    if (!CallsTo(RVA_SLOT_SKILL_SELECT_RET, RVA_SLOT_SKILL) || !CallsTo(RVA_SLOT_SKILL_SET_RET, RVA_SLOT_SKILL)) {
        g_slotSkillHook.store(2);
        meleearm::SetHookState(2);   // [gameplay] melee_skill_armed needs the hook
        Log("vrcam: throw_auto_skill NOT possible - the controller's slot-skill reads are not where they were (another build?); a throw presses the pad button of the slot that holds Throw");
        return;
    }
    g_slotSelectRet = d2rsig::Addr(RVA_SLOT_SKILL_SELECT_RET);
    g_slotSetRet = d2rsig::Addr(RVA_SLOT_SKILL_SET_RET);
    const bool in = d2rsig::Hook(RVA_SLOT_SKILL, kSigSlotSkill, sizeof kSigSlotSkill, (void*)&HookSlotSkill, (void**)&OrigSlotSkill);
    g_slotSkillHook.store(in ? 1 : 2);
    bowquiverwire::SetHookReady(in);        // [bow] quiver: the armed bow skill's shot needs the hook
    meleearm::SetHookState(in ? 1 : 2);     // [gameplay] melee_skill_armed too
    Log(in ? "vrcam: throw_auto_skill in - with a throwing weapon in hand a throw's A press is read by the game as its Throw skill (no skill slot needed), or as the skill chosen from the quiver"
           : "vrcam: throw_auto_skill hook FAILED - a throw presses the pad button of the slot that holds Throw");
}

void InstallSpellAimHooks() {
    if (!g_ctx || g_spellAimHook.load() != 0 || !(g_set.spellAim.load() || g_set.whirlStickSteer.load() || g_set.bowAim.load() || g_set.throwAim.load() || g_set.throwGesture.load() || bowdrawwire::On() || shieldsmite::On() || g_set.meleeTouch.load() || g_set.vrBodyPickHand.load() || g_set.pointPickup.load() || (FlatRules() && g_set.flatBodyTarget.load() && g_set.flatBodyPick.load()) ||
                                                   (FlatRules() && (g_set.flatPickupKeyOn.load() || g_set.flatItemHitbox.load())) ||
                                                   ((g_set.flatShotAtCrosshair.load() || g_set.flatSpellAtCrosshair.load()) && FlatRules())) || !OrigAttackPoint) return;   // the point's hook in first ([input] flat_body_target: flat, the map click's lookup answered; [input] flat_shot_at_crosshair, flat_spell_at_crosshair: for the hover lookup)
    if (!Matches(RVA_SPELL_RESOLVE, kSigSpellResolve, sizeof kSigSpellResolve) || !Matches(RVA_SPELL_TARGET, kSigSpellTarget, sizeof kSigSpellTarget) ||
        !Matches(RVA_HOVER_UNIT, kSigHoverUnit, sizeof kSigHoverUnit) || !Matches(RVA_CLIENT_INDEX, kSigClientIndex, sizeof kSigClientIndex) ||
        !Matches(RVA_CTRL_HANDLER, kSigCtrlHandler, sizeof kSigCtrlHandler) || !Matches(RVA_CTRL_SKILL, kSigCtrlSkill, sizeof kSigCtrlSkill) ||
        !Matches(RVA_CLICK_TARGET, kSigClickTarget, sizeof kSigClickTarget))
        return;
    if (!CallsTo(RVA_SPELL_TARGET_RET, RVA_SPELL_TARGET) || !CallsTo(RVA_SPELL_HOVER_RET, RVA_HOVER_UNIT) ||
        !CallsTo(RVA_SPELL_POINT_RET, RVA_ATTACK_POINT) ||
        !CallsTo(RVA_CLICK_TARGET_RET, RVA_CLICK_TARGET) || !TailJumpsTo(RVA_CLICK_TARGET, RVA_SPELL_TARGET) ||
        !TailJumpsTo(RVA_CLICK_TARGET, RVA_HOVER_UNIT)) {
        g_spellAimHook.store(2);
        Log("vrcam: spell aim NOT possible - the cast resolver's calls are not where they were (another build?); spells keep the game's targeting");
        return;
    }
    g_spellTargetRet = d2rsig::Addr(RVA_SPELL_TARGET_RET);
    g_spellHoverRet = d2rsig::Addr(RVA_SPELL_HOVER_RET);
    g_spellPointRet = d2rsig::Addr(RVA_SPELL_POINT_RET);
    g_clickTargetRet = d2rsig::Addr(RVA_CLICK_TARGET_RET);
    if (CallsTo(RVA_DISPATCH_TARGET_RET, RVA_CLICK_TARGET)) g_dispatchTargetRet = d2rsig::Addr(RVA_DISPATCH_TARGET_RET);
    else Log("vrcam: spell aim - the cast flags' look at the controller's target (0x145534) is not where it was (another build?): [gameplay] aim_no_chase does nothing");
    // the lookups first, the resolver last: nothing is aimed until all three are in
    bool in = d2rsig::Hook(RVA_SPELL_TARGET, kSigSpellTarget, sizeof kSigSpellTarget, (void*)&HookSpellTarget, (void**)&OrigSpellTarget);
    if (in) g_hoverHooked.store(in = d2rsig::Hook(RVA_HOVER_UNIT, kSigHoverUnit, sizeof kSigHoverUnit, (void*)&HookSpellHover, (void**)&OrigSpellHover));
    if (in) in = d2rsig::Hook(RVA_SPELL_RESOLVE, kSigSpellResolve, sizeof kSigSpellResolve, (void*)&HookSpellResolve, (void**)&OrigSpellResolve);
    g_spellAimHook.store(in ? 1 : 2);
    Log(in ? "vrcam: spell aim in - a spell that flies goes along the hand, the game's target and aim assist off for that cast"
           : "vrcam: spell aim hooks FAILED - spells keep the game's targeting");
}

}  // namespace vrc
