// vr/body/arms.cpp - cut from vr/vrcam.cpp (docs/plan_modules.md M12); what it gives: vr/body/body.h. It sees vrcam.cpp's headers.
#include "../vrcam_headers.h"
#include "pose_views.h"
#include "../flat_weapon.h"   // [body] flat_weapon_adjust: flat F3, the arms with their weapons out of the middle
#include "../aim_tilt.h"      // [body] flat_aim_tilt: flat F3, the arms tilt with the crosshair (kFreshMs: how old a body under it may be)
#include "../drawn_hand.h"    // [hands] left_slot_drawn_left: a weapon alone in the left slot, drawn in the hand that holds it
#include "../skill_wheel.h"   // [weight] grab_items_empty_grip: the skill panel (its gestures tab) keeps the grip
#include "../gesture_play_wire.h"   // the Gestures tab's Play: the take moves the drawn arms (F4, visual only)
#include "../client_verdict.h"      // [world] town_heads_look: IsTown
#include "../blade_shape.h"         // [weight] shield_collide_unheld: an orb's or a claw's blade axis and thickness

using namespace D2RL;
using namespace vrc;   // as in vrcam.cpp

namespace vrc {

// For the skeleton hook, on every pose: the controllers from the block the
// camera reads its head from (during a pair, the pair's own copy).
// The head sample the hands came with and the head in BodyWalk's room (OpenXR stage axes): what puts
// the controllers in the room for a weapon with weight (vr/weight.cpp). No room from BodyWalk: the head
// stands at the room's middle, turned as BodyWalk turned it last.
void HeadInRoom(const D2RVR_Shared* sh, skel::Input* in) {
    in->sample = sh->counter;
    if (sh->roomMagic == D2RVR_ROOM_MAGIC) {
        memcpy(in->headRoom, sh->headRoom, sizeof in->headRoom);
        in->headYawDeg = sh->headYawRoomDeg;
    } else {
        in->headRoom[0] = 0.0f; in->headRoom[1] = sh->headHeightM; in->headRoom[2] = 0.0f;
        in->headYawDeg = sh->headYawDeg;
    }
}

bool FreshHands(skel::Input* in) {
    const D2RVR_Shared* sh = Shared();
    if (!sh || sh->version != D2RVR_SHARED_VERSION || !sh->headValid) return false;
    HeadInRoom(sh, in);
    in->handsValid = sh->handsValid;
    memcpy(in->hand[0], sh->rightHand, sizeof in->hand[0]); memcpy(in->hand[1], sh->leftHand, sizeof in->hand[1]);
    memcpy(in->rot[0], sh->rightRot, sizeof in->rot[0]); memcpy(in->rot[1], sh->leftRot, sizeof in->rot[1]);
    in->userHeadM = UserEyeHeightM();   // standing, seated or not (see TrueScale)
    in->grip[0] = sh->gripMagic == D2RVR_GRIP_MAGIC ? sh->rightGrip : -1.0f;
    in->grip[1] = sh->gripMagic == D2RVR_GRIP_MAGIC ? sh->leftGrip : -1.0f;
    // [gameplay] melee_touch: which hand sample this pose is made from, and the world it stands in
    in->poseStamp = sh->sampleStamp;
    in->havePoseStamp = sh->sampleStampMagic == D2RVR_SAMPLE_STAMP_MAGIC;
    in->worldEpoch = g_gen.load();
    meleetouch::NoteHands(sh, in->worldEpoch);
    // [weight]: the swap gesture's claim of a grip as of THIS pose (the 10 ms copy may be a press old): that grip takes no weapon off the
    // floor (it does take one stowed on the back); and the grips as the controllers have them (a grip on the weapon is taken from the
    // layout, so it reads as let go in in->grip)
    if (in->weight.on) {
        for (int side = 0; side < 2; ++side) in->weight.claimed[side] = shoulderwire::Claims(side);
        float raw[2];
        in->weight.haveRawGrip = weightwire::RawGrips(raw);
        if (in->weight.haveRawGrip) { in->weight.rawGrip[0] = raw[0]; in->weight.rawGrip[1] = raw[1]; }
        float rawTrig[2];
        in->weight.haveRawTrigger = weightwire::RawTriggers(rawTrig);
        if (in->weight.haveRawTrigger) { in->weight.rawTrigger[0] = rawTrig[0]; in->weight.rawTrigger[1] = rawTrig[1]; }
    }
    // [hands] shield_fist: the left hand's fingers follow the grip as the controller has it (not what the layout kept after its takes);
    // no native frame: the shared block's grip is the real one (-1 = skeletons use Input::grip[1])
    in->shieldRaw[0] = in->shieldRaw[1] = -1.0f;
    if (in->weight.on) {   // [hands] shoulder_draw: the game's world under the room, of this pose - a weapon that lies on the floor is carried by how it moved (vr/world_anchor.h)
        AcquireSRWLockShared(&g_stickLock);
        const StickFrame sf = g_stickFrame;
        ReleaseSRWLockShared(&g_stickLock);
        in->weight.worldOk = sf.valid && g_eyeOk.load();
        if (in->weight.worldOk) {
            for (int i = 0; i < 3; ++i) { in->weight.worldEye[i] = g_eyeWorld[i].load(); in->weight.worldCamR[i] = sf.camR[i]; in->weight.worldCamF[i] = sf.camF[i]; }
            in->weight.worldUpm = std::max(1.0f, ViewHeight()) / UserEyeHeightM();
        }
    }
    if (in->grabOn || in->itemsOn || in->wallsOn) {   // [weight] grab_bodies / grab_items / world_contact_hands: the render world of this pose, as the weight model's (the bodies, the items, the walls are in it)
        AcquireSRWLockShared(&g_stickLock);
        const StickFrame sf = g_stickFrame;
        ReleaseSRWLockShared(&g_stickLock);
        in->grabWorldOk = sf.valid && g_eyeOk.load();
        if (in->grabWorldOk) {
            for (int i = 0; i < 3; ++i) { in->grabEye[i] = g_eyeWorld[i].load(); in->grabCamR[i] = sf.camR[i]; in->grabCamF[i] = sf.camF[i]; }
            in->grabUpm = std::max(1.0f, ViewHeight()) / UserEyeHeightM();
        }
    }
    if (in->shieldFist || in->shieldFistRightSlot || (in->shieldHolster && in->shieldStow) || in->rangedHolster) {
        float raw[2];
        if (weightwire::RawGrips(raw)) { in->shieldRaw[0] = raw[0]; in->shieldRaw[1] = raw[1]; }
    }
    return true;
}

void PushArms() {
    // Only in a game area: on the main menu's character screen the hero stood
    // headless, his arms on the controllers (2026-10-05) - there he is the game's.
    const bool on = g_enabled.load() && g_inWorld.load();
    const D2RVR_Shared* sh = Shared();
    skel::Input in;
    if (sh && sh->version == D2RVR_SHARED_VERSION && sh->headValid) {
        HeadInRoom(sh, &in);
        in.handsValid = sh->handsValid;
        memcpy(in.hand[0], sh->rightHand, sizeof in.hand[0]); memcpy(in.hand[1], sh->leftHand, sizeof in.hand[1]);
        memcpy(in.rot[0], sh->rightRot, sizeof in.rot[0]); memcpy(in.rot[1], sh->leftRot, sizeof in.rot[1]);
        in.userHeadM = UserEyeHeightM();   // standing, seated or not (see TrueScale)
        in.grip[0] = sh->gripMagic == D2RVR_GRIP_MAGIC ? sh->rightGrip : -1.0f;
        in.grip[1] = sh->gripMagic == D2RVR_GRIP_MAGIC ? sh->leftGrip : -1.0f;
    }
    float hero[3];
    if (LookAtNow(hero)) {
        skel::SetHeroPos(hero[0], hero[1], hero[2]);
        memcpy(g_heroPosNow, hero, sizeof hero);
        if (simplersun::WantsHero()) {   // [render] sun_shadow_radius_m: the point the sun's map is fitted round, and the hero's own model (never left out)
            skel::HeroXform hx;
            simplersun::SetHero(hero, std::max(1.0f, ViewHeight()) / UserEyeHeightM(), skel::HeroTransform(&hx) ? (hx.entity & 0xFFFFFu) : simplersun::kNoEntity);
        }
    }
    // third person, the game on the floor and F1 in perspective: the whole hero as the game
    // animates him, head included (on the floor he stood headless, 2026-10-05)
    // VR F1 (from above) and F3 (the floor): the game's own hero, nothing of ours on him - whether or not the view is drawn in 3D (Overhead). Drawn as a flat
    // window F1 counted as first person: the whole hero turned to the look, his head hidden (Serg on 0.192.39: "in F1 the doll is still taken over")
    // (VR F5, [mode] f5_ar_view: as flat F3 - vr/ar_view.h RulesFor)
    const arview::Rules rules = arview::RulesFor(g_set.platform.load(), ViewNow(), g_set.vrView.load(), g_set.f5ArView.load());
    const int view = rules.view, platform = rules.platform;
    const bool vrVanilla = poseviews::Vanilla(platform, view);
    skel::SetPoseView(poseviews::AnyAllowed(platform, view));   // (the pose thread and the skinning: every writer, vr/body/pose_views.h)
    const bool own = on && !ThirdPerson() && !Overhead() && !vrVanilla;
    in.mode = own ? ArmsMode() : 0;
    // From behind the game animates all of him, but he still turns with the
    // camera: else the right stick only swung the camera round a hero who
    // kept facing wherever he last walked.
    // Without the body the hero is turned whole, about the vertical only, and seen from his eyes.
    in.bodyTurn = own ? (FullBody() ? g_set.bodyTurn.load() : 2) : on && ThirdPerson() && !Overhead() && !vrVanilla && g_set.thirdTurn.load() ? 2 : 0;
#if D2RVR_FIRST_PERSON
    {   // [body] gait_legs_third / gait_legs_f4: our own hero's legs by the gait (the library loaded here, the update thread, never in the pose hook). From behind
        // only while the whole hero turns with the camera ([body] turn_third); in F4 the whole body is turned with the look for it (the pelvis faces where you do).
        const bool third = on && ThirdPerson() && !Overhead() && !vrVanilla && g_set.gaitThird.load() && in.bodyTurn == 2;
        const bool f4 = own && FullBody() && g_set.gaitF4.load();
        in.gaitLegs = (third || f4) && gaitlib::Ensure();
        if (in.gaitLegs && f4) in.bodyTurn = 2;
    }
#endif
#if D2RVR_FIRST_PERSON
    in.hideHead = own && (g_set.hideHead.load() || !FullBody());
    const int likeStaff = HeldLikeStaff();
    // a staff in the hands: aimed from hand to hand ([bow] staff_two_hands) or fast in the right one with
    // the left free (staff_free_left) - the latter no longer waits for the aim's box (off by default since
    // 2026-10-06, it left the free left hand stiff in the staff's grip, never closing with the grip)
    in.staff = own && (((g_set.staffTwoHands.load() || g_set.staffFreeLeft.load()) && gamestate::WeaponType() == D2RVR_TYPE_STAFF) ||
                       XbowLikeStaff() || likeStaff);
    in.staffHand = gamestate::WeaponType() == D2RVR_TYPE_CROSSBOW ? g_set.xbowHand.load()
                 : likeStaff == 1 ? (gamestate::WeaponType() == D2RVR_TYPE_SPEAR || gamestate::WeaponType() == D2RVR_TYPE_POLEARM
                                     ? g_set.spearHand.load() : g_set.axeHand.load())
                 : likeStaff == 2 ? g_set.swordHand.load()
                 // a staff: [hands] staff_hand, right by default like every other weapon (a barbarian's
                 // battle staff floated off the hand with the old left wrist, 2026-10-06)
                 : StaffByRule() ? g_set.staffHand.load() : 1;
    in.staffHandAuto = likeStaff != 0;   // the staff and the crossbow keep the wrist they were found on
    in.leftHilt = likeStaff == 2;
    in.leftHiltAtM = g_set.swordLeftAtCm.load() * 0.01f;
    in.leftHiltSlideM = g_set.swordSlideCm.load() * 0.01f;
    {
        const uint32_t t = gamestate::WeaponType();
        in.shaftAxis = likeStaff == 2 ? g_set.swordHiltAxis.load()
                     : likeStaff == 1 ? (t == D2RVR_TYPE_SPEAR || t == D2RVR_TYPE_POLEARM ? g_set.spearShaftAxis.load() : g_set.axeShaftAxis.load())
                     : StaffByRule() ? g_set.staffShaftAxis.load()
                     : 0;
    }
    in.stockAxis = g_set.xbowStockAxis.load();
    in.gunFrame = g_set.xbowGunFrame.load();
    for (int i = 0; i < 3; ++i) in.lineTurnDeg[i] = g_set.xbowLine[i].load();
    in.staffHands = g_set.staffHands.load();
    // spears, polearms and two-handed swords have only this way (the old one turned the
    // weapon through both hands as the animation holds them)
    in.staffFreeLeft = g_set.staffFreeLeft.load() || likeStaff;
    // [hands] fist: a hand whose slot holds nothing is free. Bows and crossbows
    // keep the animation's hands (the drawing hand holds the string); a staff
    // sits in the right slot, and the left is free only in staff_free_left
    // (the hook then keeps it from a fist while it is on the shaft).
    in.fist = own && g_set.fist.load();
    in.shieldFist = own && g_set.shieldFist.load() && viewgate::F4() && gamestate::LeftShield();   // [hands] shield_fist: F4 only
    in.forearmTwist = own && g_set.forearmTwist.load() && viewgate::F4() ? g_set.forearmShare.load() : -1.0f;   // [hands] forearm_twist: F4 only
    // [hands] shoulder_draw, the shield: it follows the sword to the forearm opposite the hand that holds it - the strap is how it goes on the right one, so it implies [shield] forearm
    {   // [hands] shoulder_draw_ranged: a bow or crossbow is the weapon - it can be put away and drawn; its own hand (the legacy aim hand, the slot's wrist), the swap, who has the string
        const uint32_t wc = gamestate::WeaponClass();
        const bool ranged = wc == 3 || wc == 4;   // D2RVR_WEAPON_BOW, D2RVR_WEAPON_CROSSBOW
        // [bow] swap_by_grab: a bow passed from hand to hand at its grip - the same holster, with or without the shoulder's put-away
        in.rangedShoulder = g_set.shoulderDraw.load() && g_set.rangedHolster.load();
        in.rangedGrab = g_set.bowSwapByGrab.load() && wc == 3;
        in.rangedHolster = own && viewgate::F4() && ranged && (in.rangedShoulder || in.rangedGrab);
        in.rangedSwap = g_set.rangedSwap.load();
        in.rangedBow = wc == 3;
        in.rangedHome = BowStartHand();
        in.rangedBone = wc == 4 ? g_set.xbowHand.load() : RangedHomeHand();   // (the game hangs a crossbow on the left wrist; a bow on its aim hand's)
        // the hand that has the string: its grip is the draw's; with the grab, any draw under way (the string taken by the trigger too) - the hand without the bow does not take it then
        const int stringHand = in.rangedGrab && bowdrawwire::Drawing() ? AimHand() ^ 1 : -1;
        for (int side = 0; side < 2; ++side) in.rangedBusy[side] = bowdrawwire::HoldsGrip(side) || side == stringHand;
    }
    in.shieldFollow = g_set.shieldDraw.load();
    in.shieldStow = g_set.shieldStow.load();
    in.shieldHolster = own && viewgate::F4() && g_set.shoulderDraw.load() && (in.shieldFollow || in.shieldStow) && gamestate::LeftShield();
    {   // why the shield's holster is on or off, told when it changes: with no shield in the weapon set (a two-handed weapon, a quiver in the left slot) there is nothing to put away
        static int toldHolster = -1;
        const int now = in.shieldHolster ? 1 : 0;
        if (now != toldHolster) {
            toldHolster = now;
            if (now) Log("vrcam: shield holster - on: a shield is in the left slot, F4, shoulder_draw on");
            else LogF("vrcam: shield holster - off: %s",
                      !own ? "the arms are not on the controllers" : !viewgate::F4() ? "not the F4 view" : !g_set.shoulderDraw.load() ? "[hands] shoulder_draw is off" :
                      !(in.shieldFollow || in.shieldStow) ? "both shield ticks are off" : "the left slot holds no shield (this weapon set has none: a two-handed weapon, a crossbow with a quiver, a bow)");
        }
    }
    in.shieldTick = g_set.weightTakeHaptic.load() ? g_set.weightTakeHapticPct.load() * 0.01f : 0.0f;
    for (int side = 0; side < 2; ++side) in.shieldBusy[side] = engitem::BeltBusy(side);
    in.shieldForearm = own && (g_set.shieldForearm.load() || in.shieldHolster) && viewgate::F4() && gamestate::LeftShield();         // [shield] forearm: F4 only
    in.headsHang = own && g_set.headsHang.load() && viewgate::F4() && gamestate::HeadSide() >= 0;   // [shield] heads_hang: F4 only, a head in either hand slot
    in.headsOtherHand = in.headsHang && g_set.headsOtherHand.load();
    in.headSide = gamestate::HeadSide();
    in.headsConeDeg = in.headsHang && g_set.headsCone.load() ? g_set.headsConeDeg.load() : 180.0f;   // [shield] heads_hang_cone: 180 = none                                 // [shield] heads_hang_other_hand: on the right arm, from the right hand
    {   // [shield] heads_hang: once for each change, what the hands hold and whether a head hangs (or why not)
        const int headSide = gamestate::HeadSide();
        const uint32_t codes[2] = {gamestate::HandCode(0), gamestate::HandCode(1)};
        const int state = !g_set.headsHang.load() ? 1 : !viewgate::F4() ? 2 : !own ? 3 : headSide < 0 ? 4 : 0;
        static int toldState = -1;
        static uint32_t toldCodes[2] = {~0u, ~0u};
        if (state != toldState || codes[0] != toldCodes[0] || codes[1] != toldCodes[1]) {
            toldState = state;
            toldCodes[0] = codes[0];
            toldCodes[1] = codes[1];
            char hand[2][5];
            for (int s = 0; s < 2; ++s) {
                for (int i = 0; i < 4; ++i) hand[s][i] = codes[s] ? (char)((codes[s] >> (8 * i)) & 0xFF) : ' ';
                hand[s][4] = 0;
            }
            static const char* const kWhy[5] = {"it hangs from its cord (the head's own skeleton is turned - the 'head hang' lines say how)", "not hung: [shield] heads_hang is off",
                                                "not hung: not the F4 view", "not hung: the arms are not on the controllers", "neither is a Necromancer's head (ItemTypes head) - nothing to hang"};
            LogF("vrcam: heads hang - hands right '%s' left '%s': %s%s", hand[0], hand[1],
                 headSide == 1 ? "the left item is a head, " : headSide == 0 ? "the right item is a head (a shield in the weapon's slot), " : "", kWhy[state]);
        }
    }
    for (int k = 0; k < 6; ++k) in.shieldAdj[k] = g_set.shieldAdj[k].load();
    in.shieldBlink = g_set.shieldBlink.load();
    {   // [hands] shoulder_zone_body: the shoulders' reach (the swap gesture, the weapon's draw, the shield's and the bow's put-away) from the body, set once a pose and told when it changes
        static int toldEyeMm = -1;
        static bool toldBody = false;
        const bool body = g_set.shoulderZoneBody.load();
        const int eyeMm = (int)std::lround(in.userHeadM * 1000.0f);
        if (body != toldBody || (body && std::abs(eyeMm - toldEyeMm) >= 10)) {
            toldBody = body;
            toldEyeMm = eyeMm;
            shoulderswap::SetZone(body ? shoulderswap::BodyZone(in.userHeadM) : shoulderswap::Zone{});
            const shoulderswap::Zone z = shoulderswap::GetZone();
            LogF("vrcam: shoulder zones - %s: behind a shoulder is x %.2f..%.2f (from the spine) y %.2f..%.2f z %.2f..%.2f m from the head%s", body ? "fitted to the body" : "the fixed ones",
                 z.absXMin, z.absXMax, z.yMin, z.yMax, z.zMin, z.zMax, body ? (std::string(" (eye height ") + std::to_string((int)std::lround(in.userHeadM * 100.0f)) + " cm)").c_str() : "");
        }
    }
    {   // what the forearm twist found on this rig and the shield's strap, told when it changes; the rolls with it
        static std::string toldNote;
        static int toldStrap = 0;
        float roll[2];
        const std::string note = skel::ForearmTwistNote(roll);
        const int strap = skel::ShieldStrapped();
        if (in.forearmTwist >= 0.0f && !note.empty() && note != toldNote) {
            toldNote = note;
            Log(("vrcam: forearm twist (share " + std::to_string((int)std::lround(in.forearmTwist * 100.0f)) + "%) - the rig's forearm twist bones: " + note).c_str());
        }
        {   // [shield] x y z pitch yaw roll: what reached the hook and what it did to the strapped shield, told when the numbers change (a slider that seems to do nothing: this says where)
            static float toldAdj[6] = {};
            static int toldAdjStrap = 0;
            float seen[6], moveCm, turnDeg;
            skel::ShieldAdjNote(seen, &moveCm, &turnDeg);
            bool same = toldAdjStrap == strap;
            for (int q = 0; q < 6; ++q) same = same && std::fabs(seen[q] - toldAdj[q]) < 0.05f;
            if (!same && strap != 0) {
                for (int q = 0; q < 6; ++q) toldAdj[q] = seen[q];
                toldAdjStrap = strap;
                LogF("vrcam: shield corrections at the hook: x %.1f y %.1f z %.1f cm, pitch %.0f yaw %.0f roll %.0f deg - the shield %s: moved %.1f cm and turned %.0f deg from the plain strap",
                     seen[0], seen[1], seen[2], seen[3], seen[4], seen[5], strap > 0 ? "is strapped" : "is NOT strapped (no strap, so no corrections)", moveCm, turnDeg);
            }
        }
        if (strap != toldStrap) {
            toldStrap = strap;
            LogF("vrcam: shield %s (rolls about the forearms: right %.0f, left %.0f deg)",
                 strap == 3 ? "strapped to the RIGHT forearm, the left one's strap mirrored - [hands] shoulder_draw" :
                 strap == 2 ? "PUT AWAY at the left shoulder (its attach bone shrunk, not drawn) - [hands] shoulder_draw_shield_stow" :
                 strap > 0 ? "strapped to the left forearm, its bind pose there - [shield] forearm" :
                 strap < 0 ? "NOT strapped to the forearm (the game hides it, or the rig's bind pose did not read) - on the hand as before" :
                             "on the hand as before", roll[0], roll[1]);
        }
    }
    for (int c = 0; c < 8; ++c) { in.fistClose[c] = g_set.fistClose[c].load() * 0.01f; in.fistOpen[c] = g_set.fistOpen[c].load() * 0.01f; }
    in.fistKnuckle = g_set.fistKnuckle.load();   // [fist] from_knuckle (every view the fist acts in: it is the same fist, bent at the right bones)
    in.palmKnuckle = g_set.palmKnuckle.load();   // [hands] palm_from_knuckle (the hands on the controllers are placed in VR F4 only)
    for (int side = 0; side < 2; ++side) in.fistCap[side] = engitem::FistCap(side);   // a belt potion in it: round the bottle, not a full fist
    {
        const uint32_t held = gamestate::HandsHeld(), type = gamestate::WeaponType();
        const bool xbowHeld = type == D2RVR_TYPE_CROSSBOW && in.staff;   // held as the staff, see XbowLikeStaff
        const bool ranged = type == D2RVR_TYPE_BOW || (type == D2RVR_TYPE_CROSSBOW && !xbowHeld);
        const bool staffBoth = (type == D2RVR_TYPE_STAFF || xbowHeld) && !(in.staffFreeLeft && in.staff);
        // Held in the right hand alone (staff_free_left): the left is free whichever slot the
        // game keeps it in - a crossbow sits in the left one, and that hand stayed stiff in the
        // animation's grip, never relaxed nor closed with the grip as on the staff (2026-10-05).
        const bool rightHolds = in.staff && in.staffFreeLeft;
        for (int side = 0; side < 2; ++side)
            in.handFree[side] = rightHolds ? side == 1 : !(held & (1u << side)) && !ranged && !staffBoth;
    }
    // [weight] (vr/weight.cpp): a melee weapon held alone, in either hand (not a second weapon in the other hand) is a body
    // of its own - heavy, taken by a hand where its grip closes on the shaft, passed from hand to hand. The
    // staff's and the two-handed weapons' own ways (the left hand on the shaft or hilt) give way to it.
    {
        skel::Input::Weight& w = in.weight;
        const uint32_t type = gamestate::WeaponType(), two = gamestate::TwoHanded(), held = gamestate::HandsHeld();
        using K = heft::hold::Kind;
        const auto kindOf = [](uint32_t t) {
            switch (t) {
            case D2RVR_TYPE_SWORD: return (int)K::Sword;
            case D2RVR_TYPE_AXE: return (int)K::Axe;
            case D2RVR_TYPE_MACE: return (int)K::Mace;
            case D2RVR_TYPE_SCEPTER: return (int)K::Scepter;
            case D2RVR_TYPE_WAND: return (int)K::Wand;
            case D2RVR_TYPE_STAFF: return (int)K::Staff;
            case D2RVR_TYPE_POLEARM: return (int)K::Polearm;
            case D2RVR_TYPE_SPEAR: return (int)K::Spear;
            case D2RVR_TYPE_DAGGER: return (int)K::Dagger;
            case D2RVR_TYPE_THROWING: return (int)K::Throwing;
            case D2RVR_TYPE_JAVELIN: return (int)K::Javelin;
            case D2RVR_TYPE_OTHER: return (int)K::Other;
            default: return -1;   // nothing held, bows and crossbows, claws (on the fist), orbs (in the palm)
            }
        };
        const int kind = kindOf(type);
        // F4 only (vr/view_gate.h): in.mode == 2 is the first-person body on the controllers, and the view test is asked here too
        // A weapon alone in EITHER hand's slot (the game's left one too: «оружие в левой руке - кукла прозрачная», the headset 2026-10-23 - it was left out with
        // the second weapon). A weapon in each hand: the first (the slot the game's kind comes from) is the weight model's, the other a body of its own beside it
        // (vr/weight.cpp StepSecond: «когда два оружия в двух руках, они проходят сквозь куклу») - one hand on each
        // (a shield in the right slot beside a weapon in the left: the weapon is alone - HandKind reads 0 for a shield or a quiver)
        const bool alone = meleetouch::HeldAlone((two & D2RVR_LEFT_WEAPON) != 0, gamestate::HandKind(0) != 0);
        const int otherKind = alone ? -1 : kindOf(gamestate::HandKind((int)(gamestate::WeaponHand() & 1u) ^ 1));
        // (a bow with its quiver: no kind on either side - nothing held, the draw keeps both hands; weight_drive_test)
        const meleetouch::Holds holds = meleetouch::WeightHolds(own && in.mode == 2 && viewgate::F4() && g_set.weightOn.load(), kind, alone, otherKind);
        w.on = holds.on;
        w.second = holds.second;
        w.secondKind = holds.secondKind;
        w.secondLetsGo = g_set.weightSecondLetsGo.load();   // (from the settings' load: reading the 220 KB ini here on every tick held the update thread ~50 %, crash batch 2026-11-05)
        w.dualCollide = g_set.weightDualCollide.load();   // [weight] dual_collide: the two weapons of a pair meet each other, steel on steel   // [weight] second_lets_go: the second weapon let go by its grip, as the first
        // [weight] shield_collide: the weapon in one hand meets the hero's own shield on the other arm (F4 only; the shield's code: its slot's - the left one, or the
        // right one beside a weapon alone in the left slot)
        w.shieldCode = gamestate::LeftShield() ? gamestate::HandCode(1) : gamestate::RightShield() ? gamestate::HandCode(0) : 0u;
        w.shieldCollide = g_set.weightShieldCollide.load() && viewgate::F4() && w.shieldCode != 0;
        // [weight] shield_collide_unheld (vr/shield_push.h): an orb or a claw is never the weight model's (kindOf: -1), so it went through the shield whatever
        // shield_collide said - with this tick its drawn hand is held back off the shield's face by the skeleton. Its blade is hit by touch's (the same ends).
        w.shieldNeverThrough = g_set.weightShieldNeverThrough.load();   // [weight] shield_never_through: no way through it
        w.shieldUnheld = false;
        if (w.shieldCollide && !w.on && g_set.weightShieldUnheld.load() && own && in.mode == 2 && (type == D2RVR_TYPE_ORB || type == D2RVR_TYPE_CLAW)) {
            const int side = (int)(gamestate::WeaponHand() & 1u);
            float unitM = 0.0f;
            {
                skel::PosedWeaponPose pw;
                if (skel::PosedWeapon(pw) && pw.blade[side].ok) unitM = pw.blade[side].unitM;
            }
            const meleetouch::BladeExtent be = meleetouch::BladeFor(gamestate::HandCode(side), type, false, unitM);
            const bladeshape::Shape ks = bladeshape::ForKind(type, false);   // (the axis and the thickness: a claw lies along its bone's Z)
            if (be.tipM + be.buttM > 0.02f) {
                w.shieldUnheld = true;
                w.unheldSide = side;
                w.unheldTipM = be.tipM;
                w.unheldButtM = be.buttM;
                w.unheldTipAxis = (be.tipSign < 0 ? -1 : 1) * (ks.axis + 1);
                w.unheldR = ks.radius;
            }
        }
        if (w.on) {
            w.kind = kind;
            w.twoHanded = (two & D2RVR_TWO_HANDED) != 0;
            w.slot = (int)(gamestate::WeaponHand() & 1u);
            w.otherBusy = (held & (1u << (w.slot ^ 1))) != 0;
            // a hand with a belt potion (or one lit to be taken) takes nothing; one whose grip is the weapon swap's (behind a shoulder) takes
            // nothing off the floor and calls nothing back (claimed) - but takes a weapon stowed on the back
            for (int side = 0; side < 2; ++side) {
                // [weight] grab_bodies: a hand that holds a body takes no weapon; one over a body it would take does not call the weapon back from afar (the grab's
                // grip, not the recall's - the headset 0.183: pressed at Warriv, the spear flew into the hand); the weapon in its reach (zone 1, 2) is still taken first
                w.busy[side] = engitem::BeltBusy(side) || ((grabwire::Holding() >> side) & 1u) || (((grabwire::OverBody() >> side) & 1u) && weight::TakeZone(side, nullptr) == 3);
                w.claimed[side] = shoulderwire::Claims(side);
            }
            // The weight model's shaft is the weapon bone AS DRAWN with the very ends the hit-by-touch blade has (bladeshape::ForItem, tuned): the bone's Y
            // toward the tip on the side the blade says (a dagger's blade runs along -Y), the wood so far ahead of the bone's origin and so far behind it
            // (a short staff: by its model 0.75 m of wood ahead of the bone and 0.96 m behind it). The old axis choice ([hands] staff_shaft_axis, spear_shaft_axis,
            // axe_shaft_axis, sword_hilt_axis) belongs to the logic of weight off.
            // (with the weapon model's own ends where the last pose has the unit of its model in metres - vr/weapon_extents.h; the constants where the touch is off and there is no pose)
            float modelUnitM = 0.0f;
            {
                skel::PosedWeaponPose pw;
                if (skel::PosedWeapon(pw) && pw.blade[w.slot & 1].ok) modelUnitM = pw.blade[w.slot & 1].unitM;
            }
            const meleetouch::BladeExtent be = meleetouch::BladeFor(gamestate::HandCode(w.slot), type, (two & D2RVR_TWO_HANDS_ON) != 0, modelUnitM);
            w.tipAxis = be.tipSign < 0 ? -2 : 2;
            w.shaftTipM = be.tipM;
            w.shaftButtM = be.buttM;
            if (w.second) {   // [weight] second_lets_go: the second weapon's own blade, as the first's (its shaft is measured off its drawn bone)
                float unit2 = 0.0f;
                {
                    skel::PosedWeaponPose pw;
                    if (skel::PosedWeapon(pw) && pw.blade[(w.slot & 1) ^ 1].ok) unit2 = pw.blade[(w.slot & 1) ^ 1].unitM;
                }
                const int slot2 = (int)((w.slot & 1) ^ 1);
                const meleetouch::BladeExtent b2 = meleetouch::BladeFor(gamestate::HandCode(slot2), gamestate::HandKind(slot2), false, unit2);
                w.secondTipAxis = b2.tipSign < 0 ? -2 : 2;
                w.shaft2TipM = b2.tipM;
                w.shaft2ButtM = b2.buttM;
                // [weight] dual_collide with [gameplay] melee_head_volume: each weapon's head as its own volume where its model has it (an axe's blade beside the shaft),
                // as hit by touch has it against the monsters - the other weapon of the pair stops on it (the user, 2026-10-26: «меч проходит сквозь лезвие топора но
                // не проходит сквозь древко»). The item's own volume, whether or not this pose's blade is measured (the skeleton checks the drawn bone's own unit: a
                // pose without one - the other hand's throw - kept the head away for a moment, «the axe's blade is not solid»).
                if (w.dualCollide && meleetouch::HeadVolume()) {
                    // A flat head (an axe's blade, a hammer's, a pick's, a pole-arm's) as the thin slab of capsules its mesh is (vr/weapon_head_parts.h), not the one
                    // capsule round it that is as thick as the head is tall (the user, 2026-10-28: «its collision volume is much bigger than the drawn model»).
                    static_assert(weaponheadparts::kParts == skel::Input::Weight::kHeadParts, "the head parts' table is the skeleton's");
                    const uint32_t code[2] = {gamestate::HandCode(w.slot), gamestate::HandCode(slot2)};
                    const uint32_t kinds[2] = {type, gamestate::HandKind(slot2)};
                    const float units[2] = {modelUnitM, unit2};
                    static uint32_t told[2] = {};
                    for (int k = 0; k < 2; ++k) {
                        metalhead::Volume vol;
                        if (!metalhead::VolumeOf(code[k], strikedir::KindIndex(kinds[k]), &vol)) continue;
                        const weaponheadparts::Row* parts = weaponheadparts::RowOf(code[k]);
                        if (parts && parts->n > 0) {
                            for (int p = 0; p < parts->n; ++p)
                                for (int i = 0; i < 7; ++i) w.headPart[k][p][i] = parts->part[p][i];
                            w.headParts[k] = parts->n;
                        } else {
                            for (int i = 0; i < 3; ++i) { w.headPart[k][0][i] = vol.a[i]; w.headPart[k][0][3 + i] = vol.b[i]; }
                            w.headPart[k][0][6] = vol.r;
                            w.headParts[k] = 1;
                        }
                        if (told[k] != code[k] && units[k] > 0.0f) {   // once an item: its head as the mesh has it, and what it is made of
                            told[k] = code[k];
                            const float um = units[k] * 100.0f;
                            float rLo = 1e9f, rHi = 0.0f;
                            for (int p = 0; p < w.headParts[k]; ++p) { rLo = std::min(rLo, w.headPart[k][p][6]); rHi = std::max(rHi, w.headPart[k][p][6]); }
                            if (parts)
                                LogF("vrcam: weight - the %s weapon's head ('%c%c%c%c'): the mesh's %.0f cm along the shaft, %.0f cm out of it, %.1f cm thick -> %d capsule(s) r %.1f - %.1f cm "
                                     "(the one round it was r %.1f cm)", k ? "second" : "first", (char)(code[k] & 255), (char)((code[k] >> 8) & 255), (char)((code[k] >> 16) & 255),
                                     (char)((code[k] >> 24) & 255), parts->mesh[0] * um, parts->mesh[1] * um, parts->mesh[2] * um, w.headParts[k], rLo * um, rHi * um, vol.r * um);
                            else
                                LogF("vrcam: weight - the %s weapon's head ('%c%c%c%c'): no parts row - the one capsule round it, r %.1f cm", k ? "second" : "first",
                                     (char)(code[k] & 255), (char)((code[k] >> 8) & 255), (char)((code[k] >> 16) & 255), (char)((code[k] >> 24) & 255), vol.r * um);
                        }
                    }
                }
            }
            w.backTakeM = g_set.weightBackTakeCm.load() * 0.01f;
            w.feel = g_set.weightFeel.load() * 0.01f;
            // [flail] ball_weight_pct: a flail whose ball swings on its chain ([flail] chain) weighs its handle and links plus the ball(s) times the slider
            if (g_set.flailChain.load()) w.feel *= flailchain::WeaponMassFactor(flailchain::HeadOfCode(gamestate::HandCode(w.slot)), g_set.flailWeightPct.load() * 0.01f);
            w.strength = g_set.weightStrength.load() * 0.01f;
            w.gravity = g_set.weightGravity.load() * 0.01f;
            w.damping = g_set.weightDamping.load() * 0.01f;
            w.gravityFeel = g_set.weightGravityFeel.load();
            w.handsModel = g_set.weightHandsModel.load();
            w.handsModelFlags = g_set.weightHandsPalm.load() ? 1u : 0u;
            w.gripModel = g_set.weightGripModel.load();
            if (g_set.weightHeroStrength.load()) {   // the hero's Strength and the weapon's requirement, from the game (vr/hero_strength.h)
                const int cls = skel::HeroClass();
                w.heroStrength = true;
                w.heroStr = gamestate::HeroStrength();
                w.reqStr = gamestate::HandRequiredStrength(w.slot);
                w.strengthClassPct = cls >= 0 && cls < 8 ? g_set.weightStrengthClass[cls].load() : 100.0f;
                w.strengthEffect = g_set.weightStrengthEffect.load();
                w.strengthHonest = g_set.weightStrengthHonest.load();
            }
            w.twoHandsDouble = g_set.weightTwoHandsDouble.load();
            w.grabM = g_set.weightGrabCm.load() * 0.01f;
            w.letGoM = g_set.weightLetGoCm.load() * 0.01f;
            for (int k = 0; k < 3; ++k) w.fist[k] = g_set.weightFist[k].load() * 0.01f;
            w.gripFit = g_set.weightGripFit.load();
            w.gripLikeBase = g_set.weightGripLikeBase.load();
            w.gripFingers = g_set.weightGripFingers.load();
            w.attachApart = g_set.weightAttachApart.load();
            for (int k = 0; k < 6; ++k) { w.gripHand[0][k] = g_set.weightGripHand[0][k].load(); w.gripHand[1][k] = g_set.weightGripHand[1][k].load(); }
            // [weight] to_back: a long weapon (a staff, a spear, a polearm, a javelin, anything two-handed) lies diagonally across the back, a short one lower
            w.drawMode = g_set.shoulderDraw.load();   // [hands] shoulder_draw (F4 only, with the weight model: w.on)
            w.drawStowS = g_set.shoulderDrawStowMs.load() * 0.001f;
            w.shieldZone = w.drawMode && g_set.shieldStow.load() && gamestate::LeftShield();   // the left shoulder is the shield's: the weapon is drawn from the right one only
            w.afterDrop = w.drawMode ? 1 : g_set.weightAfterDrop.load();   // (1: with shoulder_draw the weapon goes to the back after the delay, drawn slung there - whatever after_drop says; and a weapon taken by the other hand is drawn where the body has it)
            w.stowAfterS = g_set.weightToBackMs.load() * 0.001f;
            {   // the ground the player sees under the hero: how far the head is over it (vr/weight_floor.h) - a let-go weapon falls to THAT, not to the room's floor
                const float upmWorld = std::max(1.0f, ViewHeight()) / UserEyeHeightM();
                w.headAboveGroundM = weightfloor::HeadAboveGroundM(g_eyeOk.load() ? g_eyeWorld[1].load() : std::nanf(""), g_heroPosNow[1], upmWorld, UserEyeHeightM());
            }
            w.takeHaptic = g_set.weightTakeHaptic.load() ? g_set.weightTakeHapticPct.load() * 0.01f : 0.0f;
            w.recallAny = g_set.weightRecallAny.load();
            w.monsterBodies = g_set.weightMonsterBodies.load() && viewgate::F4();   // [weight] monster_bodies: VR first person only
            w.ownBody = meleetouch::OwnBodyWanted() && viewgate::F4();               // [weight] own_body: the same, on its own
            w.worldContact = (worldcontact::WeaponWanted() || wallcollide::Wanted()) && viewgate::F4();   // [weight] world_contact / wall_collide: the same (the walls from the one that is on)
            w.stabIn = g_set.weightStabIn.load() && viewgate::F4();                 // [weight] stab_in: the same
            w.stabMinSpeed = g_set.stabMinSpeed.load();
            w.stabMaxAngleDeg = g_set.stabMaxAngleDeg.load();
            w.stabResistPct = g_set.stabResistPct.load();
            w.stabDepthCm = g_set.stabDepthCm.load();
            w.stabTearCm = g_set.stabTearCm.load();
            w.stabUnlockN = g_set.stabUnlockN.load();
            {   // [weight] stick_by_strength, stick_pct: how hard it sticks - the strength table's class multiplier (not the hero's Strength stat), as much as strength matters
                const int cls = skel::HeroClass();
                w.stickByStrength = g_set.stickByStrength.load() && g_set.weightHeroStrength.load();   // (the table is the hero's strength group's)
                w.stickPct = g_set.stickPct.load();
                w.stick = (float)stickstr::Factor(w.stickByStrength, cls >= 0 && cls < 8 ? g_set.weightStrengthClass[cls].load() : 100.0f, g_set.weightStrengthEffect.load(), w.stickPct);
            }
            w.stabDebug = g_set.stabDebug.load() && viewgate::F4();
            w.stabWithRun = g_set.stabWithRun.load();
            w.strikeMeasure = g_set.strikeMeasure.load() && viewgate::F4();
            w.strikeByForce = (g_set.strikeByForce.load() || meleedirectclient::WantsForce() || meleedirect::ByRules()) && viewgate::F4();   // [weight] strike_by_force: the strikes measured for hit by touch (also for [gameplay] melee_direct_client's force rule)
            w.monsterRagdoll = w.monsterBodies && g_set.weightMonsterRagdoll.load();   // [weight] monster_ragdoll (probe)
            w.thrownFlyMs = g_set.weightThrownFlyMs.load();
            w.throwReachPct = g_set.weightThrowReachPct.load();
            w.throwMaxCells = g_set.weightThrowMaxCells.load();
            w.unitsPerMetre = std::max(1.0f, ViewHeight()) / UserEyeHeightM();   // world units per metre at the hero's size (a cell is two units): the cap in metres
            w.thrownModel = g_set.weightThrownModel.load();
            // [hands] quick_throw: the game's missile is made that much sooner, so the model hands over to it sooner by the same time (a handoff of 0 stays 0)
            w.thrownHandoffMs = std::max(0.0f, g_set.weightThrownHandoffMs.load() - (float)animcut::CutMs(animcut::Kind::Throw));   // (a potion's rows are not cut: CutMs is 0 while one is in hand)
            w.thrownHandEmptyMs = g_set.weightThrownHandEmptyMs.load();
            w.thrownPotion = gamestate::HandIsThrowPotion(w.slot);   // a throwing potion in the hand: with potion_model_flies its model flies to the landing (vr/weight_throw.h)
            w.potionFlies = g_set.weightPotionFlies.load();
            w.slide = g_set.weightSlide.load();
            w.slideKinds = g_set.weightSlideKinds.load();
            w.hiltOnly = g_set.weightHiltOnly.load();
            for (int i = 0; i < gripzone::kCount; ++i) w.hiltCm[i] = g_set.weightHiltCm[i].load();
            w.backLong = w.twoHanded || type == D2RVR_TYPE_STAFF || type == D2RVR_TYPE_POLEARM || type == D2RVR_TYPE_SPEAR || type == D2RVR_TYPE_JAVELIN;
            for (int k = 0; k < 6; ++k) w.back[k] = (w.backLong ? g_set.weightBackLong[k] : g_set.weightBackShort[k]).load();
            in.staff = false;
            in.staffFreeLeft = false;
            in.leftHilt = false;
            // a hand is free when its slot is empty; the slot's own hand when it lets go of the weapon (skeletons)
            for (int side = 0; side < 2; ++side) in.handFree[side] = !(held & (1u << side));
            // [weight] second_lets_go: the second weapon let go - its hand is empty though the game's slot still has it: free (the empty hand's pose, the fist by its grip)
            if (w.second && weight::SecondLetGo()) in.handFree[w.slot ^ 1] = true;
        }
    }
    {   // staff_free_left: once per staff taken up, what the hook made of it
        static bool told = false;
        static uint32_t toldKind = 0;   // told again for another weapon held this way
        float dir[3], gap = 0.0f;
        const bool now = in.staff && in.staffFreeLeft && in.mode == 2 && skel::StaffAxis(dir, &gap);
        const uint32_t kindNow = gamestate::WeaponType() * 4u + (uint32_t)likeStaff;
        if (now && (!told || kindNow != toldKind)) {
            toldKind = kindNow;
            float sc[2];
            const int found = skel::GripHand(sc);
            const int wrist = in.staffHandAuto && found >= 0 ? found : in.staffHand;
            const uint32_t type = gamestate::WeaponType();
            LogF("vrcam: %s%s in the right hand (the game hangs it on the %s wrist%s; attach bones R %.2f L %.2f), hands %.2f model units "
                 "apart in its grip, shaft %.2f %.2f %.2f; left hand on it %s%s", likeStaff == 2 ? "two-handed " : "",
                 type < D2RVR_TYPE_COUNT ? kD2RVRWeaponTypeNames[type] : "?", wrist == 0 ? "right" : "left",
                 !in.staffHandAuto ? "" : found >= 0 ? ", read from its attach bones" : ", attach bones did not tell - [hands] spear_hand/sword_hand",
                 sc[0], sc[1], gap, dir[0], dir[1], dir[2],
                 in.grip[1] < 0.0f ? "always (bridge sends no grip - older than 0.13)" : "while its grip is held",
                 in.leftHilt ? " (on the hilt, does not turn it)" : "");
        }
        // (told again only once the staff is put away or another weapon taken: with [weight] off the hook's axis comes and goes, and each
        // return logged the line again - ~44 a minute in playful_pony's 0.214.0 log, at ~34 ms a line there)
        if (now) told = true;
        else if (!in.staff) told = false;
        // which bone axis the crossbow's stock was laid along (skeletons GunFrame) - it jumped with the grip
        static int toldAxis = 0;
        if (const int ax = now ? skel::GunAxis() : 0; ax && ax != toldAxis) {
            toldAxis = ax;
            LogF("vrcam: crossbow stock along its bone's %c%c axis (grip gap %.2f)%s", ax < 0 ? '-' : '+', "xyz"[abs(ax) - 1], gap,
                 g_set.xbowStockAxis.load() ? " - [hands] xbow_stock_axis" : " - from the grip");
        }
    }
    in.weaponType = (int)gamestate::WeaponType();
    in.weaponSide = (int)gamestate::WeaponHand();
    {   // [hands] left_slot_drawn_left (vr/drawn_hand.h): a weapon alone in the left slot is drawn by the game on the right attach bone - the pose carries that bone to the
        // left slot's (the hand that holds it), and a right-slot shield to the right forearm. F4 only; the pose confirms the game shows the right bone before it carries.
        drawnhand::Slots slots;
        for (int side = 0; side < 2; ++side) slots.kind[side] = gamestate::HandKind(side);
        slots.shield[0] = gamestate::RightShield();
        slots.shield[1] = gamestate::LeftShield();
        slots.two = gamestate::TwoHanded();
        const drawnhand::Plan plan = drawnhand::Decide(slots);
        const bool on = own && in.mode == 2 && viewgate::F4() && g_set.leftSlotDrawn.load();
        in.leftSlotDrawn = on && plan.carry;
        in.leftSlotShieldRight = in.leftSlotDrawn && plan.shieldToRight;
        in.shieldFistRightSlot = in.leftSlotShieldRight && g_set.shieldFist.load();   // [hands] shield_fist: the right slot's shield (F4 by leftSlotDrawn)
        static int told = -1;   // what the slots say, once a change (the pose tells whether it carried)
        const int key = !on ? 0 : 1 + (int)plan.why * 2 + (plan.shieldToRight ? 1 : 0);
        if (key != told && (told != -1 || key != 0)) {
            told = key;
            if (!on) Log("vrcam: left slot weapon - not looked at (not F4, the arms not on the controllers, or [hands] left_slot_drawn_left off)");
            else LogF("vrcam: left slot weapon - %s%s", drawnhand::WhyText(plan.why), plan.shieldToRight ? "; a shield in the right slot (to the right forearm)" : "");
        }
    }
    // The bow's own work - the rig pose, the string's place, the string hand's pose - is F4's alone: the other views keep the game's bow.
    in.bowRig = own && FullBody() && g_set.bowRigPose.load() && gamestate::WeaponType() == D2RVR_TYPE_BOW;   // [bow] rig_pose
    in.bowRigGrip = g_set.bowRigGrip.load();
    // [flail] chain: F4's alone like the rest; the hook itself knows a flail by its model (any hand slot)
    in.flailChain = own && FullBody() && g_set.flailChain.load();
    in.flailDamping = 0.6f * g_set.flailDampingPct.load() * 0.01f;
    in.flailSwing = g_set.flailSwingPct.load() * 0.01f;
    in.flailHit = g_set.flailHitPct.load() * 0.01f;
    in.flailWeight = g_set.flailWeightPct.load() * 0.01f;
    in.bowString = own && bowdrawwire::WantsModelString() && gamestate::WeaponType() == D2RVR_TYPE_BOW;   // [hands] bow_draw: the touch point off the posed bow
    in.bowHandPose = own && FullBody() && g_set.bowHandPose.load() && gamestate::WeaponType() == D2RVR_TYPE_BOW;   // [bow] hand_pose: relaxed, hooked on the string
    in.bowAim = own && FullBody() && g_set.bowAimAlong.load() && gamestate::WeaponType() == D2RVR_TYPE_BOW;   // [bow] aim_along_hands: F4 only like the rest of the bow's work
    in.bowAimBlendMs = g_set.bowAimBlendMs.load();
    in.bowAimRoll = g_set.bowAimRoll.load();
    for (int i = 0; i < 3; ++i) in.bowRestCm[i] = g_set.bowRestCm[i].load();   // [bow] arrow_rest_*: with the rig pose (the arrow is ours), F4 only like it
    in.bowRestModel = in.bowRig && g_set.bowRestModel.load();   // [bow] arrow_rest_model: the bow's own arrow rest, read off its skeleton
    in.bowRest = in.bowRig && (in.bowRestModel || in.bowRestCm[0] != 0.0f || in.bowRestCm[1] != 0.0f || in.bowRestCm[2] != 0.0f);
    in.bowRestClear = g_set.bowRestClear.load();
    in.bowAxis = own && FullBody() && bowdrawwire::DebugWanted() && gamestate::WeaponType() == D2RVR_TYPE_BOW;   // [debug] bow_vectors: the bow's real axis drawn
    in.bowStave = own && FullBody() && bowquiverwire::WantsOrbs() && gamestate::WeaponType() == D2RVR_TYPE_BOW;   // [bow] quiver_orbs: the bow's stave, for the orbs along it
    in.bowArrow = own && FullBody() && bowquiverwire::WantsArrowFx() && gamestate::WeaponType() == D2RVR_TYPE_BOW;   // [bow] arrow_fx: the bow's own arrow, for the light on it
    in.bowHook = g_set.bowHook.load();
    in.bowHookGame = g_set.bowHookGame.load();
    in.bowHookCurl = g_set.bowHookCurl.load();
    in.bowHookThumbDeg = g_set.bowHookThumbDeg.load();
    in.bowStringAnchor = g_set.bowStringAnchor.load();
    for (int i = 0; i < 3; ++i) in.bowAnchorCm[i] = g_set.bowAnchorCm[i].load();
    // the hand opposite the bow's aim hand (0 right, 1 left): the hand pose's string hand, and - the bow being in the other - where the
    // bow's rig and the aim look for the bow when the attach bones cannot tell (an Amazon's quiver shows both)
    in.bowStringSide = in.bowHandPose || in.bowRig || in.bowString || in.bowAim || in.bowAxis || in.bowStave || in.bowArrow ? AimHand() ^ 1 : -1;
    if (in.bowString) {   // a held bow that is not the hunter's rig: its layout, once, for the rig work
        static std::string toldProbe;
        const std::string probe = skel::BowProbe();
        if (!probe.empty() && probe != toldProbe) { toldProbe = probe; LogF("vrcam: bow rig: %s", probe.c_str()); }
    }
    if (in.bowAim) {   // [bow] aim_along_hands: once for each change, what the aim did (its angle is in the debug's five-a-second line)
        static const char* toldAim = nullptr;
        const char* why = nullptr;
        skel::BowAimState(nullptr, nullptr, nullptr, &why);
        static std::string toldWho;
        const std::string who = skel::BowAimWho();   // which wrist it took the bow to be on, and by what
        if (why != toldAim || who != toldWho) { toldAim = why; toldWho = who; Log(("vrcam: bow aim: " + std::string(why ? why : "") + (who.empty() ? "" : " (" + who + ")")).c_str()); }
    }
    if (in.bowStringAnchor && (in.bowAim || in.bowAxis || in.bowRest || in.bowRig || in.bowString)) {   // [bow] string_anchor: which bones the anchor is made of and in which pose, said once and again when it changes
        static std::string toldAnchor;
        const std::string who = skel::StringAnchorWho();
        if (!who.empty() && who != toldAnchor) { toldAnchor = who; LogF("vrcam: bow string anchor: %s", who.c_str()); }
    }
    if (in.bowRig || in.bowString || in.bowAim || in.bowAxis) {   // every bow skeleton the game poses, whose it is and what the rig did with it: on change, twice a second at most
        static std::string toldBows;
        static ULONGLONG toldBowsAt = 0;
        if (GetTickCount64() - toldBowsAt >= 500) {
            toldBowsAt = GetTickCount64();
            const std::string bows = skel::BowRigWho();
            if (bows != toldBows) { toldBows = bows; Log(("vrcam: bow skeletons: " + bows).c_str()); }
        }
    }
    if (in.bowHandPose) {   // [bow] hand_pose: once for each change, what the string hand's pose did
        static std::string told;
        const std::string now = skel::BowHandPoseDiag();
        if (now != told) { told = now; LogF("vrcam: bow hand pose: %s", now.c_str()); }
    }
    {   // [bow] rig_pose: once for each change, what the bow's rig made of the drawn string
        static const char* told = nullptr;
        const char* now = in.bowRig ? skel::BowRigStatus() : nullptr;
        if (now != told) { told = now; if (now) LogF("vrcam: bow rig pose: %s", now); }
        if (in.bowRig) { const std::string note = skel::BowRigTakeNote(); if (!note.empty()) Log(("vrcam: " + note).c_str()); }   // which bow, which layout, once
        static std::string toldArrow;
        if (in.bowRig) {   // what the game's own pose does with the arrow bone, when its range changes
            std::string a = skel::BowRigDiag();
            a.resize(std::min<size_t>(a.size(), a.find(" (") == std::string::npos ? a.size() : a.find(" (")));
            if (a != toldArrow) { toldArrow = a; Log(("vrcam: bow rig pose: " + a).c_str()); }
        }
    }
    {   // [flail] chain: once for each change, what the hero's flail's chain does; which flail models and chains were learned, once each
        static const char* told = nullptr;
        const char* now = in.flailChain ? skel::FlailStatus() : nullptr;
        if (now != told) { told = now; if (now) LogF("vrcam: flail chain: %s", now); }
        if (in.flailChain) { const std::string note = skel::FlailTakeNote(); if (!note.empty()) Log(("vrcam: " + note).c_str()); }
        if (in.flailChain) { const std::string frames = skel::FlailFramesLine(); if (!frames.empty()) Log(("vrcam: " + frames).c_str()); }   // one step a game frame
    }
    {   // [shield] heads_hang: once for each change, what the hero's head does; which head models were learned and where they hang from, once each
        static const char* told = nullptr;
        const char* now = in.headsHang ? skel::HeadStatus() : nullptr;
        if (now != told) { told = now; if (now) LogF("vrcam: head hang: %s", now); }
        if (in.headsHang) { const std::string note = skel::HeadTakeNote(); if (!note.empty()) Log(("vrcam: " + note).c_str()); }
        // which arm the head is on ([hands] shoulder_draw_shield moves it to the right one when the wand ends up in the left hand) and what holds it there
        static int toldArm = -9;
        const int wire = shieldarmwire::Arm();   // (the pose's own Input gets it there; this copy does not)
        const int arm = !in.headsHang ? -9 : wire == 0 || wire == 2 ? wire : in.headSide == 0 ? 10 : wire;   // 10: in the right hand slot
        if (arm != toldArm) {
            toldArm = arm;
            if (in.headsHang)
                LogF("vrcam: heads hang - the head is %s", arm == 0 ? (in.headsOtherHand ? "on the RIGHT arm (it followed the wand): hangs from the right hand ([shield] heads_hang_other_hand)"
                                                                                       : "on the RIGHT arm (it followed the wand): strapped to the right forearm and hung from that strap - the wrist's bend does not move it ([shield] heads_hang_other_hand off)")
                                                       : arm == 2 ? "put away (shoulder_draw_shield_stow): not drawn"
                                                       : arm == 10 ? (in.headsOtherHand ? "in the RIGHT hand slot: hangs from the right hand ([shield] heads_hang_other_hand)"
                                                                                        : "in the RIGHT hand slot, drawn by the game on the left arm: hangs from the left hand ([shield] heads_hang_other_hand off)")
                                                       : "on the left arm: hangs from the left hand");
        }
    }
    if (const std::string note = skel::ArmTakeNote(); !note.empty()) Log(("vrcam: " + note).c_str());   // the arms as drawn (once per rig), [arms] full_reach's work
    in.dollTrace = g_set.dollTrace.load();
    in.dollRebuild = g_set.dollRebuild.load();
    {   // what the pose hook noted - [debug] doll_trace: the hero's rig let go and taken again; always: the arms given back to the game's pose (F4)
        const std::string note = skel::DollTakeNote();
        for (size_t at = 0; at < note.size();) {
            const size_t end = std::min(note.find('\n', at), note.size());
            Log(("vrcam: " + note.substr(at, end - at)).c_str());
            at = end + 1;
        }
    }
    in.posedWeapon = meleetouch::Wanted() && FullBody();
    in.dualBlades = in.posedWeapon && bladeshape::DualWield(gamestate::HandKind(0), gamestate::HandKind(1));   // a blade in each hand: both bones kept   // [gameplay] melee_touch (F4 only): skel::PosedWeapon is made only while asked for
    // The grip is taken again for any change of what the two hands hold, not only of the kind: a barbarian's
    // axe and shield, then the shield for a dagger - still "Axe", the dagger hung where the shield's stance had
    // the left attach bone, out of the left hand (2026-10-06). Kept in the bits above the kind's own key.
    const int handsKey = (int)(gamestate::HandsKey() & 0x7FFFu) << 16;
    in.carryAxis = g_set.carryAxis.load();
    in.carryM = g_set.carryCm.load() * 0.01f;
    in.bothAttach = g_set.bothAttach.load() && (gamestate::TwoHanded() & D2RVR_TWO_HANDS_ON) && in.weaponType != D2RVR_TYPE_BOW && in.weaponType != D2RVR_TYPE_CROSSBOW;
    if (in.bothAttach) {   // which attach bone the game shows the weapon on, when that changes
        static int told = -1;
        float sz[2]; skel::AttachSizes(sz);
        const int now = (sz[0] > 0.5f ? 1 : 0) | (sz[1] > 0.5f ? 2 : 0);
        if (now != told) { told = now; LogF("vrcam: two-handed weapon's attach bones as the game animates them: R %.2f L %.2f", sz[0], sz[1]); }
        static ULONGLONG diagAt = 0;   // what the game's animation does with them, once a second ([debug] weapon_diag)
        if (g_set.weaponDiag.load() && GetTickCount64() - diagAt > 1000) {
            diagAt = GetTickCount64();
            float d[14]; skel::WeaponDiag(d);
            LogF("vrcam: 2H diag (game pose) R attach vs grip %.1f cm %.0f deg | L attach vs grip %.1f cm %.0f deg | skins apart %.1f cm | "
                 "attaches apart %.1f cm | from right wrist R %.1f L %.1f cm | walking %d", d[0], d[1], d[2], d[3], d[4], d[5], d[6], d[7], g_walkSteady.load() ? 1 : 0);
            LogF("vrcam: 2H ours: R attach vs grip %.1f cm %.0f deg (as we leave it) | det L %.2f R %.2f", d[10], d[11], d[12], d[13]);
            Log(("vrcam: 2H item: " + skel::WeaponItemDiag()).c_str());   // LogF stops at 256
            Log(("vrcam: 2H entity: " + skel::WeaponEntityDiag()).c_str());
        }
    }
    in.gunStock = in.staff && in.weaponType == D2RVR_TYPE_CROSSBOW;
    // a sword in both hands is held otherwise than in one (the game's 2HS animation): its own grip
    if (likeStaff == 2) in.weaponType += 0x100;
    // and the grip is taken relative to the wrist it hangs on: another wrist, another grip
    if (in.staff) in.weaponType += 0x1000 * (in.staffHand + 1);
    in.weaponType += handsKey;
    // Every weapon sits fast in its grip: following the game's animation, the bow,
    // the crossbow and the rest jumped about in the hand at every shot or blow
    // ("fix it all, no movement", 2026-10-05). Its own parts still move (a bow's
    // string). Javelins and throwing weapons too for now - a thrown one is hidden
    // by the game shrinking its bone, which stays the game's (skeletons.cpp);
    // that it flies out of the hand comes back later as an exception.
    in.holdGrip = true;
    in.attacking = g_skillHeld.load();
    for (int i = 0; i < 3; ++i) in.staffOffset[i] = g_set.staffOffset[i].load();
    for (int i = 0; i < 3; ++i) in.leftStaffOffset[i] = (in.gunStock ? g_set.xbowLeftOffset[i] : in.leftHilt ? g_set.leftSwordOffset[i] : g_set.leftStaffOffset[i]).load();
    // Weapon Adjust: the same for every two-handed weapon ("for all of them", 2026-10-06 - it was per kind);
    // a crossbow keeps its own (xbow_left_*), its left hand sits under the stock
    for (int i = 0; i < 3; ++i) in.leftStaffTurnDeg[i] = in.gunStock ? 0.0f : g_set.leftHoldTurn[i].load();
    if (!in.gunStock)
        for (int i = 0; i < 3; ++i) in.leftStaffOffset[i] += g_set.leftHold[i].load();
    in.leftStaffRollDeg = in.gunStock ? g_set.xbowLeftRoll.load() : 0.0f;
    in.leftStaffAtM = in.gunStock ? g_set.xbowLeftAtCm.load() * 0.01f : -1.0f;
    {   // the crossbow's left hand (vr/xbow_grip.h): VR first person (F4) only, each by its own key; elsewhere as before
        const bool f4 = in.gunStock && FullBody();
        in.xbowLatch = f4 && g_set.xbowGripLatch.load();
        in.xbowWrist = f4 && g_set.xbowWristTracked.load();
        // a grip taken from a wide pose has the left hand off the crossbow: only with the wrist on the controller is that hand not read from it
        in.xbowWide = f4 && g_set.xbowGripWide.load() && in.xbowWrist;
        in.xbowModel = f4 && g_set.xbowSupportModel.load();
        in.xbowDropM = g_set.xbowSupportDropCm.load() * 0.01f;
        in.xbowBackM = g_set.xbowSupportBackCm.load() * 0.01f;
        in.xbowBarrelDebug = f4 && g_set.xbowBarrelLine.load();
        in.xbowAimBarrel = f4 && g_set.xbowAimBarrel.load();
        in.xbowBoltOrigin = f4 && g_set.xbowBoltOrigin.load();
        in.xbowBoltShiftM[0] = g_set.xbowBoltFwdCm.load() * 0.01f;
        in.xbowBoltShiftM[1] = g_set.xbowBoltUpCm.load() * 0.01f;
        in.xbowBoltShiftM[2] = g_set.xbowBoltSideCm.load() * 0.01f;
        in.xbowHoldGrip = f4 && g_set.xbowHoldGrip.load();
        in.xbowSupportGame = f4 && g_set.xbowSupportGame.load();
        in.xbowSupportClose = f4 && g_set.xbowSupportClose.load();
        in.xbowHandover = f4 && g_set.xbowHandover.load();
        in.xbowBarrelForward = f4 && g_set.xbowBarrelForward.load();
        static std::string toldBarrel;   // what the barrel's reading says, on change
        // the barrel as drawn needs the renderer's world-matrix function hooked (potion_hide's hook, shared; it only reads for us)
        potionhide::WantHooks(in.xbowModel || in.xbowBarrelDebug || in.xbowAimBarrel || in.xbowBoltOrigin);
        if (in.xbowModel || in.xbowBarrelDebug || in.xbowAimBarrel || in.xbowBoltOrigin) {
            const std::string why = skel::XbowBarrelWhy();
            if (why != toldBarrel) { toldBarrel = why; Log(("vrcam: crossbow barrel (xbow_support_model): " + why).c_str()); }
        } else {
            toldBarrel.clear();
        }
        const std::string note = skel::XbowNoteTake();
        for (size_t at = 0; at < note.size();) {
            const size_t end = std::min(note.find('\n', at), note.size());
            Log(("vrcam: " + note.substr(at, end - at)).c_str());
            at = end + 1;
        }
    }
    in.staffGrabM = g_set.staffGrabCm.load() * 0.01f;
    if (const uint32_t type = gamestate::WeaponType(); type < D2RVR_TYPE_COUNT) memcpy(in.weaponAdj, g_set.weaponAdj[type], sizeof in.weaponAdj);
    // the left hand's weapon by its own kind (a sword in the left beside an axe in the right: the sword's sliders); nothing of its own there
    // (empty, a shield, a quiver): the same numbers as before
    if (const uint32_t left = gamestate::HandKind(1); left > D2RVR_TYPE_UNARMED && left < D2RVR_TYPE_COUNT) memcpy(in.weaponAdjLeft, g_set.weaponAdj[left], sizeof in.weaponAdjLeft);
    else memcpy(in.weaponAdjLeft, in.weaponAdj, sizeof in.weaponAdjLeft);
    memcpy(in.shrinkBone, g_set.shrinkBone, sizeof in.shrinkBone);
    in.lockUpper = own && FullBody() && g_set.lockUpper.load();   // the game's animation in the other views
    {   // [body] crouch (vr/crouch.h; from bearstonem/d2r-pcvr, MIT): you crouch, the camera goes down with your head, and the hero's
        // body goes down as far, his legs bent to keep his feet. VR first person (F4) only, its own tick, off by default: off, or in
        // F1, F2, F3 and the flat views, crouchDrop stays 0 and PoseBody is as before. The drop in metres becomes model units at
        // the camera's own scale - the hero's bind-pose eyes over your eye height (measured, [calibration], or set) - so the neck
        // lands under the lowered camera; nothing tuned by hand. Drawn bones only: no game state, hit box or movement changes.
        static crouch::Tracker tracker;
        static ULONGLONG last = 0;
        const ULONGLONG now = GetTickCount64();
        const float dt = last ? (float)(now - last) * 0.001f : 0.0f;
        last = now;
        const bool want = own && FullBody() && g_set.crouch.load();
        static bool toldOn = false;
        static int toldLegs = -2, toldCrouches = 0;
        if (want != toldOn && g_set.crouch.load() == want) {   // the tick, not a view change
            toldOn = want;
            Log(want ? "vrcam: crouch - the hero crouches when you do ([body] crouch, F4)" : "vrcam: crouch - off, the hero stands as the game poses him");
        }
        if (!want) {
            tracker.Reset();
        } else {
            const ULONGLONG at = g_headDownAt.load();
            const bool fresh = at && now - at < 250;   // the camera follows the head's height and drew a moment ago
            crouch::Params p;
            p.enterM = g_set.crouchCm.load() * 0.01f;
            p.floorM = UserEyeHeightM();
            const bool was = tracker.Crouched();
            const float downM = tracker.Step(fresh, g_headDownM.load(), dt, p);
            in.crouchDrop = downM * std::max(1.0f, ViewHeight()) / UserEyeHeightM() / std::max(0.1f, g_heroScale.load());
            if (tracker.Crouched() && !was && toldCrouches < 5) {
                ++toldCrouches;
                LogF("vrcam: crouch - the head %.0f cm below its standing height (threshold %.0f cm): the body goes down with it", g_headDownM.load() * 100.0f,
                     p.enterM * 100.0f);
            }
            if (const int legs = skel::CrouchLegs(nullptr); legs >= 0 && legs != toldLegs) {
                toldLegs = legs;
                Log(legs ? "vrcam: crouch - the hero's legs found (hip, knee, foot each side): they bend to keep his feet"
                         : "vrcam: crouch - this hero's rig has no leg chain found (a bone named foot or ankle under knee and hip): he stays standing");
            }
        }
    }
#endif
    in.legsUnder = g_set.legsUnder.load();
    // [shapeshift] forms_first_person: a druid's werewolf / werebear as our body (skeletons.cpp Learn / PoseBody), VR F4 only; off, or in
    // F1, F2, F3 and the flat views, the form's rig is never ours and the game draws its own beast, as before
    in.formGraft = own && g_set.formsFirstPerson.load() && viewgate::F4();
    // [shapeshift] claw_hits: the grafted form's paws are the touch's blades (skel::PosedWeapon paws; melee_touch.cpp judges them)
    in.clawHits = in.formGraft && in.posedWeapon && g_set.clawHits.load();
    in.formHeight[0] = g_set.formHeight[0].load();
    in.formHeight[1] = g_set.formHeight[1].load();
    // [body] flat_hold_trunk: flat first person (F3), the game's own animation - a swing took the torso out from under the camera. As F4
    // holds the body under the head: the trunk's axis in the bind pose, the hips under it, the arms still the game's (skeletons.cpp PoseBody)
    in.holdTrunk = own && FlatRules() && g_set.flatHoldTrunk.load();   // (flat F3, VR F5)
    // [body] flat_hold_trunk_twist: and the arms keep the chest's turn the hold drops (a side swing crosses in front, not past the camera)
    in.holdTrunkTwist = in.holdTrunk && g_set.flatHoldTrunkTwist.load();
    // [body] flat_hide_shoulder_right / _left: flat first person (F3), the shoulder pads a swing lifts in front of the camera not drawn (vr/shoulder_pads.h)
    for (int s = 0; s < 2; ++s) in.hidePad[s] = own && FlatRules() && g_set.flatHideShoulder[s].load();
    in.walkBack = g_set.walkBack.load();
    in.walkBackReverse = g_set.walkBackReverse.load();
    in.dollFeet = g_set.dollFeet.load() && !vrVanilla;   // (in every other view; VR F1 / F3 the game's)
    // [body] legs_rear and all it carries (the hold, the cones, the side walk): never in F1 (from above) or F3 (the floor), VR or flat - the game's own
    // animation there, as vanilla (Serg, 0.192.35: "in F1 and F3 don't freeze the doll at all")
    in.legsRear = g_set.legsRear.load() && poseviews::Allowed(poseviews::kHeroLegs, platform, view);
    in.legsRearCycle = g_set.legsRearCycle.load();
    in.legsFrontConeDeg = g_set.legsFrontConeDeg.load();
    in.legsRearConeDeg = g_set.legsRearConeDeg.load();
    in.legsSideGame = g_set.legsSideGame.load();
    in.legsTurn = in.legsSideGame && g_set.legsTurn.load();
    in.legsSideRagdoll = in.legsRear && !in.legsSideGame && g_set.legsSideRagdoll.load() && stridelib::Ensure();   // (the library loaded here, never in the pose hook)
    in.legsSideSteps = in.legsSideRagdoll && !g_set.legsSideGait.load() && stridelib::HasSteps();   // (the steps the default since 0.192.36)
    in.legsSideCross = in.legsSideSteps && g_set.legsSideCross.load();   // (a library older than stride 2.2 reads no stagger: its bound)
    in.heroAnimMode = HeroAnimMode();   // (walk_back_reverse keeps the game's walk and run only - not a Whirlwind, a Leap, a knockback)
    in.followJump = own && g_set.followJump.load();
    in.jumpFrom = g_set.jumpFrom.load();
    {   // the hero's own eye height, once per hero (class) and when it changes
        static float toldEye = 0.0f;
        float eye = 0.0f, lift = 0.0f;
        if (skel::HeroEye(&eye, &lift) && fabsf(eye - toldEye) > 0.01f) {
            toldEye = eye;
            LogF("vrcam: the hero's eyes stand %.2f model units up = %.2f world units (scale %.3f)%s",
                 eye, eye * g_heroScale.load(), g_heroScale.load(),
                 g_set.heightAuto.load() ? " - the camera's height" : " - unused, [camera] height_auto=0");
        }
    }
    static int toldLock = 0;
    if (const int ls = skel::LockState(); ls != toldLock) {
        toldLock = ls;
        Log(ls > 0 ? "vrcam: bind pose read - the body above the pelvis can be held still"
                   : "vrcam: the bind pose did not read as a pose - [body] lock stays off");
    }
    // a measured arm span fits the arm bones to it (skeletons.cpp) and the hands stay 1:1: [arms] scale counts as 1 then
    in.armSpanM = calib::MeasuredSpanM();
    // [calibration] default_span: nothing measured - fitted all the same, to a person's span for the eye height (skeletons.cpp works it out from userHeadM); F4 only
    in.defaultSpan = !(in.armSpanM > 0.0f) && g_set.defaultSpan.load() && viewgate::F4();
    in.scale = in.armSpanM > 0.0f || in.defaultSpan ? 1.0f : g_set.armScale.load();
    in.fullReach = g_set.fullReach.load() && viewgate::F4();   // [arms] full_reach: F4 only
    calib::NoteSpanInUse(in.armSpanM > 0.0f ? in.armSpanM : in.defaultSpan ? bodycal::DefaultSpan(UserEyeHeightM()) : 0.0f);   // the headset panel's Arm span stepper shows it
    in.wrist = g_set.wrist.load();
    in.wristDeg[0] = g_set.wristPitch.load(); in.wristDeg[1] = g_set.wristYaw.load(); in.wristDeg[2] = g_set.wristRoll.load();
    float yaw = 0.0f;
    in.handOffset[0] = g_set.handSide.load() * 0.01f;
    in.handOffset[1] = g_set.handUp.load() * 0.01f;
    in.handOffset[2] = -g_set.handFwd.load() * 0.01f;
    bool eyeOk = false;
    in.haveYaw = on && (in.mode == 2 || in.bodyTurn > 0) && CameraYawInModel(&yaw, in.eyeModel, &eyeOk);
    in.haveEye = in.haveYaw && eyeOk;
    in.haveCamFwd = in.haveYaw && CameraForwardInModel(in.camFwd);   // ([debug] body_dump)
#if D2RVR_FIRST_PERSON
    {   // [body] attack_lean (vr/attack_lean.h): the 2D views - the monitor's F2 and F3 (our camera), VR F2. Not VR F1 / F3 (the game's own hero there,
        // vr/body/pose_views.h) nor F4 (the arms are the controllers'). The crosshair's ray in the hero's model space, read here when the body's turn did not.
        const bool leanView = on && ((platform == 0 && (view == 2 || view == 3)) || (platform == 1 && view == 2)) && !Overhead();
        // [body] flat_aim_tilt (vr/aim_tilt.h): the monitor's F3 - the arms tilt with the crosshair all the time, and onto the monster's body under it while
        // the attack plays; attack_lean steps aside there (both would turn the arms). The camera's forward in the hero's model, read here when the body's turn did not.
        const bool tiltView = on && platform == 0 && view == 3 && !Overhead();
        in.aimTilt = tiltView && g_set.flatAimTilt.load();
        in.aimTiltPct = ArView() ? g_set.f5AimTiltPct.load() : g_set.flatAimTiltPct.load();   // ([body] f5_aim_tilt_pct: VR F5's own share)
        in.aimTiltMaxDeg = g_set.flatAimTiltMaxDeg.load();
        in.aimTiltTarget = g_set.flatAimTiltTarget.load();
        if (in.aimTilt) {
            if (!in.haveYaw) {
                float tiltYaw = 0.0f, tiltEye[3];
                bool tiltEyeOk = false;
                CameraYawInModel(&tiltYaw, tiltEye, &tiltEyeOk);   // (refreshes the forward and the model's matrix it is read through)
            }
            in.aimFwdOk = CameraForwardInModel(in.aimFwd);
            float w[3];
            const bool fresh = FlatAimBody(w, (ULONGLONG)aimtilt::kFreshMs, &in.aimBodyAgeMs);
            in.aimBodyOk = in.aimTiltTarget && fresh && WorldPointInModel(w, in.aimBody);
        }
        {
            static int toldTilt = -1;   // on / off and why, when it changes
            const int tiltState = !g_set.flatAimTilt.load() ? 0 : !tiltView ? 1 : !in.aimFwdOk ? 2 : 3;
            if (tiltState != toldTilt) {
                toldTilt = tiltState;
                static const char* const kTiltWhy[4] = {"off ([body] flat_aim_tilt)", "not in this view (the monitor's F3 only)",
                                                        "the camera's forward in the hero's model is not known yet", "on"};
                char tail[200] = "";
                if (tiltState == 3)
                    snprintf(tail, sizeof tail, ": the arms follow %.0f %% of the crosshair's pitch, at most %.0f deg%s (drawn only; attack_lean steps aside here)",
                             in.aimTiltPct, in.aimTiltMaxDeg, in.aimTiltTarget ? ", onto the monster's body under it through a swing" : "");
                LogF("vrcam: aim tilt - %s%s", kTiltWhy[tiltState], tail);
            }
        }
        in.attackLean = leanView && g_set.attackLean.load() && !in.aimTilt;
        in.attackLeanMaxDeg = g_set.attackLeanMaxDeg.load();
        in.leanView = platform * 10 + view;
        if (in.attackLean) {
            float leanYaw = 0.0f;
            bool leanEyeOk = in.haveEye;
            if (in.haveEye) memcpy(in.leanEye, in.eyeModel, sizeof in.leanEye);
            else if (!CameraYawInModel(&leanYaw, in.leanEye, &leanEyeOk)) leanEyeOk = false;
            in.leanRayOk = leanEyeOk && CameraForwardInModel(in.leanFwd);
        }
        static int toldLean = -1;   // on / off and why, when it changes
        const int leanState = !g_set.attackLean.load() ? 0 : !leanView ? 1 : in.aimTilt ? 4 : !in.leanRayOk ? 2 : 3;
        if (leanState != toldLean) {
            toldLean = leanState;
            static const char* const kLeanWhy[5] = {"off ([body] attack_lean)", "not in this view (the monitor's F2 / F3 and VR F2 only)",
                                                    "the camera's ray in the hero's model is not known yet", "on",
                                                    "aside in F3 ([body] flat_aim_tilt turns the arms there)"};
            LogF("vrcam: attack lean - %s%s", kLeanWhy[leanState],
                 leanState == 3 ? (std::string(": the swing leans toward where the crosshair looks, at most ") + std::to_string((int)std::lround(in.attackLeanMaxDeg)) +
                                   " deg (drawn only)").c_str() : "");
        }
        if (const std::string note = skel::AttackLeanTakeNote(); !note.empty())
            for (size_t at = 0; at < note.size();) {
                const size_t end = std::min(note.find('\n', at), note.size());
                Log(("vrcam: " + note.substr(at, end - at)).c_str());
                at = end + 1;
            }
    }
#endif
    {   // [body] flat_weapon_adjust (vr/flat_weapon.h): flat F3, each arm with its weapon moved along the camera's axes by its kind's [flat_weapon_<kind>]
        const int kinds[2] = {flatweapon::KindFor(0, (int)gamestate::WeaponType(), (int)gamestate::HandKind(1), D2RVR_TYPE_UNARMED, D2RVR_TYPE_COUNT),
                              flatweapon::KindFor(1, (int)gamestate::WeaponType(), (int)gamestate::HandKind(1), D2RVR_TYPE_UNARMED, D2RVR_TYPE_COUNT)};
        for (int side = 0; side < 2; ++side)
            for (int k = 0; k < 3; ++k)
                in.flatWeaponCm[side][k] = kinds[side] > D2RVR_TYPE_UNKNOWN && kinds[side] < D2RVR_TYPE_COUNT ? g_set.weaponFlat[kinds[side]][side * 3 + k] : 0.0f;
        const flatweapon::Why why = flatweapon::Gate(g_set.flatWeaponAdjust.load(), platform, own, in.mode,
                                                     flatweapon::Any(in.flatWeaponCm[0]) || flatweapon::Any(in.flatWeaponCm[1]));
        in.flatWeapon = why == flatweapon::Why::On && in.haveYaw;
        in.haveCamRight = in.flatWeapon && CameraRightInModel(in.camRight);
        in.flatWeapon = in.flatWeapon && in.haveCamRight && in.haveCamFwd;
        // the log: the numbers in use and why, whenever they or the reason change (not every tick: a line costs ~1 ms)
        static float told[2][3] = {{NAN, NAN, NAN}, {NAN, NAN, NAN}};
        static int toldWhy = -1, toldKind[2] = {-1, -1}, toldOn = -1;
        const int whyN = (int)why, on = in.flatWeapon ? 1 : 0;
        if (platform == 0 && (whyN != toldWhy || on != toldOn || kinds[0] != toldKind[0] || kinds[1] != toldKind[1] || memcmp(told, in.flatWeaponCm, sizeof told) != 0)) {
            toldWhy = whyN; toldOn = on; toldKind[0] = kinds[0]; toldKind[1] = kinds[1];
            memcpy(told, in.flatWeaponCm, sizeof told);
            const auto name = [](int k) { return k > D2RVR_TYPE_UNKNOWN && k < D2RVR_TYPE_COUNT ? kD2RVRWeaponTypeNames[k] : "none"; };
            const float* r = in.flatWeaponCm[0];
            const float* l = in.flatWeaponCm[1];
            LogF("vrcam: flat weapon adjust (F3) %s%s - right arm (%s) %.1f out, %.1f up, %.1f ahead cm; left arm (%s) %.1f out, %.1f up, %.1f ahead cm "
                 "([flat_weapon_<kind>] right_* / left_*; visual only, the attack is the game's)",
                 flatweapon::WhyText(why), why == flatweapon::Why::On && !on ? " but waiting for the camera's axes in the hero's model" : "",
                 name(kinds[0]), r[0], r[1], r[2], name(kinds[1]), l[0], l[1], l[2]);
        }
    }
    // the offset turns arms and body together: both read "ahead" from this yaw
    in.yawInModel = in.haveYaw ? g_set.facingSign.load() * yaw + g_set.bodyYawDeg.load() * 0.0174532925f : 0.0f;
#if D2RVR_FIRST_PERSON
    // [weight] grab_bodies (vr/grab_wire.cpp): F4 only; a hand may take a body when it is empty - no item in its slot, or the weight model's weapon not in it
    // (dropped, on the back) - holds no bottle, its grip is no other gesture's (the swap behind a shoulder, the bow's string, the throw) and the weight model
    // would not take the weapon with it (TakeZone: the weapon first, as for the belt)
    in.itemsOn = on && in.mode == 2 && g_set.weightGrabItems.load() && viewgate::F4();   // [weight] grab_items
    in.wallsOn = on && in.mode == 2 && worldcontact::HandsWanted() && viewgate::F4();   // [weight] world_contact_hands
    // [weight] grab_props: the same hands take the level's props (knock_props' world) - either box ticked
    in.grabBodies = g_set.weightGrabBodies.load();
    in.grabProps = g_set.weightGrabProps.load() && knockprops::GrabReady();
    in.grabOn = on && in.mode == 2 && (in.grabBodies || in.grabProps) && viewgate::F4();
    in.grabBodies = in.grabBodies && in.grabOn;
    in.grabProps = in.grabProps && in.grabOn;
    {
        const uint32_t wc = gamestate::WeaponClass();
        // A crossbow held the staff's way ([bow] xbow_two_hands, in.staff): its hands are vrcam's own handFree - the right holds it, and with staff_free_left the
        // left is free unless it is on the crossbow (the skeleton hook's word). The bow's rule took the aim hand - the left with [bow] ranged_left - as the one
        // holding it, and the free left hand took no NPC (Serg 2026-12-12: "the left holds nothing, the crossbow is in the right").
        const bool xbowStaff = wc == 4 && in.staff;
        const bool ranged = (wc == 3 || wc == 4) && !xbowStaff;   // D2RVR_WEAPON_BOW, D2RVR_WEAPON_CROSSBOW: the bow hand holds it, the string hand is free (grabbodies::BusyWhy)
        const int bowHand = ranged ? AimHand() : -1;
        bool leftOnXbow = false;
        if (xbowStaff && in.staffFreeLeft) {
            float axis[3];
            if (!skel::StaffAxis(axis, nullptr, &leftOnXbow)) leftOnXbow = false;
        }
        // [shapeshift] a grafted werewolf / werebear holds nothing: the druid's weapon is in her slots, not in the paws - both paws are free for the grab, as empty hands
        // (the gestures that own a grip - a bottle, the throw, a shoulder - still keep it). Its grip point is the paw's palm (grab_wire, skel::PawGrip).
        const bool paws = in.formGraft && skel::GraftedForm() != 0;
        {
            static bool told = false;
            if (paws != told && in.grabOn) {
                told = paws;
                Log(paws ? "vrcam: grab - the form's paws are free hands: they take and throw at their palms ([weight] grab_bodies / grab_throw, F4)"
                         : "vrcam: grab - a person's hands again");
            }
        }
        for (int side = 0; side < 2; ++side) {
            grabbodies::HandCase c;
            c.weightOn = in.weight.on;
            c.weightHolds = in.weight.on && weight::HoldsWeapon(side);
            c.secondHere = in.weight.on && weight::SecondHand() == side;
            c.weightSlot = in.weight.on && side == in.weight.slot;
            c.slotFree = in.handFree[side] && !(side == 1 && leftOnXbow);   // (the staff in both hands too: vrcam's own word; the left on the crossbow holds it)
            c.ranged = ranged;
            c.bowHand = side == bowHand;
            if (paws) {   // (a paw: no weapon in it, none of the weight model's, no bow)
                c.weightHolds = c.secondHere = c.weightSlot = c.ranged = c.bowHand = false;
                c.slotFree = true;
            }
            c.bottle = engitem::BeltBusy(side);
            c.shoulder = shoulderwire::Claims(side);
            c.bowString = bowdrawwire::HoldsGrip(side);
            c.throwGrip = throwwire::GripIsThrowsAt(throwhand::XrOfSide(side));
            {   // the weapon taken first only where the grip takes it in reach - its shaft (1) or the back (2); its call from afar (3) gives way to a body under the palm
                const int zone = in.weight.on ? weight::TakeZone(side, nullptr) : 0;
                c.takeZone = !paws && (zone == 1 || zone == 2);
            }
            in.grabBusy[side] = grabbodies::BusyWhy(c);
            in.grabFree[side] = in.grabOn && in.grabBusy[side] == 0;
            // [weight] grab_items: free as for a body, and the bodies' grab not over a body or holding one with it
            in.itemsFree[side] = in.itemsOn && in.grabBusy[side] == 0 && !(((grabwire::OverBody() | grabwire::Holding()) >> side) & 1u);
            {   // [weight] grab_items_empty_grip (vr/empty_grip.h): an empty hand's grip alone takes the item its ray lit - the verdict, for point_pickup's listener
                emptygrip::In eg;
                eg.on = on && in.mode == 2 && viewgate::F4() && g_set.weightGrabItemsEmptyGrip.load() && g_set.pointPickup.load();
                eg.panel = skillwheel::IsOpen();
                eg.busy = in.grabBusy[side];
                eg.recall = !paws && in.weight.on && weight::TakeZone(side, nullptr) == 3;   // the right grip calls a dropped weapon back: the recall's
                eg.bodyOrProp = (((grabwire::OverBody() | grabwire::Holding()) >> side) & 1u) != 0;
                eg.nearItem = pointpickup::ItemNear(side == 0 ? 1 : 0);
                pointpickup::SetEmptyGrip(side == 0 ? 1 : 0, (int)emptygrip::Decide(eg));
            }
        }
    }
    in.itemsReachM = g_set.weightGrabItemsReachCm.load() * 0.01f;
    in.grabReachM = g_set.weightGrabReachCm.load() * 0.01f;
    in.grabBreakM = g_set.weightGrabBreakCm.load() * 0.01f;
    in.grabArmReach = g_set.weightGrabArmReach.load();   // [weight] grab_arm_reach
    in.armWorldLate = g_set.orbDrawnHand.load();   // [hud] hand_vitals_orb_drawn_hand
    // [hud] hand_vitals_orb_on_bone: the forearms' boxes only while the balls want them ([shapeshift] hand_vitals_orb_form_auto: the druid's and her form's skin measured by them)
    in.armBox = handvitals::OrbsOn() && (handvitals::Settings().orbOnBone || (handvitals::Settings().orbFormAuto && g_set.formsFirstPerson.load()));
    // ([weight] strength: the hands' strength, as on the weapon; [shapeshift] wolf_strength_pct / bear_strength_pct: a grafted form's paws stronger - the grab's hand and
    // the knock-down's hold and throw, the weight model only: vr/form_strength.h)
    {
        const int form = in.formGraft ? skel::GraftedForm() : 0;
        const float factor = formstrength::Factor(form, g_set.formStrengthPct[0].load(), g_set.formStrengthPct[1].load());
        in.grabStrength = formstrength::Hands(g_set.weightStrength.load() * 0.01f, form, g_set.formStrengthPct[0].load(), g_set.formStrengthPct[1].load());
        knockdown::SetFormStrength(factor);
    }
    in.grabWrap = in.grabOn && g_set.weightGrabWrap.load();   // [weight] grab_wrap (with grab_bodies or grab_props)
    in.grabMuscle = g_set.weightGrabMusclePct.load() * 0.01f;   // [weight] grab_muscle_pct
    // The Gestures tab's Play (vr/gesture_play_wire.h): the take moves the drawn arms - from the controllers, once, back to them. F4 only, visual only:
    // the grab, the items and the walls' hands rest meanwhile (and the touch attacks nothing: meleetouch::SetPaused)
    if (gplaywire::Playing() && sh && in.mode == 2 && viewgate::F4()) {
        const float pitch = sh->pitchValid ? sh->headPitchDeg * 0.0174532925f : 0.0f;
        const float* room = sh->roomMagic == D2RVR_ROOM_MAGIC ? sh->headRoom : nullptr;
        float ctlGrip[2] = {std::max(0.0f, in.grip[0]), std::max(0.0f, in.grip[1])};
        gplay::Arms a;
        if (gplaywire::ArmsNow(pitch, in.hand, in.rot, ctlGrip, room, &a)) {
            for (int side = 0; side < 2; ++side) {
                if (!(a.valid & (1u << side))) continue;
                for (int k = 0; k < 3; ++k) in.hand[side][k] = a.hand[side][k];
                for (int k = 0; k < 4; ++k) in.rot[side][k] = a.rot[side][k];
                in.grip[side] = a.grip[side];
                in.handsValid |= 1u << side;
                in.grabFree[side] = false;
                in.itemsFree[side] = false;
            }
            in.grabOn = in.grabBodies = in.grabProps = false;
            in.itemsOn = false;
            in.wallsOn = false;
            in.grabWrap = false;
        }
    }
    {   // [world] town_heads_look: the town's people turn their heads to your eyes - VR F4, in a town, the eyes known (menus too: a vendor you talk to
        // keeps looking at you while the trade is up). Who looks is decided again at each visit (a new salt when a town is entered).
        static int level = 0;
        static ULONGLONG levelAt = 0, mercsAt = 0;
        static uint32_t salt = 0;
        static skel::HeadLookIn look;   // (this thread only: the hirelings kept between their reads)
        const ULONGLONG now = GetTickCount64();
        const bool wanted = g_set.townHeadsLook.load();
        if (wanted && on && now - levelAt >= 250) {
            levelAt = now;
            const int was = level;
            level = SewerLevel(SewerHero());
            if (level != was && clientverdict::IsTown(level)) salt = (uint32_t)now ^ (uint32_t)(level * 2654435761u);
        }
        const bool town = on && level > 0 && clientverdict::IsTown(level);
        look.wanted = wanted;
        look.on = wanted && town && own && viewgate::F4() && g_eyeOk.load();
        for (int i = 0; i < 3; ++i) look.eye[i] = g_eyeWorld[i].load();
        look.upm = std::max(1.0f, ViewHeight()) / UserEyeHeightM();
        look.rangeM = g_set.townHeadsRangeM.load();
        look.chance = g_set.townHeadsChance.load();
        look.yawDeg = g_set.townHeadsYaw.load();
        look.upDeg = g_set.townHeadsUp.load();
        look.downDeg = g_set.townHeadsDown.load();
        look.salt = salt;
        if (look.on && now - mercsAt >= 500) {   // the mercenaries' places: an NPC model standing there is a hireling (the rogues' and guards' models are shared)
            mercsAt = now;
            look.hirelings = (int)meleetouch::HirelingSpots(merctint::kHirelingClasses, merctint::kHirelingCount, look.hireling, 8);
        }
        if (!look.on) look.hirelings = 0;
        skel::SetHeadLook(look);
        if (wanted) {
            static bool told = false;
            if (look.on != told) {
                told = look.on;
                LogF("vrcam: town heads look - %s", look.on ? "on: the town's people near you may turn their heads to you" :
                     !town ? "waiting: not in a town" : !own || !viewgate::F4() ? "waiting: not in F4" : "waiting: the eyes are not known yet");
            }
            const std::string note = skel::HeadLookNote();
            for (size_t at = 0; at < note.size();) {
                const size_t end = std::min(note.find('\n', at), note.size());
                LogF("vrcam: %s", note.substr(at, end - at).c_str());
                at = end + 1;
            }
        }
    }
#endif
    skel::Set(in);
}

}  // namespace vrc
