// vr/input/input.h - what vrcam.cpp uses of the VR layer's input parts (vr/input/*.cpp, docs/plan_modules.md M10).
#pragma once

#include <atomic>
#include <cstdint>

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <xinput.h>

#include "../spell_aim_model.h"   // spellmodel::Out

namespace skel { struct Input; }
namespace throwborn { struct AimAsk; }
namespace pointcast { struct Arc; enum class Element : uint8_t; }
namespace lootbeams { struct Drawn; }   // [hud] loot_beams (vr/loot_beams.h)

namespace vrc {

// vr/input/spell_aim.cpp: spell aim, leap by gaze, the sewer's stairs, the slot's skill
void InstallSpellAimHooks();
void InstallSlotSkillHook();   // [hands] throw_auto_skill
bool ThrowAutoSkillReady();
float PointCapCells(int skill);

// vr/input/walk.cpp: mouse look and W A S D, the chat line, the key move, the lean gait, BodyWalk's walking stick
bool KeyMoveMode();
bool ShooterActive();
bool ChatOpen();
bool StickHookIn();
float GameRunThreshold();   // the game's stickRunToggleThreshold (0 = not readable): [direct] walk_by_lean, [walk_in_place]
bool GameRunSwitchOn();     // the game's Run / walk switch is on run
extern std::atomic<bool> g_mouseLookOn;   // [input] mouse_look, F9
bool ChatFlagFound();
bool ChatFlag();
extern std::atomic<ULONGLONG> g_chatEnterAt;
bool FlatKeyMode();
bool FlatNoPad();
extern std::atomic<bool> g_flatPadTouched;
extern std::atomic<int> g_keyMove;
extern std::atomic<uint32_t> g_keyMoveCalls;
extern std::atomic<bool> g_keyMoveGateOk;
bool VrKeyWalk();
void InstallKeyMoveHook();
void InstallStickHook();

// vr/input/flat_click.cpp: [body] flat_aim_tilt_target - where the crosshair's ray last went into a monster's body ([input] flat_body_pick; the render world,
// the point on the ray), when that was at most maxAgeMs ago; *ageMs (may be null): how long ago it was, -1 never
bool FlatAimBody(float world[3], ULONGLONG maxAgeMs, int* ageMs);
// vr/input/flat_click.cpp: [input] flat_potion_arc (vr/flat_lob.h) - a throwing potion's arc and circle to draw now, world units (the render thread):
// the circle's middle and the colour of the potion's element; false when none is up
bool FlatLobShown(pointcast::Arc* arc, float ring[3], float rgb[3]);
// ... [input] flat_potion_bottle: the potions in flight now, two capsules each (world units: a, b, radius - the body, then the neck) and the potion's element;
// how many bottles were written (up to maxBottles: a, b, radius hold twice as many)
int FlatLobBottles(float (*a)[3], float (*b)[3], float* radius, pointcast::Element* element, int maxBottles);

// vr/input/flat_click.cpp: [hud] loot_beams (vr/loot_beams.h) - the floor's items read on the game's UI thread (gamestate's read of the hands), an
// item's name the game laid out (labels.cpp: Show items on), whether the label hooks are wanted for that, and the beams to draw now (the render thread)
void LootBeamsUiRead();
void LootBeamsNoteName(uint32_t unitId);
bool LootBeamsWantNames();
int LootBeamsNow(::lootbeams::Drawn* out);

// vr/input/pad.cpp: the stick turned onto the game's screen, BodyWalk's pad mirror, the flat raw controls, XInput's detours, the input log
void InputLogF(const char* fmt, ...);
void HookXInput();
void HookXInputSet();   // [debug] frame_trace only
void ReportXInputUse();
void FlatPadTick();
void FlatRawTick();
bool FlatControllerGate();
bool FlatPressSink(const char* what);
void BeltFlickSink(uint32_t column, int stick, int dir);
void BowLatencyPad(bool a);
extern std::atomic<float> g_latYaw;   // [debug] bow_latency
extern std::atomic<double> g_latYawS, g_latPadDownS, g_latPadUpS;
// vr/input/spell_aim.cpp, also read by the pad
bool ThrownInHand();

// vr/input/aim.cpp: the bow's stick, the aiming hand, the staff's and the spell model's aim, the hand's ray; the aim by mouse, turn and
// gesture; the facing hook, the attack's point and target hooks (HandRay, with a default argument, is declared where it is called)
constexpr uint64_t RVA_ATTACK_TARGET = 0x143960;
using AttackTargetFn = uint64_t (*)(void* self, void* unit, float* dir, int* outX, int* outY);
constexpr uint64_t RVA_UNIT_FACING = 0x349EF0, RVA_AIM_FACING_RET = 0x144824;
using UnitFacingFn = void (*)(void* unit, float* out);
extern const uint8_t kSigAttackPoint[16];
extern const uint8_t kSigAttackTarget[16];
extern const uint8_t kSigUnitFacing[16];
extern AttackTargetFn OrigAttackTarget;
extern UnitFacingFn OrigUnitFacing;
float* HookAttackPoint(void* mgr, float* out, void* unit, uint64_t from, uint64_t dir);
uint64_t HookAttackTarget(void* self, void* unit, float* dir, int* outX, int* outY);
void HookUnitFacing(void* unit, float* out);
int AimHand();
int RangedHomeHand();
int BowStartHand();
bool BowInHand();
int HeldLikeStaff();
bool XbowLikeStaff();
bool StaffByRule();
bool StaffAim();
bool SpellModelWanted();
spellmodel::Out SpellModelAim();
bool SpellArmCells(float* base, float* farCells);
float ArmRayMetres(float baseCells, float farCells);
bool HandsLineToRender(const StickFrame& f, const float s[3], const float d[3], float o[3], float w[3]);
bool GestureCanAim();
bool GestureHeroId(uint32_t* id);
bool GestureHeroMode(uint32_t* mode);
bool FlatReleaseAim(const throwborn::AimAsk& a, int* tx, int* ty);   // the shot at release, flat (flat_click.cpp; throw_born.cpp's create hook asks it)
bool AskHeroFacingNow(float* deg) noexcept;
extern std::atomic<LONGLONG> g_logicFacingAt;
extern std::atomic<bool> g_walkSteady;
extern std::atomic<float> g_walkTheta;

// vr/input/actions.cpp: keys and the mouse sent to the game, the pause key; the game's actions from the pad (interact apart from
// attack, the item grab, ApplyActions), the interact target's hook
void PauseKeyTick();
void GameFrontTick();   // [openxr] game_front: no controllers - the game's window gets the keyboard back, Esc reaches it (update thread)
extern std::atomic<ULONGLONG> g_postedEscAt;
using InteractTargetFn = uintptr_t (*)(uintptr_t mgr, uint32_t player);
constexpr uint64_t RVA_INTERACT_TARGET = 0x18D960;
extern const uint8_t kSigInteractTarget[16];
extern InteractTargetFn OrigInteractTarget;
extern std::atomic<bool> g_interactHooked;
extern std::atomic<bool> g_interactHeld;
uintptr_t HookInteractTarget(uintptr_t mgr, uint32_t player);
void GrabHandsStep(skel::Input* in);
namespace itemgrabwire { bool Pressing(); }   // [weight] grab_items: a grip's pick-up press in flight (F4), its item the interact target

// vr/input/flat_click.cpp: the flat game's clicks - the map click's hook, the mouse on raised ground, the body under the pointer, the
// town portal's oval
constexpr uint64_t RVA_FLAT_UNITS = 0x2A23910, RVA_FLAT_MONSTATS = 0x975B0;
void InstallMapClickHook();
void InstallMouseGroundHook();   // [input] flat_aim_ground (flat), [input] vr_body_pick (VR)
// [input] vr_body_pick_hand (vr/vr_body_pick.h): F4, the unit the aiming hand points at that answers the controller's lookup `ask`, 0 none (the game's
// answer stays). The game's UI thread, inside its lookups.
uintptr_t VrHandTarget(vrbody::Ask ask);
// [input] flat_body_target (vr/vr_body_pick.h): flat, the unit the crosshair's ray (the game's mouse pixel through our camera) meets first that
// answers the map click's target lookup, 0 none (the game's answer stays). game: the game's own answer (an item there keeps it). The game's thread.
uintptr_t FlatClickTarget(uintptr_t game);
// vr/input/spell_aim.cpp: the map click's target lookup is hooked (HoverUnit / the spell target, its return address known) - its answer can be ours.
bool ClickLookupHooked();
// [input] flat_pickup_key_on / flat_item_hitbox (vr/flat_pickup.h): flat, the map click's lookup answered with an item - the pick-up key's while its
// press is under way, else (Alt held) the one the crosshair's ray meets by its hitbox; 0 none (the caller's answer stays). game: the game's own answer.
// The game's thread. FlatPickupKeyDown: the key went down in the game's window (vr/hud/window.cpp); true = the game does not get it.
// FlatPickupFrame: the key's press, once a frame (vr/view/camera.cpp VrFrame).
uintptr_t FlatItemClickAnswer(uintptr_t game);
bool FlatPickupKeyDown(unsigned vk, bool repeat);
bool FlatPickupKeyWanted(unsigned vk);
void FlatPickupFrame();
// [input] point_pickup (vr/unleashed_loot_aim.h): F4, the controller's interact answered with the item on the floor the aiming hand points at.
// game: the game's own answer; returns what the lookup gets (the game's own when no item is pointed at). The game's UI thread, inside its lookups.
uintptr_t PointPickupAnswer(uintptr_t game);
// [debug] point_pickup_ray: the ray the pick used last (world units: o, d unit), whether the arm was out (the pick's ray) and the aim pose its
// source, the hero's floor height, the picked item's floor point. False when none in the last 300 ms. Any thread.
struct PointRayDebug {
    struct Hand { bool valid = false, pointing = false; int src = 0; float o[3] = {}, d[3] = {}; };
    Hand hand[2];   // 0 right, 1 left
    int owner = -1;   // the hand whose pick is lit (0 right, 1 left; -1 none)
    bool item = false;
    ULONGLONG at = 0;
    float floorY = 0.0f, itemAt[3] = {};
};
// [input] point_pickup: one hand's pointing ray in the world (vr/input/aim.cpp; hand 0 right, 1 left): out of the drawn hand along the drawn forearm
// (kRayArm), else the controller's aim pose (kRayAim); *reachM the origin's level distance from the head (m).
constexpr int kRayNone = 0, kRayArm = 1, kRayAim = 2;
bool PointRay(int hand, float* o, float* d, float* reachM, int* src);
bool PointRayDebugNow(PointRayDebug* out);
void PortalOvalTick();           // [input] flat_portal_no_oval (flat), [render] portal_no_oval (VR)
bool PortalClass(uint32_t cls);
int ObjectKindOf(uint32_t cls);   // an object's kind by its Objects.txt id (flat_pick_obj.inc: 4 portal, 5 waypoint, 6 stairs / trap door), 0 none
bool ObjectAimFromFeet(uint32_t cls, float* dx, float* dy);   // [input] portal_aim_box (vr/obj_box.h): cells from its feet to its selection box's middle
// [input] walk_enter (vr/walk_enter.h, vr/input/spell_aim.cpp): VR F4, walking into a portal or a level warp enters it. WalkEnterFrame: once a
// frame (VrFrame); WalkEnterGameTick: the game's thread, in the interact target's lookup - the game's reach and line test for the target offered;
// WalkEnterPressTarget: the unit the pad's A is pressed on now (0 none) - ApplyActions presses interact, the interact lookups answer it.
void WalkEnterFrame();
void WalkEnterGameTick();
uintptr_t WalkEnterPressTarget();
// [input] flat_walk_enter: flat F2 / F3, the unit the walk-in's click is on now (0 none) - the map click's target lookup answers it, the hover is
// compared with it (any thread).
uintptr_t FlatWalkClickUnit();
bool WalkStickNow(float* sx, float* sy);   // vr/input/walk.cpp: the walk stick as held (x right, y forward of the view), false at rest
extern std::atomic<bool> g_portalForce, g_portalHover;
extern std::atomic<float> g_portalForceX, g_portalForceZ;

}  // namespace vrc
