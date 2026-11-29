// portal_ring.h - [render] portal_ring_on_oval (VR) / [input] flat_portal_ring_on_oval (flat): the town portal's blue ring kept on its black
// oval in F2 and F3 too, not only in first person.
//
// Why the oval stood beside the ring (sajmonsoft's decoding of vfx_town_portal*.particles, github.com/sotodeshi/d2r3dflat CHANGES.md section 6,
// and bearstonem/d2r-pcvr's live captures, vr/portal_billboard.h): the black oval (renderer "portalBack", fx_mesh_portalSphere*) stays where
// the portal object puts it, at the effect's anchor (0, 4, 0). The blue ring's meshes are cards born again and again, each placed 3 units
// from that anchor along the camera's direction at its birth and turned to that camera. For the game's one fixed camera that offset runs
// along the line of sight and the ring is drawn round the oval; from any other camera, or one that turns, the ring lands up to 3 units
// beside the oval ("the ring leaves the centre"). [stereo] portal_once / portal_centers (vr/billboards.cpp, after bearstonem/d2r-pcvr, MIT)
// already undo that in first person: the cards' centres collapse onto the anchor and face the head's centre, upright toward the portal.
// This key lets that same correction run in F2 (behind the hero, VR and flat) and VR F3 (the game on the floor), so the ring sits on the
// oval there too (flat F3 is first person: it had it already). F1, the game's own angle from above, is left alone; the oval itself is never moved.
//
// Pure part; the test is cleanroom/tests/portal_ring_test.cpp, the game side vr/billboards.cpp and vr/frame/frame_order.cpp.
#pragma once

#include <cmath>

namespace portalring {

// Whether the portal's correction runs now. on: our camera is on (g_enabled); thirdPerson / overhead: the views' kinds (vr/view/view_state.h);
// viewNow: 1..5 (ViewNow, VR or flat); allViews: this platform's key. First person keeps its old rule (always, as before this key).
inline bool Wants(bool on, bool inWorld, bool menuOpen, bool thirdPerson, bool overhead, int viewNow, bool allViews) {
    if (!on || !inWorld || menuOpen) return false;
    if (!thirdPerson && !overhead) return true;            // first person (VR F4, flat F3): as before
    return allViews && (viewNow == 2 || viewNow == 3);     // F2 / F3 through our camera; F1 (the game's angle from above) and F5 never
}

// How near the native view's eye must be to the head's centre (squared, world units) for that view to count as ours - bearstonem's guard is
// 2 units; an eye half a gap away (F3's diorama scale, a wide third-person gap) is let in with a unit to spare. Shadow and other views of the
// game stay far from the head.
inline float ReachSq(float eyeHalf) {
    if (!std::isfinite(eyeHalf) || eyeHalf <= 1.0f) return 4.0f;
    const float r = std::fmin(eyeHalf, 50.0f) + 1.0f;
    return r * r;
}

}  // namespace portalring
