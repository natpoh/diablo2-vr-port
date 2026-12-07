// obj_box.h - [input] portal_aim_box: in F2 / F3 the game's mouse point goes onto a portal, a waypoint or stairs at the middle of the game's own
// selection box for it, not at its feet - so the game's own hover finds it, and its click takes it, as in the isometric view (F1).
//
// Player rivas_10 (Discord #support, 2026-12-05, 0.229): in third and first person the Arcane Sanctuary's red portal in the palace cellar and the
// passage into Duriel's room cannot be clicked, and walking into them does not take them either; a town portal works; F1 works.
// Why: the game finds what is under its mouse by the GROUND point its mouse ray stands for, tested against each unit's box as its own view from
// above draws it (vr/flat_body.h). An object's box is its Objects.txt row - Left, Top, Width, Height round its place, in the game's old 2D pixels,
// y down - moved by its drawing offset (Xoffset, Yoffset). F2 / F3 put the game's mouse point on an object's FEET (flat_body_pick's cell, the
// walk-in's and portal_auto's click): its cell's middle, 8 pixels below its place in that view. A town portal's box reaches 10 pixels below its
// place (-40, -100, 80 x 110): the feet are in it, it works. The Arcane portal's ends at its place (-30, -80, 60 x 80), the Hellgate's and the
// Arcane teleport pads' too, Duriel's Lair's starts 38 pixels above it (-40, -80, 80 x 80 moved -14, -38), the Ancients' gateway's 47: the feet
// are never in them - no hover, a walk-in's or portal_auto's click waits for a hover that never comes, and a click with nothing hovered is a shot.
//
// The fix: the point the game is handed for such an object is the middle of its box - the part the plain box and the moved one share (which of
// the two the game's hover tests is not known; their common part is in both), else the moved one - turned from pixels into cells as the game's
// view from above lays them: x right 16 pixels a cell along (x - y), y down 8 along (x + y). (Bodies are hovered on the same line behind their
// place: flat_body.h's 0.0612 cells a pixel of height against 0.0625 here.) No box of its own (waypoints, most stairs objects): the feet, as before.
// The game's own hover and click then do the rest - nothing of ours decides what is entered.
//
// Pure: the table is vr/obj_box.inc (tools/gen_obj_box.py from the game's Objects.txt). Test: cleanroom/tests/obj_box_test.cpp.
#pragma once

#include <algorithm>
#include <cstdint>

namespace objbox {

struct Box {
    int16_t left = 0, top = 0, width = 0, height = 0;   // round the object's place, the game's old 2D pixels, y down
    int16_t xoff = 0, yoff = 0;                         // the drawing offset (Objects.txt Xoffset, Yoffset)
};

#include "obj_box.inc"

inline const Box* Of(uint32_t cls) { return cls < (uint32_t)kBoxN ? &kBox[cls] : nullptr; }

// The pixel the game's hover is sure to find the object at, round its place: the middle of what the plain box and the moved one share (a
// common part at least 4 pixels each way), else of the moved one. False: no box of its own.
inline bool AimPixel(const Box& b, float* px, float* py) {
    if (b.width <= 0 || b.height <= 0) return false;
    const float l0 = b.left, r0 = float(b.left + b.width), t0 = b.top, d0 = float(b.top + b.height);
    const float l1 = l0 + b.xoff, r1 = r0 + b.xoff, t1 = t0 + b.yoff, d1 = d0 + b.yoff;
    float l = std::max(l0, l1), r = std::min(r0, r1), t = std::max(t0, t1), d = std::min(d0, d1);
    if (r - l < 4.0f || d - t < 4.0f) { l = l1; r = r1; t = t1; d = d1; }
    *px = 0.5f * (l + r);
    *py = 0.5f * (t + d);
    return true;
}

// A pixel offset in the game's view from above as cells on its grid: x right = 16 pixels a cell along (x - y), y down = 8 along (x + y).
inline void PixelToCells(float px, float py, float* dx, float* dy) {
    *dx = px / 32.0f + py / 16.0f;
    *dy = py / 16.0f - px / 32.0f;
}
// ... and back (the test's check that the point lies in the box).
inline void CellsToPixel(float dx, float dy, float* px, float* py) {
    *px = (dx - dy) * 16.0f;
    *py = (dx + dy) * 8.0f;
}

// Whether a pixel round the place lies in the plain box and in the moved one (the test; the log).
inline bool InPlain(const Box& b, float px, float py) {
    return b.width > 0 && b.height > 0 && px >= b.left && px <= b.left + b.width && py >= b.top && py <= b.top + b.height;
}
inline bool InMoved(const Box& b, float px, float py) {
    return b.width > 0 && b.height > 0 && px >= b.left + b.xoff && px <= b.left + b.width + b.xoff && py >= b.top + b.yoff &&
           py <= b.top + b.height + b.yoff;
}

// Which objects: portals (4), waypoints (5), stairs / trap doors / level entrances (6) - flat_pick_obj.inc's kinds.
inline bool KindWanted(int objKind) { return objKind == 4 || objKind == 5 || objKind == 6; }

// The cells to add to an object's FEET (its cell's middle: place + 0.5, as flat_body_pick, the walk-in and portal_auto hand it) for the point
// the game's hover finds it at. False: not such an object, or no box of its own - the feet stay.
inline bool AimFromFeet(uint32_t cls, int objKind, float* dx, float* dy) {
    const Box* b = Of(cls);
    float px = 0.0f, py = 0.0f;
    if (!KindWanted(objKind) || !b || !AimPixel(*b, &px, &py)) return false;
    PixelToCells(px, py, dx, dy);
    *dx -= 0.5f;   // (from the place, not its cell's middle)
    *dy -= 0.5f;
    return true;
}

}  // namespace objbox
