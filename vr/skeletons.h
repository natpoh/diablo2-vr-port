// skeletons.h - what vrcam hands the skeleton hook (skeletons.cpp) every 10 ms.
#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include "d2r_vr_build.h"
#include "monster_rig.h"
#include "d2r_vr_fall.h"   // [weight] knock_down: the humanoid's joints (MonsterRig::joint)
#include "doll_pose.h"   // [weight] monster_ragdoll_pose: the monsters as drawn give way with their dolls
#include "remote_pose.h"   // [multiplayer] pose_share_hero: the other players' heroes posed from the poses that came

namespace skel {

struct Input {
    int mode = 0;               // arms: 0 game animation, 1 test pose (arms ahead), 2 controllers
    int bodyTurn = 0;           // 0 the game's facing, 1 above the pelvis, 2 whole body faces where the camera looks
    // [body] gait_legs_third / gait_legs_f4: our own hero's legs step along his travel by the gait library (vr/gait_lib.h), whatever way his turned body faces
    // (back steps walking backward, side steps strafing) - the game's run would carry them along his path while the body faces the camera. Only with the
    // whole body turned (bodyTurn 2; vrcam asks it so in F4 when it is on). Visual only.
    bool gaitLegs = false;
    bool hideHead = false;      // shrink the hero's head away (first person)
    bool lockUpper = false;     // nothing above the pelvis follows the game's animation: bind pose, then ours
    bool legsUnder = false;     // with lockUpper: pelvis and legs kept under that body - no lunge ahead, no hip turn
    // [shapeshift] forms_first_person (F4 only): a druid's werewolf / werebear rig is ours - grafted under the camera, its eyes at the
    // form's height (vr/unleashed_shapeshift_form.h); off, or another view: the game's own beast, as before. formHeight: [shapeshift]
    // wolf_height / bear_height as fractions of the form's own height.
    bool formGraft = false;
    float formHeight[2] = {1.0f, 1.0f};
    // [body] flat_hold_trunk (flat F3, without lockUpper): the trunk's axis - spine_01 up to the head - in the bind pose and the hips held under it
    // (as legsUnder), the arms, hands and what they hold keeping the game's animation on that still chest: a swing no longer takes the torso out
    // from under the camera. Drawn bones only.
    bool holdTrunk = false;
    // [body] flat_hold_trunk_twist (with holdTrunk): the arms and what they hold turned by the animation's own turn of the chest about the vertical, which
    // the held chest drops - a side swing (the barbarian's attack 2) crosses in front of the camera again, not out past it. Drawn bones only.
    bool holdTrunkTwist = false;
    // [body] flat_hide_shoulder_right / _left (flat F3; vr/shoulder_pads.h): the bones that carry that shoulder pad shrunk to a point - the pad not seen. Drawn bones only.
    bool hidePad[2] = {false, false};
    // [body] attack_lean (flat F2 / F3, VR F2; vr/attack_lean.h): while the hero's attack mode plays, the spine from spine_01 up to the chest bends
    // toward where the crosshair looks - the point its ray meets (the floor, or the hero's reach about his chest) seen from the chest - so the swing
    // comes down onto a small monster or up at a tall one; at most attackLeanMaxDeg, eased in and out. Drawn bones only (handed to the skinning).
    bool attackLean = false;
    float attackLeanMaxDeg = 40.0f;
    int leanView = 0;             // for its log: 2 / 3 the monitor's F2 / F3, 12 VR F2
    bool leanRayOk = false;       // the crosshair's ray in the hero's model space (the camera's eye and forward), whether or not the body turns with the look
    float leanEye[3] = {};
    float leanFwd[3] = {};
    // [body] flat_aim_tilt (flat F3; vr/aim_tilt.h): the arms and what they hold turn about the shoulders' line with the crosshair's pitch (aimFwd, the
    // camera's forward in the hero's model), aimTiltPct of it, at most aimTiltMaxDeg either way; with aimTiltTarget, while the attack plays, eased toward
    // the elevation of aimBody - where the crosshair's ray went into a monster's body ([input] flat_body_pick; model space, aimBodyOk when fresh). Instead
    // of attack_lean in F3 (vrcam leaves attackLean off there while this is on). Drawn bones only (handed to the skinning).
    bool aimTilt = false;
    bool aimFwdOk = false;
    float aimFwd[3] = {};
    float aimTiltPct = 100.0f;
    float aimTiltMaxDeg = 60.0f;
    bool aimTiltTarget = false;
    bool aimBodyOk = false;
    float aimBody[3] = {};
    int aimBodyAgeMs = -1;        // (its log) how long ago the crosshair's ray last went into a monster's body, -1 never
    // [body] walk_back: turned whole with the look (bodyTurn 2, no gaitLegs) and walking the other way, the game's own walk mirrored front to back - the legs step
    // backward (legik::MirrorAlong, the knees solved again), not forward while he goes back (the 2026-10-27 crossed legs). Visual only.
    bool walkBack = false;
    // [body] walk_back_reverse (with walkBack): instead of the mirror, the game's own walk played backwards in time (vr/walk_back.h) - the lower body's poses
    // kept while he walks, drawn from a cursor going back through them: the heel lifts behind him, the toes reach back, every joint the game's own. Visual only.
    bool walkBackReverse = false;
    // [body] doll_feet: the feet are the doll's, not the game's (vr/doll_feet.h) - planted in the world, stepping after the body (its place, facing and
    // travel are all the game gives); the legs put on them (vr/leg_ik.h). In every view the hero is posed in, turned or not; instead of walk_back. Visual only.
    bool dollFeet = false;
    // [body] legs_rear: while he goes, any way, the lower body held in the game's own standing pose (vr/walk_back.h StandHold) - he glides; the trunk and
    // the arms the game's. legsRearCycle ([body] legs_rear_cycle, 0.192.1-3's way): instead, moving into the rear half the lower body plays the game's own
    // forward walk / run backwards. With the whole body turned (bodyTurn 2). Visual only.
    bool legsRear = false;
    bool legsRearCycle = false;
    float legsFrontConeDeg = 90.0f;   // [body] legs_front_cone_deg: the cone straight ahead (its whole width) where the legs are the game's walk and run
    float legsRearConeDeg = 90.0f;    // [body] legs_rear_cone_deg: the cone straight back (its whole width) where they play the game's walk / run backwards
    bool legsTurn = true;             // [body] legs_turn: with legsSideGame, the hips and legs turned to where he goes, the twist spread over the spine
    bool legsSideGame = true;         // [body] legs_side_game: up to 90 deg off the facing the game's own walk / run, past it played backwards (no cones, no side zone)
    bool legsSideSteps = false;       // [body] legs_side_ragdoll's side walk the stepping feet (D2rsStep; legs_side_gait 0) - else the gait
    bool legsSideCross = false;       // [body] legs_side_cross: ... the feet take turns, one always down, passing each other (stride 2.2) - else stride 2.1's bound
    bool legsSideRagdoll = false;     // [body] legs_side_ragdoll: between the cones the feet step after him by the ragdoll library's walk (vr/stride_lib.h; loaded)
    int heroAnimMode = -1;     // the hero's unit mode as the game's client has it (2 walk, 3 run, 6 town walk; -1 not known): walk_back_reverse keeps only his walk
    float crouchDrop = 0.0f;    // [body] crouch (F4): the body this far down (model units), the legs bent to keep the feet; 0 = as the game poses it
    bool roomShiftOn = false;   // [openxr] roomscale_body (F4, room walking): the whole drawn body moved across the floor by roomShift ...
    float roomShift[3] = {};    // ... model units, x and z: from the hero's place to the floor under your neck (drawn bones only);
                                // [body] under_camera adds the move under the camera (vr/under_camera.h): the camera's lag across the
                                // floor, and [2] up - a Leap's arc that the game lifts his model by, taken out or followed by the camera
    bool upperShiftOn = false;  // [camera] smooth_follow, the views from inside (VR F4, VR F5, flat F3): the drawn body glides with the eased camera -
    float bodyShift[3] = {};    // the offset's part across the floor (model units) added to every bone at the pose's end, the legs too, and
    float upperShift[3] = {};   // its height's part to every bone above the pelvis by its share (smoothfollow::UpperWeights: the hips and legs
                                // none, the chest and all above it whole, the belly between); the head and the hands get the camera's exactly
    bool wrist = false;         // mode 2: the hands turn with the controllers, not only follow the forearm
    float wristDeg[3] = {};     // pitch, yaw, roll on top, in the controller's own axes (mirrored for the left)
    float scale = 1.0f;         // arm reach on top of the hero/user height ratio
    float userHeadM = 1.7f;     // the user's head above the floor
    float armSpanM = 0.0f;      // > 0: the measured grip-to-grip span (T-pose, [calibration]): the arm bones are fitted to it, scale is 1
    bool defaultSpan = false;   // [calibration] default_span (F4): armSpanM 0 - the arm bones fitted to bodycal::DefaultSpan(userHeadM) all the same, scale is 1
    bool fullReach = false;     // [arms] full_reach (F4, mode 2): a hand out of the arm's reach is still drawn on its controller - the collarbone turns the shoulder toward it, then the arm lengthens (vr/full_reach.h)
    uint32_t handsValid = 0;    // bit 0 right, bit 1 left
    float hand[2][3] = {};      // [0] right, [1] left: metres from the head, x right y up z back
    float rot[2][4] = {};       // controller orientation in that frame, x y z w
    float handOffset[3] = {};   // added to both hands, metres in the same frame (x right, y up, z back)
    bool haveEye = false;       // eyeModel is known: hands hang off the camera, not the hero's head bone
    float eyeModel[3] = {};     // the camera's eye point in the hero's model space
    bool haveCamFwd = false;    // [debug] body_dump: camFwd is known
    float camFwd[3] = {};       // ... the camera's forward in the hero's model space (unit, y up)
    bool haveYaw = false;       // yawInModel is known (the hero's model matrix is found)
    float yawInModel = 0.0f;    // where the camera looks, as a yaw in model space (0 = model forward)
    bool followJump = true;     // the held upper body (and HeroEye's lift) goes up with the hips
    bool dollRebuild = true;    // [hands] doll_rebuild: the doll held through the hero's model rebuilt (a weapon swap): both rigs posed while the game poses both (skeletons.cpp OursNow)
    bool dollTrace = false;
    bool along = false;         // (set by the hook, not vrcam) this rig is posed along with the hero's, not taken: nothing is learned from its pose (the grip)     // [debug] doll_trace: a note each time the hero's rig is let go (not posed as ours) and taken again, with why (DollTakeNote)
    float jumpFrom = 0.3f;      // model units of hip rise taken for the stride's bob, not a jump
    float grip[2] = {-1.0f, -1.0f};   // the controllers' grips 0..1 ([0] right); < 0 unknown (an older bridge): the left stays on a staff
    // The posed weapon for PosedWeapon() below (melee by touch): wanted only when asked, so nothing is done for it otherwise.
    bool posedWeapon = false;
    bool dualBlades = false;    // a melee weapon in each hand's slot: PosedWeapon() then keeps the other hand's weapon bone too (blade[])
    // [shapeshift] claw_hits (with posedWeapon and formGraft): a grafted werewolf / werebear's two paws are PosedWeapon()'s blades - each from its wrist to the farthest bone
    // under it (vr/claw_strike.h), PosedWeaponPose::paws set. Its rig has no weapon bones.
    bool clawHits = false;
    uint32_t poseStamp = 0;     // the stamp of the hand sample this pose is made from (sampleStamp of the shared block)
    bool havePoseStamp = false;
    uint32_t worldEpoch = 0;    // bumped whenever the world frame turns under a still hand (a snap turn, a recenter, a view change)
    // The head sample the hands came with (BodyWalk's counter) and where that head stood in the room:
    // what puts the controllers in the room, where a weapon with weight lives (vr/weight.cpp).
    uint32_t sample = 0;
    float headRoom[3] = {};     // metres, OpenXR stage axes (no room from BodyWalk: 0, the head's height, 0)
    float headYawDeg = 0.0f;    // the turn the hands' frame has in the room (positive = left)
#if D2RVR_FIRST_PERSON
    // [weight] (vr/weight.cpp): the weapon in hand is a body of its own - heavy, taken by a hand where its
    // grip closes on the shaft, passed from hand to hand. on: this pose's weapon is held that way.
    struct Weight {
        bool on = false;
        int kind = 0;              // heft::hold::Kind
        bool twoHanded = false;    // the game's "2handed": a longer, heavier shape
        int slot = 0;              // the hand slot the game has it in (0 right, 1 left)
        bool otherBusy = false;    // the other hand holds something of its own (a shield): it takes nothing
        int shieldArm = -1;        // the arm the shield is on when [hands] shoulder_draw handles it (0 right, 1 left, 2 put away): with shieldFollow it is opposite the weapon's hand, so no hand is busy with it; -1: not handled - otherBusy says it
        bool shieldFollow = true;  // [hands] shoulder_draw_shield: the shield jumps to the other arm when the weapon comes into its hand. Off: the hand that wears the shield is busy with it (cannot take the weapon)
        bool busy[2] = {};         // a belt potion in that hand, or one lit to be taken: it takes nothing
        int tipAxis = 2;           // the weapon bone's axis toward its tip, +-1..3 (x y z)
        float feel = 0.5f;         // [weight] feel % / 100: the steel's mass x this (default 50 %)
        float strength = 1.0f;     // [weight] strength % / 100: the muscles' ceilings x this
        float gravity = 1.0f;      // [weight] gravity_pct / 100: the steel's weight x this (0 = only inertia)
        float damping = 1.0f;      // [weight] damping_pct / 100: the muscles' dampers x this
        bool gravityFeel = false;  // [weight] gravity_feel: the soft wrists (cleanroom/heft/hold.h UseGravityFeel); off = the old stiff ones
        int handsModel = 0;        // [weight] hands_model: 0 our own physics; 1 the weight-physics library (vr/weight_lib.h), when it is loaded - else ours
        unsigned handsModelFlags = 0;   // [weight] hands_model_palm: bit 0, the library's weight in the palm
        float grabM = 0.12f;       // [weight] grab_cm: how near the shaft a grip takes it
        float letGoM = 0.25f;      // [weight] let_go_cm: hands pulled this far apart off their places let go
        float fist[3] = {};        // [weight] fist_x/y/z: the closed fist's middle from the right controller, its axes, m
        // The grips as the controllers really have them (direct_input's frame, vr/weight_wire.h): a grip that holds the weapon is taken from
        // the layout, and a taken one reads as let go in Input::grip - so the weight model reads these when there are any.
        bool haveRawGrip = false;
        float rawGrip[2] = {};     // [0] right, [1] left
        bool haveRawTrigger = false;
        float rawTrigger[2] = {};  // the triggers the same way (0..1): only the grip library's loose hold reads them
        int gripModel = 0;         // [weight] grip_model: 0 our own way of holding; 1 the grip library's (vr/grip_lib.h), when it is loaded - else ours
        // [weight] hero_strength (vr/hero_strength.h): the hero's Strength against the weapon's requirement scales the steel's mass and the hands' strength - in both models. heroStr: the
        // hero's Strength stat from the game (< 0 not read: nothing is scaled); reqStr: the weapon's Strength requirement from the game's tables (< 0 not known: a typical one for its
        // kind); strengthClassPct: his class' multiplier in % ([weight] str_<class>); strengthEffect: how much it matters in % ([weight] strength_effect).
        bool heroStrength = false;
        int heroStr = -1, reqStr = -1;
        float strengthClassPct = 100.0f, strengthEffect = 100.0f;
        bool strengthHonest = false;   // [weight] strength_honest: the ratio as it is (vr/hero_strength.h)
        bool twoHandsDouble = false;   // [weight] two_hands_double: both hands on the weapon double each hand's strength (heft::hold::Settings)
        bool claimed[2] = {};      // that hand's grip is another gesture's (the weapon swap behind a shoulder): it takes nothing off the floor and calls
                                   // nothing back - but it does take a weapon stowed on the back (busy, a belt potion, blocks that too)
        // [weight] after_drop: what becomes of a weapon let go that has landed. 0 it lies on the floor; 1 after stowAfterS it goes to the hero's back
        // and is drawn slung there (vr/weapon_back.h); 2 after stowAfterS it is not drawn at all (still the game's equipped weapon).
        int afterDrop = 0;
        float stowAfterS = 0.6f;   // [weight] to_back_delay_ms / 1000
        // Metres from the head to the game's ground under the hero (vr/weight_floor.h): the floor a let-go weapon falls to is that far below the head in the
        // room, not the room's floor. <= 0: not known - the room's floor.
        float headAboveGroundM = 0.0f;
        bool slide = false;           // [weight] slide_second_hand: the second hand slides along a long shaft while its grip stays squeezed (cleanroom/heft/slide.h)
        bool hiltOnly = false;        // [weight] grip_hilt_only: the second hand takes a sword, a dagger, a scepter, an axe or a mace only on its hilt (vr/grip_zone.h)
        float hiltCm[5] = {};         // [weight] grip_hilt_cm_<kind> (vr/grip_zone.h kKinds): the hilt's length from the pommel, cm; 0 = the weight model's own
        uint32_t slideKinds = 0xFFFFFFFFu;   // [weight] slide_second_hand_<kind>: the weapon kinds whose second hand slides (vr/slide_kinds.h, one bit each); all: every long shaft's, as before the list
        // The wood's extent ahead of and behind the weapon bone's origin, metres - the hit-by-touch blade's (bladeshape::ForItem, tuned): the weight model's
        // shaft is the drawn bone's axis with these ends (vr/weapon_shaft.h). tipAxis (above) is then the blade's: +2, or -2 where the tip lies along -Y.
        float shaftTipM = 0.0f, shaftButtM = 0.0f;   // 0, 0: not known - the shaft is not measured
        float backTakeM = 0.25f;      // [weight] back_take_cm / 100: a fist this near the weapon stowed on the back takes it with the grip, anywhere along it
        float thrownHandoffMs = 350.0f;     // [weight] thrown_handoff_ms: the thrown model flies out of the hand this long (or to the game's action frame) before it hands over to the game's missile and vanishes (0: at once)
        float thrownHandEmptyMs = 900.0f;  // [weight] thrown_hand_empty_ms: the hand is empty at the most this long after the game took a throw (0: not hidden)
        int thrownModel = 0;        // [weight] thrown_model: 0 the model vanishes the moment the game takes the throw (its own missile flies), 1 it flies on physically
        bool thrownPotion = false;  // the weapon in hand is one of the six throwing potions (gamestate::HandIsThrowPotion)
        bool potionFlies = true;    // [weight] potion_model_flies (or the potion tick): a thrown potion's model is not handed over to the game's missile - it flies to its landing and breaks there
        float thrownFlyMs = 3000.0f;  // [weight] thrown_fly_ms: a thrown weapon's model flies at most this long after the release (vr/weight_throw.h)
        // The throw worked out by the weight model (weight::LastThrow, vr/weight_flight.h): the horizontal release velocity scaled by throwReachPct (a real arm
        // throws a few metres), the landing held to throwMaxCells cells (the game refuses an aim point more than 50 cells off the hero on an axis) - a cell is two
        // world units, unitsPerMetre = world units per metre at the hero's size (<= 0: not known, the cap is not applied).
        float throwReachPct = 800.0f, throwMaxCells = 48.0f, unitsPerMetre = 0.0f;
        float takeHaptic = 0.0f;   // [weight] take_haptic: the pulse (amplitude 0..1) in a hand entering the take zone behind a shoulder while a weapon is away; 0 = none
        bool recallAny = false;    // [weight] recall_any_hand: the grip of any free hand, anywhere, calls a weapon that is away
        bool worldContact = false;    // [weight] world_contact (vr/world_contact.h): the held weapon meets the level's walls and big props (F4 only; needs worldOk)
        bool ownBody = false;         // [weight] own_body (vr/own_body.h): the held weapon stops on the hero's own trunk, legs, head and free arms (F4 only; needs worldOk) - with
                                      // monster_bodies off too
        bool monsterBodies = false;   // [weight] monster_bodies (vr/monster_bodies.h): the held weapon stops on the hostile monsters' bodies or glances off them (F4 only; needs the world's frame, worldOk)
        bool stabIn = false;          // [weight] stab_in (cleanroom/heft/stab.h): with monsterBodies, a thrusting weapon driven point first into a body goes in and is held there (F4 only)
        // ... its sliders (stab::Sliders, live): stab_min_speed m/s, stab_max_angle deg, stab_resist_pct % of the dampers, stab_depth_cm (0 the blade's), stab_tear_cm, stab_unlock_n
        float stabMinSpeed = 0.5f, stabMaxAngleDeg = 60.0f, stabResistPct = 30.0f, stabDepthCm = 0.0f, stabTearCm = 45.0f, stabUnlockN = 150.0f;
        bool stabDebug = false;       // [debug] stab_debug (vr/stab_debug.h): the stab's readout over the weapon hand and its marks with the melee boxes
        bool stabWithRun = false;     // [gameplay] melee_thrust_with_run: the bodies get their velocity in the room (the hero's run in it) - the stab's speed against the body counts the run
        // A weapon in each hand (vr/weight.cpp StepSecond): the other slot's weapon is a body of its own, held by that hand alone; its heft::hold::Kind (-1: none)
        bool second = false;
        int secondKind = -1;
        // [weight] second_lets_go: the second weapon is held by its hand's grip as the first is - let go, it falls and lies; that hand's grip pressed away from it calls it back
        // (into the hand, as the game holds it), or the fist closing on it takes it up. Off: held for good, as before.
        bool secondLetsGo = true;
        // ... its shaft as drawn (as shaftTipM / shaftButtM / tipAxis are the first's): the skeleton measures its drawn bone against its body while it is in its own hand
        // (weight::SetDrawnShaft2), so a hand that takes it closes on the drawn weapon - the right hand on the left's sword in its palm, not beside it. 0, 0: not known.
        // [weight] dual_collide: the two weapons of a pair meet each other - steel on steel: each stops on the other, glances along it, a knock is felt (a pulse). Off: they pass.
        bool dualCollide = true;
        // [weight] shield_collide: the weapon in one hand meets the hero's own shield on the other arm - stops on its face, slides along it, its hand giving way (up to
        // 60 cm, then through), a knock felt, a hard one heard. F4 only. The skeleton tells the shield's face where it is drawn (weight::SetDrawnShield) while it is on:
        // shieldCode is the shield's item code (gamestate::HandCode of its slot; 0: no shield).
        bool shieldCollide = false;
        uint32_t shieldCode = 0;
        // [weight] shield_collide_unheld (vr/shield_push.h): a weapon the weight model does not hold - an orb, a claw - meets the shield too: the drawn hand of
        // unheldSide is held back off the shield's face. Its blade as hit by touch has it (melee_touch BladeFor): unheldTipM ahead of the weapon bone's origin,
        // unheldButtM behind it (negative: a fist weapon's blade starts ahead), along the bone's axis unheldTipAxis (+-1..3, x y z), unheldR thick.
        bool shieldUnheld = false;
        // [weight] shield_never_through: the weapon never goes through the shield (shield_collide and shield_collide_unheld) - the hand gives way however far the
        // controller goes; false: through past shieldcollide::kGiveM until clear, as before
        bool shieldNeverThrough = false;
        int unheldSide = 0, unheldTipAxis = 2;
        float unheldTipM = 0.0f, unheldButtM = 0.0f, unheldR = 0.045f;
        int secondTipAxis = 2;
        float shaft2TipM = 0.0f, shaft2ButtM = 0.0f;
        // ... and with [gameplay] melee_head_volume, each weapon's head as its own volume - the capsules of vr/weapon_head_parts.h where its mesh is (an axe's blade
        // a thin slab), else vr/metal_head.h's one: each a, b, radius in the weapon model's units, its own x y z - [0] the first weapon's, [1] the second's; 0 parts: none
        // (a blade, wood, an item with no row, the options off). The skeleton puts them where the drawn bone has them, against the weapon's body
        // (weight::SetDrawnHeadParts, SetDrawnHeadParts2): the other weapon of the pair stops on them.
        static constexpr int kHeadParts = 12;   // (weight::kHeadParts, weaponheadparts::kParts)
        float headPart[2][kHeadParts][7] = {};
        int headParts[2] = {};
        // [weight] stick_by_strength, stick_pct (vr/stick_strength.h): how hard a weapon sticks in a wound and on the bodies - the factor (1 as before), and what made it
        float stick = 1.0f;
        bool stickByStrength = false;
        float stickPct = 100.0f;
        bool strikeByForce = false;   // [weight] strike_by_force (vr/strike_force.h): the strikes are measured (as strike_measure's) and handed to hit by touch (weight::LiveStrikes)
        bool strikeMeasure = false;   // [debug] strike_measure (vr/strike_measure.h): each strike on a body measured into the log - the arrival, the hands' drive, the cut, the stab
        bool monsterRagdoll = false;  // [weight] monster_ragdoll (probe, the doll library vr/doll_lib.h): ... and their limbs give way to it by their weight (needs monsterBodies)
        // [hands] shoulder_draw (vr/shoulder_draw.h): a weapon let go lies where it fell - in the WORLD, not carried by the hero's walking - and the grip of either hand calls it back
        // while it is in the air or lies there; after drawStowS on the floor it goes to the back, and from then on a hand behind a shoulder draws it into that hand, whichever hand it
        // is (afterDrop is then 1 for the skeleton's sake: a weapon taken by the other hand is drawn where the body model has it).
        bool drawMode = false;
        float drawStowS = 1.0f;    // [hands] shoulder_draw_stow_ms / 1000: how long it lies before it goes to the back
        bool shieldZone = false;   // [hands] shoulder_draw_shield_stow: the LEFT shoulder is the shield's (put it away, draw it): the weapon is drawn from the right one only
        // The game's world under the room, as of this pose (vrcam fills it in FreshHands): the camera's place in the world (render world units), the head frame's right and forward there
        // and the world units per metre - vr/world_anchor.h carries a weapon that lies on the floor by how they change from one head sample to the next. worldOk false: not known.
        bool worldOk = false;
        float worldEye[3] = {}, worldCamR[3] = {}, worldCamF[3] = {};
        float worldUpm = 0.0f;
        bool backLong = false;     // the weapon is a long one (a staff, a spear, a polearm, a javelin, anything two-handed): its place on the back
        float back[6] = {};        // that class's live tuning: x y z in cm, pitch yaw roll in degrees (weaponback::Tuning)
        // [weight] grip_fit (vr/grip_fit.h): a hand on the weapon is laid on the shaft as drawn. A hand that TOOK it (closed its fist on the shaft: the second hand, one that took it
        // over from the other, the game's hand taking it up again) has its palm's middle put on the shaft's axis at its grasp point and its knuckle line laid along the shaft - and,
        // with gripLikeBase, sitting on it the way the game's own grip has the base hand (offset from the axis, lean) - and closes with the controller's squeeze (also with [hands]
        // fist off). Every hand has its own live corrections in the shaft's own frame, by HAND (0 right, 1 left): x y z in cm (along the shaft toward the tip, across toward the
        // fingertips, up out of the palm), then the roll about the shaft and the two tilts in degrees. The base hand (the game's, as placed) keeps the game's pose, only these act.
        bool gripFit = false;
        bool gripLikeBase = true;
        // [weight] grip_fit_fingers (vr/grip_pose.h): the hand that took the weapon has the game's own weapon-grip POSE of the fingers and the thumb - read off the game's hand (the
        // slot's) and put on it mirrored as the hand needs (in the hand's own frame, whatever the rig's axes) - held while it holds the weapon, not driven by the squeeze, opening
        // as it lets go. Needs gripFit; off: the fingers close with the squeeze as before.
        bool gripFingers = true;
        // [weight] attach_apart: the weapon's two attach bones are kept apart along the weapon's own axis ([hands] carry_cm, carry_axis) - the game lays a two-handed weapon along the line
        // from one to the other, and with both in one point the weapon is squashed flat along its length. Off: both in one point.
        bool attachApart = true;
        float gripHand[2][6] = {};
    } weight;
    bool staff = false;         // mode 2, a staff in hand: it is turned to run through the other hand too
    int staffHand = 1;          // the hand it is attached to: 0 right, 1 left
    float staffOffset[3] = {};  // cm: where the staff runs past the other hand, along that hand's own axes
    bool staffHands = true;     // both hands turn with the staff (as the game's animation grips it), not with the controllers
    // [hands] staff_free_left: the right hand holds the staff fast (no turning
    // it through the other hand); the left is free, and its grip puts it on the
    // staff, sliding along it with the controller.
    bool staffFreeLeft = false;
    // [hands] fist: a hand holding nothing closes into a fist with its grip
    // and relaxes when it is let go. handFree: holds nothing (vrcam's word,
    // from the game's hand slots); the left on a staff is not free.
    bool fist = false;
    bool handFree[2] = {};
    // [hands] shield_fist: the left hand with a shield on it closes with the controller's grip like a free hand - the fingers only,
    // the shield's bone and the arm stay as the game draws them (vr/shield_fist.h). shieldFist: asked for (box ticked, F4, a shield
    // in the left slot); shieldRaw: the grips as the controllers really have them (before the layout took any; [0] right, [1] left), < 0 not
    // known: grip[] then. With shieldArm (below) the fist is on the hand of the arm the shield is on.
    bool shieldFist = false;
    float shieldRaw[2] = {-1.0f, -1.0f};
    // [weight] grab_bodies (vr/grab_bodies.h, grab_wire.cpp): an empty hand's grip holds a monster's or an NPC's body. grabOn: the box ticked and F4 (vrcam);
    // grabFree: that hand may take a body now (empty, no bottle, its grip nobody else's); the sliders; and the render world the bodies are in, as the
    // weight model gets it (grabWorldOk, eye in world units, the view's right and forward, world units per metre - FreshHands, every pose).
    bool grabOn = false;
    bool grabBodies = false, grabProps = false;   // ... what it takes: the bodies ([weight] grab_bodies), the level's props ([weight] grab_props: knock_props' world)
    bool grabFree[2] = {};
    unsigned grabBusy[2] = {};   // ... and why not (grabbodies::Busy bits; 0 free), for the log of a grip that took nothing
    // [weight] grab_wrap (grab_wire.cpp fills it, the hook reads it): a hand that holds a body is laid ON it - the palm against the surface, facing it, the fingers closed
    // round it until each touches (the grip library's hand step, d2r_vr_grip.dll; without it the palm is laid on and the fist closes as ever). The held body as drawn:
    // a capsule from grabCapA to grabCapB, grabCapR round it, in the hands' frame (metres from the head, x right, y up, z back).
    bool grabWrap = false;
    bool grabHolding[2] = {};
    float grabCapA[2][3] = {}, grabCapB[2][3] = {}, grabCapR[2] = {};
    float grabReachM = 0.08f, grabBreakM = 0.8f, grabStrength = 1.0f;
    bool grabArmReach = true;   // [weight] grab_arm_reach: a held point past the drawn arm's reach lets go - the arm is never lengthened to it (grabbodies::PastArm)
    bool armWorldLate = true;   // [hud] hand_vitals_orb_drawn_hand: HeroArmWorld read again at the end of the pose - the hand as drawn at last (laid on a body, fitted to the weapon)
    bool armBox = true;         // [hud] hand_vitals_orb_on_bone: ... and each forearm bone's mesh box with it (HeroArm::box), at the end of the pose
    float grabMuscle = 1.0f;   // [weight] grab_muscle_pct / 100: a held monster's joints' muscles
    bool grabWorldOk = false;
    // [weight] world_contact_hands (vr/world_contact.h): a bare hand is held at the level's walls - the box ticked and F4 (vrcam); grabWorldOk / grabEye... are filled for it too
    bool wallsOn = false;
    // [weight] grab_items (vr/item_grab.h, vrcam's ItemGrabStep): an empty hand's grip on an item on the ground picks it up through the game's own pick-up. itemsOn: the box
    // ticked and F4; itemsFree: that hand may (free as for a body, and not over or holding a body). grabWorldOk / grabEye... are filled for it too.
    bool itemsOn = false;
    bool itemsFree[2] = {};
    float itemsReachM = 0.25f;
    float grabEye[3] = {}, grabCamR[3] = {}, grabCamF[3] = {}, grabUpm = 4.0f;
    // [hands] shoulder_draw, the shield (vr/shield_arm.h, shield_arm_wire.cpp): shieldHolster asks for it (vrcam: the box ticked, F4, a shield in the left slot); shieldArm
    // is the answer, put in by shieldarmwire::Apply in the hook before the weight model: the shield follows the sword to the forearm opposite the hand that holds it - 0 the RIGHT
    // forearm (mirrored), 1 the left (the game's own place). -1: not asked - the old logic, the left arm only.
    bool shieldHolster = false;
    int shieldArm = -1;          // 0 right, 1 left, 2 put away (not drawn)
    bool shieldFollow = true;    // [hands] shoulder_draw_shield: weapon and shield always on opposite arms
    bool shieldStow = false;     // [hands] shoulder_draw_shield_stow: a grip behind the left shoulder puts the shield away and draws it (by a hand that holds nothing)
    bool shieldBusy[2] = {};     // a hand holds a belt potion: it neither puts the shield away nor draws it
    float shieldTick = 0.0f;     // the pulse (0..1) in a hand entering the left shoulder while the shield is put away; 0 none
    // [hands] shoulder_draw_ranged (vr/ranged_hand.h, ranged_hand_wire.cpp): a bow or crossbow put away behind a shoulder and drawn from it, with the swap into the hand that reached.
    // rangedHolster asks for it (vrcam: shoulder_draw and the tick, F4, a bow or crossbow is the weapon); rangedSwap/rangedBow/rangedHome tell the rules, rangedBusy[side] that the hand
    // has the string. The answer (put in by rangedwire::Apply in the hook): rangedStowed - put away: not drawn, nothing posed round it; rangedSide - the hand that holds it now (0 right,
    // 1 left), -1 when not handled. rangedBone: the side of the attach bone the game hangs the item on (0 right, 1 left), for when the bones' sizes do not tell.
    // [bow] swap_by_grab (vr/bow_swap.h): rangedGrab - the free hand's grip at the bow's grip takes the bow (rangedHolster is asked for it too, with or without the shoulder);
    // rangedShoulder - the shoulder's put-away and draw (shoulder_draw + shoulder_draw_ranged). With the grab, rangedHome is the side [bow] bow_hand remembers.
    bool rangedHolster = false, rangedSwap = false, rangedBow = true;
    bool rangedShoulder = true, rangedGrab = false;
    int rangedHome = 1, rangedBone = 1;
    bool rangedBusy[2] = {};
    bool rangedStowed = false;
    int rangedSide = -1;
    // [hands] forearm_twist: the forearm turns with the wrist (vr/forearm_twist.h) - the controller's roll about the forearm, read
    // against the rig's bind pose, is shared: the forearm bone forearmTwist of it (0..1), a twist bone along the forearm more the nearer
    // the wrist, the hand the rest. < 0: off (the forearm keeps the animation's roll, as before). vrcam: F4 only.
    float forearmTwist = -1.0f;
    // [shield] forearm: the shield on the left arm is strapped to the forearm, not hung on the hand - the rig's own bind pose of its
    // attach bone against the forearm (no animation, no Weapon Adjust of the weapon in the other hand), turned with the forearm's twist
    // where it sits, then [shield] x y z (cm) / pitch yaw roll (deg) in the attach bone's own axes. vrcam: F4 only, a shield in the
    // left slot.
    bool shieldForearm = false;
    bool shieldBlink = false;   // [debug] shield_blink: the strapped shield's bone is hidden half a second in every two (does the shield on the screen blink?)
    float shieldAdj[6] = {};
    // [shield] heads_hang (vr/head_hang.h): a Necromancer's head in the left slot is not strapped to the forearm - its bones stay with the hand,
    // and the head's own bones (PoseHead, the skeleton hook) turn it about the point it hangs from: down under gravity, swinging and twisting
    // after the hand. vrcam: F4 only, a head in either hand slot. Off = a shield's strap (or the hand), as before.
    bool headsHang = false;
    // [shield] heads_hang_other_hand: with headsHang, a head in the RIGHT hand slot (headSide 0 - the game still draws it on the left arm), or one that followed the wand to
    // the right arm ([hands] shoulder_draw_shield, shieldArm 0), hangs from the right HAND (HoldHeadOther: the left hand's hold reflected). Off = the left hand, or the strap on
    // the right forearm, as before.
    bool headsOtherHand = false;
    int headSide = -1;           // gamestate::HeadSide(): the hand slot the head is in - 0 right, 1 left, -1 none
    // [shield] heads_hang_cone / heads_hang_cone_angle: with headsHang, the cord swings no farther than this many degrees from the line the hand holds the head
    // along (headhang::Params::coneDeg): it cannot hang back up through the hand when the wrist bends. 180 = no cone, as before.
    float headsConeDeg = 180.0f;
    // [fist] <class>_close / <class>_open, % / 100: how far a free hand closes with the grip
    // squeezed and with it let go, per hero class (kHeroClasses) - the rigs differ: the full
    // fist rolled the paladin's fingers into his palm (2026-10-06).
    float fistClose[8] = {1.0f, 1.0f, 1.0f, 0.65f, 1.0f, 1.0f, 1.0f, 1.0f};
    float fistOpen[8] = {0.2f, 0.2f, 0.2f, 0.2f, 0.2f, 0.2f, 0.2f, 0.2f};
    // [fist] from_knuckle (vr/finger_chain.h): a finger curls from its knuckle as the rig's own bones tell it - a four-bone finger chain (the Amazon's, the
    // Paladin's, the Druid's; the Assassin's ring and little finger) starts with a bone inside the palm, which is not bent. Off = from the chain's first bone
    // unless its name says "metacarpal" (up to 0.215: those three rigs' palms folded in half as the hand closed).
    bool fistKnuckle = true;
    // [hands] palm_from_knuckle (vr/palm_knuckle.h): every hand placed by its palm (on the controller's grip point, a shaft, a held body, the
    // crossbow's fore-grip) takes the palm's middle half way to the middle finger's KNUCKLE as the rig's own bones tell it - on the Amazon's,
    // the Paladin's and the Druid's rig the finger's first bone lies inside the palm and the hand sat ~2 cm past the grip. Off = half way to
    // the finger's first bone, as before. The other five rigs are the same either way.
    bool palmKnuckle = false;
    // >= 0: the hand closes at most this far (a part, as fistClose) - a belt potion in it ([hands] belt_hold_close)
    float fistCap[2] = {-1.0f, -1.0f};
    float staffGrabM = 0.15f;   // the grip takes the staff only with the left hand this close to it (metres)
    float leftStaffAtM = -1.0f;      // >= 0: the left hand takes the shaft at this one place, metres ahead of the right fist (a crossbow); < 0 slides
    float leftStaffRollDeg = 0.0f;   // the left hand on the shaft turned about it (a crossbow's: from below, palm up)
    float leftStaffOffset[3] = {};   // cm: the left hand on the staff moved along its own axes, until the fist closes round the shaft
    float leftStaffTurnDeg[3] = {};  // deg: and turned about its own x, y, z, round its point on the shaft ([hands] left_hold_pitch/yaw/roll)
    // A two-handed sword ([hands] sword_two_hands): the left hand takes the hilt
    // leftHiltAtM from the right fist (toward where the game's grip has the left
    // hand; < 0 the other way) and slides at most leftHiltSlideM either side of
    // it. It only holds: the sword points where the right hand does.
    bool leftHilt = false;
    float leftHiltAtM = 0.1f;
    float leftHiltSlideM = 0.04f;
    // The bone axis the shaft or hilt runs along, from the right fist toward where the left
    // hand takes it, +-1..3 (x y z); 0 = the one nearest the palms in the game's grip. The
    // game's two-handed sword animation keeps the left hand off the hilt: that gave its X,
    // across the blade (2026-10-06); the hilt is its -Y.
    int shaftAxis = 0;
    // The wrist the game hangs it on is read from its attach bones when the grip
    // is taken (the empty one is shrunk), staffHand when they do not tell.
    bool staffHandAuto = false;
    float lineTurnDeg[3] = {34.0f, 15.0f, 0.0f};   // gunStock: the shot line alone (the bolt, the left hand) turned - pitch, yaw, roll about the controller's right, top, forward ([hands] xbow_line_*)
    bool gunFrame = true;       // gunStock: laid in the right controller's frame (GunFrame); false = the game's grip, like the staff ([hands] xbow_gun_frame)
    int stockAxis = 0;          // gunStock: the crossbow's stock as its bone's axis, +-1..3 (x y z); 0 = from the game's grip ([hands] xbow_stock_axis)
    bool gunStock = false;      // a crossbow held as the staff: its stock along the right controller, like a gun
    // The crossbow's left hand (vr/xbow_grip.h), each its own [hands] key, vrcam: VR F4 only (off = as before):
    //   xbowLatch  [hands] xbow_grip_latch: the grip holds it while held, lets go on a weapon / model change and on lost tracking
    //              (the hand free, not on the stock), a squeeze from before takes nothing; no "both hands" fallback while waiting.
    //   xbowWide   [hands] xbow_grip_wide: the game's grip may be taken from a wide pose (placed by the controller anyway).
    //   xbowWrist  [hands] xbow_wrist_tracked: the left hand keeps the controller's turn on the stock (from below or above), its palm's
    //              middle on the place - not turned into the game's grip round the line.
    //   xbowModel  [hands] xbow_support_model: that place is under the crossbow's barrel as drawn (its bolt_helper), xbowDropM below it,
    //              never past the bow's limbs - not on the line set by eye. The shot keeps the old line.
    //   xbowBarrelDebug  [debug] xbow_barrel_line: the barrel and that place drawn (XbowBarrelDebug).
    bool xbowLatch = false, xbowWide = false, xbowWrist = false, xbowModel = false, xbowBarrelDebug = false;
    // [hands] xbow_support_drop_adj_cm / xbow_support_back_adj_cm: xbowModel's place moved from d2r-pcvr's (7 cm below the barrel, 6 cm
    // behind the front of the stock where the limbs meet it), metres - small adjustments around 0
    float xbowDropM = 0.0f;
    float xbowBackM = 0.0f;
    // [hands] xbow_aim_barrel: the shot along the crossbow's barrel as drawn (from bearstonem/d2r-pcvr), the hand-set line only when that
    // is not fresh (100 ms) - vrcam: F4 only
    bool xbowAimBarrel = false;
    // [bow] xbow_bolt_origin: the crossbow's release bone (bolt_helper) on the drawn barrel published for vrcam's shot line (XbowReleasePoint) -
    // the line and our drawn bolt start there, not at the controller - vrcam: F4 only
    bool xbowBoltOrigin = false;
    // [bow] xbow_bolt_fwd_cm / xbow_bolt_up_cm / xbow_bolt_side_cm: the player's shift of that exit point on top of the model's, along the drawn
    // barrel (forward, its up, the shooter's right), metres - 0 0 0 = the model's point (xbowgrip::ExitShift)
    float xbowBoltShiftM[3] = {0.0f, 0.0f, 0.0f};
    // [hands] xbow_hold_grip: the crossbow's grip (where the game's own palm sits on it) in the right palm, not its attach bone's origin
    bool xbowHoldGrip = false;
    // [hands] xbow_support_game: the left hand on the game's own fore-grip of the crossbow (where the game's other hand holds it in its own
    // two-handed hold), learned from the game's pose; before that is learned, under the drawn barrel (xbowModel) or on the shot line
    bool xbowSupportGame = false;
    // [hands] xbow_support_close: on that fore-grip the left hand turned and its fingers closed as the game's own support hand holds it (mirrored)
    bool xbowSupportClose = false;
    // [hands] xbow_handover: the crossbow passed from hand to hand - the free hand takes it with a new squeeze at its grip; the support hand mirrored
    bool xbowHandover = false;
    // [hands] xbow_barrel_forward: the crossbow laid by its own drawn barrel along the controller's forward (its up along the controller's top)
    bool xbowBarrelForward = false;
    // A two-handed weapon in both hands (not a bow or crossbow): the game moves it from one
    // wrist's attach bone to the other's in some animations (a great axe went to the left hand
    // while walking, 2026-10-06) - both attach bones are put where the holding hand has it.
    bool bothAttach = false;
    int carryAxis = 2;
    float carryM = 0.4f;   // [hands] carry_cm / 100   // [hands] carry_axis: the other attach bone goes 40 cm along this axis of the holding one (+-1..3)
    int weaponSide = 0;         // the hand slot the weapon is in (0 right, 1 left), for [debug] bone_axes
    // [hands] left_slot_drawn_left (vr/drawn_hand.h): a weapon alone in the LEFT slot is drawn by the game on the RIGHT attach bone (the right hand) while ours - the weight model,
    // Weapon Adjust, the touch's blade - pose the left one: the right bone takes the left one's pose (its own handedness and drawn size kept), so the weapon is drawn where it is
    // held and hits. leftSlotShieldRight: a shield in the right slot, which the game draws on the left arm, is strapped to the right forearm then (while the weapon is not in the
    // right hand alone). vrcam: F4 only, the box ticked, drawnhand::Decide says carry; the pose confirms the game shows the right bone (drawnhand::Shown) before it carries.
    bool leftSlotDrawn = false;
    bool leftSlotShieldRight = false;
    // [hands] shield_fist for that right slot's shield: asked for (box ticked, F4) while leftSlotShieldRight - the fist on the hand of the forearm it is strapped to
    // (the right one; the left while the right hand alone holds the weapon). nikswat, 0.223.0, spear in the left slot, shield in the right: "the right hand is
    // positioned as if holding a weapon shaft" and "when I press the grip while holding a weapon and a shield, the hands don't clench into a fist" - the right
    // hand kept the game's animation, which grips a weapon there (the game animates a lone left-slot weapon as a right-hand one), and shield_fist looked at the
    // left slot only.
    bool shieldFistRightSlot = false;
    int weaponType = 0;         // D2RVR_WeaponType in hand (d2r_vr_state.h); a new one takes a new grip
    bool holdGrip = false;      // mode 2: the weapon keeps one grip, not the animation's (vrcam: every weapon, 2026-10-05)
    bool attacking = false;     // a skill button is down: no grip is taken from the animation then
    float weaponAdj[6] = {};
    float weaponAdjLeft[6] = {};   // ... the left hand's weapon: its own kind's [weapon_<kind>] (a weapon in each hand), else the same as weaponAdj; mirrored there (vr/weapon_mirror.h)
    // [body] flat_weapon_adjust (vr/flat_weapon.h): flat F3, the game's own arms - each upper arm and all under it moved along the camera's axes
    bool flatWeapon = false;
    float flatWeaponCm[2][3] = {};   // [0] right, [1] left: cm out to that hand's side, up, ahead
    bool haveCamRight = false;
    float camRight[3] = {};          // the camera's right in the hero's model space (unit, y up), as camFwd
    char shrinkBone[48] = {};   // [debug] shrink_bone: the hero's bone of this name drawn shrunk to a point - what hangs on it vanishes    // mode 2: the weapon in the hand moved x y z (cm) and turned pitch yaw roll (deg), its own axes
    // [bow] rig_pose: a bow in hand has its own string, limbs and arrow bones posed by the pull
    // (SetBowDraw, vr/bow_rig.h) instead of the game's animation; off = the game's animation, always.
    bool bowRig = false;
    // [debug] bow_rig_grip: with no SetBowDraw feed, the string hand's squeezed grip is the draw (to try the
    // posing without the draw detector).
    bool bowRigGrip = false;
    // [flail] chain (vr/flail_chain.h): the hero's flail's chain bones are posed from a simulation - the head hangs and swings free with the hand,
    // and a hit by touch (FlailHit) kicks it back - instead of the game's animation of them. vrcam: F4 only. flailDamping: 1/s, how fast a swing
    // dies against the hand ([flail] damping_pct, 100 % = 0.6); flailSwing: the share of the hand's motion felt (0..2, [flail] swing_pct);
    // flailHit: a hit's kick (0..2, [flail] hit_pct). Off = the game's animation of the chain, as before.
    bool flailChain = false;
    float flailDamping = 0.6f, flailSwing = 1.0f, flailHit = 1.0f;
    float flailWeight = 1.0f;   // [flail] ball_weight_pct / 100: the ball's weight against the model's (flailchain::Params::weight)
    // [hands] bow_draw: the posed bow's string place is read (BowString) for the draw's touch point and the debug vectors.
    bool bowString = false;
    // [bow] quiver_orbs: the posed bow's stave (the riser's middle, the upper limb's end, which way the archer is) is read (BowStave) for the orbs along it.
    bool bowStave = false;
    // [bow] arrow_fx: the bow's own arrow as it is drawn (its nock and head) is read (BowArrow) for the loaded skill's fire, frost or arcane light on it.
    bool bowArrow = false;
    // [bow] hand_pose: the free hand of a bow is relaxed and hooks on the string while it is drawn, not the game's animation
    // of it. bowHook: how far the fingers close on the string, 0..1 (the thumb stays loose).
    bool bowHandPose = false;
    float bowHook = 0.85f;
    // [bow] hook_game_pose: with the string taken the Amazon's right hand (the string hand) takes the pose of the game's own bow-draw animation -
    // fingers hooked, the knuckles open, the thumb turned in (vr/bow_hook.h, measured off the animation) - held as it is whatever the controls
    // read, instead of the fist table's hook (which looked like a fist). Any other rig keeps the table's hook (bowHook).
    bool bowHookGame = true;
    // [bow] hook_curl, hook_thumb_deg (live sliders under hook_game_pose): the pose as it is looked at - the four fingers' bend against the
    // measured one (1 = as measured), the thumb turned further in (+) or out (-), degrees (vr/bow_hook.h Tune).
    float bowHookCurl = 1.0f;
    float bowHookThumbDeg = 0.0f;
    // [bow] string_anchor: the bow's string is drawn to the first joints of the hooked fingers (index, middle, ring) - where the game's draw
    // animation has them - not to the controller's grip point in the middle of the palm, a hand's length behind them. bowAnchorCm: moved
    // from there by this many cm along the fingers, toward the thumb side, out of the palm (live). Eased in and out with the draw
    // (bowAimBlendMs). With hand_pose on it needs hook_game_pose and the Amazon's right hand (the rig the pose was measured on); with hand_pose OFF the joints are
    // those of the fingers as the game animates them (any hand); off = the grip point, as before.
    bool bowStringAnchor = true;
    float bowAnchorCm[3] = {0.0f, 0.0f, 0.8f};
    // [bow] aim_along_hands: while the string is taken, the bow (and its arrow, and the bow hand with it) lies along the line from the
    // string hand to the bow hand, vr/bow_aim.h: the hand's plan is turned by the turn that takes the bow's axis onto that line.
    // bowAimBlendMs: the time the turn comes in over and goes out over (take, release, cancel). bowAimRoll: 0 keeps the roll the
    // controller has, 1 keeps the bow upright. bowAxis: the bow's real axis is wanted for the debug vectors ([debug] bow_vectors),
    // whether the turn is on or not.
    bool bowAim = false;
    float bowAimBlendMs = 120.0f;
    int bowAimRoll = 0;
    bool bowAxis = false;
    // [bow] arrow_rest_x_cm / y / z: the point the nocked arrow passes the bow hand at, FIXED in the bow hand's own frame (vr/bow_aim.h
    // SolveRest): this far, cm, from the hand's reference point - x along the bow (+ toward the target), y across it (+ toward the
    // archer's left), z up the limbs - and the arrow (and the bow's turn along the hands) lies on the line from the string hand THROUGH
    // it. All 0 = through the reference point itself, as it was. bowRest: any of them is not 0, with the rig pose (the arrow is ours).
    // It comes in and goes out with the draw over bowAimBlendMs. The arrow bone's (and the bow's turn's) pose only.
    bool bowRest = false;
    float bowRestCm[3] = {0.0f, 0.0f, 0.0f};
    // [bow] arrow_rest_model: the rest point is the bow MODEL's own - where its arrow crosses the riser in its bind pose (bowrig::ArrowRestPoint), read off the
    // bow's own skeleton and carried with it - not the offsets above (they are the fallback while it is not read). Makes bowRest true with the rig pose.
    bool bowRestModel = false;
    // [bow] arrow_rest_clear: where the arrow's line would pass through the bow hand, the wrist or the forearm (the string hand low or far to a
    // side, the hand turned out) the nock and the arrow are lifted off the arm, up the bow's limb axis, by as little as clears it - at most 8 cm.
    // Off: the point exactly as the offsets above put it. With bowRest.
    bool bowRestClear = true;
    // The hand that takes the string, 0 right 1 left (vrcam: the one opposite the bow's aim hand), for when the draw feed is not
    // there; -1 = not told. The wrist the game hung the bow on is the last resort for the string hand: a bow with a quiver cannot tell it.
    // Told while any of the bow's work is on. The bow hand is the other one, which the bow's rig and the aim use when the attach bones
    // cannot tell (vr/bow_aim.h ChooseBowWrist).
    int bowStringSide = -1;
#endif
};

// The hero classes as the game's model folders name them (data/hd/character/player/<name>/).
inline const char* const kHeroClasses[8] = {"amazon", "sorceress", "necromancer", "paladin", "barbarian", "druid", "assassin", "warlock"};
// The hero's class as last posed: an index into kHeroClasses, -1 not known.
int HeroClass();
// The weapon attach bones' sizes in this pose as the game animates them ([0] right): ~1 shown,
// ~0 the game hides what hangs there - for vrcam's log.
void AttachSizes(float out[2]);
// A two-handed weapon in the game's own pose (vrcam's log): R attach vs its grip cm, deg; L attach vs its
// grip cm, deg; the two skin origins apart cm; the two attach bones apart cm; R and L attach from the right wrist cm.
void WeaponDiag(float out[14]);   // [12] [13]: the game's L and R attach determinants (< 0 mirrored)   // [10] [11]: OUR final R attach against its grip, cm and deg   // [8] [9]: the body's two_hand_weapon_attach from the wrist's, cm and deg, in the game's pose
#if D2RVR_FIRST_PERSON
// HoldWeaponItem's counters since the last call, for vrcam's log (resets them).
std::string WeaponItemDiag();
// The held weapons whose entity's parent is the hero: their TransformComponent local and world.
std::string WeaponEntityDiag();
#endif

void Set(const Input& in);
#if D2RVR_FIRST_PERSON
// Forget the weapon grip: the next calm pose takes it again (F11).
void ResetGrip();
// The hero's forearm as last drawn (side 0 right, 1 left): elbow and wrist,
// and the hand's axis across the arm (turns with the wrist), in BodyWalk's
// hand frame - metres from the head, x right, y up, z back, head yaw only.
// False when the arms have not been posed for a quarter of a second.
bool HeroForearm(int side, float elbow[3], float wrist[3], float across[3]);
// The palm's middle as last drawn (wrist to middle knuckle, halfway, 3 cm out of the palm), the same frame.
bool HeroPalm(int side, float palm[3]);
// [weight] grip_fit, for the debug (vrcam's [debug] phantom_ray): where a fitted hand takes the shaft - the grasp point on its axis - and where its palm's middle really is
// (after the fit and the arm's reach), both from the eye in the head's turn-only frame, metres (as GrabLine). False when that hand was not fitted in the last 300 ms.
bool GripMarks(int side, float grasp[3], float palm[3]);
// [debug] grip_draw: both weapon attach bones (their origins and unit axes) and both hands (the palm's middle and the wrist's unit axes) as the finished pose has them, in GripMarks'
// frame (the head's turn-only frame, metres from the eye). False when stale (> 300 ms) or the key is off.
struct GripDraw {
    float attach[2][3] = {}, attachAxes[2][3][3] = {};
    bool attachShown[2] = {false, false};   // the game shows that bone (a shrunk one hangs nothing)
    float hand[2][3] = {}, handAxes[2][3][3] = {};
    int drawnBone = 0;                      // the bone the game draws the weapon on (0 R_weapon_attach, 1 L_)
    unsigned long long at = 0;
};
bool GripDrawNow(GripDraw* out);
// [debug] grip_trace (and the grip table test): who holds the weapon against what the pose did with it, the last pose (sides: 0 right, 1 left)
struct GripState {
    bool on = false;
    int slot = 0;            // the weapon's slot (the weight model's, else the game's)
    bool holdsR = false, holdsL = false;
    int main = 0, holder = 0;   // the hand that has held it longest; the one measured (the only one, else main)
    bool carried = false;    // [hands] left_slot_drawn_left carried the drawn bone onto the left slot's pose
    int drawnBone = 0;       // the attach bone the game draws it on
    int gripFrom = 0;        // the slot's bone's grip: 0 none, 1 the game's animation, 2 the game's right-hand grip mirrored (left_slot_drawn_left)
    int poseHand = 0;        // the hand the fingers' grip pose is read off
    int bladeBone = 0;       // the attach bone the touch's blade is read off
    int weaponType = 0;
    float offGripDeg = 0.0f, offGripCm = 0.0f;   // the weapon bone against the holding wrist, from the game's grip of that hand
    bool drawnNear = false, bladeNear = false;   // the drawn bone / the blade's bone nearer the holding hand than the other
    unsigned long long at = 0;
};
GripState GripStateNow();
// [bow] aim_distance_by_arm (vr/arm_reach.h): where each shoulder of the drawn hero stands, and how far it is from there to the controller's grip - the arm as drawn, which is the
// player's own: its bones are fitted to the measured T-pose span ([calibration]), else to the height. `shoulder`: metres from the eye in the head's turn-only frame (x right, y up, z
// back) - the hands' frame, so a hand's position minus it is the arm. `lengthM`: the shoulder to the grip, straight, metres. side 0 right, 1 left. False when the arms have not been
// posed for half a second (no body, not first person with the arms on the controllers).
bool ArmReach(int side, float shoulder[3], float* lengthM);
// [gameplay] leap_arc_head: the middle of the drawn hero's belly - half way between his pelvis bone and the first spine bone (spine_01: the rig's own
// bones, the same names the head and the arms are found by), as the last pose drew them; the spine bone alone in a rig with no pelvis above the root.
// Metres from the eye in the head's turn-only frame, as ArmReach's shoulder. False when the body has not been posed for half a second.
bool BodyBelly(float belly[3]);
// [gameplay] shield_smite: the left hand's weapon attach bone (where a shield hangs) as last posed, in the render
// world: its place, the way its Y axis runs, and where the hero stands (all world units - divide by the units per
// metre), with the generation of his model. Posed only while WantShield(true) was asked lately; false when it was
// not posed in the last 100 ms.
struct ShieldPose { float origin[3]; float axis[3]; float player[3]; uint32_t heroGeneration; };
void WantShield(bool on);
// [hands] forearm_twist: the rig's forearm twist bones as found (for the log), and each hand's roll about its forearm as last read
// (degrees; NaN while not twisted). [shield] forearm: 1 strapped to the forearm in the last pose, -1 asked but not (the game hides
// it, no bind pose), 0 not asked.
std::string ForearmTwistNote(float roll[2]);
int ShieldStrapped();
// [shield] x y z (cm) pitch yaw roll (deg) as the last strap was given them in the hook (what really reached it), and how far they moved (cm) and turned (deg) the shield from the plain strap.
void ShieldAdjNote(float seen[6], float* moveCm, float* turnDeg);
bool ShieldAttach(ShieldPose* out);
// The same point in his model space (as his bones are posed): his model matrix puts it in the world.
bool HeroPalmModel(int side, float palm[3]);
// The hero's arm as the hook drew it, in the WORLD (the game's render world, world units; directions unit), made at the very pose from the hero's own model-to-world
// (his TransformComponent's local matrix read then, as NotePosedWeapon does): the elbow (forearm bone), the wrist (hand bone), the way the palm faces from the forearm and the
// knuckles' line (`across`), and - with the knuckles found (`hand`) - the hand's own frame: `point` wrist -> middle knuckle, `face` out of the palm (what a belt bottle in the hand
// is held by). Exactly where the arm is drawn, whatever the IK or the [arms] offsets do; side 0 right, 1 left. False when the arms have not been posed for a quarter of a second,
// or the hero's transform was not readable.
// An arm whose world read failed at the last poses is still the last one read, with its age: `ageMs` is how old it is (0xFFFFFFFF: never), the call fails when it is older than `maxAgeMs`.
// box: [hud] hand_vitals_orb_on_bone - the forearm bone's own mesh box as posed at the end of the pose (its middle and its three half sides, world units: the vertices the
// game's mesh binds to that bone, OBB in the bone's frame - vr/monster_rig.h), false when the hero's meshes gave that bone none or it is off.
struct HeroArm { float elbow[3], wrist[3], across[3], point[3], face[3]; bool hand; bool box; float boxC[3], boxH[3][3]; };
bool HeroArmWorld(int side, HeroArm* out, unsigned maxAgeMs = 250, unsigned* ageMs = nullptr);
// [hud] wrist_game_models: told the arm in the world as the pose ends (the same instant HeroArmWorld's last copy is made, before the game skins the
// hero with it) - the medallions are laid on it then, with no frame of lag (engitem::WristArmPosed). Any thread the hook runs on; null: none.
using ArmPosedFn = void (*)(int side, const HeroArm& arm);
void SetArmPosed(ArmPosedFn fn);
// Why the newest pose could not put the arm in the world ("" when it could): the entity tables not found, the transform not read ...
const char* HeroArmWhy();
#endif
// Called by the hook on every pose, before it is used: the camera's yaw and eye
// point in model space from the hero's model matrix as it is NOW. The 10 ms
// copy in Input lagged while the game turned the hero - the body turned part
// of the way and shook. Returns false to keep the Input's values. In: the
// same sign/offset settings vrcam applies (yawInModel = sign*yaw + offset).
// It also hands over the controllers from the same head sample the camera is
// drawn with (the 10 ms copy came from another moment: arms shook on head turns).
using FreshFn = bool (*)(float* yawInModel, float* eyeModel, bool* eyeOk);
using FreshHandsFn = bool (*)(Input* in);   // fills handsValid, hand, rot, userHeadM
void SetFreshHands(FreshHandsFn fn);
// [weight] grab_bodies: after the weight model, before the arms are posed - a hand that holds a body is moved to where it holds it (vrcam registers
// grabwire::Apply; unregistered: nothing). The hook's thread, mode 2 only.
using GrabHandsFn = void (*)(Input* in);
void SetGrabHands(GrabHandsFn fn);
// [weight] world_contact_hands: after the weight model, before the grab - a bare hand (holds[side] false: not on the weapon the weight model holds) held at the
// level's walls (vrcam registers worldcontact::BlockHands; unregistered: nothing). The hook's thread, mode 2 only.
using WorldHandsFn = void (*)(Input* in, const bool holds[2]);
void SetWorldHands(WorldHandsFn fn);
// ... where the last pose drew a holding hand's palm (the middle of it, in the hands' frame: metres from the head) and how it was laid on the body ("the grip library",
// "our own frame", or why not); false when that hand held nothing in the last 200 ms. For grab_wire's log of a held grip.
bool GrabPalmDrawn(int side, float head[3], const char** how);
// [shapeshift] a grafted werewolf / werebear (F4, forms_first_person): the paw's grip point - its palm's middle, from the form's own wrist and middle knuckle - against the
// controller's point (Input::hand + handOffset), in the CONTROLLER's own frame (turn it by Input::rot to the head's), as the last pose with that hand empty drew it.
// False when the hero is not in a grafted form now. For [weight] grab_bodies: a paw takes and holds at its palm.
bool PawGrip(int side, float local[3]);
// ... the hero's grafted form drawn now: 1 the werewolf, 2 the werebear, 0 none (a person, another view, the key off).
int GraftedForm();
void SetFresh(FreshFn fn);
// [openxr] roomscale_body: at the hero's pose, right after the fresh facing, the drawn body's move across the floor (Input::roomShift, model
// units, from the matrix that facing was read with), with [body] under_camera's move under the camera. False: none (off, not room
// walking and no camera lag, no matrix).
using RoomShiftFn = bool (*)(float shift[3]);
void SetFreshRoomShift(RoomShiftFn fn);
// [camera] smooth_follow (vr/smooth_follow.h): at the hero's pose, right after the fresh facing, the camera's eased offset in his model units in
// a view from inside, in its two parts (Input::bodyShift across the floor, Input::upperShift the height's). False: none (off, another view).
using UpperShiftFn = bool (*)(float whole[3], float upper[3]);
void SetFreshUpperShift(UpperShiftFn fn);
// [weight] grip_model 1: the grip library's hand step (vrcam registers griplib::HandStep) - where the hand sits on the wood and how its fingers close. The hook uses it only when the
// weight model says the library holds the weapon (weight::Out::gripLib). None registered: the hook has only its own fit.
}  // namespace skel
struct D2rgHandIn;
struct D2rgRig;
struct D2rgHandState;
struct D2rgHandOut;
namespace skel {
using GripHandStepFn = int (*)(const D2rgHandIn&, const D2rgRig&, D2rgHandState*, D2rgHandOut*);
using GripAbiFn = int (*)();   // the interface version the loaded library speaks (griplib::Abi), 0 when none; none registered: the newest
void SetGripHandStep(GripHandStepFn fn, GripAbiFn abi = nullptr);
// 0 nothing learned yet, 1 the bind pose is read and used, -1 it did not read as a pose (no lock)
int LockState();
// The hero's eyes standing (model space y, from his own rig - each class has
// its height) and how far a jump lifts him now (model units, 0 on the ground;
// rawLift: the hips' rise before the stride's bob is cut). False until a pose
// of the hero has been seen in the last second.
bool HeroEye(float* eyeY, float* lift, float* rawLift = nullptr);
// [body] crouch: whether the hero's legs were found to bend (1 both, 0 not - the body is not taken down; -1 not asked yet) and
// how far the body was last taken down (model units, 0 standing).
int CrouchLegs(float* applied);
#if D2RVR_FIRST_PERSON
// staff_free_left: the staff as last posed - its direction (from the left
// hand's place on it toward the right hand, as the game's grip has them) in
// the head's turn-only frame (x right, y up, z back), and how far apart the
// game's animation holds the two hands (model units). False when no staff has
// been held that way in the last 0.3 s. leftOn: the left hand is on it now.
bool StaffAxis(float dir[3], float* handGap = nullptr, bool* leftOn = nullptr);
// The bone axis the crossbow's stock was laid along last, +-1..3 (x y z); 0 = none yet.
int GunAxis();
// staffHandAuto: the wrist the last grip found the weapon on (0 right, 1 left), -1 the
// attach bones did not tell (staffHand used). scale: the two attach bones' sizes then.
int GripHand(float scale[2] = nullptr);
// [debug] the stretch of shaft or hilt the left hand takes a staff, spear or two-handed sword
// by, as last posed: its two ends, same frame as GunBone. False when none lately (a crossbow's
// line is vrcam's HandRay).
bool GrabLine(float a[3], float b[3]);
// [debug] xbow_barrel_line: the crossbow's barrel as drawn (from its bolt_helper bone: a = 40 cm behind the front of the stock,
// b = 30 cm ahead of it) and where [hands] xbow_support_model puts the left palm, same frame as GrabLine. False when none lately.
// why: what the barrel's reading said last (for the log).
// rendered: the barrel as the renderer draws the crossbow (else from the item's own transform, which is not how it is drawn - not used by the hand).
bool XbowBarrelDebug(float a[3], float b[3], float support[3], bool* rendered = nullptr);
const char* XbowBarrelWhy();
// [debug] xbow_barrel_line: the shot's ray as the aim uses it now, live - from the muzzle (the front of the stock on the drawn barrel) along
// the drawn barrel ([hands] xbow_aim_barrel and read) or the hand-set shot line, to where it meets the floor (floor true) or 8 m out; same
// frame as XbowBarrelDebug. barrel: the drawn barrel's direction is the one used. The game's own aim takes only its heading on the ground.
bool XbowShotRay(float a[3], float b[3], bool* barrel = nullptr, bool* floor = nullptr);
// [bow] xbow_bolt_origin: where the crossbow's missile leaves it as drawn - its release bone (bolt_helper, the bone the game's crossbow
// names as its MissileReleasePoint) on the drawn barrel, from the eye in metres, the head's turn-only frame (x right, y up, z back), as
// DRAWN ([arms] offsets included - not the hands' frame of XbowShotRay). False when not posed within maxAgeMs (the key off, no crossbow
// held the gun's way in F4, its barrel not read or not seen placed by the renderer yet).
bool XbowReleasePoint(float p[3], unsigned maxAgeMs = 150);
// [debug] xbow_barrel_line: the crossbow's left palm's middle (wrist to middle knuckle, halfway) as the pose leaves it, same frame; cm: how
// far from the place it was put on (0 = on it). False when none lately.
bool XbowPalmDebug(float p[3], float* cm = nullptr);
// The world-matrix function's result for an entity (vr/potion_hide.h SetXformObserver): the hero's crossbow as the renderer places it is
// learned against our attach bone (only that entity; cheap for the rest). Renderer's thread, read-only.
void XbowRendered(uint32_t entity, uintptr_t component, uintptr_t out);
// What the crossbow's barrel has to say since the last call (lines, newline-separated): the renderer's placing against the item's own
// transform once a model, and every 3 s with [debug] xbow_barrel_line the points in the head frame.
std::string XbowNoteTake();
// The bone of the weapon in hand as last posed (a crossbow: GunFrame), for vrcam's debug
// drawing: its origin from the eye in metres and its three axes, in the head's turn-only
// frame (x right, y up, z back - as the bridge sends the hands). False when no weapon lately.
bool GunBone(float origin[3], float axes[3][3]);
// [hands] spell_aim_model (vr/spell_aim_model.h): the hands and the weapon in hand as the finished pose draws them, same frame as GunBone (the head's
// turn-only frame, metres from the eyes; directions unit): each hand's palm middle (halfway from the wrist to the middle knuckle), its fingers (wrist ->
// middle knuckle) and the way out of its palm; the weapon's attach bone GunBone gives - its origin, its +Y (the tip side: vr/blade_shape.h) and the wrist
// it is on (0 right, 1 left). A part not posed in the last maxAgeMs is marked not there; false when none is.
struct CastPose {
    bool hand[2] = {};
    float palm[2][3] = {}, fingers[2][3] = {}, face[2][3] = {};
    bool weapon = false;
    int weaponSide = 0;
    float weaponOrigin[3] = {}, weaponTip[3] = {};
    // [hands] spell_aim_weapons: the same bone's Z (a claw's or katar's blade lies along it) and its sign against the forearm in the game's own
    // pose (+1 toward the fist, -1 against, 0 unknown) - as skel::PosedBlade's axis[2] / zSign, for vr/blade_shape.h LineOf
    float weaponZ[3] = {0, 0, 1};
    int weaponZSign = 0;
};
bool CastPoseNow(CastPose* out, unsigned maxAgeMs = 100);

// The weapon in hand exactly as the finished pose draws it (the final attach bone, after the hand has been put on the
// controller), in the game's WORLD units, for melee by touch. origin: the attach bone's place; axis: its +Y, the
// blade / shaft direction (-Y is the hilt), unit length; hero: the hero model's own origin in the same frame;
// poseStamp: the hand sample (Input::poseStamp) the pose was made from; worldEpoch and heroGeneration as they
// were at that pose. Only made while Input::posedWeapon is on; false when no pose of the weapon came in the
// last 100 ms, or the hero was rebuilt since.
// blade[side]: the weapon bone of that hand slot AS THE DEBUG'S RED LINE HAS IT - its origin and its three axes in the head's
// turn-only frame, metres from the eyes (the numbers GunBone() gives, but kept with the pose's stamp): the way to the blade that lies
// on the drawn weapon (vr/blade_shape.h). Filled for the slot `side` below and, with Input::dualBlades, for the other hand's too.
struct PosedBlade {
    bool ok = false;
    float origin[3]{}, axis[3][3]{};
    // Metres of the render per unit of the weapon's own model as this pose draws it (the attach bone's Y row over the hero model's units per metre,
    // weaponextent::UnitM): what the weapon models' bounds (vr/weapon_extents.h) are turned into metres with. 0 = not known.
    float unitM = 0.0f;
    // Which way the bone's Z axis runs against the forearm in the GAME'S OWN pose (the elbow -> wrist line): +1 the same way (a fist weapon's blade, along Z, goes forward
    // out of the fist), -1 against it, 0 not told (the weapon's bone is a point, or the Z is across the forearm). Read from the animation's pose, which our controller's
    // wrist cannot turn; for the claws and katars only (bladeshape::LineOf).
    int zSign = 0;
    // [flail] chain on, a flail in this slot: the ball swinging on its chain - it is what strikes, not the handle. Its centre and the last
    // link's direction (toward the ball) in the same frame, and its radius in metres (vr/flail_chain.h HeadOf: measured on the model's mesh).
    bool ball = false;
    float ballCentre[3]{}, ballDir[3]{};
    float ballRadius = 0.0f;
    // ... Khalim's Flail and Will: three chains, three balls - each strikes. The others (beside the one above) in the same frame, the same radius.
    static constexpr int kMoreBalls = 3;
    int moreBalls = 0;
    float moreCentre[kMoreBalls][3]{}, moreDir[kMoreBalls][3]{};
    // [shapeshift] claw_hits: this blade is a form's paw - origin its wrist, axis[1] toward its claw's tip, pawLength and pawRadius in metres (vr/claw_strike.h PawFrom)
    bool paw = false;
    float pawLength = 0.0f, pawRadius = 0.0f;
};
struct PosedWeaponPose {
    float origin[3]{}, axis[3]{}, hero[3]{};
    uint32_t poseStamp = 0, worldEpoch = 0, heroGeneration = 0;
    uint32_t weaponType = 0;
    PosedBlade blade[2];
    int side = 0;   // the hero's hand slot the bone belongs to (0 right, 1 left)
    bool paws = false;   // [shapeshift] claw_hits: blade[0] and blade[1] are a form's right and left paws (no weapon)
};
bool PosedWeapon(PosedWeaponPose& out);
#endif
#if D2RVR_FIRST_PERSON
// The bow's own rig drawn by the pull ([bow] rig_pose, vr/bow_rig.h). The draw detector feeds this every
// tick (about 10 ms; a feed older than 150 ms counts as no draw); the string hand and the bow hand are the
// controllers the arms already follow, so the minimum is drawing (+ stringHand if the bow is not on the left wrist). While drawing - and 0.7 s
// after - the hero's bow rig is posed by us, never otherwise: no feed, no override.
struct BowDraw {
    bool drawing = false;       // the string is nocked and pulled
    float draw = 0.0f;          // 0..1, how far; used when the hands cannot place the string (a controller lost)
    bool arrowVisible = true;   // the arrow sits on the string
    int stringHand = -1;        // the hand that pulls the string, 0 right 1 left (as Input::hand); -1 = the one opposite the bow's wrist
    // The pull that just ended came to nothing - a cancel: with drawing false, the string goes back to rest over ~0.13 s
    // (bowrig::kCancelMs), eased, the arrow still on it, and then the game's own animation is left alone. Without it (false),
    // drawing going false is a shot's release: the string snaps to rest, the arrow is hidden and the rest pose is held for
    // 0.7 s, so the game's own wind-up, started by the shot, is not played a second time - except that a pull whose largest
    // `draw` was under 0.25 (bowrig::kShortPull, too short to shoot) is read as a cancel anyway. Hold it true from the cancel
    // on until the next pull starts (a feed older than 150 ms counts as none).
    bool cancelled = false;
    // The feeder may place the string itself: nock and the way the arrow points, in the frame of Input::hand
    // (metres from the head, x right, y up, z back; direction: the same axes, unit). Off = the controllers.
    bool anchored = false;
    float nock[3] = {};
    float dir[3] = {};
};
void SetBowDraw(const BowDraw& d);
// [bow] hand_pose: the string hand's own trigger and squeeze (0..1), as the controller has them - read by the draw's wire BEFORE the draw
// takes the control from the layout (a taken control reads as let go in Input::grip). `side` is the hand, 0 right 1 left (as Input::hand).
// A feed older than 150 ms counts as none, and then the hand follows Input::grip as it always did.
void SetBowHandControls(int side, float trigger, float squeeze);
// For vrcam's log: "posed" when the hero's bow was posed within the last second, else why not (a fixed
// string; it changes only while the string is drawn - nothing is looked at otherwise). It is the HERO's bow that this tells of: the
// other bow skeletons the game keeps (his other weapon set's, another's) have their own statuses in BowRigWho.
const char* BowRigStatus();
// Every bow skeleton posed lately and what the rig did with each: "the hero's bow: long_battle_bow.skeleton, 18 bones (skeleton .., entity ..):
// posed | other bow skeletons: light_crossbow.skeleton, 15 bones (.., another's, hangs off entity ..): not the hero's". For the log, on change.
std::string BowRigWho();
// [flail] chain: hit by touch tells a hit of the weapon in that hand slot (0 right, 1 left): the flail's head there is kicked back. Any thread.
void FlailHit(int side);
// For vrcam's log: what the last pose of the hero's flail did with its chain ("posed - ..." or why not; a fixed string), and one line for each
// flail model learned since the last call (its chains, or why it has none). Empty when none.
const char* FlailStatus();
std::string FlailTakeNote();
// ... and every 10 s while it is posed, how its poses met the game frames (FrameHold: one step a frame, the other eye of a pair laid again); empty otherwise.
std::string FlailFramesLine();
// [shield] heads_hang, for vrcam's log: what the last pose of the hero's head did ("posed - ..." or why not; a fixed string), and one line for
// each head model learned since the last call (where it hangs from, how long its cord is, or why it cannot hang). Empty when none.
const char* HeadStatus();
std::string HeadTakeNote();
// [arms] full_reach, for vrcam's log: each arm's fit (once per hero rig) and, a few seconds apart while it acts, how far a hand was out of reach and what
// brought it there (the shoulder's turn, the stretch). Empty when none.
std::string ArmTakeNote();
// [body] attack_lean, for vrcam's log: one line per attack it leaned (view, the crosshair's pitch, the aimed point, the lean), and the rig's chest once per rig.
// Empty when none.
std::string AttackLeanTakeNote();
// [debug] doll_trace: the lines the pose hook noted since the last call ('\n' between them) - the hero's rig let go (which test it failed, its numbers, what was
// taken instead) and taken again. The hook only notes; vrcam's tick writes them to the log (a log line costs a millisecond on the game's thread).
std::string DollTakeNote();
// And for the log: one line for every bow skeleton learned or refused since the last call - which model, which layout
// (bows are matched by what their bones are: vr/bow_layouts.h), or the bones of one that is not known. Empty when none.
std::string BowRigTakeNote();
// Also for the log: how big the game's own pose leaves the bow's arrow bone against its bind pose (lowest and highest
// seen) - the game shows and hides the arrow, which is part of the bow's mesh, by that size.
std::string BowRigDiag();
// [hands] bow_draw: where the posed bow's string rests (the bowString bone of the bow's rig at its bind pose, on the bow as
// it hangs in the hero's hand now), in the frame of Input::hand - metres from the head, x right, y up, z back, without the ini's
// hand offset: the frame D2RVR_Shared's hands are in. Read while Input::bowString is on; false when not read within the last
// 300 ms (no bow, another rig, the hands not placed).
bool BowString(float out[3]);
// [bow] arrow_fx: the bow's own arrow as it is drawn now, in the same frame as BowStave (metres from the head, x right, y up, z back, the head's turn, without
// the ini's hand offset): its nock and its head. Read off the arrow bone as the last pose of the hero's bow left it - the game's own pose while the string is not
// drawn (the arrow nocked at rest), ours while it is (the arrow on the drawn string, lifted off the arm, along the aim) - so it is the arrow as it is drawn, not a
// line between the controllers. The head: the farthest of the arrow's own bones along the arrow in the bow's bind pose; bones that do not reach past the riser give
// the riser (where the arrow passes the bow). *drawn: our pose (the string drawn). Read while Input::bowArrow is on; false when not read within the last 300 ms
// (no bow, a rig that is not known, the arrow hidden - after a shot).
bool BowArrow(float nock[3], float head[3], bool* drawn = nullptr);
// For vrcam's log, once read: how the head was found ("the arrow bones reach 61 cm ahead of the nock" / "... not past the riser: the head at the riser, 24 cm").
std::string BowArrowWho();
// [bow] quiver_orbs: the bow's stave as it hangs in the hero's hand now, in the frame of Input::hand (metres from the head, x right, y up, z back, the head's turn): the riser's
// middle, the end of the limb that POINTS UP (where the string is tied to it; a bow has no top of its own, its rig's "upper" limb may hang down), and the unit direction from the stave
// toward the archer (the way the nock lies). Read off the bow's own
// rig (vr/bow_layouts.h) at its rest pose, so it follows the bow wherever the hand takes it. Read while Input::bowStave is on; false when not read within the last 300 ms (no
// bow, a rig that is not known, the hands not placed).
bool BowStave(float grip[3], float tip[3], float back[3]);
// [bow] aim_along_hands (and [debug] bow_vectors): the bow's own forward axis as the hero's pose has it now - after the turn, if there
// is one - in the frame of Input::hand (x right, y up, z back, unit), the frame the debug vectors are in. False when not read within
// 300 ms (no bow, its axes not read, the feature and the debug both off).
bool BowAxis(float out[3]);
// How the aim stands, as of the last pose: `blend` how far the turn is in (0..1), `angleDeg` the angle between the bow's forward axis
// and the line from the string hand to the bow hand now, `rawDeg` the same before the turn (as the controller holds the bow), and
// `why` what stopped it if nothing turns it. False when [bow] aim_along_hands is off.
bool BowAimState(float* blend, float* angleDeg, float* rawDeg, const char** why);
// And which wrist the aim took the bow to be on and how it knew, with the attach bones' sizes ("the left wrist, told by the draw's feed;
// attach bones R 1.00 L 1.00"). Empty until a pose has been made for it.
std::string BowAimWho();
// [bow] arrow_rest_*: the point the arrow rests on, where the aim from the string hand passes the bow hand - fixed in the bow hand's own
// frame - in the frame of Input::hand (x right, y up, z back, metres from the head, without the ini's hand offset: what D2RVR_Shared's
// hands are in). False when not made within the last 300 ms (the offsets are 0, no bow, the aim not made). For the draw's aim ([bow]
// arrow_rest_aims: the shot goes along the line through it, as the arrow lies) and the debug dot.
bool BowRestPoint(float out[3]);
// [bow] string_anchor: where the bow's string is held while it is drawn (the fingers' first joints, eased in with the draw) in the same frame as
// BowRestPoint. False when it is not held there (off, not drawn, not the Amazon's right hand, nothing made in the last 300 ms). For the draw's aim
// line under arrow_rest_aims: it starts where the arrow does, so the shot goes where the arrow points.
bool StringAnchorHands(float out[3]);
// And what the anchor is made of, once it has been (empty before): "the first joints of the index, middle and ring fingers (bones R_ind_finger_03_bind_jnt, ...), as the game animates them
// (hand_pose off)". For vrcam's log, on change.
std::string StringAnchorWho();
// For vrcam's log: what the string hand's pose did last ([bow] hand_pose) - "posed - the right hand, told by the draw's feed", or
// why it did not. Changes only when that does.
std::string BowHandPoseDiag();
// For vrcam's log: a held bow whose skeleton is not the hunter's 13-bone rig (its path, bone count and bone names), empty until one
// is met. Read only while Input::bowString is on.
std::string BowProbe();
#endif
// Where the game's own pose points the hero, in model space (deg, atan2 of each bone's z row):
// root, anim, pelvis - for the facing diagnostics in vrcam's log.
void PoseYaws(float out[3]);
bool Dump(const wchar_t* outPath);
void SetHeroPos(float x, float y, float z);

// The hero's TransformComponent in the renderer's ECS (skeletons.cpp, docs/doll_binding.md):
// from the SkeletonInstance the hook identifies as the hero, through its entity, with no memory
// search. comp + 0x00 = local (the model-to-world set for this frame before the poses), + 0x40 =
// world (worked out after the poses), + 0xC0 = parent entity (low 20 bits 0xFFFFF = none).
struct HeroXform { uintptr_t comp = 0; uintptr_t self = 0; uint32_t entity = 0; uint32_t parent = 0xFFFFFFFFu; };
void SetGameBase(uintptr_t base);
// On: the hook notes the hero even while it changes nothing in his pose (needed to find his facing).
void TrackHero(bool on);
// [weight] death_ragdoll_flat: the hook keeps where the hero's two weapon bones (R_ / L_weapon_attach, else the hands) are drawn on each of his poses - in every
// view, the game's own swing - and where his model stands (world units; t: seconds of the performance counter, WeaponTrailNow's clock). On: kept; off: none.
struct WeaponTrailSample { double t = 0.0; float root[3] = {}; float p[2][3] = {}; bool ok[2] = {false, false}; };
void SetWeaponTrail(bool on);
int WeaponTrail(WeaponTrailSample* out, int max);   // the newest `max` (or fewer), oldest first
double WeaponTrailNow();                            // the trail's clock now
unsigned WeaponTrailNoted();                        // samples kept since the last call (the log)
// Resolved now (cheap: a few reads; a new SkeletonInstance costs one pass over the storage).
// False with *why set when the chain does not read.
bool HeroTransform(HeroXform* out, const char** why = nullptr);
// [weight] world_contact: the entities holding a unit's skeleton (a player, a monster, an NPC, a merc, an item, a missile: vr/unit_models.h UnitPath), by their
// index (the low 20 bits), sorted - nor they nor what hangs on them are ever walls. One pass over the SkeletonComponents (each path read once an instance).
// False with *why set when the storages do not read.
bool UnitEntities(std::vector<uint32_t>* out, const char** why = nullptr);
// Any entity's TransformComponent, the same layout (engine items, vrcam's engitem). The storage's
// array moves when it grows: use the pointer at once, on the registry's own thread.
bool EntityTransform(uint32_t entity, uintptr_t* comp);
// Any entity's model instance (its ModelComponent's first qword; vr/monster_rig.h), 0: it has none or the storage is not found - [hands] belt_empty_bottle's
// mesh hide and belt_inner_glow (vrcam's engitem), on the registry's own thread.
uintptr_t EntityModelInstance(uint32_t entity);
// [hud] hand_vitals_orb_on_bone: the hero's own body parts' model instances (his root's ModelComponent and the children in its AttachedChildrenComponent, held weapons and
// shields left out - as a monster's, vr/monster_rig.h PartModels) into models (at most cap), *key a hash of their resources (another armour: another key). How many.
int HeroPartModels(uint32_t entity, uintptr_t* models, int cap, uint64_t* key);
// [weight] own_body: the hero's own trunk and legs as capsules his held weapon meets (monsterhumanoid::OwnBodyBones; his arms and head left out), from his
// meshes' boxes on his bones as drawn now (his pose after ours), world units; their bones in bone[] (may be null). How many (0: not read, *why says).
// head: his head too; arm[2] (0 left, 1 right; null: none): that free arm down to its wrist (monsterhumanoid::OwnBodyBones). capsule[i].bone tells which bone.
int HeroBodyCaps(monsterrig::Capsule* out, int cap, const char** why, bool head = false, const bool* arm = nullptr);
// [weight] monster_bodies (vr/monster_rig.h): the models near (x, z) - the game's render world, its units - that stand on their own (no parent: not a weapon in a
// hand) and are not a hero's, the nearest first, each with a capsule on each of its limbs: its bones as the game posed them this frame times its place, as thick as its
// meshes' boxes of them (world units). A model whose boxes or pose do not read is given with n 0 and why. Read-only, off the pose hook (any thread but the hook's).
struct MonsterRig {
    uint32_t entity = 0;
    uintptr_t self = 0;
    float root[3] = {};        // where the model stands (its transform's translation), world units
    char model[48] = {};       // the last part of its model's path (for the log)
    int bones = 0, boxes = 0;  // its skeleton's bones, those with a box
    // boxes left out: not at their bone (monsterrig::AtItsBone), not the body of a humanoid (BodyBones: a rope, a strip of cloth); the first few by name (the log)
    int offBone = 0, notBody = 0;
    int alongBone = 0;   // ... of the off ones, a humanoid's limb bones given a capsule along the bone instead (monsterrig::AlongBone: a robe over the legs)
    char leftOut[420] = {};
    int n = 0;
    monsterrig::Capsule c[monsterrig::kMaxPerRig];
    // [weight] monster_shields (SetHeldWanted): what it holds - its weapons and its shield - as capsules of their own kind (heldKind 1 a weapon, 2 a shield)
    static constexpr int kMaxHeldCaps = 6;
    int nHeld = 0;
    monsterrig::Capsule held[kMaxHeldCaps];
    int heldKind[kMaxHeldCaps] = {};
    const char* heldWhy = "";   // why a held part it has gave none (the log)
    int heldParts = 0;          // its held parts (RH / LH / SH children with a model), read or not
    int heldOff = 0;            // their boxes on no bone of the skeleton
    char heldSaid[360] = {};    // each held part: its slot, its boxes (or why none), the bones they are on (the log)
    const char* why = "";
    // [weight] monster_ragdoll: is it a humanoid (vr/monster_humanoid.h)? -1 its bone names say not (or tell nothing), 0 they say so but it has not been seen
    // standing up yet (a beast on a two-legged rig never is), 1 a humanoid. dollWhy: the names' reason; dollPose: what its last pose said (Upright);
    // dollSaid: its limbs by their first bones' names (the log).
    int doll = -1;
    const char* dollWhy = "";
    const char* dollPose = "";
    char dollSaid[240] = {};
    // [weight] monster_ragdoll_pose: the entity's model -> world rows (3x3) and its skeleton's parents (dollpose::Build)
    float m3[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};
    int16_t parent[dollpose::kMaxBones] = {};
    // [weight] monster_ragdoll: its pose held still for a second - a corpse (vr/corpse_watch.h): no doll, and no hostile monster takes it for its body
    bool still = false;
    // [weight] monster_ragdoll_all: its limbs are from its bones' segments (vr/bone_segments.h) - its model has no part meshes to read boxes from
    bool segments = false;
    // [weight] knock_down: the bone of each of the knock-down's joints (shared/d2r_vr_fall.h; monsterhumanoid::MapJoints) - joints: all it needs were found
    int16_t joint[D2RF_JOINTS] = {};
    bool joints = false;
    char jointsSaid[160] = {};   // ... the log: the bones, or what was missing
    // [weight] knock_down: its root's children (its parts' entities, what it holds) - their bounds are grown while it is drawn away from its place (vr/held_bounds.h)
    static constexpr int kMaxParts = 24;
    uint32_t parts[kMaxParts] = {};
    int nParts = 0;
};
// keep / nKeep: places (x, z, world units) whose skeleton is taken first and whatever the reach - the bodies drawn away ([weight] knock_down's FarPlaces).
size_t MonsterRigs(float x, float z, float reach, MonsterRig* out, size_t cap, const float (*keep)[2] = nullptr, int nKeep = 0, float upm = 0.0f);
// [weight] monster_shields: MonsterRigs reads the held parts too (MonsterRig::held). Off: none read.
void SetHeldWanted(bool on);
// [weight] monster_ragdoll_all: every monster gets a doll, not only the humanoids (MonsterRig::doll 1 for any that is not still), a skeleton with no part
// meshes its limbs from its bones' segments, the bones that are no limbs (NotLimbName) left out. Off: humanoids only, as before.
void SetRagdollAll(bool on);
// [weight] monster_ragdoll_pose: the turns of a monster's bones the doll wants now (meleetouch::MonsterPose: false - none for this SkeletonInstance). The hook
// asks it for every skeleton it poses, after the game's own pose, and turns the bones so (vr/doll_pose.h). Null: none.
using MonsterPoseFn = bool (*)(uintptr_t self, dollpose::Pose* out);
void SetMonsterPoseSource(MonsterPoseFn fn);
// vr/body/pose_views.h AnyAllowed, the update thread each tick (PushArms): false in VR F1 / F3 - the pose hook writes nothing there (the hero, his gear, a
// struck monster, the other heroes) and the skinning is handed none of our poses (headshadow::SetPoseView)
void SetPoseView(bool allowed);
// vrcam's HookDrawGameScreen: the game draw being drawn (a stereo pair's two passes one number; eyes by turns, a plain frame one each), 0 when it is over.
// What is posed inside it once a game frame goes by it ([flail] chain: both eyes of a pair get one chain). Any thread.
void SetGameDraw(uint64_t serial);
// ... the same by a world pose the game hands its skinning (Pose::poseCur / posePrev, else Pose::skel and the pose's matrices; meleetouch::MonsterPosesForSkin): the skinning composite draws a struck
// monster from a turned copy of its pose (headshadow::SetDollSkin; vr/head_shadow.h) - the pose hook then leaves the game's pose as it made it.
using MonsterPoseByWorldFn = int (*)(uintptr_t skeleton, uintptr_t worldPose, dollpose::Pose* out, int max, bool* exact);
void SetMonsterPoseByWorldSource(MonsterPoseByWorldFn fn);
// [weight] death_ragdoll: a corpse kept as it lies (dollpose::Knock::frozen) is drawn from its bones as they were when it came to rest - fn fills mats (n bones,
// the model's frame, the model standing at m3 / root now) for SkeletonInstance self; false: none kept for it (laid on the game's pose then). Null: none.
using FrozenPoseFn = bool (*)(uintptr_t self, const float m3[9], const float root[3], float (*mats)[16], int n);
void SetFrozenPoseSource(FrozenPoseFn fn);
// ... and an entity's parent in the renderer's tree (knockprops::EntityParent): the skinning finds a body by the root of the entity drawn - its anchor
// (vr/skin_anchor.h), before any matching of matrices. None: the old ways only.
using EntityParentFn = bool (*)(uint32_t entity, uint32_t* parent);
void SetEntityParentSource(EntityParentFn fn);
// [weight] grab_hold_steady: a body held to the world (dollpose::Knock::steady) is laid on its bones as the game had them when the hand took it - fn copies
// them (n bones, the model's frame) into mats for SkeletonInstance self; false: none kept (laid on the game's pose of the moment then). Null: none.
using HeldBaseFn = bool (*)(uintptr_t self, float (*mats)[16], int n);
void SetHeldBaseSource(HeldBaseFn fn);
// ... and where a unit's model stands NOW: the matrix of root entity `entity` (its TransformComponent's local, +0x00 - what the game sets for the unit before
// the frame's poses; a root's world is its local) - 16 floats, row vectors. The skinning lays a held body's joints through it, so the place is the one the
// frame is drawn with, not the one the timer read a tick before. False: not a root, or it does not read. Any thread; guarded reads, no lock held on them.
bool EntityPlaceNow(uint32_t entity, float m[16]);
// ... and any entity's world matrix as the renderer has it (its TransformComponent +0x40) by the same storage - what knockprops::EntityWorld reads through
// the props' scan, for when that scan has not found the storage ([weight] knock_props off). False: it does not read. Any thread; guarded reads.
bool EntityWorldNow(uint32_t entity, float m[16]);
// A SkeletonInstance's world poses: this frame's (+0x20) and the last's (+0x28). False when they do not read.
bool WorldPoses(uintptr_t self, uintptr_t* cur, uintptr_t* prev, uintptr_t* skeleton = nullptr);
// [weight] knock_down: a SkeletonInstance's world pose as the game made it (the model's frame) into m - its bone count, 0 when it does not read or has more
// than max bones.
int PoseNow(uintptr_t self, float (*m)[16], int max);
// [debug] monster_rig_dump: the next model whose boxes are read for the first time has every read written out (its Granny model, its ModelComponent's
// model instance, the meshes, their first bone bindings, the skeleton's first bones) - one line, taken by RigDumpTakeIn (empty: none); the paths of the
// models that are not bodies (items, gold, arrows) in short lines. For the headset test that proves the layout.
void SetRigDump(bool on);
std::string RigDumpTakeIn();
// Bumped whenever the hero's SkeletonInstance changes: a weapon swap rebuilds his model.
uint32_t HeroGen();
// The hero's rig was posed (taken as ours) within the last `ms` - the game still draws him: a facing that does not read is held on ([hands] doll_rebuild).
bool HeroPosedLately(unsigned ms);
#if D2RVR_FIRST_PERSON
// [multiplayer] pose_share_hero (vr/remote_pose.h): the other players' heroes as their poses say - the head as the headset is held, the arms on the controllers
// (our arm IK), the weapon in hand with the wrist, the upper body turned to the look. Each of their rigs (one the doll did not take as ours) is matched
// to the target whose hero stands nearest it. Any view (the hook poses every rig). vrcam hands the targets over from its update thread, n 0 = none
// (off); a list older than 300 ms is not used. Visual only: the drawn bones of those rigs.
void SetRemoteHeroes(const remotepose::Target* t, int n);
// What was done since the last call, for the log: rigs posed, players' rigs with no target near them, rigs not posed (no bind pose read / bones missing).
struct RemoteHeroCount { unsigned posed = 0, unmatched = 0, unposable = 0, weapon = 0, legs = 0, legsNoPose = 0, yawFromWorld = 0, handsDrawn = 0, facing = 0; float reachMissCm = 0.0f; };   // handsDrawn: hands placed as the sender draws them (format 6), reachMissCm the most one was out of the arm's reach   // weapon: slots placed as the sender draws them   // yawFromWorld: turned by the world heading through his rig   // legsNoPose: a player who sends no pose, his legs stepped all the same   // facing: of those, turned by the facing he sends ([multiplayer] pose_share_facing)   // loose: a weapon hung where the sender's lies; legs: stepped by the gait
RemoteHeroCount TakeRemoteHeroCount();
// [multiplayer] pose_share_facing (vr/remote_pose.h FacingOnly): the other players who send only their drawn body's turn (not VR F4, our mod turning their hero to
// their camera), as targets with unit, place and heading - each such rig is turned whole to it instead of the game's facing (PoseLegsOnly). n 0 = none; older
// than 300 ms not used. Visual only.
void SetRemoteFacings(const remotepose::Target* t, int n);
// Our own hero's whole drawn body was turned to the camera (PoseBody's bodyTurn 2: [body] turn_third from behind, VR F1 - F3, flat) within maxAgeMs - what
// [multiplayer] pose_share_facing sends. Not VR F4 with the body (that sends the whole pose).
bool HeroTurnedWhole(unsigned maxAgeMs);
// The camera's yaw in our own hero's model space as his arms were last posed by it (radians, PoseBody's convention) - what the other players turn our
// pose into our hero's model by. False when not posed so in the last maxAgeMs (not VR F4, no body).
bool HeroYawInModel(float* yaw, unsigned maxAgeMs);
// [multiplayer] pose_share (format 4): our hero's two weapon attach bones (R / L_weapon_attach, slot 0 / 1) as the last pose drew them - wherever the weapon is,
// in a hand, falling, lying, on the back - in the head's turn-only frame from the eye (metres; rows unit, as GunBone); `main`: the slot of the weapon in
// hand (the bone the debug axes are drawn on). False when not posed so in the last maxAgeMs or the bone is a point (the game hides a slot that holds nothing).
bool DrawnAttach(int slot, float origin[3], float rows[3][3], unsigned maxAgeMs, int* main = nullptr);
// [multiplayer] pose_share (format 6): our hero's hands as the last pose drew them - read with the attach bones, at its end - in the same frame: [0] right, [1] left,
// each hand bone's origin and rows and its elbow (the lower arm's origin); the head bone's origin; the model's units a metre the offsets were made with.
struct DrawnHand { float headBone[3], hand[2][3], rows[2][3][3], elbow[2][3], upm; };
bool DrawnHands(DrawnHand* out, unsigned maxAgeMs);
// [multiplayer] pose_share_held: another player's hand bone (side 0 right, 1 left) as his rig was last posed here from his pose, in the world (row vectors, render
// units) - what his hand has is hung on it. False: not posed so in the last maxAgeMs.
bool RemoteHandWorld(uint32_t unit, int side, float m[16], unsigned maxAgeMs);
// [multiplayer] pose_share_legs for every other hero, whether he sends a pose or not (vrcam, live): one with no pose steps along his travel with his own (the game's)
// facing. (Their bodies for our weapon are hit by touch's: meleetouch::SetPlayerBodies.)
void SetOtherHeroes(bool legs);
// [debug] pose_share_legs_self: our own hero's legs by the same gait, his own facing - the one-PC test of the legs (flat F2 / F3 or VR F2 show him). Live.
void SetSelfLegs(bool on);
// [body] gait_cone_deg: the half-angle (degrees, 45 default) of the cone about the hero's facing where the game's own walk is kept - a travel within it
// shows the game's legs, outside it the gait's (remotepose::ConeBlend: crossfaded, with hysteresis). For our own hero and the other heroes alike. Live.
void SetGaitCone(float halfAngleDeg);
// [body] gait_legs_third / _f4: how many of our own hero's poses had their legs stepped since the last call (for the log).
unsigned TakeOwnLegs();
// What the gait's legs did since the last call, one line for the log ("" when nothing): the steps, the rigs, how far the feet were put from the game's
// own, the lift, the walk's share and speed, and whether our writes were still in the bones at the rigs' next poses (or written over).
std::string LegsNote();
// [body] walk_back: what it did since the last call, for the log ("" when nothing).
std::string WalkBackNote();
// [body] doll_feet: the same - poses with the doll's feet, steps, flights, knees not solved, poses handed back to the game's legs ("" when nothing).
std::string DollNote();
// [debug] walk_back_dump: our hero's legs kept pose by pose while he moves - the game's (turned with the body) and as drawn, his travel, the walk back's
// share - the last kWalkBackDumpS seconds; when a walk back has ended, TakeWalkBackDump hands them over once as text for tools/walk_legs ("" else). Live.
void SetWalkBackDump(bool on);
std::string TakeWalkBackDump();
// [debug] body_dump: our hero's joints as they go to the game (after every change of ours) and the camera, 30 a second - TakeBodyDump hands what came since
// the last call as text for d2rloader\logs\d2r_vr_body.txt (tools/walk_legs/body_video.py). Live.
void SetBodyDump(bool on);
std::string TakeBodyDump();
// [world] town_heads_look (vr/unleashed_head_look.h, from D2R VR Unleashed): the town's people turn their heads to the player's eyes - the update
// thread, every tick. on: the key ticked, VR F4, in a town, the eyes known. eye: the camera in the world (render units); upm: render units a metre;
// salt: the visit's (a new one each time the town is entered: who looks is decided again); hirelings: where the mercenaries stand (game units, x z)
// - an NPC model standing there is a hireling, never turned. Drawn only: the skinning gets a turned copy of the pose (headshadow::SetLookSkin).
struct HeadLookIn {
    bool wanted = false;   // the key ticked (the skinning's composite hook asked for, wherever you are)
    bool on = false;
    float eye[3] = {};
    float upm = 0.0f;
    float yawDeg = 70.0f, upDeg = 30.0f, downDeg = 40.0f, rangeM = 7.0f;
    int chance = 50;
    uint32_t salt = 0;
    int hirelings = 0;
    float hireling[8][2] = {};
};
void SetHeadLook(const HeadLookIn& in);
// What it did in the last 10 s, one line for the log ("" when nothing) - and once per model the head it learned (or why none).
std::string HeadLookNote();
#endif
void** OrigSlot();
void* Detour();

}  // namespace skel
